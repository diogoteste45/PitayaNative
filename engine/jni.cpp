#include "engine.hpp"
#include "kernel.hpp"
#include <array>
#include <algorithm>
#include <cerrno>
#include <jni.h>
#include <exception>
#include <signal.h>
#include <unistd.h>
namespace {
struct Utf {JNIEnv* e;jstring s;const char* p;Utf(JNIEnv* env,jstring str):e(env),s(str),p(str?env->GetStringUTFChars(str,nullptr):nullptr){}~Utf(){if(p)e->ReleaseStringUTFChars(s,p);}};
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeEngineInit(JNIEnv* e,jobject,jstring path){
  Utf p(e,path);if(!p.p)return e->NewStringUTF("ERROR: invalid log path");
  try{return e->NewStringUTF(pitaya::engine::initialize(p.p).c_str());}catch(const std::exception& ex){return e->NewStringUTF(ex.what());}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeCompile(JNIEnv* e,jobject,jstring input,jstring output){
  Utf in(e,input),out(e,output);if(!in.p||!out.p)return e->NewStringUTF("ERROR: invalid path");
  try{return e->NewStringUTF(pitaya::engine::prepare(in.p,out.p).c_str());}catch(...){return e->NewStringUTF("ERROR: compatibility analysis failed");}
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeHasSdkGuest(JNIEnv*,jobject){return pitaya::engine::has_sdk_guest()?JNI_TRUE:JNI_FALSE;}
extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetSdkMode(JNIEnv*,jobject,jint mode){pitaya::engine::request_sdk(mode);}

extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetSdkInput(JNIEnv*,jobject,jint bits){pitaya::engine::set_sdk_input(uint32_t(bits));}

extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetDriverPath(JNIEnv* e,jobject,jstring path){Utf p(e,path);pitaya::engine::request_driver(p.p?std::filesystem::path(p.p):std::filesystem::path{});}

extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeDiagnostics(JNIEnv* e,jobject,jint kind){return e->NewStringUTF(pitaya::engine::diagnostic_snapshot(unsigned(kind)).c_str());}

extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeWatchdogProbe(JNIEnv*,jobject){try{return pitaya::engine::run_watchdog_probe()?JNI_TRUE:JNI_FALSE;}catch(...){return JNI_FALSE;}}

// Fixed synthetic probe only: no external guest library or arbitrary path accepted.
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_GuestProbeService_nativeProbe(JNIEnv* e,jobject){
  try{if(pitaya::engine::run_watchdog_probe())return e->NewStringUTF(pitaya::engine::diagnostic_snapshot(3).c_str());}catch(...){}
  return e->NewStringUTF("");
}
extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_GuestProbeService_nativeTerminateProbe(JNIEnv*,jobject){
  // Deliberate abrupt native-process death, not a simulated SIGSEGV or recovery handler.
  kill(getpid(),SIGKILL);
  _exit(86);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeSafMountProbe(JNIEnv* e,jobject,jobject backend,jstring title,jstring savePath,jstring relative){
  Utf id(e,title),save(e,savePath),rel(e,relative);if(!id.p||!save.p||!rel.p||!backend)return JNI_FALSE;
  auto cls=e->GetObjectClass(backend);auto open=e->GetMethodID(cls,"openReadOnlyFd","(Ljava/lang/String;)I");
  if(!open){if(e->ExceptionCheck())e->ExceptionClear();return JNI_FALSE;}
  try{
    pitaya::hle::Kernel k(65536);k.mount(save.p,save.p,id.p,[&](const std::string& path){
      auto s=e->NewStringUTF(path.c_str());if(!s)return -ENOMEM;
      auto fd=e->CallIntMethod(backend,open,s);e->DeleteLocalRef(s);
      if(e->ExceptionCheck()){e->ExceptionClear();return -EIO;}return int(fd);
    });
    auto put=[&](const std::string& s){auto p=k.memory.allocate(s.size()+1,4);auto m=k.memory.view(p,s.size()+1);std::copy(s.begin(),s.end(),m.begin());return p;};
    auto call=[&](uint32_t nid,std::initializer_list<uint32_t> args){return k.imports.invoke(nid,{args.begin(),args.size()});};
    uint32_t buf=k.memory.allocate(4,4);
    std::array<uint8_t,4> first{};
    unsigned pass=0;
    for(auto path:{std::string("app0:/")+rel.p,std::string("UX0:/APP/")+id.p+"/"+rel.p}){
      auto fd=call(0x6C60AC61,{put(path),1,0});if(fd<1)return JNI_FALSE;
      if(call(0xFDB32293,{uint32_t(fd),buf,4})!=4||k.seek(fd,0,0)!=0)return JNI_FALSE;
      auto bytes=k.memory.view(buf,4);
      if(pass++==0)std::copy(bytes.begin(),bytes.end(),first.begin());else if(!std::equal(bytes.begin(),bytes.end(),first.begin()))return JNI_FALSE;
      if(call(0xC70B8886,{uint32_t(fd)}))return JNI_FALSE;
      auto st=k.memory.allocate(0x58,8);if(call(0xBCA5B623,{put(path),st}))return JNI_FALSE;
    }
    if(call(0x6C60AC61,{put("app0:/eboot.bin"),0x402,0})!=int32_t(0x8001000du))return JNI_FALSE;
    if(call(0x6C60AC61,{put("app0:/__pitaya_missing_fixture__"),1,0})!=int32_t(0x80010002u))return JNI_FALSE;
    if(call(0x6C60AC61,{put("app0:/../eboot.bin"),1,0})!=int32_t(0x8001000du))return JNI_FALSE;
    return JNI_TRUE;
  }catch(...){return JNI_FALSE;}
}
