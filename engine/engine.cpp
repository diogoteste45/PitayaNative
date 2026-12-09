#include "engine.hpp"
#include "recomp.hpp"
#include "cfg.hpp"
#include "vita.hpp"
#include "kernel.hpp"
#include "bridge.hpp"
#include "diagnostic_state.hpp"
#include "compatibility.hpp"
#include "local_guest.hpp"
#include "../gxm_vk/shader_cache.hpp"
#include <vector>
#include <atomic>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#ifdef __ANDROID__
#include <android/log.h>
#include <dlfcn.h>
#endif
namespace pitaya::engine {
namespace {std::mutex lock;std::filesystem::path logFile;DiagnosticState diagnostics;}
std::string boot_local_guest(const std::filesystem::path& input,const std::filesystem::path& modules,const std::filesystem::path& app,const std::filesystem::path& save,const std::string& title,const hle::AppBackend& source){
 static std::mutex bootMutex;std::unique_lock guard(bootMutex,std::try_to_lock);
 if(!guard.owns_lock())return "ERROR: outro guest em execução";
 // Always collect static evidence before strict execution, even if the linker rejects.
 prepare(input,modules);
 try{
  LocalGuest guest(load_local_modules(input,modules));
  if(!guest.module.moduleRecords.empty()){
   std::error_code ec;auto relative=std::filesystem::relative(input,app,ec);
   if(!ec&&!relative.empty()&&!relative.is_absolute()){
     bool valid=true;for(const auto& part:relative)if(part==".."||part==".")valid=false;
     if(valid)guest.module.moduleRecords.front().logicalPath="app0:/"+relative.generic_string();
   }
  }
  Bridge bridge([](const std::string& s){log(s);});guest.attach(bridge);
  bridge.kernel.mount(app,save,title,source);
  auto cp=cache_path();if(!cp.empty()){
    bridge.kernel.gxm.shaderCache=cp.parent_path()/"pitaya-shader-cache-v1";
    auto warm=gxm::warm_shader_cache_file(input,bridge.kernel.gxm.shaderCache);
    log("[GXM-AOT] candidates="+std::to_string(warm.candidates)+" translated="+std::to_string(warm.translated)+" cached="+std::to_string(warm.hits)+" rejected="+std::to_string(warm.rejected)+" limited="+std::to_string(warm.limited));
  }
  bridge.audit=[](uint32_t library,uint32_t nid,uint32_t thread){diagnostics.hle(library,nid,thread);};
  bridge.fault=[](const std::string& s){diagnostics.fault(s);};
  auto run=[&](uint32_t start,uint32_t budget){
   uint32_t r[16]{},flags=0;r[13]=guest.base+uint32_t(guest.memory.size())-16;r[14]=0xffffffffu;
   auto status=bridge.execute(r,&flags,budget,start);
   std::ostringstream s;s<<"[LOCAL] status="<<status<<" r0="<<r[0]<<" pc=0x"<<std::hex<<r[15]<<" nid=0x"<<bridge.lastNid.load();
   log(s.str());return std::pair{status,r[0]};
  };
  log("[LOCAL] mapped and linked plaintext modules; ARM/Thumb interpreter");
  if(guest.module.opaqueTlsExports)log("[LOCAL] TLS export metadata unbound count="+std::to_string(guest.module.opaqueTlsExports)+"; cross-module TLS imports rejected");
  unsigned completed=0;
  auto append=[&](const std::string& line){log(line);std::lock_guard guard(lock);if(!logFile.empty()){std::ofstream f(logFile.parent_path()/"compatibility.txt",std::ios::app);f<<line<<'\n';}};
  auto progress=[&](const std::string& state){append("runtime_initializers_total="+std::to_string(guest.module.initializers.size())+"\nruntime_initializers_completed="+std::to_string(completed)+"\nruntime_execution_state="+state+"\nruntime_main_reached_bytes="+std::to_string(guest.covered_main_bytes())+"\nruntime_main_executable_bytes="+std::to_string(guest.mainExecutableBytes));};
  auto initLine=[&](size_t index,const std::string& state){std::ostringstream out;out<<"initializer index="<<index<<" module="<<guest.module.initializerModules.at(index)<<" address=0x"<<std::hex<<guest.module.initializers[index]<<std::dec<<" "<<state;return out.str();};
  progress("linked");
  for(size_t i=0;i<guest.module.initializers.size();++i)append(initLine(i,"state=planned"));
  for(size_t i=0;i<guest.module.initializers.size();++i){
   auto init=guest.module.initializers[i];append(initLine(i,"state=starting budget=1000000 guest_deadline_ms=10000"));
   auto begin=std::chrono::steady_clock::now();auto [status,result]=run(init,1000000u);
   auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count();
   bool ok=Bridge::initializer_completed(status,result);
   append(initLine(i,"state="+std::string(ok?"completed":"failed")+" status="+std::to_string(status)+" return="+std::to_string(result)+" elapsed_ms="+std::to_string(elapsed)+(ok&&status==2?" completion=exit_thread":"")));
   if(!ok){
     for(size_t j=i+1;j<guest.module.initializers.size();++j)append(initLine(j,"state=not_run reason=earlier_initializer_failed"));
     bridge.finish_threads();progress("initializer_failed");return "Inicializador módulo #"+std::to_string(guest.module.initializerModules[i])+": status "+std::to_string(status)+", retorno "+std::to_string(result)+". Exporte os logs.";
   }
   guest.mark_module_started(guest.module.initializerModules[i]);++completed;
  }
  guest.mark_module_started(0);progress("entry_started");
  log("[LOCAL] entering actual guest entry");
  auto [status,result]=run(0,20000000u);bridge.finish_threads();progress(status<0?"entry_fault":"entry_returned");
  std::string report="Execução local: status "+std::to_string(status)+", retorno "+std::to_string(result)+"; quadros SceDisplay="+std::to_string(bridge.kernel.display.frames.load())+".";
  log(report);return report;
 }catch(const std::exception& e){
  auto reason=loader_rejection(e.what());
  log("[LOCAL] loader/runtime rejected: "+reason);
  {std::lock_guard guard(lock);if(!logFile.empty()){std::ofstream file(logFile.parent_path()/"compatibility.txt",std::ios::app);file<<"runtime_loader=failed\nruntime_reason="<<reason<<"\n";}}
  return "ERROR: "+reason;
 }
}
std::string diagnostic_snapshot(unsigned kind){if(kind==0)return diagnostics.modules_text();if(kind==1)return diagnostics.hle_text();if(kind==3)return diagnostics.fault_text();if(kind==2||kind==4||kind==5){std::lock_guard guard(lock);if(logFile.empty())return {};auto path=logFile.parent_path()/(kind==4?"last-performance.txt":kind==5?"last-vulkan.txt":"compatibility.txt");std::error_code ec;auto size=std::filesystem::file_size(path,ec);if(ec||size>4*1024*1024)return {};std::ifstream in(path);return std::string(std::istreambuf_iterator<char>(in),{});}return {};}
std::filesystem::path cache_path(){std::lock_guard guard(lock);return logFile.empty()?std::filesystem::path{}:logFile.parent_path()/"pitaya-vk.cache";}
void log(const std::string& message){
  std::lock_guard guard(lock);
  if(!logFile.empty()){
    std::error_code ec;auto size=std::filesystem::file_size(logFile,ec);
    if(!ec && size>1024*1024){std::ofstream reset(logFile,std::ios::trunc);}
    if(message.starts_with("[PERF] ")){std::ofstream last(logFile.parent_path()/"last-performance.txt",std::ios::trunc);last<<message<<'\n';}
    if(message.starts_with("[Vulkan] loader=")){std::ofstream last(logFile.parent_path()/"last-vulkan.txt",std::ios::trunc);last<<message<<'\n';}
    std::ofstream f(logFile,std::ios::app);f<<message<<'\n';
  }
#ifdef __ANDROID__
  __android_log_print(ANDROID_LOG_INFO,"PitayaEngine","%s",message.c_str());
#endif
}
#ifdef __ANDROID__
static std::atomic<uint32_t> sdkInput=0;
void set_sdk_input(uint32_t bits){sdkInput.store(bits);}
uint32_t sdk_input(){return sdkInput.load();}
struct GuestHandle {void* h;const char* name;~GuestHandle(){if(h){dlclose(h);diagnostics.unloaded(name);log(std::string("[MODULE] unloaded ")+name);}}};
bool run_watchdog_probe(){
  const char* library="libpitaya_guest_tls_probe.so";
  void* handle=dlopen(library,RTLD_NOW|RTLD_LOCAL);if(!handle)return false;
  GuestHandle close{handle,library};diagnostics.loaded(library);
  using Size=size_t(*)();using Base=uint32_t(*)();using Init=bool(*)(uint8_t*,size_t);
  auto baseFn=reinterpret_cast<Base>(dlsym(handle,"pitaya_guest_base"));
  auto sizeFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_size"));
  auto heapFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_heap"));
  auto init=reinterpret_cast<Init>(dlsym(handle,"pitaya_guest_init"));
  auto entry=reinterpret_cast<Bridge::Entry>(dlsym(handle,"pitaya_guest_run"));
  auto tlsSize=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_tls_size"));
  auto tlsInit=reinterpret_cast<Bridge::TlsInit>(dlsym(handle,"pitaya_guest_tls_init"));
  auto tlsSet=reinterpret_cast<Bridge::TlsSet>(dlsym(handle,"pitaya_guest_set_tls"));
  auto watchdog=reinterpret_cast<void(*)(uint32_t)>(dlsym(handle,"pitaya_guest_set_watchdog_ms"));
  if(!baseFn||!sizeFn||!heapFn||!init||!entry||!tlsSize||!tlsInit||!tlsSet||!watchdog)return false;
  auto base=baseFn();auto size=sizeFn();if(size<65536||size>34*1024*1024||uint64_t(base)+size>UINT32_MAX)return false;
  std::vector<uint8_t> memory(size);if(!init(memory.data(),size))return false;
  Bridge bridge([](const std::string&){});bridge.attach(memory.data(),base,size,heapFn());bridge.run=entry;
  if(!bridge.configure_tls(tlsSize(),tlsInit,tlsSet))return false;
  uint32_t regs[16]{},flags=0;regs[14]=0xffffffffu;
  if(bridge.execute(regs,&flags,100)!=0||regs[0]!=42)return false;
  std::string fault;bridge.fault=[&](const std::string& value){fault=value;diagnostics.fault(value);};
  // A 1 ms deadline may expire before the fixture reaches its import on a
  // scheduled emulator. Keep the real watchdog, but allow the short prefix.
  watchdog(100);auto result=bridge.execute(regs,&flags,UINT32_MAX,base+32);watchdog(10000);
  bool ok=result==-5&&fault.find("pc=0x81000024")!=std::string::npos&&fault.find("nid=0xdeadbeef")!=std::string::npos&&fault.find("library=0x11223344")!=std::string::npos;
  if(ok)log("Synthetic guest watchdog and TLS verified");else log("Synthetic watchdog verification failed: "+fault);return ok;
}
static bool run_linked(const char* library,bool sdk,GuestFrame* frameOut=nullptr,int mode=0){
  void* handle=dlopen(library,RTLD_NOW|RTLD_LOCAL);
  if(!handle){log(std::string("guest load failed: ")+library);return false;}
  GuestHandle close{handle,library};diagnostics.loaded(library);log(std::string("[MODULE] loaded ")+library);
  using Base=uint32_t(*)();using Size=size_t(*)();using Init=bool(*)(uint8_t*,size_t);
  using Entry=int(*)(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
  auto baseFn=reinterpret_cast<Base>(dlsym(handle,"pitaya_guest_base"));
  auto sizeFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_size"));
  auto heapFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_heap"));
  auto init=reinterpret_cast<Init>(dlsym(handle,"pitaya_guest_init"));
  auto entry=reinterpret_cast<Entry>(dlsym(handle,"pitaya_guest_run"));
  if(!baseFn||!sizeFn||!heapFn||!init||!entry){log("guest exports missing");return false;}
  auto base=baseFn();auto size=sizeFn();if(size<4096||size>34*1024*1024||uint64_t(base)+size>UINT32_MAX){log("guest layout invalid");return false;}
  std::vector<uint8_t> memory(size);if(!init(memory.data(),size))return false;
  std::string trace;Bridge bridge([&](auto s){log(s);trace+=s+"\n";});
  bridge.attach(memory.data(),base,size,heapFn());bridge.run=entry;
  auto tlsSize=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_tls_size"));
  auto tlsInit=reinterpret_cast<Bridge::TlsInit>(dlsym(handle,"pitaya_guest_tls_init"));
  auto tlsSet=reinterpret_cast<Bridge::TlsSet>(dlsym(handle,"pitaya_guest_set_tls"));
  if(tlsSize&&!bridge.configure_tls(tlsSize(),tlsInit,tlsSet)){log("guest TLS allocation failed");return false;}
  bridge.audit=[](uint32_t library,uint32_t nid,uint32_t thread){diagnostics.hle(library,nid,thread);};
  bridge.fault=[](const std::string& text){diagnostics.fault(text);};
  auto cp=cache_path();if(!cp.empty())bridge.kernel.gxm.shaderCache=cp.parent_path()/"pitaya-shader-cache-v1";
  auto initCount=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_module_init_count"));
  auto initAddress=reinterpret_cast<uint32_t(*)(size_t)>(dlsym(handle,"pitaya_guest_module_init_address"));
  if(bool(initCount)!=bool(initAddress)||(initCount&&initCount()>7)){log("module initializer metadata invalid");return false;}
  if(initCount)for(size_t i=0;i<initCount();++i){
    auto start=initAddress(i);if(!start){log("module initializer address missing");return false;}
    uint32_t regs[16]{},flags=0;regs[13]=base+uint32_t(size)-16;regs[14]=0xffffffffu;
    auto status=bridge.execute(regs,&flags,1000000u,start);
    if(!Bridge::initializer_completed(status,regs[0])){log("module initializer failed");bridge.finish_threads();return false;}
  }
  auto input=sdk_input();
  if(mode==7){bridge.kernel.controller.buttons=(input&1)?0x4000:0;if(input&2){hle::Kernel::TouchPoint p{0,128,uint16_t((input>>2)&2047),uint16_t((input>>13)&2047)};bridge.kernel.set_touch(0,{&p,1});}}
  uint32_t r[16]{},f=0;r[13]=base+uint32_t(size)-16;r[14]=0xffffffff;
  if(sdk)r[0]=uint32_t(mode);
  auto status=bridge.execute(r,&f,sdk?1000000u:10000u);
  bridge.finish_threads();
  if(sdk)log("GXM shader cache hits="+std::to_string(bridge.kernel.gxm.shaderHits)+" misses="+std::to_string(bridge.kernel.gxm.shaderMisses));
  bool ok=status==0&&r[0]==(sdk?0u:0xffffffffu)&&trace.find("call _sceKernelCreateSema")!=std::string::npos&&trace.find("call _sceKernelWaitSema")!=std::string::npos;
  if(sdk&&mode==7){
    auto& frame=bridge.kernel.frame;unsigned channel=(input&2)?2:(input&1)?1:0;
    ok=status==0&&r[0]==0&&frame.width==480&&frame.height==272&&frame.rgba.size()==480*272*4&&trace.find("call sceCtrlPeekBufferPositive")!=std::string::npos&&trace.find("call sceTouchPeek")!=std::string::npos;
    for(size_t i=0;ok&&i<frame.rgba.size();i+=4)for(unsigned c=0;c<4;++c)if(frame.rgba[i+c]!=(c==channel||c==3?255:0))ok=false;
    if(ok&&frameOut){frameOut->width=frame.width;frameOut->height=frame.height;frameOut->rgba=std::move(frame.rgba);}
    if(ok)log("SDK input color verified channel="+std::to_string(channel));
  }else if(sdk&&mode==3){
    auto pcm=bridge.kernel.audio.samples();
    ok=status==0&&r[0]==0&&pcm.size()==128&&pcm[0]==0&&pcm[32]==20000&&pcm[33]==-20000&&pcm[96]==-20000&&pcm[97]==20000&&trace.find("call sceAudioOutReleasePort")!=std::string::npos;
    if(ok)log("SDK AAudio PCM write and drain verified");
  }else if(sdk){
    const auto& frame=bridge.kernel.frame;
    bool pixels=frame.width==480&&frame.height==272&&frame.rgba.size()==480*272*4&&frame.rgba[0]==0xf0&&frame.rgba[1]==0x20&&frame.rgba[2]==0xa0&&frame.rgba[frame.rgba.size()-4]==0x60&&frame.rgba[frame.rgba.size()-3]==0xd0;
    ok=ok&&trace.find("guest worker completed status=2")!=std::string::npos&&trace.find("call sceKernelDeleteSema")!=std::string::npos&&trace.find("call sceKernelGetSystemTimeWide")!=std::string::npos;
    if(mode==0||mode==1)ok=ok&&pixels&&trace.find("call _sceDisplaySetFrameBuf")!=std::string::npos;
    else ok=ok&&trace.find("call _sceDisplaySetFrameBuf")==std::string::npos;
    if(mode!=1)ok=ok&&bridge.kernel.gxm.draw.queued&&trace.find("call sceGxmDraw")!=std::string::npos;
    else ok=ok&&!bridge.kernel.gxm.draw.queued;
    if(mode==6)ok=ok&&bridge.kernel.gxm.capturedFrames.size()==12&&bridge.kernel.gxm.draw.matrixEnabled;
    if(mode==5)ok=ok&&bridge.kernel.gxm.draw.depthEnabled&&bridge.kernel.gxm.draw.depthWrite&&bridge.kernel.gxm.draw.indices.size()==36&&bridge.kernel.gxm.draw.texRgba.size()==16;
    if(mode==4)ok=ok&&bridge.kernel.gxm.draw.texRgba.size()==16&&trace.find("call sceGxmSetFragmentTexture")!=std::string::npos;
    if(mode==8||mode==9){
      const auto& d=bridge.kernel.gxm.draw;unsigned w=mode==8?16:8,channel=mode==8?2:0;
      ok=ok&&d.depthEnabled&&d.texWidth==w&&d.texHeight==8&&d.texRgba.size()==w*8*4&&trace.find("call sceGxmTextureInitSwizzled")!=std::string::npos;
      for(size_t i=0;ok&&i<d.texRgba.size();++i)if(d.texRgba[i]!=(i%4==channel||i%4==3?255:0))ok=false;
    }
    if(ok&&frameOut){frameOut->width=frame.width;frameOut->height=frame.height;frameOut->rgba=frame.rgba;frameOut->draw=bridge.kernel.gxm.draw;frameOut->frames=std::move(bridge.kernel.gxm.capturedFrames);}
  }
  else ok=ok&&trace.find("unimplemented NID 0xdeadbeef")!=std::string::npos;
  std::ostringstream out;out<<(sdk?"SDK homebrew":"SCE import fixture")<<(ok?" executed":" FAILED")<<" status="<<status<<" r0="<<r[0]<<" pc=0x"<<std::hex<<r[15]<<" lastNID=0x"<<bridge.lastNid.load()<<" lastLibrary=0x"<<bridge.lastLibrary.load();log(out.str());return ok;
}
std::string boot_guest(const std::filesystem::path& app,const std::filesystem::path& save,const std::string& title,const hle::AppBackend& source,bool fixture){
  // Only the build-time packaged library (or the fixed original test fixture).
  // Do not dlopen an arbitrary file selected from shared storage.
  static std::mutex bootLock;std::unique_lock guard(bootLock,std::try_to_lock);
  if(!guard.owns_lock())return "ERROR: outro guest em execução";
  const char* library=fixture?"libpitaya_guest_import.so":"libpitaya_guest_boot.so";
  void* handle=dlopen(library,RTLD_NOW|RTLD_LOCAL);
  if(!handle)return "ERROR: APK sem biblioteca ARM64 do jogo";
  GuestHandle close{handle,library};diagnostics.loaded(library);
  log(std::string("[BOOT] loaded ")+library);
  using Size=size_t(*)();using Base=uint32_t(*)();using Init=bool(*)(uint8_t*,size_t);
  auto baseFn=reinterpret_cast<Base>(dlsym(handle,"pitaya_guest_base"));
  auto sizeFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_size"));
  auto heapFn=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_heap"));
  auto init=reinterpret_cast<Init>(dlsym(handle,"pitaya_guest_init"));
  auto entry=reinterpret_cast<Bridge::Entry>(dlsym(handle,"pitaya_guest_run"));
  auto tlsSize=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_tls_size"));
  auto tlsInit=reinterpret_cast<Bridge::TlsInit>(dlsym(handle,"pitaya_guest_tls_init"));
  auto tlsSet=reinterpret_cast<Bridge::TlsSet>(dlsym(handle,"pitaya_guest_set_tls"));
  auto initCount=reinterpret_cast<Size>(dlsym(handle,"pitaya_guest_module_init_count"));
  auto initAddress=reinterpret_cast<uint32_t(*)(size_t)>(dlsym(handle,"pitaya_guest_module_init_address"));
  if(!baseFn||!sizeFn||!heapFn||!init||!entry||bool(initCount)!=bool(initAddress))return "ERROR: ABI guest incompatível";
  uint32_t base=baseFn();size_t size=sizeFn(),heap=heapFn();
  if(size<131072||size>128u*1024*1024||heap>size-131072||uint64_t(base)+size>UINT32_MAX)return "ERROR: memória guest inválida";
  if(initCount&&initCount()>7)return "ERROR: excesso de inicializadores";
  std::vector<uint8_t> memory(size);
  if(!init(memory.data(),size))return "ERROR: falha ao mapear guest";
  Bridge bridge([](const std::string& s){log(s);});
  bridge.attach(memory.data(),base,size,heap);bridge.run=entry;bridge.strictImports=true;
  if(auto paramFn=reinterpret_cast<uint32_t(*)()>(dlsym(handle,"pitaya_guest_process_param"))){
    auto addr=paramFn();
    if(addr&&(addr<base||uint64_t(addr)-base+48>heap||(addr&3u)))return "ERROR: parâmetros de processo inválidos";
    bridge.processParamAddress=addr;
  }
  bridge.kernel.mount(app,save,title,source);
  bridge.audit=[](uint32_t library,uint32_t nid,uint32_t thread){diagnostics.hle(library,nid,thread);};
  bridge.fault=[](const std::string& s){diagnostics.fault(s);};
  if(tlsSize&&!bridge.configure_tls(tlsSize(),tlsInit,tlsSet))return "ERROR: TLS guest inválido";
  auto cp=cache_path();if(!cp.empty())bridge.kernel.gxm.shaderCache=cp.parent_path()/"pitaya-shader-cache-v1";
  auto run=[&](uint32_t start,uint32_t budget){
    uint32_t regs[16]{},flags=0;regs[13]=base+uint32_t(size)-16;regs[14]=0xffffffffu;
    int status=bridge.execute(regs,&flags,budget,start);
    std::ostringstream out;out<<"[BOOT] status="<<status<<" r0="<<regs[0]<<" pc=0x"<<std::hex<<regs[15]<<" nid=0x"<<bridge.lastNid.load()<<std::dec;
    log(out.str());return std::pair{status,regs[0]};
  };
  if(initCount)for(size_t i=0;i<initCount();++i){
    uint32_t start=initAddress(i);if(!start)return "ERROR: inicializador sem endereço";
    log("[BOOT] module initializer "+std::to_string(i));
    auto [status,result]=run(start,1000000u);
    if(!Bridge::initializer_completed(status,result)){bridge.finish_threads();return "Inicializador interrompido: status "+std::to_string(status)+", retorno "+std::to_string(result)+". Exporte o ZIP.";}
  }
  log("[BOOT] entering actual guest entry point");
  auto [status,result]=run(0,20000000u);
  bridge.finish_threads();
  std::string message="Execução guest: status "+std::to_string(status)+", retorno "+std::to_string(result);
  message+="; quadros SceDisplay="+std::to_string(bridge.kernel.display.frames.load())+". Exporte o ZIP. Não é validação de jogabilidade.";
  log(message);return message;
}
bool has_sdk_guest(){
#ifdef PITAYA_HAS_SDK_GUEST
  return true;
#else
  return false;
#endif
}
static std::atomic<int> sdkRequested=0;
static std::mutex driverLock;static std::filesystem::path requestedDriver;
void request_driver(std::filesystem::path path){std::lock_guard g(driverLock);requestedDriver=std::move(path);}
std::filesystem::path take_driver_request(){std::lock_guard g(driverLock);auto path=std::move(requestedDriver);requestedDriver.clear();return path;}
void request_sdk(int mode){sdkInput.store(0);sdkRequested.store(mode);}
int take_sdk_request(){return sdkRequested.exchange(0);}
GuestFrame run_sdk_frame(int mode){
  GuestFrame frame;
  if(!has_sdk_guest()||!run_linked("libpitaya_guest_sdk.so",true,&frame,mode))throw std::runtime_error("SDK homebrew failed");
  return frame;
}
static void run_fixture(){
  void* handle=dlopen("libpitaya_guest_fixture.so",RTLD_NOW|RTLD_LOCAL);
  if(!handle){const char* err=dlerror();log(std::string("AOT fixture load failed: ")+(err?err:"unknown"));return;}
  GuestHandle close{handle,"libpitaya_guest_fixture.so"};diagnostics.loaded(close.name);log(std::string("[MODULE] loaded ")+close.name);
  using Entry=int(*)(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
  auto entry=reinterpret_cast<Entry>(dlsym(handle,"pitaya_guest_entry"));
  uint32_t regs[16]{},flags=0;uint8_t mem[16]{};regs[1]=0x2000;
  if(entry&&entry(regs,&flags,mem,0x2000,sizeof mem,32)==0&&regs[0]==42&&mem[0]==42&&(flags&(1u<<30)))
    log("AOT fixture executed: r0=42, memory=42, Z=1");
  else log("AOT fixture execution failed");
}
#endif
std::string initialize(const std::filesystem::path& path){
  {std::lock_guard guard(lock);std::ofstream f(path,std::ios::app);if(!f)throw std::runtime_error("cannot open engine log");logFile=path;}
  static hle::Kernel kernel(16*1024*1024,[](const std::string& s){log(s);});
  log("engine loaded");
#ifdef __ANDROID__
  run_fixture();
  run_linked("libpitaya_guest_import.so",false);
#ifdef PITAYA_HAS_SDK_GUEST
  run_linked("libpitaya_guest_sdk.so",true);
#endif
#endif
  return "engine loaded";
}
std::string prepare(const std::filesystem::path& in,const std::filesystem::path& out){
 // Static analysis only. No generated C++ or guest execution on phone.
 auto report=compatibility_file(in,out);
 {std::lock_guard guard(lock);if(logFile.empty())return "ERROR: engine not initialized";
 auto path=logFile.parent_path()/"compatibility.txt";auto temp=path;temp+=".tmp";
 std::ofstream file(temp);if(!(file<<report))return "ERROR: report write failed";file.close();std::error_code ec;std::filesystem::rename(temp,path,ec);if(ec)return "ERROR: report save failed";}
 log("Compatibility report generated; no guest execution");
 if(report.find("loader=ok\n")!=std::string::npos){
   auto rejected=report.find("runtime_link_reason=");
   if(rejected!=std::string::npos){auto end=report.find('\n',rejected);return "Relatório de compatibilidade pronto • execução bloqueada: "+report.substr(rejected+20,end-rejected-20);}
   return "Relatório de compatibilidade pronto. Exporte o ZIP.";
 }
 if(report.find("reason=unrecognized executable header\n")!=std::string::npos)return "eboot.bin com cabeçalho desconhecido: não é ELF/SELF reconhecido. A pasta foi importada, mas a recompilação está bloqueada.";
 auto at=report.find("reason=");auto end=at==std::string::npos?at:report.find('\n',at);
 return at==std::string::npos?"Formato não suportado. Exporte o ZIP.":"ERROR: "+report.substr(at+7,end-at-7);
}
}
