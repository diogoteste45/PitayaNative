#include "bridge.hpp"
#include <vector>
#include <iostream>
using namespace pitaya::engine;
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size(),pitaya_guest_heap();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
int main(int argc,char** argv){
 unsigned mode=argc>=2?unsigned(std::stoi(argv[1])):0;if(mode>7)return 1;
 unsigned input=argc>=3?unsigned(std::stoi(argv[2])):0;
 std::string logs;Bridge bridge([&](auto s){logs+=s+"\n";});
 std::vector<uint8_t> memory(pitaya_guest_size());
 if(!pitaya_guest_init(memory.data(),memory.size()))return 1;
 auto base=pitaya_guest_base();bridge.attach(memory.data(),base,memory.size(),pitaya_guest_heap());bridge.run=pitaya_guest_run;
 if(mode==7){bridge.kernel.controller.buttons=(input&1)?0x4000:0;if(input&2){pitaya::hle::Kernel::TouchPoint p{0,128,960,544};bridge.kernel.set_touch(0,{&p,1});}}
 uint32_t r[16]{},f=0;r[0]=mode;r[13]=base+uint32_t(memory.size())-16;r[14]=0xffffffff;
 auto status=pitaya_guest_run(r,&f,memory.data(),base,memory.size(),1000000,0,Bridge::call,&bridge);
  bridge.finish_threads();
 std::cout<<logs<<"SDK mode="<<mode<<"\nSDK homebrew status="<<status<<" r0="<<r[0]<<" pc="<<std::hex<<r[15]<<"\n";
 if(mode==7){
  const auto& pixels=bridge.kernel.frame.rgba;
  unsigned channel=(input&2)?2:(input&1)?1:0;
  bool ok=pixels.size()==480*272*4;
  for(size_t i=0;ok&&i<pixels.size();i+=4)for(unsigned c=0;c<4;++c)if(pixels[i+c]!=(c==channel||c==3?255:0))ok=false;
  if(ok)std::cout<<"SDK guest controller/touch-driven color verified, channel="<<channel<<"\n";
  return status||r[0]||!ok||logs.find("call sceCtrlPeekBufferPositive")==std::string::npos||logs.find("call sceTouchPeek")==std::string::npos;
 }
 if(mode==3){
  auto pcm=bridge.kernel.audio.samples();
  bool ok=pcm.size()==128&&pcm[0]==0&&pcm[32]==20000&&pcm[33]==-20000&&pcm[96]==-20000&&pcm[97]==20000;
  if(ok)std::cout<<"SDK audio PCM sine samples verified (host sink)\n";
  return status||r[0]||!ok||logs.find("call sceAudioOutReleasePort")==std::string::npos;
 }
 if(mode==6){
  const auto& frames=bridge.kernel.gxm.capturedFrames;
  bool ok=frames.size()==12;
  if(ok){for(auto& d:frames)ok=ok&&d.queued&&d.matrixEnabled&&d.depthEnabled&&d.indices.size()==36&&d.vertices==frames.front().vertices;
    ok=ok&&frames[0].matrix[0]==1&&frames[0].matrix[1]==0&&frames[1].matrix[0]>0.8f&&frames[1].matrix[0]<0.9f&&frames[1].matrix[1]==-0.5f;}
  if(ok)std::cout<<"SDK 12 guest matrix updates captured with unchanged cube geometry\n";
  return status||r[0]||!ok||logs.find("call sceGxmSetUniformDataF")==std::string::npos||logs.find("call sceGxmSetVertexDefaultUniformBuffer")==std::string::npos;
 }
 if(mode==5){
  const auto& g=bridge.kernel.gxm.draw;
  bool ok=g.queued&&g.depthEnabled&&g.depthWrite&&g.depthCompare==1&&g.indices.size()==36&&g.vertices.size()==144&&g.texRgba.size()==16;
  if(ok)std::cout<<"SDK static cube geometry and depth state verified\n";
  return status||r[0]||!ok||logs.find("call sceGxmDepthStencilSurfaceInit")==std::string::npos;
 }
 if(mode==4){
  const auto& g=bridge.kernel.gxm.draw;
  const std::vector<uint8_t> rgba={255,0,0,255,0,255,0,255,0,0,255,255,255,255,255,255};
  bool ok=g.queued&&g.stride==24&&g.vertices.size()==24&&g.indices==std::vector<uint16_t>{0,1,2,0,2,3}&&g.texWidth==2&&g.texHeight==2&&g.texRgba==rgba;
  if(ok)std::cout<<"SDK GXM textured quad captured, guest RGBA texels verified\n";
  return status||r[0]||!ok||logs.find("call sceGxmSetFragmentTexture")==std::string::npos||logs.find("call _sceDisplaySetFrameBuf")!=std::string::npos;
 }
 const auto& frame=bridge.kernel.frame;
 bool pixels=frame.width==480&&frame.height==272&&frame.rgba.size()==480*272*4&&frame.rgba[0]==0xf0&&frame.rgba[1]==0x20&&frame.rgba[2]==0xa0&&frame.rgba[frame.rgba.size()-4]==0x60&&frame.rgba[frame.rgba.size()-3]==0xd0;
 if(pixels)std::cout<<"SDK guest framebuffer verified: 480x272, two colors\n";
 const auto& g=bridge.kernel.gxm.draw;
 bool geometry=g.queued&&g.indices==std::vector<uint16_t>{0,1,2}&&g.vertices.size()==12&&g.vertices[0]==-0.75f&&g.vs.size()>5&&g.fs.size()>5;
 if(geometry)std::cout<<"SDK GXM indexed draw captured with translated GXP shaders\n";
 bool selected=(mode==1?!geometry:geometry)&&(mode==2?!pixels:pixels);
 if(mode==2&&logs.find("call _sceDisplaySetFrameBuf")!=std::string::npos)return 2;
 if(mode==1&&logs.find("call sceGxmDraw")!=std::string::npos)return 2;
 return !selected||status||r[0]||logs.find("guest worker completed status=2")==std::string::npos||logs.find("call _sceKernelCreateSema")==std::string::npos||logs.find("call _sceKernelWaitSema")==std::string::npos||logs.find("call sceKernelDeleteSema")==std::string::npos||logs.find("call sceKernelGetSystemTimeWide")==std::string::npos;
}
