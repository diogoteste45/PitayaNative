#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <android/log.h>
#include <jni.h>
#include "recomp.hpp"
#include "triangle.hpp"
#include <memory>
#include <fstream>
#include <stdexcept>
namespace {
struct Session {std::unique_ptr<pitaya::vk::Triangle> triangle;};
void command(android_app* app,int32_t cmd){
  auto& s=*static_cast<Session*>(app->userData);
  if(cmd==APP_CMD_INIT_WINDOW && app->window){
    try{s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window);s.triangle->draw();}
    catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"PitayaVK","%s",e.what());s.triangle.reset();}
  } else if(cmd==APP_CMD_TERM_WINDOW)s.triangle.reset();
}
struct Utf {
  JNIEnv* e; jstring s;const char* p;
  Utf(JNIEnv* env,jstring str):e(env),s(str),p(str?env->GetStringUTFChars(str,nullptr):nullptr){}
  ~Utf(){if(p)e->ReleaseStringUTFChars(s,p);}
};
}
void android_main(android_app* app){
  Session s;app->userData=&s;app->onAppCmd=command;
  while(!app->destroyRequested){
    int events=0;void* data=nullptr;
    int result=ALooper_pollOnce(-1,nullptr,&events,&data);
    if(result>=0 && data)static_cast<android_poll_source*>(data)->process(app,static_cast<android_poll_source*>(data));
  }
  s.triangle.reset();app->userData=nullptr;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeCompile(JNIEnv* env,jobject,jstring input,jstring output){
  Utf in(env,input),out(env,output);
  if(!in.p || !out.p)return env->NewStringUTF("ERROR: invalid path");
  try{
    pitaya::generate(pitaya::load_file(in.p),out.p);
    return env->NewStringUTF("C++ generated. On-device ARM64 toolchain and game execution are not implemented.");
  }catch(const std::exception& e){
    std::string msg="ERROR: ";msg+=e.what();return env->NewStringUTF(msg.c_str());
  }
}
