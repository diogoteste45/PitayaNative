#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <android/log.h>
#include <jni.h>
#include "engine.hpp"
#include "triangle.hpp"
#include <memory>
#include <chrono>
#include <array>
#include <fstream>
#include <stdexcept>
namespace {
struct Session {std::unique_ptr<pitaya::vk::Triangle> triangle;int sdk=0;std::vector<std::array<float,16>> matrices;size_t frame=0;uint32_t input=0;std::filesystem::path driver;};
void command(android_app* app,int32_t cmd){
  auto& s=*static_cast<Session*>(app->userData);
  if(cmd==APP_CMD_INIT_WINDOW && app->window){
    try{
      if(s.sdk){
        auto frame=pitaya::engine::run_sdk_frame(s.sdk==10?1:s.sdk==11?4:s.sdk);
        if(s.sdk==10){
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),frame.width,frame.height,std::move(frame.rgba),true,true,s.driver);
          s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());pitaya::engine::log(s.triangle->device_info());auto error=s.triangle->fsr_reference_error();
          pitaya::engine::log("FSR EASU + RCAS compute 2x; reference max error="+std::to_string(error)+" RGBA8 levels (limit 2)");
          if(error>2)throw std::runtime_error("FSR reference mismatch");
          pitaya::engine::log("FSR final SceDisplay framebuffer verified and presented");
        }else if(s.sdk==11){
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),std::move(frame.draw),s.driver,true);
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());
          if(!s.triangle->verify_quad())throw std::runtime_error("FSR GXM quadrant readback mismatch");
          pitaya::engine::log("FSR EASU + RCAS GXM offscreen frame verified and presented");
        }else if(s.sdk==3){pitaya::engine::log("SDK audio diagnostic completed; return to launcher");}
        else if(s.sdk==7){
          s.input=pitaya::engine::sdk_input();
          unsigned channel=frame.rgba[2]==255?2:frame.rgba[1]==255?1:0;
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),frame.width,frame.height,std::move(frame.rgba),true,false,s.driver);s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());pitaya::engine::log(s.triangle->device_info());
          if(!s.triangle->verify_solid(channel))throw std::runtime_error("input framebuffer GPU readback mismatch");
          pitaya::engine::log("SDK input frame GPU verified channel="+std::to_string(channel));
        }
        else if(s.sdk==6){
          if(frame.frames.size()!=12)throw std::runtime_error("matrix frame count");
          for(const auto& f:frame.frames){
            if(!f.matrixEnabled||f.vertices!=frame.frames[0].vertices||f.indices!=frame.frames[0].indices||f.vs!=frame.frames[0].vs||f.fs!=frame.frames[0].fs||f.texRgba!=frame.frames[0].texRgba)throw std::runtime_error("matrix capture resource mismatch");
            s.matrices.push_back(f.matrix);
          }
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),std::move(frame.frames[0]),s.driver);
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());
          if(!s.triangle->verify_cube())throw std::runtime_error("matrix identity depth pixels mismatch");
          auto first=s.triangle->pixels();s.triangle->set_matrix(s.matrices[1]);s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());auto second=s.triangle->pixels();
          if(first.size()!=second.size()||first.empty())throw std::runtime_error("matrix readback extent mismatch");
          size_t changed=0;for(size_t i=0;i<first.size();i+=4)if(first[i]!=second[i]||first[i+1]!=second[i+1]||first[i+2]!=second[i+2])++changed;
          if(changed<first.size()/400)throw std::runtime_error("matrix rotation produced no substantial pixel change");
          pitaya::engine::log("SDK GXM matrix cube two GPU frames verified; changed pixels="+std::to_string(changed));
          s.frame=2;
        }
        else if(s.sdk==2||s.sdk==4||s.sdk==5||s.sdk==8||s.sdk==9){
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),std::move(frame.draw),s.driver);
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());if(s.sdk==4){if(!s.triangle->verify_quad())throw std::runtime_error("GXM textured quad pixel mismatch");pitaya::engine::log("SDK GXM textured quad GPU pixels verified (4 quadrants)");}
          else if(s.sdk==5){if(!s.triangle->verify_cube())throw std::runtime_error("GXM cube depth pixel mismatch");pitaya::engine::log("SDK GXM static cube depth pixels verified");}
          else if(s.sdk==8||s.sdk==9){if(!s.triangle->verify_cube(s.sdk==8?2:0))throw std::runtime_error("PVRTC GXM GPU pixel mismatch");pitaya::engine::log("SDK PVRTC"+std::to_string(s.sdk==8?2:4)+"bpp GXM GPU pixels verified");}
          else pitaya::engine::log("SDK GXM indexed draw submitted and presented via Vulkan (translated GXP)");
        }else{
          s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),frame.width,frame.height,std::move(frame.rgba),false,false,s.driver);
          pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());pitaya::engine::log("SDK guest framebuffer submitted and presented via Vulkan (SceDisplay, not GXM)");
        }
      }else{
        s.triangle=std::make_unique<pitaya::vk::Triangle>(app->window,pitaya::engine::cache_path(),s.driver);pitaya::engine::log(s.triangle->device_info());s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());pitaya::engine::log("Vulkan textured triangle submitted and presented (see actual driver above)");
      }
    }
    catch(const std::exception& e){__android_log_print(ANDROID_LOG_ERROR,"PitayaVK","%s",e.what());pitaya::engine::log(std::string("Vulkan error: ")+e.what());s.triangle.reset();s.matrices.clear();}
  } else if(cmd==APP_CMD_TERM_WINDOW){s.triangle.reset();s.matrices.clear();}
}

}
void android_main(android_app* app){
  Session s;s.sdk=pitaya::engine::take_sdk_request();s.driver=pitaya::engine::take_driver_request();app->userData=&s;app->onAppCmd=command;
  while(!app->destroyRequested){
    int events=0;void* data=nullptr;
    int result=ALooper_pollOnce(s.triangle&&(!s.matrices.empty()||s.sdk==7)?80:-1,nullptr,&events,&data);
    if(result>=0 && data)static_cast<android_poll_source*>(data)->process(app,static_cast<android_poll_source*>(data));
    if(result==ALOOPER_POLL_TIMEOUT&&s.triangle&&s.sdk==7&&s.input!=pitaya::engine::sdk_input())try{
      s.input=pitaya::engine::sdk_input();auto frame=pitaya::engine::run_sdk_frame(7);
      unsigned channel=frame.rgba[2]==255?2:frame.rgba[1]==255?1:0;
      s.triangle->update_pixels(frame.rgba);s.triangle->draw();pitaya::engine::log(s.triangle->performance_info());
      if(!s.triangle->verify_solid(channel))throw std::runtime_error("input framebuffer GPU readback mismatch");
      pitaya::engine::log("SDK input frame GPU verified channel="+std::to_string(channel));
    }catch(const std::exception& e){pitaya::engine::log(std::string("Vulkan error: ")+e.what());s.triangle.reset();}
    if(result==ALOOPER_POLL_TIMEOUT&&s.triangle&&!s.matrices.empty())try{s.triangle->set_matrix(s.matrices[s.frame++%s.matrices.size()]);s.triangle->draw();}catch(const std::exception& e){pitaya::engine::log(std::string("Vulkan error: ")+e.what());s.matrices.clear();s.triangle.reset();}
  }
  s.triangle.reset();app->userData=nullptr;
}
