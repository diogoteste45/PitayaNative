#include "kernel.hpp"
#include "module_probe.hpp"
#include "../gxm_vk/texture.hpp"
#include <stdexcept>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <ctime>
#include <system_error>
#include <cstring>
#include <arpa/inet.h>
namespace pitaya::hle {
namespace {
int32_t io_error(int e){return int32_t(0x80010000u|uint32_t(e));}
void write_le(std::span<uint8_t> b,size_t at,uint64_t value,unsigned len){for(unsigned i=0;i<len;++i)b[at+i]=uint8_t(value>>(8*i));}
void date(std::span<uint8_t> b,size_t at,std::time_t t){std::tm tm{};if(!gmtime_r(&t,&tm))return;unsigned v[]={unsigned(tm.tm_year+1900),unsigned(tm.tm_mon+1),unsigned(tm.tm_mday),unsigned(tm.tm_hour),unsigned(tm.tm_min),unsigned(tm.tm_sec)};for(unsigned i=0;i<6;++i)write_le(b,at+2*i,v[i],2);}
void fill_remote_stat(std::span<uint8_t> out,const AppEntry& entry){
 std::fill(out.begin(),out.end(),0);
 write_le(out,0,entry.directory?0010555u:0020444u,4);
 write_le(out,4,entry.directory?0x10u:0x20u,4);
 write_le(out,8,entry.directory?0:entry.size,8);
 if(entry.modified>0)date(out,48,std::time_t(entry.modified));
}
constexpr int32_t invalid=int32_t(0x80020005u),waitTimeout=int32_t(0x80028005u),unknownUid=int32_t(0x80028001u);
uint32_t getword(Memory& memory,uint32_t p){auto b=memory.view(p,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(b[i])<<(8*i);return x;}
void putword(Memory& memory,uint32_t p,uint32_t x){auto b=memory.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(x>>(8*i));}
}

uint32_t Kernel::errno_slot(){
 std::lock_guard lk(guard);auto id=std::this_thread::get_id();
 auto it=errnoSlots.find(id);if(it!=errnoSlots.end())return it->second;
 auto p=memory.allocate(4,4);try{errnoSlots.emplace(id,p);}catch(...){memory.release(p);throw;}return p;
}
uint32_t Kernel::net_errno_slot(){
 std::lock_guard lk(guard);auto id=std::this_thread::get_id();
 auto it=netErrnoSlots.find(id);if(it!=netErrnoSlots.end())return it->second;
 auto p=memory.allocate(4,4);try{netErrnoSlots.emplace(id,p);}catch(...){memory.release(p);throw;}return p;
}
void Kernel::clear_thread_errno(){
 std::lock_guard lk(guard);
 for(auto* slots:{&errnoSlots,&netErrnoSlots}){auto it=slots->find(std::this_thread::get_id());if(it!=slots->end()){memory.release(it->second);slots->erase(it);}}
}
Kernel::File::~File(){if(fd>=0)::close(fd);}
namespace {
void fill_host_stat(std::span<uint8_t> out,const struct stat& st){
 std::fill(out.begin(),out.end(),0);
 uint32_t mode=S_ISDIR(st.st_mode)?0010000u:S_ISREG(st.st_mode)?0020000u:0040000u;
 uint32_t attr=S_ISDIR(st.st_mode)?0x10u:S_ISREG(st.st_mode)?0x20u:8u;
 write_le(out,0,mode|(st.st_mode&0707u),4);write_le(out,4,attr,4);write_le(out,8,st.st_size,8);
 date(out,16,st.st_ctime);date(out,32,st.st_atime);date(out,48,st.st_mtime);
}
}
void Kernel::fill_stat(std::span<uint8_t> out,const std::filesystem::path& path){
 struct stat st{};if(::lstat(path.c_str(),&st)<0)throw std::system_error(errno,std::generic_category());
 fill_host_stat(out,st);
}
int64_t Kernel::seek(uint32_t id,int64_t offset,uint32_t whence){
 if(whence>2)return io_error(EINVAL);
 if(id>=stdioBase&&id<stdioBase+3){std::lock_guard lk(guard);return io_error(stdioOpen[id-stdioBase]?ESPIPE:EBADF);}
 try{auto f=get(files,id);std::lock_guard g(f->lock);
   auto value=::lseek64(f->fd,offset,int(whence));return value<0?io_error(errno):value;
 }catch(...){return io_error(EBADF);}
}
std::string Kernel::guest_string(uint32_t p){std::string s;for(unsigned i=0;i<1024;++i){if(uint64_t(p)+i>UINT32_MAX)throw std::runtime_error("string overflow");auto c=memory.view(p+i,1)[0];if(!c)return s;s+=char(c);}throw std::runtime_error("unterminated guest path");}
std::string Kernel::module_load_report(std::span<const uint32_t> a){
 if(a.size()<6)return "module_load state=invalid_arguments";
 std::string report;
 try{report=filesystem?inspect_module_request(*filesystem,guest_string(a[0])):"module_load state=no_mount";}
 catch(const std::exception&){report="module_load state=invalid_guest_path";}
 std::string optionSize="none";if(a[4]){try{optionSize=std::to_string(getword(memory,a[4]));}catch(const std::exception&){optionSize="unreadable";}}
 return report+" option_size="+optionSize+" arg_bytes="+std::to_string(a[1])+" arg_ptr="+std::to_string(a[2])+
   " flags="+std::to_string(a[3])+" option_ptr="+std::to_string(a[4])+" status_ptr="+std::to_string(a[5])+
   " action=not_loaded";
}
std::optional<Kernel::ModuleInput> Kernel::read_ordinary_module(uint32_t ptr){
 if(!filesystem)return {};
 auto path=guest_string(ptr);if(path.find(':')==std::string::npos)path="app0:/"+path;
 auto rel=filesystem->app_relative(path);auto key=rel;
 for(auto& c:key)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
 if(!key.starts_with("sce_module/")||!key.ends_with(".suprx")||key.size()>240||
    key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-/." )!=std::string::npos)return {};
 struct Fd{int fd;~Fd(){if(fd>=0)::close(fd);}};
 int handle=filesystem->external_app()?filesystem->open_app(path):
   ::open(filesystem->resolve(path).c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
 if(handle<0)throw std::system_error(filesystem->external_app()?-handle:errno,std::generic_category());
 Fd fd{handle};struct stat st{};
 if(::fstat(fd.fd,&st))throw std::system_error(errno,std::generic_category());
 if(!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>16*1024*1024)throw std::runtime_error("module input size/type");
 ModuleInput result{"app0:/"+key,std::vector<uint8_t>(size_t(st.st_size))};
 size_t done=0;
 while(done<result.bytes.size()){
   auto n=::pread(fd.fd,result.bytes.data()+done,result.bytes.size()-done,off_t(done));
   if(n<0&&errno==EINTR)continue;
   if(n<=0)throw std::runtime_error("module input read failure");done+=size_t(n);
 }
 return result;
}
void Kernel::set_touch(unsigned port,std::span<const TouchPoint> points){
 if(port>=touch.size()||points.size()>8)throw std::runtime_error("touch snapshot");
 auto& p=touch[port];std::lock_guard lock(p.guard);p.points.assign(points.begin(),points.end());
}
Kernel::Kernel(size_t bytes,std::function<void(const std::string&)> logger):memory(bytes),gxm(memory){
  imports.set_logger(logger);
  auto bind=[&](uint32_t nid,const char* name,size_t argc,auto fn){
    imports.name(nid,name);
    imports.bind(nid,[=](std::span<const uint32_t> a)->int32_t{
      try{if(a.size()<argc)throw std::runtime_error("missing arguments");return fn(a);}
      catch(const std::system_error& e){return io_error(e.code().value());}
      catch(const std::exception& e){if(logger)logger(std::string("[HLE] ")+name+": "+e.what());return unsupported;}
    });
  };
  bind_lwmutex();
  // Isolated app lifecycle and deterministic offline console preferences.
  // No network, entitlement, store, or external app service is emulated here.
  constexpr int32_t appParam=int32_t(0x80100600u),appNotInit=int32_t(0x80100601u),appBusy=int32_t(0x80100603u);
  bind(0xDAFFE671,"sceAppUtilInit",2,[this](auto a)->int32_t{
    std::lock_guard lk(guard);
    if(appUtilInitialized)return appBusy;
    if(!filesystem||!a[0]||!a[1]||((a[0]|a[1])&3))return appParam;
    try{
      auto init=memory.view(a[0],64),boot=memory.view(a[1],40);
      if(uint64_t(a[0])+64>a[1]&&uint64_t(a[1])+40>a[0])return appParam;
      if(std::any_of(init.begin(),init.end(),[](uint8_t b){return b!=0;})||
         std::any_of(boot.begin(),boot.end(),[](uint8_t b){return b!=0;}))return appParam;
      // A normal cold boot with no external launch event. Both documented
      // structures are already zero initialized; preserve that representation.
      appUtilInitialized=true;return 0;
    }catch(const std::out_of_range&){return appParam;}
  });
  bind(0xB220B00B,"sceAppUtilShutdown",0,[this](auto)->int32_t{
    std::lock_guard lk(guard);if(!appUtilInitialized)return appNotInit;
    appUtilInitialized=false;return 0;
  });
  bind(0x5DFB9CA0,"sceAppUtilSystemParamGetInt",2,[this](auto a)->int32_t{
    std::lock_guard lk(guard);if(!appUtilInitialized)return appNotInit;
    if(!a[1]||(a[1]&3))return appParam;
    uint32_t value;
    switch(a[0]){
      case 1:value=1;break; // US English; no host-account data
      case 2:value=1;break; // cross confirms
      case 4:value=2;break; // month/day/year
      case 5:value=1;break; // 24 hour
      case 6:case 7:value=0;break; // UTC, no DST
      default:return appParam;
    }
    try{putword(memory,a[1],value);return 0;}catch(const std::out_of_range&){return appParam;}
  });
  bind(0x6E6AA267,"sceAppUtilSystemParamGetString",3,[this](auto a)->int32_t{
    std::lock_guard lk(guard);if(!appUtilInitialized)return appNotInit;
    constexpr char name[]="Player";
    if(a[0]!=3||!a[1]||a[2]<sizeof(name)||a[2]>4096)return appParam;
    try{auto dest=memory.view(a[1],a[2]);std::fill(dest.begin(),dest.end(),0);std::copy_n(name,sizeof(name),dest.begin());return 0;}
    catch(const std::out_of_range&){return appParam;}
  });
  // FW 3.60 validates the revision only; it does not retain a registration.
  bind(0x50F2F2AA,"_sceUlobjMgrRegisterLibultProtocolRevision",1,[](auto a)->int32_t{
    return a[0]>=0x01800000u&&(a[0]&0xffffu)?0:invalid;
  });
  auto stdio=[this](unsigned stream)->int32_t{std::lock_guard lk(guard);return stdioOpen[stream]?int32_t(stdioBase+stream):io_error(EBADF);};
  bind(0xC1727F59,"sceKernelGetStdin",0,[stdio](auto){return stdio(0);});
  bind(0xE5AA625C,"sceKernelGetStdout",0,[stdio](auto){return stdio(1);});
  bind(0xFA5E3ADA,"sceKernelGetStderr",0,[stdio](auto){return stdio(2);});
  // Only default options/attributes are supported. Nondefault modes fail explicitly.
  bind(0x0D76458E,"_sceKernelCreateSema",5,[this](auto a){if(a[1]||a[4])return unsupported;return int32_t(insert(semas,std::make_shared<Semaphore>(a[2],a[3])));});
  bind(0xE6B761D1,"sceKernelSignalSema",2,[this](auto a){return get(semas,a[0])->signal(a[1])?0:unsupported;});
  bind(0x45389B6B,"_sceKernelWaitSema",3,[this](auto a){
    uint32_t us=a[2]?getword(memory,a[2]):5000000;
    if(us>5000000||!a[1])return invalid;
    auto now=std::chrono::steady_clock::now();
    bool ok=get(semas,a[0])->wait(a[1],std::chrono::milliseconds((us+999)/1000));
    if(a[2]){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();putword(memory,a[2],elapsed>=us?0:us-uint32_t(elapsed));}
    return ok?0:waitTimeout;
  });
  bind(0x866EF048,"sceKernelPollSema",2,[this](auto a)->int32_t{
    if(!a[1]||a[1]>INT32_MAX)return invalid;
    std::shared_ptr<Semaphore> s;try{s=get(semas,a[0]);}catch(...){return int32_t(0x80028101u);}
    return s->wait(a[1],std::chrono::milliseconds(0))?0:int32_t(0x80028102u);
  });
  bind(0xDB32948A,"sceKernelDeleteSema",1,[this](auto a){return remove(semas,a[0]);});
  bind(0x38AA5E8E,"_sceKernelCreateEventFlag",4,[this](auto a)->int32_t{if(a[1]&~0x1000u||a[3])return int32_t(0x8002000eu);auto e=std::make_shared<Event>(bool(a[1]&0x1000u));e->set(a[2]);return int32_t(insert(events,e));});
  imports.bind(0x8516D040,[this](auto a){return imports.invoke(0x38AA5E8E,a);});
  imports.name(0x8516D040,"sceKernelCreateEventFlag");
  bind(0xEC94DFF7,"sceKernelSetEventFlag",2,[this](auto a){get(events,a[0])->set(a[1]);return 0;});
  bind(0x4CB87CA7,"sceKernelClearEventFlag",2,[this](auto a){get(events,a[0])->clear(a[1]);return 0;});
  bind(0x5840162C,"sceKernelDeleteEventFlag",1,[this](auto a)->int32_t{
    std::shared_ptr<Event> e;{std::lock_guard g(guard);auto it=events.find(a[0]);if(it==events.end())return int32_t(0x800280e1u);e=it->second;events.erase(it);}e->destroy();return 0;
  });
  auto waitEvent=[this](auto a,bool poll)->int32_t{
    std::shared_ptr<Event> e;try{e=get(events,a[0]);}catch(...){return int32_t(0x800280e1u);}
    uint32_t ptr=poll?0:a[4];uint32_t us=poll?0:(ptr?getword(memory,ptr):5000000);
    if(us>5000000)return invalid;if(a[3])memory.view(a[3],4);
    auto start=std::chrono::steady_clock::now();uint32_t matched=0;
    auto status=e->wait(a[1],a[2],matched,std::chrono::microseconds(us),poll);
    if(ptr){auto dt=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();putword(memory,ptr,dt>=us?0:us-uint32_t(dt));}
    if(!status&&a[3])putword(memory,a[3],matched);return status;
  };
  bind(0xFCE2F728,"_sceKernelWaitEventFlag",5,[=](auto a){return waitEvent(a,false);});
  bind(0x83C0E2AF,"sceKernelWaitEventFlag",5,[=](auto a){return waitEvent(a,false);});
  bind(0xDAB1B1C8,"_sceKernelPollEventFlag",4,[=](auto a){return waitEvent(a,true);});
  bind(0x1FBB0FE1,"sceKernelPollEventFlag",4,[=](auto a){return waitEvent(a,true);});
  auto createMutex=[this](auto a)->int32_t{
    constexpr uint32_t recursive=2u;
    if(a[1]&~recursive||a[2]>INT32_MAX||(!(a[1]&recursive)&&a[2]>1))return invalid;
    if(a[3]&&getword(memory,a[3])!=4)return invalid;
    if(a[0])guest_string(a[0]);
    auto m=std::make_shared<Mutex>();m->attr=a[1];m->count=a[2];m->owner=a[2]?guestThreadId:0;
    return int32_t(insert(mutexes,std::move(m)));
  };
  bind(0x92667AE5,"_sceKernelCreateMutex",4,createMutex);
  bind(0xED53334A,"sceKernelCreateMutex",4,createMutex);
  auto lockMutex=[this](auto a,bool poll)->int32_t{
    std::shared_ptr<Mutex> m;try{m=get(mutexes,a[0]);}catch(...){return int32_t(0x80028141u);}
    std::unique_lock lk(m->guard);
    if(m->deleted)return int32_t(0x80028141u);
    uint32_t n=a[1],tid=guestThreadId;
    if(!n||n>INT32_MAX||(!(m->attr&2u)&&n!=1))return invalid;
    if(m->count&&m->owner==tid){
      if(!(m->attr&2u))return int32_t(0x80028142u);
      if(n>uint32_t(INT32_MAX)-m->count)return int32_t(0x80028143u);
      m->count+=n;return 0;
    }
    if(m->count&&poll)return int32_t(0x80028145u);
    if(!poll){
      uint32_t us=a[2]?getword(memory,a[2]):5000000;if(us>5000000)return invalid;
      auto now=std::chrono::steady_clock::now();
      ++m->waiters;
      bool ok=m->cv.wait_for(lk,std::chrono::microseconds(us),[&]{return !m->count||m->deleted;});
      --m->waiters;
      if(a[2]){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();putword(memory,a[2],elapsed>=us?0:us-uint32_t(elapsed));}
      if(m->deleted)return int32_t(0x800281a2u);
      if(!ok)return waitTimeout;
    }
    m->owner=tid;m->count=n;return 0;
  };
  bind(0x7FA945AD,"_sceKernelLockMutex",3,[lockMutex](auto a){return lockMutex(a,false);});
  bind(0x1D8D7945,"sceKernelLockMutex",3,[lockMutex](auto a){return lockMutex(a,false);});
  bind(0x72FC1F54,"sceKernelTryLockMutex",2,[lockMutex](auto a){return lockMutex(a,true);});
  bind(0x1A372EC8,"sceKernelUnlockMutex",2,[this](auto a)->int32_t{
    std::shared_ptr<Mutex> m;try{m=get(mutexes,a[0]);}catch(...){return int32_t(0x80028141u);}
    std::lock_guard lk(m->guard);if(m->deleted)return int32_t(0x80028141u);
    if(!a[1]||a[1]>INT32_MAX)return invalid;
    if(!m->count||m->owner!=guestThreadId)return int32_t(0x80028146u);
    if(a[1]>m->count)return int32_t(0x80028144u);
    m->count-=a[1];if(!m->count){m->owner=0;m->cv.notify_one();}return 0;
  });
  bind(0xCB78710D,"sceKernelDeleteMutex",1,[this](auto a)->int32_t{
    std::shared_ptr<Mutex> m;try{m=get(mutexes,a[0]);}catch(...){return int32_t(0x80028141u);}
    {std::lock_guard lk(m->guard);if(m->deleted)return int32_t(0x80028141u);m->deleted=true;m->cv.notify_all();}
    return remove(mutexes,a[0]);
  });
  auto captureDisplay=[this](auto a)->int32_t{
    if(a[1]>1)return int32_t(0x80290006u);
    if(!a[0]){frame={};return 0;}
    auto desc=memory.view(a[0],24);
    auto word=[&](size_t pos){uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(desc[pos+i])<<(8*i);return v;};
    auto len=word(0),addr=word(4),pitch=word(8),format=word(12),width=word(16),height=word(20);
    if(len!=24)return int32_t(0x80290001u);
    if(!addr||(addr&255u))return int32_t(0x80290002u);
    if(format!=0)return int32_t(0x80290003u);
    if((pitch&63u)||pitch<width||pitch-width>=512)return int32_t(0x80290004u);
    if(!((width==960&&height==544)||(width==480&&height==272)||(width==640&&height==368)||(width==720&&height==408)))return int32_t(0x80290005u);
    auto source=memory.view(addr,size_t(pitch)*height*4);
    Frame next;next.width=width;next.height=height;next.rgba.resize(size_t(width)*height*4);
    for(uint32_t y=0;y<height;++y)std::copy_n(source.data()+size_t(y)*pitch*4,size_t(width)*4,next.rgba.data()+size_t(y)*width*4);
    frame=std::move(next);display.frames++;return 0;
  };
  bind(0xF51523CB,"_sceDisplaySetFrameBuf",3,[captureDisplay](auto a)->int32_t{
    if(a[1]!=1)return int32_t(0x80290006u);
    return captureDisplay(a);
  });
  bind(0x7A410B64,"sceDisplaySetFrameBuf",2,[captureDisplay](auto a){return captureDisplay(a);});
  bind(0x5795E898,"sceDisplayWaitVblankStart",0,[this](auto)->int32_t{
    using namespace std::chrono;
    auto now=steady_clock::now();auto ns=duration_cast<nanoseconds>(now-vblankEpoch).count();
    auto pulse=ns/1000000000LL*60+(ns%1000000000LL)*60/1000000000LL+1;
    std::this_thread::sleep_until(vblankEpoch+nanoseconds(pulse/60*1000000000LL+(pulse%60)*1000000000LL/60));return 0;
  });
  bind(0xB6FDE0BA,"sceDisplayGetVcount",0,[this](auto){return int32_t(display.frames.load());});
  bind(0x4B675D05,"sceKernelDelayThread",1,[](auto a){if(a[0]>1000000)return unsupported;std::this_thread::sleep_for(std::chrono::microseconds(a[0]));return 0;});
  imports.bind(0x1BD67366,[this](auto a){return imports.invoke(0x0D76458E,a);});
  imports.bind(0x0C7B834B,[this](auto a){return imports.invoke(0x45389B6B,a);});
  imports.name(0x1BD67366,"sceKernelCreateSema");
  imports.name(0x0C7B834B,"sceKernelWaitSema");
  imports.name(0xF4EE4FA9,"sceKernelGetSystemTimeWide");
  imports.name(0x7595D9AA,"sceKernelExitProcess");
  imports.name(0xC053DC6B,"_sceKernelExitProcessForUser");
  imports.name(0x0FB972F9,"sceKernelGetThreadId");
  imports.name(0x9DCB4B7A,"sceKernelGetProcessId");
  imports.name(0xCD248267,"sceKernelGetCurrentProcess");
  imports.name(0xBACA6891,"sceKernelGetThreadTLSAddr");
  imports.name(0xB295EB61,"sceKernelGetTLSAddr");
  bind(0xB0F1E4EC,"sceGxmInitialize",1,[this](auto a){return gxm.invoke(0xB0F1E4EC,a);});
  bind(0xED8B6C69,"sceGxmProgramCheck",1,[this](auto a){return gxm.invoke(0xED8B6C69,a);});
  bind(0x8FA3F9C3,"sceGxmProgramGetDefaultUniformBufferSize",1,[this](auto a){return gxm.invoke(0x8FA3F9C3,a);});
  bind(0x0B94C50A,"sceGxmDestroyRenderTarget",1,[this](auto a){return gxm.invoke(0x0B94C50A,a);});
  bind(0x3D25FCE9,"sceGxmPadHeartbeat",2,[this](auto a){return gxm.invoke(0x3D25FCE9,a);});
  bind(0xE1CA72AE,"sceGxmSetCullMode",2,[this](auto a){return gxm.invoke(0xE1CA72AE,a);});
  bind(0x8FA6FE44,"sceGxmSetFrontStencilRef",2,[this](auto a){return gxm.invoke(0x8FA6FE44,a);});
  bind(0xB8645A9A,"sceGxmSetFrontStencilFunc",7,[this](auto a){return gxm.invoke(0xB8645A9A,a);});
  bind(0x97118913,"sceGxmReserveVertexDefaultUniformBuffer",2,[this](auto a){return gxm.invoke(0x97118913,a);});
  bind(0x7B1FABB6,"sceGxmReserveFragmentDefaultUniformBuffer",2,[this](auto a){return gxm.invoke(0x7B1FABB6,a);});
  bind(0xC61E34FC,"sceGxmMapMemory",3,[this](auto a){return gxm.invoke(0xC61E34FC,a);});
  bind(0xFA437510,"sceGxmMapVertexUsseMemory",3,[this](auto a){return gxm.invoke(0xFA437510,a);});
  bind(0x008402C6,"sceGxmMapFragmentUsseMemory",3,[this](auto a){return gxm.invoke(0x008402C6,a);});
  bind(0x828C68E8,"sceGxmUnmapMemory",1,[this](auto a){return gxm.invoke(0x828C68E8,a);});
  bind(0x099134F5,"sceGxmUnmapVertexUsseMemory",1,[this](auto a){return gxm.invoke(0x099134F5,a);});
  bind(0x80CCEDBB,"sceGxmUnmapFragmentUsseMemory",1,[this](auto a){return gxm.invoke(0x80CCEDBB,a);});
  bind(0xB627DE66,"sceGxmTerminate",0,[this](auto a){return gxm.invoke(0xB627DE66,a);});
  bind(0xE84CE5B4,"sceGxmCreateContext",2,[this](auto a){return gxm.invoke(0xE84CE5B4,a);});
  bind(0x207AF96B,"sceGxmCreateRenderTarget",2,[this](auto a){return gxm.invoke(0x207AF96B,a);});
  bind(0x5032658,"sceGxmShaderPatcherCreate",2,[this](auto a){return gxm.invoke(0x5032658,a);});
  bind(0xEAA5B100,"sceGxmShaderPatcherDestroy",1,[this](auto a){return gxm.invoke(0xEAA5B100,a);});
  bind(0x96A7E6DD,"sceGxmShaderPatcherGetUserData",1,[this](auto a){return gxm.invoke(0x96A7E6DD,a);});
  bind(0x277794C4,"sceGxmProgramFindParameterByName",2,[this](auto a){return gxm.invoke(0x277794C4,a);});
  bind(0x06FF9151,"sceGxmProgramGetParameter",2,[this](auto a){return gxm.invoke(0x06FF9151,a);});
  bind(0xD5D5FCCD,"sceGxmProgramGetParameterCount",1,[this](auto a){return gxm.invoke(0xD5D5FCCD,a);});
  bind(0x1997DC17,"sceGxmProgramParameterGetCategory",1,[this](auto a){return gxm.invoke(0x1997DC17,a);});
  bind(0x6AF88A5D,"sceGxmProgramParameterGetName",1,[this](auto a){return gxm.invoke(0x6AF88A5D,a);});
  bind(0x5C79D59A,"sceGxmProgramParameterGetResourceIndex",1,[this](auto a){return gxm.invoke(0x5C79D59A,a);});
  bind(0x7B9023C3,"sceGxmProgramParameterGetType",1,[this](auto a){return gxm.invoke(0x7B9023C3,a);});
  bind(0x65DD0C84,"sceGxmSetUniformDataF",5,[this](auto a){return gxm.invoke(0x65DD0C84,a);});
  bind(0xC697CAE5,"sceGxmSetVertexDefaultUniformBuffer",2,[this](auto a){return gxm.invoke(0xC697CAE5,a);});
  bind(0x2B528462,"sceGxmShaderPatcherRegisterProgram",3,[this](auto a){return gxm.invoke(0x2B528462,a);});
  bind(0xB7BBA6D5,"sceGxmShaderPatcherCreateVertexProgram",7,[this](auto a){return gxm.invoke(0xB7BBA6D5,a);});
  bind(0x4ED2E49D,"sceGxmShaderPatcherCreateFragmentProgram",7,[this](auto a){return gxm.invoke(0x4ED2E49D,a);});
  bind(0xED0F6E25,"sceGxmColorSurfaceInit",9,[this](auto a){return gxm.invoke(0xED0F6E25,a);});
  bind(0xCA9D41D1,"sceGxmDepthStencilSurfaceInit",6,[this](auto a){return gxm.invoke(0xCA9D41D1,a);});
  bind(0x32F280F0,"sceGxmDepthStencilSurfaceSetBackgroundDepth",2,[this](auto a){return gxm.invoke(0x32F280F0,a);});
  bind(0x14BD831F,"sceGxmSetFrontDepthFunc",2,[this](auto a){return gxm.invoke(0x14BD831F,a);});
  bind(0xF32CBF34,"sceGxmSetFrontDepthWriteEnable",2,[this](auto a){return gxm.invoke(0xF32CBF34,a);});
  bind(0x6A6013E1,"sceGxmSyncObjectCreate",1,[this](auto a){return gxm.invoke(0x6A6013E1,a);});
  bind(0x31FF8ABD,"sceGxmSetVertexProgram",2,[this](auto a){return gxm.invoke(0x31FF8ABD,a);});
  bind(0xAD2F48D9,"sceGxmSetFragmentProgram",2,[this](auto a){return gxm.invoke(0xAD2F48D9,a);});
  bind(0x895DF2E9,"sceGxmSetVertexStream",3,[this](auto a){return gxm.invoke(0x895DF2E9,a);});
  bind(0x8734FF4E,"sceGxmBeginScene",8,[this](auto a){return gxm.invoke(0x8734FF4E,a);});
  bind(0xDBA33160,"_sceGxmBeginScene",8,[this](auto a){return gxm.invoke(0xDBA33160,a);});
  bind(0xBC059AFC,"sceGxmDraw",5,[this](auto a){return gxm.invoke(0xBC059AFC,a);});
  bind(0xFE300E2F,"sceGxmEndScene",3,[this](auto a){return gxm.invoke(0xFE300E2F,a);});
  bind(0xEC5C26B5,"sceGxmDisplayQueueAddEntry",3,[this](auto a){return gxm.invoke(0xEC5C26B5,a);});
  imports.name(0xC0FAF6A3,"sceKernelCreateThreadForUser");
  imports.name(0xC30B1745,"_sceKernelStartThread");
  bind(0xB9D5EBDE,"sceKernelAllocMemBlock",4,[this](auto a)->int32_t{
    uint32_t align=4096;if(a[1]==0x09408060)align=256*1024;else if(a[1]==0x0C80D060)align=1024*1024;else if(a[1]!=0x0C20D060&&a[1]!=0x0C208060)return int32_t(0x80024B01u);
    if(!a[2]||a[2]%align||a[3])return int32_t(0x80024B05u);
    uint32_t addr;try{addr=memory.allocate(a[2],align);}catch(const std::bad_alloc&){return int32_t(0x8002710Bu);}
    try{return int32_t(insert(blocks,std::make_shared<MemBlock>(MemBlock{addr,a[2],a[1]})));}catch(...){memory.release(addr);throw;}
  });
  bind(0xA33B99D1,"sceKernelFindMemBlockByAddr",2,[this](auto a)->int32_t{
    std::lock_guard g(guard);
    for(auto& [id,b]:blocks)if(a[0]>=b->address&&uint64_t(a[0])-b->address<b->size&&uint64_t(a[0])-b->address+a[1]<=b->size)return int32_t(id);
    return unknownUid;
  });
  bind(0xB8EF5818,"sceKernelGetMemBlockBase",2,[this](auto a)->int32_t{
    std::lock_guard g(guard);auto it=blocks.find(a[0]);if(it==blocks.end())return unknownUid;
    if(!a[1])return invalid;putword(memory,a[1],it->second->address);return 0;
  });
  bind(0xA91E15EE,"sceKernelFreeMemBlock",1,[this](auto a)->int32_t{
    std::lock_guard g(guard);auto it=blocks.find(a[0]);if(it==blocks.end())return unknownUid;
    memory.release(it->second->address);blocks.erase(it);return 0;
  });

  auto open=[this](auto a)->int32_t{
    if(!filesystem||!(a[1]&3u)||(a[1]&~0xf03u))return io_error(EINVAL);
    auto guest=guest_string(a[0]);if(a[1]!=1&&!filesystem->writable(guest))return io_error(EACCES);
    if(filesystem->external_app()&&filesystem->is_app(guest)){
      int fd=filesystem->open_app(guest);if(fd<0)return io_error(-fd);
      auto f=std::make_shared<File>(fd);return int32_t(insert(files,f));
    }
    auto path=filesystem->resolve(guest);
    int flags=(a[1]&3u)==1?O_RDONLY:(a[1]&3u)==2?O_WRONLY:O_RDWR;
    if(a[1]&0x100)flags|=O_APPEND;if(a[1]&0x200)flags|=O_CREAT;if(a[1]&0x400)flags|=O_TRUNC;if(a[1]&0x800)flags|=O_EXCL;
    // Keep guest files private to the app; refuse special files and symlinks.
    int fd=::open(path.c_str(),flags|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600);if(fd<0)return io_error(errno);
    struct stat st{};if(::fstat(fd,&st)||!S_ISREG(st.st_mode)){::close(fd);return io_error(EINVAL);}
    auto f=std::make_shared<File>(fd);return int32_t(insert(files,f));
  };
  bind(0xCC67B6FD,"_sceIoOpen",3,open);bind(0x6C60AC61,"sceIoOpen",3,open);
  auto read=[this](auto a)->int32_t{
    if(a[2]>16*1024*1024)return io_error(EINVAL);
    if(a[0]>=stdioBase&&a[0]<stdioBase+3){std::lock_guard lk(guard);if(a[0]!=stdioBase||!stdioOpen[0])return io_error(EBADF);if(a[2])memory.view(a[1],a[2]);return 0;} // detached guest stdin is EOF
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    auto dest=memory.view(a[1],a[2]);std::lock_guard lk(f->lock);auto n=::read(f->fd,dest.data(),dest.size());return n<0?io_error(errno):int32_t(n);
  };
  bind(0xFDB32293,"sceIoRead",3,read);bind(0x713523E1,"sceIoRead2",3,read);
  // SceOff is signed 64-bit; AAPCS aligns it to stack words 4 and 5.
  bind(0x52315AD7,"sceIoPread",6,[this](auto a)->int32_t{
    uint64_t offset=uint64_t(a[4])|(uint64_t(a[5])<<32);
    if(a[2]>16*1024*1024||offset>uint64_t(INT64_MAX))return io_error(EINVAL);
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    if(!a[2])return 0;
    auto dest=memory.view(a[1],a[2]);std::lock_guard lk(f->lock);
    auto n=::pread64(f->fd,dest.data(),dest.size(),int64_t(offset));
    return n<0?io_error(errno):int32_t(n);
  });
  // AAPCS passes signed 64-bit offset on the stack, as for pread.
  bind(0x8FFFF5A8,"sceIoPwrite",6,[this](auto a)->int32_t{
    uint64_t offset=uint64_t(a[4])|(uint64_t(a[5])<<32);
    if(a[2]>16*1024*1024||offset>uint64_t(INT64_MAX)||a[2]>uint64_t(INT64_MAX)-offset)return io_error(EINVAL);
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    std::lock_guard lk(f->lock);
    int flags=::fcntl(f->fd,F_GETFL);if(flags<0)return io_error(errno);
    if((flags&O_ACCMODE)==O_RDONLY)return io_error(EBADF);
    // Linux pwrite with O_APPEND ignores the supplied offset. Reject this
    // unsupported combination rather than silently writing the wrong bytes.
    if(flags&O_APPEND)return io_error(EINVAL);
    if(!a[2])return 0;
    auto src=memory.view(a[1],a[2]);auto n=::pwrite64(f->fd,src.data(),src.size(),int64_t(offset));
    return n<0?io_error(errno):int32_t(n);
  });
  bind(0x16512F59,"sceIoSyncByFd",2,[this](auto a)->int32_t{
    if(a[1])return io_error(EINVAL); // only documented default mode
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    std::lock_guard lk(f->lock);return ::fsync(f->fd)<0?io_error(errno):0;
  });
  bind(0x57F8CD25,"sceIoGetstatByFd",2,[this](auto a)->int32_t{
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    auto out=memory.view(a[1],0x58);std::lock_guard lk(f->lock);
    struct stat st{};if(::fstat(f->fd,&st)<0)return io_error(errno);
    if(!S_ISREG(st.st_mode))return io_error(EINVAL);
    fill_host_stat(out,st);return 0;
  });
  auto write=[this,logger](auto a)->int32_t{
    if(a[2]>16*1024*1024)return io_error(EINVAL);
    if(a[0]>=stdioBase&&a[0]<stdioBase+3){
      unsigned stream=a[0]-stdioBase;if(!stream)return io_error(EBADF);
      std::string preview;
      {std::lock_guard lk(guard);if(!stdioOpen[stream])return io_error(EBADF);if(!a[2])return 0;
       auto src=memory.view(a[1],a[2]);auto& out=stdioOutput[stream-1];
       constexpr size_t maxHistory=65536;size_t n=std::min(src.size(),maxHistory);
       if(out.size()+n>maxHistory)out.erase(0,out.size()+n-maxHistory);
       out.append(reinterpret_cast<const char*>(src.data()+src.size()-n),n);
       if(logger){size_t count=std::min<size_t>(src.size(),1024);preview.reserve(count);for(size_t i=0;i<count;++i){auto c=src[i];preview.push_back(c>=32&&c<127?char(c):' ');}}
      }
      if(logger&&!preview.empty())logger(std::string(stream==1?"[GUEST stdout] ":"[GUEST stderr] ")+preview);
      return int32_t(a[2]);
    }
    std::shared_ptr<File> f;try{f=get(files,a[0]);}catch(...){return io_error(EBADF);}
    auto src=memory.view(a[1],a[2]);std::lock_guard lk(f->lock);auto n=::write(f->fd,src.data(),src.size());return n<0?io_error(errno):int32_t(n);
  };
  bind(0x34EFD876,"sceIoWrite",3,write);bind(0x11FED231,"sceIoWrite2",3,write);
  bind(0x49252B9B,"sceIoLseek32",3,[this](auto a)->int32_t{auto n=seek(a[0],int32_t(a[1]),a[2]);return n>INT32_MAX?io_error(EOVERFLOW):int32_t(n);});
  auto close=[this](auto a)->int32_t{
    if(a[0]>=stdioBase&&a[0]<stdioBase+3){std::lock_guard lk(guard);auto& open=stdioOpen[a[0]-stdioBase];if(!open)return io_error(EBADF);open=false;return 0;}
    return remove(files,a[0])?io_error(EBADF):0;
  };
  bind(0xC70B8886,"sceIoClose",1,close);
  bind(0xF5C6F098,"sceIoClose2",1,close);
  auto dopen=[this](auto a)->int32_t{
    if(!filesystem)return io_error(EINVAL);auto dir=std::make_shared<Directory>();auto guest=guest_string(a[0]);
    if(filesystem->external_app()&&filesystem->is_app(guest)){
      dir->external=true;int status=filesystem->list_app(guest,dir->remote);
      if(status<0)return io_error(-status);if(dir->remote.size()>4096)return io_error(ENOMEM);
      std::sort(dir->remote.begin(),dir->remote.end(),[](auto& a,auto& b){return a.name<b.name;});return int32_t(insert(directories,dir));
    }
    for(auto& entry:std::filesystem::directory_iterator(filesystem->resolve(guest))){
      if(dir->entries.size()>=4096)return io_error(ENOMEM);dir->entries.push_back(entry);
    }std::sort(dir->entries.begin(),dir->entries.end(),[](auto& a,auto& b){return a.path()<b.path();});return int32_t(insert(directories,dir));
  };
  bind(0xE6E614B5,"_sceIoDopen",1,dopen);bind(0xA9283DD0,"sceIoDopen",1,dopen);
  bind(0x422A221A,"sceIoDclose",1,[this](auto a){return remove(directories,a[0])?io_error(EBADF):0;});
  auto dread=[this](auto a)->int32_t{
    std::shared_ptr<Directory> d;try{d=get(directories,a[0]);}catch(...){return io_error(EBADF);}
    std::lock_guard g(d->lock);if(d->pos==(d->external?d->remote.size():d->entries.size()))return 0;
    auto out=memory.view(a[1],0x160);std::fill(out.begin(),out.end(),0);
    if(d->external){
      auto& entry=d->remote[d->pos];if(entry.name.size()>255)return io_error(ENAMETOOLONG);
      fill_remote_stat(out.first(0x58),entry);std::copy(entry.name.begin(),entry.name.end(),out.begin()+0x58);++d->pos;return 1;
    }
    auto path=d->entries[d->pos].path();auto name=path.filename().string();if(name.size()>255)return io_error(ENAMETOOLONG);
    fill_stat(out.first(0x58),path);std::copy(name.begin(),name.end(),out.begin()+0x58);++d->pos;return 1;
  };
  bind(0x8713D662,"_sceIoDread",2,dread);bind(0x9C8B6624,"sceIoDread",2,dread);
  auto stat=[this](auto a)->int32_t{
    if(!filesystem)return io_error(EINVAL);auto guest=guest_string(a[0]);auto out=memory.view(a[1],0x58);
    if(filesystem->external_app()&&filesystem->is_app(guest)){
      AppEntry entry;int status=filesystem->stat_app(guest,entry);if(status<0)return io_error(-status);
      fill_remote_stat(out,entry);return 0;
    }
    fill_stat(out,filesystem->resolve(guest));return 0;
  };
  bind(0x8E7E11F2,"_sceIoGetstat",2,stat);bind(0xBCA5B623,"sceIoGetstat",2,stat);
  auto mkdir=[this](auto a)->int32_t{if(!filesystem)return io_error(EINVAL);auto guest=guest_string(a[0]);if(!filesystem->writable(guest))return io_error(EACCES);return ::mkdir(filesystem->resolve(guest).c_str(),0700)?io_error(errno):0;};
  bind(0x8F1ACC32,"_sceIoMkdir",2,mkdir);bind(0x9670D39F,"sceIoMkdir",2,mkdir);
  auto unlink=[this](auto a)->int32_t{if(!filesystem)return io_error(EINVAL);auto guest=guest_string(a[0]);if(!filesystem->writable(guest))return io_error(EACCES);return ::unlink(filesystem->resolve(guest).c_str())?io_error(errno):0;};
  bind(0x78955C65,"_sceIoRemove",1,unlink);bind(0xE20ED0F3,"sceIoRemove",1,unlink);
  auto renameFile=[this](auto a)->int32_t{
    if(!filesystem)return io_error(EINVAL);
    auto old=guest_string(a[0]),target=guest_string(a[1]);
    if(!filesystem->writable(old)||!filesystem->writable(target))return io_error(EACCES);
    if(old.starts_with("savedata0:/")!=target.starts_with("savedata0:/"))return io_error(EXDEV);
    try{auto from=filesystem->mutation_path(old),to=filesystem->mutation_path(target);return ::rename(from.c_str(),to.c_str())?io_error(errno):0;}
    catch(const std::exception&){return io_error(EACCES);}
  };
  auto removeDir=[this](auto a)->int32_t{
    if(!filesystem)return io_error(EINVAL);
    auto path=guest_string(a[0]);if(!filesystem->writable(path))return io_error(EACCES);
    try{return ::rmdir(filesystem->mutation_path(path).c_str())?io_error(errno):0;}
    catch(const std::exception&){return io_error(EACCES);}
  };
  bind(0xF737E369,"sceIoRename",2,renameFile);
  bind(0x4912F748,"_sceIoRename",3,[this,renameFile](auto a)->int32_t{if(!a[2])return io_error(EINVAL);try{memory.view(a[2],16);}catch(...){return io_error(EFAULT);}return renameFile(a);});
  bind(0xE9F91EC8,"sceIoRmdir",1,removeDir);
  bind(0xFFFB4D76,"_sceIoRmdir",2,[this,removeDir](auto a)->int32_t{if(!a[1])return io_error(EINVAL);try{memory.view(a[1],8);}catch(...){return io_error(EFAULT);}return removeDir(a);});
  auto ctrl=[this](auto a)->int32_t{
    if(a[0]>1||!a[2]||a[2]>64)return int32_t(0x80340001u);
    auto b=memory.view(a[1],32);std::fill(b.begin(),b.end(),0);
    auto t=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    auto buttons=controller.buttons.load()&0xffffu;write_le(b,0,t,8);write_le(b,8,buttons,4);
    b[12]=controller.mode?controller.lx.load():128;b[13]=controller.mode?controller.ly.load():128;
    b[14]=controller.mode?controller.rx.load():128;b[15]=controller.mode?controller.ry.load():128;
    const uint32_t masks[]={0x10,0x20,0x40,0x80,0x100,0x200,0x400,0x800,0x1000,0x2000,0x4000,0x8000};
    for(unsigned i=0;i<12;++i)b[16+i]=buttons&masks[i]?255:0;
    return 1; // one current sample, no invented history
  };
  bind(0xA9C3CED6,"sceCtrlPeekBufferPositive",3,ctrl);
  bind(0x67E7AB83,"sceCtrlReadBufferPositive",3,ctrl);
  bind(0xA497B150,"sceCtrlSetSamplingMode",1,[this](auto a)->int32_t{if(a[0]>2)return int32_t(0x80340022u);return int32_t(controller.mode.exchange(a[0]));});
  bind(0xEC752AAF,"sceCtrlGetSamplingMode",1,[this](auto a)->int32_t{if(!a[0])return int32_t(0x80340001u);auto mode=controller.mode.load();putword(memory,a[0],mode);return int32_t(mode);});
  bind(0x247EE33B,"_sceRtcGetCurrentTick",1,[this](auto a)->int32_t{
    auto now=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    write_le(memory.view(a[0],8),0,uint64_t(now+62135596800000000LL),8);return 0;
  });
  // Public RTC aliases, Gregorian date conversion without host struct layout.
  bind(0x23F79274,"sceRtcGetCurrentTick",1,[this](auto a)->int32_t{
    auto now=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    write_le(memory.view(a[0],8),0,uint64_t(now+62135596800000000LL),8);return 0;
  });
  bind(0x811313B3,"sceRtcGetTickResolution",0,[](auto){return 1000000;});
  auto rtcDate=[this](uint32_t ptr,int64_t sec,uint32_t us)->int32_t{
    if(sec< -62135596800LL||sec>253402300799LL||us>=1000000)return invalid;
    std::time_t t=std::time_t(sec);if(int64_t(t)!=sec)return invalid;
    std::tm tm{};if(!gmtime_r(&t,&tm))return invalid;
    auto out=memory.view(ptr,16);date(out,0,t);write_le(out,12,us,4);return 0;
  };
  bind(0x70FDE8F1,"sceRtcGetCurrentClock",2,[rtcDate](auto a)->int32_t{
    auto tz=int32_t(a[1]);if(tz< -1440||tz>1440)return invalid;
    auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return rtcDate(a[0],us/1000000+int64_t(tz)*60,uint32_t(us%1000000));
  });
  bind(0x0572EDDC,"sceRtcGetCurrentClockLocalTime",1,[this](auto a)->int32_t{
    if(!a[0])return int32_t(0x80251001u);
    std::array<uint32_t,2> utc{a[0],0};return imports.invoke(0x70FDE8F1,utc);
  });
  bind(0x2D18AEEC,"sceRtcParseRFC3339",2,[this](auto a)->int32_t{
    constexpr int32_t bad=int32_t(0x80251080u),ptr=int32_t(0x80251001u);
    if(!a[0]||!a[1])return ptr;
    std::string s;try{s=guest_string(a[1]);memory.view(a[0],8);}catch(...){return ptr;}
    if(s.size()<20||s.size()>40||s[4]!='-'||s[7]!='-'||(s[10]!='T'&&s[10]!='t')||s[13]!=':'||s[16]!=':')return bad;
    auto number=[&](size_t p,unsigned n){int value=0;for(unsigned i=0;i<n;++i){if(p+i>=s.size()||s[p+i]<'0'||s[p+i]>'9')return -1;value=value*10+s[p+i]-'0';}return value;};
    int y=number(0,4),mo=number(5,2),d=number(8,2),h=number(11,2),mi=number(14,2),sec=number(17,2);
    using namespace std::chrono;year_month_day dayValue{year(y),month(unsigned(mo)),day(unsigned(d))};
    if(y<1||!dayValue.ok()||h<0||h>23||mi<0||mi>59||sec<0||sec>59)return bad;
    size_t i=19;int64_t micros=0;
    if(s[i]=='.'){++i;unsigned count=0;while(i<s.size()&&s[i]>='0'&&s[i]<='9'){if(count<6)micros=10*micros+s[i]-'0';++count;++i;}if(!count)return bad;while(count++<6)micros*=10;}
    int zone=0;
    if(i>=s.size())return bad;
    if(s[i]=='Z'||s[i]=='z'){if(++i!=s.size())return bad;}
    else{if((s[i]!='+'&&s[i]!='-')||s.size()!=i+6||s[i+3]!=':')return bad;int zh=number(i+1,2),zm=number(i+4,2);if(zh<0||zh>23||zm<0||zm>59)return bad;zone=(zh*60+zm)*(s[i]=='-'?-1:1);}
    int64_t secondsValue=duration_cast<seconds>(sys_days(dayValue).time_since_epoch()).count()+h*3600+mi*60+sec-zone*60+62135596800LL;
    if(secondsValue<0||secondsValue>315537897599LL)return bad;
    write_le(memory.view(a[0],8),0,uint64_t(secondsValue*1000000+micros),8);return 0;
  });
  bind(0x9FA3207B,"sceNetHtons",1,[](auto a){auto x=a[0]&65535u;return int32_t((x>>8)|(x<<8&65535u));});
  bind(0xE37F34AA,"sceNetErrnoLoc",0,[this](auto){return int32_t(net_errno_slot());});
  bind(0xD5EEB048,"sceNetInetPton",3,[this](auto a)->int32_t{
    auto fail=[&](uint32_t e){putword(memory,net_errno_slot(),e);return int32_t(0x80410100u|e);};
    if(a[0]!=2)return fail(47);
    if(!a[1]||!a[2])return fail(22);
    try{auto s=guest_string(a[1]);auto out=memory.view(a[2],4);in_addr address{};
      if(inet_pton(AF_INET,s.c_str(),&address)!=1)return fail(22);
      std::memcpy(out.data(),&address,4);return 1;
    }catch(...){return fail(22);}
  });
  bind(0xA6C36B6A,"sceRtcSetTime64_t",4,[rtcDate](auto a)->int32_t{
    uint64_t sec=uint64_t(a[2])|(uint64_t(a[3])<<32);if(sec>253402300799ULL)return invalid;
    return rtcDate(a[0],int64_t(sec),0);
  });
  bind(0xC995DE02,"sceRtcGetTime64_t",2,[this](auto a)->int32_t{
    auto in=memory.view(a[0],16);auto u16=[&](unsigned i){return unsigned(in[i])|(unsigned(in[i+1])<<8);};
    using namespace std::chrono;
    auto y=u16(0),m=u16(2),d=u16(4),h=u16(6),min=u16(8),s=u16(10);
    if(y<1||y>9999||h>23||min>59||s>59||getword(memory,a[0]+12)>=1000000)return invalid;
    year_month_day ymd{year(int(y)),month(m),day(d)};if(!ymd.ok())return invalid;
    auto sec=duration_cast<seconds>(sys_days(ymd).time_since_epoch()).count()+h*3600+min*60+s;
    if(sec<0)return invalid;
    write_le(memory.view(a[1],8),0,uint64_t(sec),8);return 0;
  });
  bind(0x0039BE45,"sceKernelLibcTime",1,[this](auto a)->int32_t{
    auto t=std::time(nullptr);if(t<0||uint64_t(t)>UINT32_MAX)return -1;
    if(a[0])putword(memory,a[0],uint32_t(t));return int32_t(uint32_t(t));
  });
  bind(0x4B879059,"sceKernelLibcGettimeofday",2,[this](auto a)->int32_t{
    auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    if(us<0||us/1000000>INT32_MAX)return invalid;
    // UTC guest policy; validate both outputs before writing.
    if(a[0])memory.view(a[0],8);if(a[1])memory.view(a[1],8);
    if(a[0]){auto b=memory.view(a[0],8);write_le(b,0,uint32_t(us/1000000),4);write_le(b,4,uint32_t(us%1000000),4);}
    if(a[1]){auto b=memory.view(a[1],8);std::fill(b.begin(),b.end(),0);}
    return 0;
  });
  // The guest's tm layout is nine signed 32-bit words. Do not copy a
  // platform struct tm (which may contain host pointers and extra fields).
  auto putTm=[](std::span<uint8_t> out,const std::tm& t){
    int values[]={t.tm_sec,t.tm_min,t.tm_hour,t.tm_mday,t.tm_mon,t.tm_year,t.tm_wday,t.tm_yday,t.tm_isdst};
    for(unsigned i=0;i<9;++i)write_le(out,i*4,uint32_t(values[i]),4);
  };
  auto breakdown=[this,putTm](auto a)->int32_t{
    if(!a[0]||!a[1])return 0;
    uint32_t secs=getword(memory,a[0]);std::time_t stamp=std::time_t(secs);
    if(uint64_t(stamp)!=secs)return 0;
    std::tm t{};if(!gmtime_r(&stamp,&t))return 0;
    putTm(memory.view(a[1],36),t);return int32_t(a[1]);
  };
  bind(0xBCA437CD,"sceKernelLibcGmtime_r",2,breakdown);
  // Local guest timezone is UTC, consistent with gettimeofday.
  bind(0x94F041ED,"sceKernelLibcLocaltime_r",2,breakdown);
  bind(0x890BDC39,"sceKernelLibcMktime",3,[this,putTm](auto a)->int32_t{
    if(!a[0])return invalid;
    auto bytes=memory.view(a[0],36);
    auto get=[&](unsigned i){uint32_t v=0;for(unsigned j=0;j<4;++j)v|=uint32_t(bytes[i*4+j])<<(8*j);return int64_t(int32_t(v));};
    auto y=get(5),m=get(4);bool absoluteYear=y>=1900;
    if(!absoluteYear)y+=1900;
    if(y<1||y>9999||m< -120000||m>120000)return invalid;
    int64_t monthIndex=y*12+m,year0=monthIndex/12,month0=monthIndex%12;
    if(month0<0){month0+=12;--year0;}if(year0<1||year0>9999)return invalid;
    using namespace std::chrono;
    auto base=duration_cast<seconds>(sys_days(year(int(year0))/month(unsigned(month0+1))/day(1)).time_since_epoch()).count();
    int64_t secs=base+(get(3)-1)*86400+get(2)*3600+get(1)*60+get(0);
    if(secs<0||uint64_t(secs)>UINT32_MAX)return invalid;
    std::time_t stamp=std::time_t(secs);if(int64_t(stamp)!=secs)return invalid;
    std::tm out{};if(!gmtime_r(&stamp,&out))return invalid;
    if(a[1])memory.view(a[1],4);if(a[2])memory.view(a[2],8);
    if(absoluteYear)out.tm_year+=1900;putTm(bytes,out);
    if(a[1])putword(memory,a[1],uint32_t(secs));
    if(a[2])write_le(memory.view(a[2],8),0,uint64_t(secs),8);
    return 0;
  });
  auto copy=[this](auto a)->int32_t{if(a[2]>16*1024*1024)return invalid;auto dst=memory.view(a[0],a[2]),src=memory.view(a[1],a[2]);std::memmove(dst.data(),src.data(),src.size());return int32_t(a[0]);};
  auto set=[this](auto a)->int32_t{if(a[2]>16*1024*1024)return invalid;auto dst=memory.view(a[0],a[2]);std::fill(dst.begin(),dst.end(),uint8_t(a[1]));return int32_t(a[0]);};
  auto absolute=[](auto a)->int32_t{return int32_t(a[0]&0x80000000u?0u-a[0]:a[0]);};
  bind(0x8E5A06C5,"abs",1,absolute);bind(0xBCEA304B,"labs",1,absolute);
  bind(0x7205BFDB,"memcpy",3,copy);bind(0x14E9DBD7,"sceClibMemcpy",3,copy);bind(0x736753C8,"sceClibMemmove",3,copy);
  bind(0x2E3B02A1,"sceClibMemcpy_safe",3,copy);
  bind(0xC458D60A,"sceClibStrncpy",3,[this](auto a)->int32_t{
    if(a[2]>16*1024*1024)return invalid;if(!a[2])return int32_t(a[0]);
    auto dst=memory.view(a[0],a[2]);std::vector<uint8_t> tmp(a[2],0);
    for(uint32_t i=0;i<a[2];++i){if(uint64_t(a[1])+i>UINT32_MAX)return invalid;auto c=memory.view(a[1]+i,1)[0];if(!c)break;tmp[i]=c;}
    std::copy(tmp.begin(),tmp.end(),dst.begin());return int32_t(a[0]);
  });
  // Bounded guest implementation of memcpy_s; no host pointer exposure.
  bind(0x64B34449,"memcpy_s",4,[this](auto a)->int32_t{
    auto d=a[0],capacity=a[1],s=a[2],n=a[3];
    if(!d||!capacity||capacity>16*1024*1024)return 22;
    auto dst=memory.view(d,capacity);
    if(!n)return 0;
    auto fail=[&](int code){std::fill(dst.begin(),dst.end(),0);return code;};
    if(n>capacity)return fail(34);
    if(!s||(uint64_t(d)<uint64_t(s)+n&&uint64_t(s)<uint64_t(d)+n))return fail(22);
    try{auto src=memory.view(s,n);std::copy(src.begin(),src.end(),dst.begin());return 0;}catch(const std::exception&){return fail(22);}
  });
  bind(0x6DC1F0D8,"memset",3,set);bind(0x632980D7,"sceClibMemset",3,set);
  bind(0x8AECC873,"strlen",1,[this](auto a)->int32_t{for(uint32_t i=0;i<1048576;++i){if(uint64_t(a[0])+i>UINT32_MAX)return invalid;if(!memory.view(a[0]+i,1)[0])return int32_t(i);}return invalid;});
  bind(0x9CC2BFDF,"sceClibMemcmp",3,[this](auto a)->int32_t{if(a[2]>16*1024*1024)return invalid;auto x=memory.view(a[0],a[2]),y=memory.view(a[1],a[2]);return std::memcmp(x.data(),y.data(),x.size());});
  auto allocate=[this](uint64_t n)->int32_t{
    if(!n)n=1;if(n>16*1024*1024)return 0;
    std::lock_guard lk(guard);
    uint32_t p=0;try{p=memory.allocate(size_t(n),8);heap.emplace(p,size_t(n));return int32_t(p);}
    catch(...){if(p)memory.release(p);return 0;}
  };
  bind(0x775A0CB2,"malloc",1,[=](auto a){return allocate(a[0]);});
  bind(0xE7EC3D0B,"calloc",2,[=,this](auto a)->int32_t{
    uint64_t n=uint64_t(a[0])*a[1];auto p=allocate(n);if(p){auto b=memory.view(uint32_t(p),size_t(n?n:1));std::fill(b.begin(),b.end(),0);}return p;
  });
  bind(0x5B9BB802,"free",1,[this](auto a)->int32_t{
    if(!a[0])return 0;std::lock_guard lk(guard);auto it=heap.find(a[0]);if(it==heap.end())return invalid;memory.release(a[0]);heap.erase(it);return 0;
  });
  bind(0xAF5C218D,"memmove",3,copy);
  bind(0x7747F6D7,"memcmp",3,[this](auto a)->int32_t{if(a[2]>16*1024*1024)return invalid;auto x=memory.view(a[0],a[2]),y=memory.view(a[1],a[2]);return std::memcmp(x.data(),y.data(),x.size());});
  auto cmp=[this](auto a,size_t n)->int32_t{
    if(n>1048576)return invalid;
    for(size_t i=0;i<n;++i){if(uint64_t(a[0])+i>UINT32_MAX||uint64_t(a[1])+i>UINT32_MAX)return invalid;auto x=memory.view(a[0]+uint32_t(i),1)[0],y=memory.view(a[1]+uint32_t(i),1)[0];if(x!=y)return int32_t(x)-int32_t(y);if(!x)return 0;}return 0;
  };
  bind(0x1B58FA3B,"strcmp",2,[=](auto a){return cmp(a,1048576);});
  bind(0xE4299DCB,"strncmp",3,[=](auto a){return cmp(a,a[2]);});
  bind(0x85B924B7,"strcpy",2,[this](auto a)->int32_t{auto s=guest_string(a[1]);auto dst=memory.view(a[0],s.size()+1);std::copy(s.begin(),s.end(),dst.begin());dst[s.size()]=0;return int32_t(a[0]);});
  // NIDs: VitaSDK vita-headers db/360/SceLibc.yml. Guest long is 32 bits.
  bind(0x9E248B76,"_sceLibcErrnoLoc",0,[this](auto){return int32_t(errno_slot());});
  bind(0x006B54BA,"realloc",2,[=,this](auto a)->int32_t{
    if(!a[0])return allocate(a[1]);
    std::lock_guard lk(guard);auto it=heap.find(a[0]);if(it==heap.end())return 0;
    if(!a[1]){memory.release(a[0]);heap.erase(it);return 0;}
    if(a[1]>16*1024*1024)return 0;
    auto oldSize=it->second;uint32_t p=0;
    try{p=memory.allocate(a[1],8);auto src=memory.view(a[0],std::min<size_t>(oldSize,a[1]));auto dst=memory.view(p,src.size());std::copy(src.begin(),src.end(),dst.begin());heap.emplace(p,a[1]);}
    catch(...){if(p)memory.release(p);return 0;}
    memory.release(a[0]);heap.erase(a[0]);return int32_t(p);
  });
  bind(0x9F87712D,"strncpy",3,[this](auto a)->int32_t{
    if(a[2]>1048576)return invalid;auto dst=memory.view(a[0],a[2]);bool ended=false;
    for(uint32_t i=0;i<a[2];++i){if(ended){dst[i]=0;continue;}if(uint64_t(a[1])+i>UINT32_MAX)return invalid;auto c=memory.view(a[1]+i,1)[0];dst[i]=c;ended=!c;}return int32_t(a[0]);
  });
  auto findChar=[this](auto a,bool last)->int32_t{
    uint32_t found=0;for(uint32_t i=0;i<1048576;++i){if(uint64_t(a[0])+i>UINT32_MAX)return invalid;auto c=memory.view(a[0]+i,1)[0];
      if(c==uint8_t(a[1])){found=a[0]+i;if(!last)return int32_t(found);}if(!c)return int32_t(found);
    }return invalid;
  };
  bind(0xB9336E16,"strchr",2,[=](auto a){return findChar(a,false);});
  bind(0xCEFDD143,"strrchr",2,[=](auto a){return findChar(a,true);});
  // Original implementations of the bounded guest libc string/memory ABI.
  // NIDs verified against VitaSDK vita-headers db/360/SceLibc.yml.
  constexpr uint32_t maxString=1048576u;
  auto readString=[this](uint32_t address,uint32_t limit,bool requireNul){
    std::string result;
    for(uint32_t i=0;i<limit;++i){
      if(uint64_t(address)+i>UINT32_MAX)throw std::runtime_error("guest string overflow");
      auto c=memory.view(address+i,1)[0];
      if(!c)return result;
      result.push_back(char(c));
    }
    if(requireNul)throw std::runtime_error("guest string limit");
    return result;
  };
  bind(0x0D5200CB,"strstr",2,[=](auto a)->int32_t{
    auto needle=readString(a[1],maxString,true);
    if(needle.empty())return int32_t(a[0]);
    auto hay=readString(a[0],maxString,true);
    auto at=hay.find(needle);
    return at==std::string::npos?0:int32_t(a[0]+uint32_t(at));
  });
  auto appendString=[=,this](auto a,bool bounded)->int32_t{
    uint32_t limit=bounded?a[2]:maxString;
    if(limit>maxString)return invalid;
    auto dest=readString(a[0],maxString,true);
    auto src=readString(a[1],limit,!bounded);
    uint64_t bytes=uint64_t(dest.size())+src.size()+1;
    if(bytes>maxString||uint64_t(a[0])+bytes>uint64_t(UINT32_MAX)+1)return invalid;
    auto out=memory.view(a[0],size_t(bytes));
    std::copy(src.begin(),src.end(),out.begin()+dest.size());
    out[bytes-1]=0;
    return int32_t(a[0]);
  };
  bind(0x1434FA46,"strcat",2,[=](auto a){return appendString(a,false);});
  bind(0xFBA69BC2,"strncat",3,[=](auto a){return appendString(a,true);});
  bind(0x2F3E5B16,"memchr",3,[this](auto a)->int32_t{
    if(!a[2])return 0;
    if(a[2]>16*1024*1024||uint64_t(a[0])+a[2]>uint64_t(UINT32_MAX)+1)return invalid;
    auto bytes=memory.view(a[0],a[2]);
    auto it=std::find(bytes.begin(),bytes.end(),uint8_t(a[1]));
    return it==bytes.end()?0:int32_t(a[0]+uint32_t(it-bytes.begin()));
  });
  bind(0xB6DA8C56,"strnlen_s",2,[=](auto a)->int32_t{
    if(!a[0]||!a[1])return 0;
    if(a[1]>maxString)return invalid;
    return int32_t(readString(a[0],a[1],false).size());
  });
  auto parseLong=[this](uint32_t address,uint32_t endp,uint32_t radix,bool sign)->int32_t{
    if(endp)memory.view(endp,4);
    if(radix==1||radix>36){putword(memory,errno_slot(),22);if(endp)putword(memory,endp,address);return 0;}
    auto input=guest_string(address);size_t i=0;
    while(i<input.size()&&(input[i]==' '||(input[i]>='\t'&&input[i]<='\r')))++i;
    bool neg=false;if(i<input.size()&&(input[i]=='+'||input[i]=='-')){neg=input[i]=='-';++i;}
    auto digit=[](char c)->unsigned{return c>='0'&&c<='9'?unsigned(c-'0'):c>='A'&&c<='Z'?unsigned(c-'A'+10):c>='a'&&c<='z'?unsigned(c-'a'+10):99u;};
    if((!radix||radix==16)&&i+2<input.size()&&input[i]=='0'&&(input[i+1]=='x'||input[i+1]=='X')&&digit(input[i+2])<16){radix=16;i+=2;}
    if(!radix)radix=i<input.size()&&input[i]=='0'?8:10;
    size_t first=i;uint64_t value=0,limit=sign?(neg?0x80000000ull:0x7fffffffull):0xffffffffull;bool overflow=false;
    while(i<input.size()&&digit(input[i])<radix){auto d=digit(input[i++]);if(value>(limit-d)/radix)overflow=true;else if(!overflow)value=value*radix+d;}
    if(endp)putword(memory,endp,first==i?address:address+uint32_t(i));
    if(first==i)return 0;
    if(overflow){putword(memory,errno_slot(),34);return int32_t(uint32_t(limit)*(sign&&neg?uint32_t(-1):1u));}
    return int32_t(neg?0u-uint32_t(value):uint32_t(value));
  };
  bind(0x181827ED,"strtol",3,[=](auto a){return parseLong(a[0],a[1],a[2],true);});
  bind(0xF34AE312,"strtoul",3,[=](auto a){return parseLong(a[0],a[1],a[2],false);});
  imports.name(0x9A004680,"printf");
  bind(0x5BC341E4,"sceAudioOutOpenPort",4,[this](auto a){return audio.open(a[0],a[1],a[2],a[3]);});
  bind(0x02DB3F5F,"sceAudioOutOutput",2,[this](auto a){return audio.output(memory,a[0],a[1]);});
  bind(0x69E2E6B5,"sceAudioOutReleasePort",1,[this](auto a){return audio.release(a[0]);});
  bind(0x9A5370C4,"sceAudioOutGetRestSample",1,[this](auto a){return audio.remaining(a[0]);});
  bind(0x64167F11,"sceAudioOutSetVolume",3,[this](auto a){return audio.set_volume(memory,a[0],a[1],a[2]);});
  imports.name(0xEB03E265,"sceNetInit");imports.name(0xEA3CC286,"sceNetTerm");imports.name(0xF084FCE3,"sceNetSocket");
  // Only locally implemented services have a module lifecycle. Unknown or
  // unsupported module loads fail, rather than pretending firmware was loaded.
  constexpr int32_t moduleInvalid=int32_t(0x805a1000u),moduleUnloaded=int32_t(0x805a1001u),moduleFatal=int32_t(0x805a10ffu);
  bind(0x79A0160A,"sceSysmoduleLoadModule",1,[this](auto a)->int32_t{
    std::lock_guard lk(guard);
    if(!a[0]||a[0]>0x55)return moduleInvalid;
    if(a[0]!=0x0f&&a[0]!=0x15)return moduleFatal;
    auto& count=hleModules[a[0]];if(count>=1024)return moduleFatal;++count;return 0;
  });
  bind(0x53099B7A,"sceSysmoduleIsLoaded",1,[this](auto a)->int32_t{
    std::lock_guard lk(guard);
    if(!a[0]||a[0]>0x55)return moduleInvalid;
    return hleModules.contains(a[0])?0:moduleUnloaded;
  });
  bind(0x31D87805,"sceSysmoduleUnloadModule",1,[this](auto a)->int32_t{
    std::lock_guard lk(guard);
    if(!a[0]||a[0]>0x55)return moduleInvalid;
    auto it=hleModules.find(a[0]);if(it==hleModules.end())return moduleUnloaded;
    if(it->second==1&&((a[0]==0x0f&&appUtilInitialized)||(a[0]==0x15&&npInitialized)))return moduleFatal;
    if(!--it->second)hleModules.erase(it);return 0;
  });
  constexpr int32_t npAlready=int32_t(0x80550001u),npNotInit=int32_t(0x80550002u),npInvalid=int32_t(0x80550003u);
  constexpr int32_t npMgrNotInit=int32_t(0x80550502u),npMgrInvalid=int32_t(0x80550503u),npIdUnavailable=int32_t(0x80550509u);
  bind(0x04D9F484,"sceNpInit",2,[this](auto a)->int32_t{
    std::lock_guard lk(guard);
    if(npInitialized)return npAlready;
    if(!hleModules.contains(0x15))return npNotInit;
    try{
      if(a[0]){
        if(a[0]&3)return npInvalid;
        memory.view(a[0],12);
        uint32_t id=getword(memory,a[0]),pass=getword(memory,a[0]+4),sig=getword(memory,a[0]+8);
        if(id)memory.view(id,12);
        if(pass)memory.view(pass,128);
        if(sig)memory.view(sig,160);
      }
      if(a[1]&&((a[1]&3)||getword(memory,a[1])!=4))return npInvalid;
      // No network transport, credentials, authentication or entitlement grant.
      npInitialized=true;return 0;
    }catch(const std::out_of_range&){return npInvalid;}
  });
  bind(0x19E40AE1,"sceNpTerm",0,[this](auto)->int32_t{
    std::lock_guard lk(guard);npInitialized=false;return 0;
  });
  bind(0x54060DF6,"sceNpGetServiceState",1,[this](auto a)->int32_t{
    std::lock_guard lk(guard);if(!npInitialized)return npMgrNotInit;
    if(!a[0]||(a[0]&3))return npMgrInvalid;
    try{putword(memory,a[0],1);return 0;}catch(const std::out_of_range&){return npMgrInvalid;}
  });
  bind(0x3C94B4B4,"sceNpManagerGetNpId",1,[this](auto a)->int32_t{
    std::lock_guard lk(guard);if(!npInitialized)return npMgrNotInit;
    if(!a[0])return npMgrInvalid;
    try{memory.view(a[0],36);}catch(const std::out_of_range&){return npMgrInvalid;}
    return npIdUnavailable; // signed out, no PSN account
  });
  bind(0xFE835967,"sceNpManagerGetAccountRegion",2,[this](auto a)->int32_t{
    std::lock_guard lk(guard);if(!npInitialized)return npMgrNotInit;
    if(!a[0]||!a[1]||(a[1]&3))return npMgrInvalid;
    try{memory.view(a[0],4);memory.view(a[1],4);}catch(const std::out_of_range&){return npMgrInvalid;}
    return npIdUnavailable;
  });
  auto initTexture=[this](auto a,gxm::Layout layout)->int32_t{
    if(a[5]>1)return int32_t(0x805b0009u);
    if(!a[0]||!a[1])return int32_t(0x805b0004u);
    if(a[1]&3)return int32_t(0x805b0005u);
    gxm::TextureDesc d{a[3],a[4],a[2],layout};
    try{auto w=gxm::texture_words(d,a[1]);memory.view(a[1],gxm::texture_bytes(d));auto b=memory.view(a[0],16);for(unsigned i=0;i<4;++i)write_le(b,i*4,w[i],4);return 0;}
    catch(const std::exception&){return int32_t(0x805b0003u);}
  };
  bind(0x4811AECB,"sceGxmTextureInitLinear",6,[=](auto a){return initTexture(a,gxm::Layout::Linear);});
  bind(0xD572D547,"sceGxmTextureInitSwizzled",6,[=](auto a){return initTexture(a,gxm::Layout::Swizzled);});
  bind(0xE6F0DB27,"sceGxmTextureInitTiled",6,[=](auto a){return initTexture(a,gxm::Layout::Tiled);});
  auto sampler=[this](auto a,unsigned shift,unsigned bits,uint32_t max)->int32_t{
    if(a[1]>max)return int32_t(0x805b0003u);
    uint32_t w=getword(memory,a[0]);auto mask=((1u<<bits)-1)<<shift;putword(memory,a[0],(w&~mask)|(a[1]<<shift));return 0;
  };
  auto texGet=[this](auto a,unsigned field)->int32_t{
    try{
      std::array<uint32_t,4> words{};auto bytes=memory.view(a[0],16);
      for(unsigned i=0;i<4;i++)for(unsigned j=0;j<4;j++)words[i]|=uint32_t(bytes[i*4+j])<<(j*8);
      auto d=gxm::texture_desc(words);
      switch(field){case 0:return int32_t(d.width);case 1:return int32_t(d.height);case 2:return int32_t(d.format);default:return int32_t(words[2]);}
    }catch(const std::exception&){return 0;}
  };
  bind(0x126A3EB3,"sceGxmTextureGetWidth",1,[=](auto a){return texGet(a,0);});
  bind(0x5420A086,"sceGxmTextureGetHeight",1,[=](auto a){return texGet(a,1);});
  bind(0xE868D2B3,"sceGxmTextureGetFormat",1,[=](auto a){return texGet(a,2);});
  bind(0x5341BD46,"sceGxmTextureGetData",1,[=](auto a){return texGet(a,3);});
  bind(0x416764E3,"sceGxmTextureSetMinFilter",2,[=](auto a){return sampler(a,10,2,1);});
  bind(0xFA695FD7,"sceGxmTextureSetMagFilter",2,[=](auto a){return sampler(a,12,2,1);});
  bind(0x4281763E,"sceGxmTextureSetUAddrMode",2,[=](auto a){return sampler(a,6,3,2);});
  bind(0x126CDAA3,"sceGxmTextureSetVAddrMode",2,[=](auto a){return sampler(a,3,3,2);});
  imports.name(0x11DC8DC9,"sceGxmTextureInitCube");
  bind(0x29C34DF5,"sceGxmSetFragmentTexture",3,[this](auto a){return gxm.invoke(0x29C34DF5,a);});
  constexpr int32_t touchInvalid=int32_t(0x80350001u);
  bind(0x1B9C5D14,"sceTouchSetSamplingState",2,[this](auto a)->int32_t{
    if(a[0]>=2||a[1]>1)return touchInvalid;auto& p=touch[a[0]];std::lock_guard lk(p.guard);p.sampling=a[1]!=0;return 0;
  });
  bind(0x26531526,"sceTouchGetSamplingState",2,[this](auto a)->int32_t{
    if(a[0]>=2||!a[1])return touchInvalid;auto& p=touch[a[0]];std::lock_guard lk(p.guard);putword(memory,a[1],p.sampling?1:0);return 0;
  });
  bind(0xFF082DF0,"sceTouchPeek",3,[this](auto a)->int32_t{
    if(a[0]>=2||!a[1]||!a[2]||a[2]>64)return touchInvalid;
    auto& p=touch[a[0]];std::lock_guard lk(p.guard);auto b=memory.view(a[1],0x90);std::fill(b.begin(),b.end(),0);
    auto now=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    write_le(b,0,uint64_t(now),8);if(p.sampling){write_le(b,12,p.points.size(),4);for(size_t i=0;i<p.points.size();++i){auto pt=p.points[i];size_t off=16+i*16;b[off]=pt.id;b[off+1]=pt.force;write_le(b,off+2,pt.x,2);write_le(b,off+4,pt.y,2);}}
    return 1;
  });
  bind(0x10A2CA25,"sceTouchGetPanelInfo",2,[this](auto a)->int32_t{
    if(a[0]>=2||!a[1])return touchInvalid;
    try{auto out=memory.view(a[1],48);std::fill(out.begin(),out.end(),0);
      uint16_t geometry[]={0,uint16_t(a[0]?108:0),1919,uint16_t(a[0]?889:1087),0,0,1919,1087};
      for(unsigned i=0;i<8;++i)write_le(out,2*i,geometry[i],2);
      out[16]=1;out[17]=128;return 0;
    }catch(...){return touchInvalid;}
  });
  imports.name(0x169A1D58,"sceTouchRead");
}
}
