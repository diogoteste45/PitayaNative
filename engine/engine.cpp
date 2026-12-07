#include "engine.hpp"
#include "recomp.hpp"
#include "cfg.hpp"
#include "vita.hpp"
#include "kernel.hpp"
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
namespace {std::mutex lock;std::filesystem::path logFile;}
std::filesystem::path cache_path(){std::lock_guard guard(lock);return logFile.empty()?std::filesystem::path{}:logFile.parent_path()/"pitaya-vk.cache";}
void log(const std::string& message){
  std::lock_guard guard(lock);
  if(!logFile.empty()){
    std::error_code ec;auto size=std::filesystem::file_size(logFile,ec);
    if(!ec && size>1024*1024){std::ofstream reset(logFile,std::ios::trunc);}
    std::ofstream f(logFile,std::ios::app);f<<message<<'\n';
  }
#ifdef __ANDROID__
  __android_log_print(ANDROID_LOG_INFO,"PitayaEngine","%s",message.c_str());
#endif
}
#ifdef __ANDROID__
static void run_fixture(){
  void* handle=dlopen("libpitaya_guest_fixture.so",RTLD_NOW|RTLD_LOCAL);
  if(!handle){const char* err=dlerror();log(std::string("AOT fixture load failed: ")+(err?err:"unknown"));return;}
  using Entry=int(*)(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
  auto entry=reinterpret_cast<Entry>(dlsym(handle,"pitaya_guest_entry"));
  uint32_t regs[16]{},flags=0;uint8_t mem[16]{};regs[1]=0x2000;
  if(entry&&entry(regs,&flags,mem,0x2000,sizeof mem,32)==0&&regs[0]==42&&mem[0]==42&&(flags&(1u<<30)))
    log("AOT fixture executed: r0=42, memory=42, Z=1");
  else log("AOT fixture execution failed");
  dlclose(handle);
}
#endif
std::string initialize(const std::filesystem::path& path){
  {std::lock_guard guard(lock);std::ofstream f(path,std::ios::app);if(!f)throw std::runtime_error("cannot open engine log");logFile=path;}
  static hle::Kernel kernel(16*1024*1024,[](const std::string& s){log(s);});
  log("engine loaded");
#ifdef __ANDROID__
  run_fixture();
#endif
  return "engine loaded";
}
std::string prepare(const std::filesystem::path& in,const std::filesystem::path& out){
  try{auto module=load_guest_file(in);log("Loaded module "+module.name+", NID entries="+std::to_string(module.symbols.size()));size_t imports=0;for(const auto& n:module.symbols)if(n.imported){if(imports++<64){std::ostringstream msg;msg<<"[loader] unresolved import library=0x"<<std::hex<<n.library<<" NID=0x"<<n.nid;log(msg.str());}}if(imports)throw std::runtime_error("SCE imports discovered but guest import linking is not implemented");generate_cfg(module.image,out);log("guest C++ generated");return "C++ generated. Native game build and execution unavailable.";}
  catch(const std::exception& e){std::string msg="ERROR: ";msg+=e.what();log(msg);return msg;}
}
}
