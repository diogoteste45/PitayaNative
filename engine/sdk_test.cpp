#include "bridge.hpp"
#include <vector>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <set>
using namespace pitaya::engine;
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size(),pitaya_guest_heap();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
// Independent software pixel oracle for the original affine, nearest-sampled
// cube fixture. Not a production renderer or a substitute for Android GPU readback.
static std::vector<uint32_t> cube_reference(const pitaya::gxm::Draw& d){
 constexpr int N=96;
 struct V {float x,y,z,u,v;};
 if(!d.matrixEnabled||!d.depthEnabled||!d.depthWrite||d.depthCompare!=1||
    d.stride!=24||d.texWidth!=2||d.texHeight!=2||d.texRgba.size()!=16||
    d.vertices.size()%6||d.indices.size()%3)return {};
 std::vector<V> vertices;
 for(size_t i=0;i<d.vertices.size();i+=6){
  const float p[]={d.vertices[i],d.vertices[i+1],d.vertices[i+2],1.f};
  float q[4]{};
  for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col)q[row]+=d.matrix[row*4+col]*p[col];
  // The test fixture is affine and fully inside the clip volume.
  if(std::abs(q[3]-1.f)>0.0001f||std::abs(q[0])>1||std::abs(q[1])>1||q[2]<0||q[2]>1)return {};
  vertices.push_back({(q[0]+1)*N/2,(q[1]+1)*N/2,q[2],d.vertices[i+4],d.vertices[i+5]});
 }
 std::vector<uint32_t> pixels(N*N,0);
 std::vector<float> depth(N*N,d.clearDepth);
 auto edge=[](const V& a,const V& b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);};
 for(size_t i=0;i<d.indices.size();i+=3){
  if(d.indices[i]>=vertices.size()||d.indices[i+1]>=vertices.size()||d.indices[i+2]>=vertices.size())return {};
  auto a=vertices[d.indices[i]],b=vertices[d.indices[i+1]],c=vertices[d.indices[i+2]];
  float area=edge(a,b,c.x,c.y);if(std::abs(area)<1e-5f)continue;
  for(int y=0;y<N;++y)for(int x=0;x<N;++x){
   float wa=edge(b,c,x+.5f,y+.5f)/area,wb=edge(c,a,x+.5f,y+.5f)/area,wc=1-wa-wb;
   if(wa<0||wb<0||wc<0)continue;
   float z=wa*a.z+wb*b.z+wc*c.z;size_t k=y*N+x;if(z>=depth[k])continue;
   depth[k]=z;
   unsigned u=unsigned(std::clamp(int((wa*a.u+wb*b.u+wc*c.u)*2),0,1));
   unsigned v=unsigned(std::clamp(int((wa*a.v+wb*b.v+wc*c.v)*2),0,1));
   unsigned t=4*(v*2+u);uint32_t color=0;
   for(unsigned ch=0;ch<4;++ch)color|=uint32_t(d.texRgba[t+ch])<<(8*ch);
   pixels[k]=color;
  }
 }
 return pixels;
}
int main(int argc,char** argv){
 unsigned mode=argc>=2?unsigned(std::stoi(argv[1])):0;if(mode>9)return 1;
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
  if(ok){
    auto a=cube_reference(frames[0]),b=cube_reference(frames[1]);
    size_t changed=0,drawnA=0,drawnB=0;std::set<uint32_t> colors;
    ok=!a.empty()&&a.size()==b.size();
    for(size_t i=0;ok&&i<a.size();++i){changed+=a[i]!=b[i];drawnA+=a[i]!=0;drawnB+=b[i]!=0;if(a[i])colors.insert(a[i]);}
    ok=ok&&changed>a.size()/100&&drawnA>a.size()/10&&drawnB>b.size()/10&&colors.size()>=2;
    std::cout<<"SDK cube CPU reference changed pixels="<<changed<<" coverage="<<drawnA<<","<<drawnB<<" colors="<<colors.size()<<"\n";
  }
  if(ok)std::cout<<"SDK 12 guest matrix updates captured with unchanged cube geometry\n";
  return status||r[0]||!ok||logs.find("call sceGxmSetUniformDataF")==std::string::npos||logs.find("call sceGxmSetVertexDefaultUniformBuffer")==std::string::npos;
 }
 if(mode==8||mode==9){
  const auto& d=bridge.kernel.gxm.draw;unsigned w=mode==8?16:8,channel=mode==8?2:0;
  bool ok=d.queued&&d.depthEnabled&&d.indices.size()==36&&d.texWidth==w&&d.texHeight==8&&d.texRgba.size()==w*8*4;
  for(size_t i=0;ok&&i<d.texRgba.size();++i)if(d.texRgba[i]!=(i%4==channel||i%4==3?255:0))ok=false;
  if(ok)std::cout<<"SDK PVRTC"<<(mode==8?2:4)<<"bpp GXM upload RGBA pixels verified\n";
  return status||r[0]||!ok||logs.find("call sceGxmTextureInitSwizzled")==std::string::npos||logs.find("call sceGxmSetFragmentTexture")==std::string::npos;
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
