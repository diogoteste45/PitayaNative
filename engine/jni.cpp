#include "engine.hpp"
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
