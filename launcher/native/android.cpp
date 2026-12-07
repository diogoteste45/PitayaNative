#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <android/log.h>
#include <jni.h>
#include "engine.hpp"
#include "triangle.hpp"
#include <memory>
#include <fstream>
#include <stdexcept>
namespace {
struct Session {std::unique_ptr<pitaya::vk::Triangle> triangle;int sdk=0;};
void command(android_app* app,int32_t cmd){
  auto& s=*static_cast<Session*>(app->userData);
  if(cmd==APP_CMD_INIT_WINDOW && app->window){
    try{
      if(s.sdk){
        auto frame=pitaya::engine::run_sdk_frame(s.sdk);
        if(s.sdk==3){pitaya::engine::log("SDK audio diagnostic completed; return to launcher");}
        else if(s.sdk==2||s.sdk==4||s.sdk==5){
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),std::move(frame.draw));
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();if(s.sdk==4){if(!s.triangle->verify_quad())throw std::runtime_error("GXM textured quad pixel mismatch");pitaya::engine::log("SDK GXM textured quad GPU pixels verified (4 quadrants)");}
          else if(s.sdk==5){if(!s.triangle->verify_cube())throw std::runtime_error("GXM cube depth pixel mismatch");pitaya::engine::log("SDK GXM static cube depth pixels verified");}
          else pitaya::engine::log("SDK GXM indexed draw submitted and presented via Vulkan (translated GXP)");
        }else{
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),frame.width,frame.height,std::move(frame.rgba));
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log("SDK guest framebuffer submitted and presented via Vulkan (SceDisplay, not GXM)");
        }
      }else{
        s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path());pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log("Vulkan textured triangle submitted and presented (system Vulkan)");
      }
    }
    catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"PitayaVK","%s",e.what());pitaya::engine::log(std::string("Vulkan error: ")+e.what());s.triangle.reset();}
  } else if(cmd==APP_CMD_TERM_WINDOW)s.triangle.reset();
}

}
void android_main(android_app* app){
  Session s;s.sdk=pitaya::engine::take_sdk_request();app->userData=&s;app->onAppCmd=command;
  while(!app->destroyRequested){
    int events=0;void* data=nullptr;
    int result=ALooper_pollOnce(-1,nullptr,&events,&data);
    if(result>=0 && data)static_cast<android_poll_source*>(data)->process(app,static_cast<android_poll_source*>(data));
  }
  s.triangle.reset();app->userData=nullptr;
}
