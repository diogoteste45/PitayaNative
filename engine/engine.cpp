#include "engine.hpp"
#include "recomp.hpp"
#include "cfg.hpp"
#include "kernel.hpp"
#include <fstream>
#include <mutex>
#include <stdexcept>
#ifdef __ANDROID__
#include <android/log.h>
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
std::string initialize(const std::filesystem::path& path){
  {std::lock_guard guard(lock);std::ofstream f(path,std::ios::app);if(!f)throw std::runtime_error("cannot open engine log");logFile=path;}
  static hle::Kernel kernel(16*1024*1024,[](const std::string& s){log(s);});
  log("engine loaded");return "engine loaded";
}
std::string prepare(const std::filesystem::path& in,const std::filesystem::path& out){
  try{auto elf=load_file(in);auto mapped=map_plain_elf(elf.bytes);generate_cfg(mapped,out);log("guest C++ generated");return "C++ generated. Native game build and execution unavailable.";}
  catch(const std::exception& e){std::string msg="ERROR: ";msg+=e.what();log(msg);return msg;}
}
}
