#include "gxm_runtime.hpp"
#include "../gxm_vk/usse.hpp"
#include <bit>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace pitaya::hle {
uint32_t Gxm::word(uint32_t p){auto b=mem.view(p,4);uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(b[i])<<(i*8);return v;}
void Gxm::put(uint32_t p,uint32_t v){auto b=mem.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(v>>(i*8));}
uint32_t Gxm::handle(){if(next>=0x20000)throw std::runtime_error("GXM handle limit");return next++;}
int32_t Gxm::invoke(uint32_t n,std::span<const uint32_t> a){
 std::lock_guard lock(mutex);
 constexpr int32_t invalid=int32_t(0x805b0000u);
 auto require=[&](bool yes,const char* reason){if(!yes)throw std::runtime_error(reason);};
 if(n==0xB0F1E4EC){require(!initialized&&a.size()>=1,"GXM already initialized");mem.view(a[0],20);
   require(word(a[0])==0&&word(a[0]+4)==1&&word(a[0]+8)==0&&word(a[0]+12)==0&&word(a[0]+16)>=0x40000,"unsupported GXM queue/initialization parameters");initialized=true;return 0;}
 require(initialized,"GXM not initialized");
 switch(n){
 case 0xE84CE5B4: {
   require(!context,"one context supported");mem.view(a[0],44);mem.view(a[1],4);
   for(unsigned i=0;i<5;++i){auto p=word(a[0]+i*8),size=word(a[0]+i*8+4);require(p&&size>=2048&&size<=16*1024*1024,"invalid context buffer");mem.view(p,size);}
   context=handle();put(a[1],context);return 0;
 }
 case 0x207AF96B:{
   require(!target,"one render target supported");mem.view(a[0],20);mem.view(a[1],4);
   auto wh=word(a[0]+4),mode=word(a[0]+8);
   require(word(a[0])==0&&mode==1&&word(a[0]+12)==0&&word(a[0]+16)==0xffffffffu,"unsupported render target parameters");
   width=wh&65535;height=wh>>16;require(width&&height&&width<=960&&height<=544,"render target dimensions");target=handle();put(a[1],target);return 0;
 }
 case 0x05032658:{
   require(!patcher,"one patcher supported");mem.view(a[0],68);mem.view(a[1],4);
   for(unsigned i:{4u,8u,12u,16u,28u,32u,48u,52u})require(word(a[0]+i)==0,"patcher callbacks unsupported");
   for(unsigned i:{20u,36u,56u}){auto p=word(a[0]+i),size=word(a[0]+i+4);require(p&&size>=2048&&size<=16*1024*1024,"invalid patcher buffer");mem.view(p,size);}
   patcher=handle();put(a[1],patcher);return 0;
 }
 case 0x2B528462:{
   require(patcher&&a[0]==patcher&&programs.size()<64,"invalid patcher/program limit");mem.view(a[2],4);
   mem.view(a[1],156);auto size=word(a[1]+8);require(size>=156&&size<=1024*1024,"GXP size");
   auto p=gxm::parse_gxp(mem.view(a[1],size));auto id=handle();programs.emplace(id,std::move(p));put(a[2],id);return 0;
 }
 case 0xB7BBA6D5:{
   require(patcher&&a[0]==patcher&&a[3]==1&&a[5]==1,"unsupported vertex program layout");
   auto it=programs.find(a[1]);require(it!=programs.end()&&!(it->second.flags&1),"invalid vertex program");
   mem.view(a[2],8);mem.view(a[4],4);mem.view(a[6],4);
   require(word(a[2])==0&&word(a[2]+4)==0x409&&word(a[4])==16,"only stream0 float4 PA0 supported");
   auto code=gxm::translate_spirv(it->second);auto id=handle();vertices.emplace(id,std::move(code));put(a[6],id);return 0;
 }
 case 0x4ED2E49D:{
   require(patcher&&a[0]==patcher&&a[2]==1&&a[3]==0&&a[4]==0&&a[5]==0,"unsupported fragment program configuration");
   auto it=programs.find(a[1]);require(it!=programs.end()&&(it->second.flags&1),"invalid fragment program");mem.view(a[6],4);
   auto code=gxm::translate_spirv(it->second);auto id=handle();fragments.emplace(id,std::move(code));put(a[6],id);return 0;
 }
 case 0xED0F6E25:{
   require(target&&a[1]==0&&a[2]==0&&a[3]==0&&a[4]==0&&a[5]==width&&a[6]==height&&a[7]==width,"unsupported color surface");
   mem.view(a[8],size_t(width)*height*4);auto b=mem.view(a[0],48);std::fill(b.begin(),b.end(),0);surface=a[0];return 0;
 }
 case 0x6A6013E1:{require(syncs.size()<16,"sync limit");mem.view(a[0],4);auto id=handle();syncs.insert(id);put(a[0],id);return 0;}
 case 0x31FF8ABD:require(context&&a[0]==context&&vertices.contains(a[1]),"invalid vertex binding");vs=a[1];return 0;
 case 0xAD2F48D9:require(context&&a[0]==context&&fragments.contains(a[1]),"invalid fragment binding");fs=a[1];return 0;
 case 0x895DF2E9:require(context&&a[0]==context&&a[1]==0,"invalid vertex stream");mem.view(a[2],16);stream=a[2];return 0;
 case 0x8734FF4E:case 0xDBA33160:
   require(context&&a[0]==context&&!scene&&!ended&&a[1]==0&&target&&a[2]==target&&a[3]==0&&a[4]==0&&syncs.contains(a[5])&&surface&&a[6]==surface&&a[7]==0,"unsupported scene");
   scene=true;sceneSync=a[5];draw={};return 0;
 case 0xBC059AFC:{
   require(scene&&a[0]==context&&a[1]==0&&a[2]==0&&a[4]>=3&&a[4]<=65535&&a[4]%3==0&&vs&&fs&&stream&&draw.indices.empty(),"unsupported indexed draw");
   auto b=mem.view(a[3],size_t(a[4])*2);std::vector<uint16_t> idx;idx.reserve(a[4]);uint16_t max=0;
   for(unsigned i=0;i<a[4];++i){uint16_t k=uint16_t(b[2*i])|uint16_t(b[2*i+1])<<8;require(k<64000,"vertex index range");idx.push_back(k);max=std::max(max,k);}
   auto data=mem.view(stream,size_t(max+1)*16);std::vector<float> v;v.reserve(size_t(max+1)*4);
   for(size_t i=0;i<data.size();i+=4){uint32_t x=0;for(unsigned j=0;j<4;++j)x|=uint32_t(data[i+j])<<(j*8);float f=std::bit_cast<float>(x);require(std::isfinite(f),"nonfinite vertex");v.push_back(f);}
   draw={vertices.at(vs),fragments.at(fs),std::move(v),std::move(idx),width,height,false};return 0;
 }
 case 0xFE300E2F:require(scene&&a[0]==context&&!a[1]&&!a[2]&&!draw.indices.empty(),"invalid EndScene");scene=false;ended=true;return 0;
 case 0xEC5C26B5:require(ended&&!draw.queued&&syncs.contains(a[0])&&a[1]==sceneSync&&!a[2],"unsupported display queue entry");draw.queued=true;return 0;
 default:return invalid;
 }
}
}
