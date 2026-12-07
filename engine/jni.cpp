#include "engine.hpp"
#include <jni.h>
#include <exception>
namespace {
struct Utf {JNIEnv* e;jstring s;const char* p;Utf(JNIEnv* env,jstring str):e(env),s(str),p(str?env->GetStringUTFChars(str,nullptr):nullptr){}~Utf(){if(p)e->ReleaseStringUTFChars(s,p);}};
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeEngineInit(JNIEnv* e,jobject,jstring path){
  Utf p(e,path);if(!p.p)return e->NewStringUTF("ERROR: invalid log path");
  try{return e->NewStringUTF(pitaya::engine::initialize(p.p).c_str());}catch(const std::exception& ex){return e->NewStringUTF(ex.what());}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeCompile(JNIEnv* e,jobject,jstring input,jstring output){
  Utf in(e,input),out(e,output);if(!in.p||!out.p)return e->NewStringUTF("ERROR: invalid path");
  return e->NewStringUTF(pitaya::engine::prepare(in.p,out.p).c_str());
}
