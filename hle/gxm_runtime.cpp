#include "gxm_runtime.hpp"
#include "../gxm_vk/usse.hpp"
#include "../gxm_vk/shader_cache.hpp"
#include "../gxm_vk/texture.hpp"
#include <bit>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace pitaya::hle {
uint32_t Gxm::word(uint32_t p){auto b=mem.view(p,4);uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(b[i])<<(i*8);return v;}
void Gxm::put(uint32_t p,uint32_t v){auto b=mem.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(v>>(i*8));}
uint32_t Gxm::handle(){if(next>=0x20000)throw std::runtime_error("GXM handle limit");return next++;}
int32_t Gxm::invoke(uint32_t n,std::span<const uint32_t> a){
 std::unique_lock lock(mutex);
 if(patcherBusy)return int32_t(0x805b0009u);
 constexpr int32_t invalid=int32_t(0x805b0000u);
 auto require=[&](bool yes,const char* reason){if(!yes)throw std::runtime_error(reason);};
 constexpr int32_t invalidValue=int32_t(0x805b0003u),invalidPointer=int32_t(0x805b0004u),invalidAlignment=int32_t(0x805b0005u),unsupportedValue=int32_t(0x805b0009u);
 if(n==0xB0F1E4EC){
   if(initialized)return int32_t(0x805b0001u);
   if(a.empty()||!a[0]||(a[0]&3))return invalidPointer;
   try{
     mem.view(a[0],20);
     InitConfig candidate{word(a[0]),word(a[0]+4),word(a[0]+8),word(a[0]+12),word(a[0]+16)};
     if(candidate.flags!=0&&candidate.flags!=0x10000&&candidate.flags!=0x20000)return invalidValue;
     if(candidate.parameterBytes<0x40000||candidate.parameterBytes>64u*1024*1024||(candidate.parameterBytes&0x3ffff))return invalidValue;
     if(!candidate.pending||candidate.pending>16||uint64_t(candidate.pending)*candidate.dataSize>512||bool(candidate.callback)!=bool(candidate.dataSize))return invalidValue;
     if(candidate.callback){
       uint32_t entry=candidate.callback&~1u;
       if(!(candidate.callback&1u)&&(entry&3u))return invalidAlignment;
       mem.view(entry,(candidate.callback&1u)?2:4);
     }
     // Keep the actual swap configuration. The backend captures translated
     // commands instead of exposing a hardware parameter buffer to the guest.
     init=candidate;initialized=true;return 0;
   }catch(const std::out_of_range&){return invalidPointer;}
 }
 // Public metadata queries work before context creation. Return guest
 // addresses only after validating the original GXP table.
 if(n==0xED8B6C69||n==0x8FA3F9C3){
   if(a.empty()||!a[0])return n==0xED8B6C69?invalidPointer:0;
   try{
     mem.view(a[0],152);auto length=word(a[0]+8);
     if(length<152||length>16u*1024*1024||uint64_t(a[0])+length>UINT32_MAX)return n==0xED8B6C69?int32_t(0x805b0008u):0;
     auto program=gxm::parse_gxp(mem.view(a[0],length));
     auto count=word(a[0]+100);
     if(count>65536)return n==0xED8B6C69?invalidValue:0;
     return n==0xED8B6C69?0:int32_t(count*4);
   }catch(const std::exception&){return n==0xED8B6C69?int32_t(0x805b0008u):0;}
 }
 if(n==0xD5D5FCCD||n==0x06FF9151){
   require(a[0]&&uint64_t(a[0])+152<=UINT32_MAX,"invalid GXP pointer");
   mem.view(a[0],152);auto size=word(a[0]+8);
   require(size>=152&&size<=16*1024*1024&&uint64_t(a[0])+size<=UINT32_MAX,"invalid GXP size");
   auto program=gxm::parse_gxp(mem.view(a[0],size));
   if(n==0xD5D5FCCD)return int32_t(program.parameters.size());
   if(a[1]>=program.parameters.size())return 0;
   auto addr=uint32_t(uint64_t(a[0])+40+word(a[0]+40)+uint64_t(a[1])*16);
   require(uniformParameters.size()<65536||uniformParameters.contains(addr),"GXP parameter cache limit");
   uniformParameters[addr]=program.parameters[a[1]];
   return int32_t(addr);
 }
 if(n==0x1997DC17||n==0x6AF88A5D||n==0x5C79D59A||n==0x7B9023C3){
   auto it=uniformParameters.find(a[0]);require(it!=uniformParameters.end(),"unknown GXP parameter");
   const auto& p=it->second;mem.view(a[0],16);
   if(n==0x1997DC17)return p.category;
   if(n==0x5C79D59A)return int32_t(p.resource);
   if(n==0x7B9023C3)return p.type;
   auto name=int64_t(a[0])+int32_t(word(a[0]));require(name>0&&uint64_t(name)+p.name.size()+1<=UINT32_MAX,"invalid GXP name pointer");
   auto bytes=mem.view(uint32_t(name),p.name.size()+1);
   require(bytes.back()==0&&std::equal(p.name.begin(),p.name.end(),bytes.begin(),[](char x,uint8_t y){return uint8_t(x)==y;}),"GXP name changed");
   return int32_t(name);
 }
 require(initialized,"GXM not initialized");
 switch(n){
 case 0xC61E34FC:case 0xFA437510:case 0x008402C6:{
   if(a.size()<3||!a[0]||!a[1])return invalidPointer;
   if((a[0]|a[1])&4095u)return invalidAlignment;
   unsigned stage=n==0xC61E34FC?0:n==0xFA437510?1:2;
   if(!stage&&(!a[2]||(a[2]&~3u)))return invalidValue;
   if(stage&&(!a[2]||(a[2]&3)))return invalidPointer;
   if(!mem.allocation_contains(a[0],a[1]))return invalidPointer;
   auto& table=mappings[stage];auto next=table.lower_bound(a[0]);
   if(table.size()>=1024||(next!=table.end()&&uint64_t(a[0])+a[1]>next->first)||
      (next!=table.begin()&&uint64_t(std::prev(next)->first)+std::prev(next)->second.size>a[0]))return invalidValue;
   uint32_t offset=0;
   try{
     if(stage){
       mem.view(a[2],4);
       offset=nextUsseOffset[stage];
       if(uint64_t(offset)+a[1]>0x10000000u)return int32_t(0x805b0002u);
     }
     table.emplace(a[0],Mapping{a[1],stage?1u:a[2],offset});
     if(stage){put(a[2],offset);nextUsseOffset[stage]+=a[1];}
     return 0;
   }catch(const std::out_of_range&){return invalidPointer;}
 }
 case 0x828C68E8:case 0x099134F5:case 0x80CCEDBB:{
   unsigned stage=n==0x828C68E8?0:n==0x099134F5?1:2;
   if(a.empty()||!a[0])return invalidPointer;
   return mappings[stage].erase(a[0])?0:invalidPointer;
 }
 case 0xB627DE66:
   if(context||target||patcher||!syncs.empty()||scene||ended)return unsupportedValue;
   for(auto& table:mappings)if(!table.empty())return unsupportedValue;
   init={};colorSurfaces.clear();depthSurfaces.clear();surface=0;initialized=false;nextUsseOffset={0,4096,4096};return 0;
 case 0xE84CE5B4: {
   require(!context,"one context supported");mem.view(a[0],44);mem.view(a[1],4);
   for(unsigned i=0;i<5;++i){auto p=word(a[0]+i*8),size=word(a[0]+i*8+4);require(p&&size>=2048&&size<=16*1024*1024,"invalid context buffer");mem.view(p,size);}
   uniformRings={Ring{word(a[0]+16),word(a[0]+20),0},Ring{word(a[0]+24),word(a[0]+28),0}};
   context=handle();put(a[1],context);return 0;
 }
 case 0x207AF96B:{
   require(!target,"one render target supported");mem.view(a[0],20);mem.view(a[1],4);
   auto wh=word(a[0]+4),mode=word(a[0]+8);
   require(word(a[0])==0&&mode==1&&word(a[0]+12)==0&&word(a[0]+16)==0xffffffffu,"unsupported render target parameters");
   width=wh&65535;height=wh>>16;require(width&&height&&width<=960&&height<=544,"render target dimensions");target=handle();put(a[1],target);return 0;
 }
 case 0x0B94C50A:
   if(a.empty()||!target||a[0]!=target)return invalidPointer;
   if(scene||ended)return int32_t(0x805b0007u);
   target=width=height=surface=0;return 0;
 case 0x3D25FCE9:
   if(a.size()<2||!colorSurfaces.contains(a[0])||!syncs.contains(a[1]))return invalidPointer;
   ++heartbeatCount;return 0; // record heartbeat, not a draw or swap
 case 0xE1CA72AE:
   if(a.size()<2||!context||a[0]!=context)return invalidPointer;
   if(a[1]>2)return invalidValue;
   cullMode=a[1];return 0;
 case 0x8FA6FE44:
   if(a.size()<2||!context||a[0]!=context)return invalidPointer;
   if(a[1]>255)return invalidValue;
   stencilRef=a[1];return 0;
 case 0xB8645A9A:
   if(a.size()<7||!context||a[0]!=context)return invalidPointer;
   if((a[1]&~0x0e000000u)||a[2]>7||a[3]>7||a[4]>7||a[5]>255||a[6]>255)return invalidValue;
   std::copy_n(a.begin()+1,6,stencil.begin());return 0;
 case 0x97118913:case 0x7B1FABB6:{
   if(a.size()<2||!context||a[0]!=context||!a[1])return invalidPointer;
   if(!scene)return int32_t(0x805b0006u);
   unsigned stage=n==0x97118913?0:1;auto shader=stage?fs:vs;
   auto it=uniformSizes.find(shader);if(!shader||it==uniformSizes.end())return int32_t(0x805b0008u);
   auto& ring=uniformRings[stage];uint32_t size=it->second;
   mem.view(a[1],4);
   if(size>ring.size-ring.used)return int32_t(0x805b000bu);
   uint32_t ptr=size?ring.address+ring.used:0;
   if(size)mem.view(ptr,size);
   ring.used+=size;put(a[1],ptr);
   if(stage)fragmentUniform=ptr;else defaultUniform=ptr;
   return 0;
 }
 case 0x05032658:{
   if(patcher)return unsupportedValue;
   if(a.size()<2||!a[0]||!a[1]||((a[0]|a[1])&3))return invalidPointer;
   mem.view(a[0],68);mem.view(a[1],4);
   uint32_t user=word(a[0]),alloc=word(a[0]+4),release=word(a[0]+8);
   if(bool(alloc)!=bool(release))return invalidValue;
   if(alloc&&!guestCallback)return unsupportedValue;
   for(unsigned i:{12u,16u,28u,32u,48u,52u})if(word(a[0]+i))return unsupportedValue;
   std::array<uint32_t,6> buffers{};unsigned index=0;
   for(unsigned i:{20u,36u,56u}){
     auto p=word(a[0]+i),size=word(a[0]+i+4);
     if(!p||size<2048||size>16*1024*1024)return invalidValue;
     mem.view(p,size);buffers[index++]=p;buffers[index++]=size;
     if(!mappings[0].empty()&&!mem.allocation_contains(p,size))return invalidPointer;
     if(i!=20&&!mappings[i==36?1:2].empty()){
       auto& table=mappings[i==36?1:2];auto it=table.find(p);
       if(it==table.end()||size>it->second.size||word(a[0]+i+8)!=it->second.offset)return invalidValue;
     }
   }
   uint32_t id=0;
   if(alloc){
     // Patcher's opaque guest object uses the actual host allocator. Do
     // not hold the graphics lock while running guest code.
     patcherBusy=true;lock.unlock();
     std::optional<uint32_t> allocated;
     try{allocated=guestCallback(alloc,{user,64,0,0});}catch(...){}
     lock.lock();patcherBusy=false;
     if(!allocated)return unsupportedValue;
     if(!*allocated)return int32_t(0x805b0002u);
     id=*allocated;
     if(id&3)return invalidAlignment;
     mem.view(id,64);
   }else id=handle();
   patcher=id;patcherUser=user;patcherHostFree=release;patcherBuffers=buffers;
   put(a[1],patcher);return 0;
 }
 case 0xEAA5B100:{
   if(a.empty()||!patcher||a[0]!=patcher)return invalidPointer;
   if(!programs.empty()||!vertices.empty()||!fragments.empty())return int32_t(0x805b000cu);
   if(patcherHostFree){
     patcherBusy=true;auto freeFn=patcherHostFree,user=patcherUser,id=patcher;lock.unlock();
     std::optional<uint32_t> result;try{result=guestCallback(freeFn,{user,id,0,0});}catch(...){}
     lock.lock();patcherBusy=false;if(!result)return unsupportedValue;
   }
   patcher=patcherUser=patcherHostFree=0;patcherBuffers={};return 0;
 }
 case 0x96A7E6DD:
   if(a.empty()||!patcher||a[0]!=patcher)return 0;
   return int32_t(patcherUser);
 case 0x2B528462:{
   require(patcher&&a[0]==patcher&&programs.size()<1024,"invalid patcher/program limit");mem.view(a[2],4);
   mem.view(a[1],156);auto size=word(a[1]+8);require(size>=156&&size<=1024*1024,"GXP size");
   auto p=gxm::parse_gxp(mem.view(a[1],size));auto id=handle();programAddresses[a[1]]=id;auto count=word(a[1]+100);require(count<=65536,"GXP uniform count");uniformSizes[id]=count*4;programs.emplace(id,std::move(p));put(a[2],id);return 0;
 }
 case 0xB7BBA6D5:{
   require(patcher&&a[0]==patcher&&(a[3]==1||a[3]==2)&&a[5]==1,"unsupported vertex program layout");
   auto it=programs.find(a[1]);require(it!=programs.end()&&!(it->second.flags&1),"invalid vertex program");
   bool color=gxm::color_matrix_vertex(it->second),matrix=color||gxm::matrix_vertex(it->second),position3=gxm::position3_vertex(it->second),offset=gxm::offset_vertex(it->second),uv=!color&&(matrix||gxm::texture_vertex(it->second));uint32_t stride=color?28:position3?20:uv?24:16;
   // Unknown shader interface must not be misreported as malformed attributes.
   if(!matrix&&!uv&&!offset&&a[3]!=1){(void)gxm::translate_spirv(it->second);return unsupportedValue;}
   require(a[3]==((uv||color||offset)?2u:1u),"vertex attribute count mismatch");
   mem.view(a[2],size_t(a[3])*8);mem.view(a[4],4);mem.view(a[6],4);
   if(matrix&&!color&&word(a[4])==20)stride=20;
   if(offset){
     // Accept only two explicitly declared float streams packed in stream 0.
     // PA0 uses XY; a four-component declaration is legal but Z/W are unused.
     auto pos=word(a[2]+4);require(word(a[2])==0&&(pos==0x209u||pos==0x409u),"unsupported offset position attribute");
     uint32_t posBytes=pos==0x209u?8:16;stride=posBytes+16;
     require(word(a[2]+8)==(posBytes<<16)&&word(a[2]+12)==0x00040409u&&word(a[4])==stride,"unsupported offset attribute stream");
   }else require(word(a[2])==0&&word(a[2]+4)==((matrix||position3)?0x309u:0x409u)&&word(a[4])==stride,"unsupported stream0 position");
   if(color)require(word(a[2]+8)==0x000c0000u&&word(a[2]+12)==0x00040409u,"unsupported float4 COLOR layout");
   if(uv)require(word(a[2]+8)==(stride==20?0x000c0000u:0x00100000u)&&word(a[2]+12)==0x00040209,"unsupported TEXCOORD layout");
   bool hit=false;auto code=gxm::cached_spirv(it->second,shaderCache,hit);if(hit)++shaderHits;else ++shaderMisses;auto id=handle();vertices.emplace(id,std::move(code));uniformSizes[id]=uniformSizes.at(a[1]);strides.emplace(id,stride);if(matrix)matrixPrograms.insert(id);if(color)colorVertices.insert(id);if(offset)offsetVertices.insert(id);put(a[6],id);return 0;
 }
 case 0x4ED2E49D:{
   require(patcher&&a[0]==patcher&&a[2]==1&&a[3]==0,"unsupported fragment program configuration");
   auto it=programs.find(a[1]);require(it!=programs.end()&&(it->second.flags&1),"invalid fragment program");mem.view(a[6],4);
   if(fragments.size()>=4096)return int32_t(0x805b0002u);
   if(a[5]){auto vertex=programAddresses.find(a[5]);if(vertex==programAddresses.end()||(programs.at(vertex->second).flags&1))return invalidValue;}
   gxm::Blend blend{};
   if(a[4]){auto decoded=gxm::decode_blend(word(a[4]));if(!decoded)return unsupportedValue;blend=*decoded;}
   std::optional<gxm::SecondaryUniformPlan> secondary;
    if(!it->second.secondary.empty())secondary=gxm::prepare_secondary_uniforms(it->second);
    bool hit=false;auto code=gxm::cached_spirv(it->second,shaderCache,hit);if(hit)++shaderHits;else ++shaderMisses;auto id=handle();if(secondary)fragmentSecondary.emplace(id,std::move(*secondary));fragments.emplace(id,std::move(code));fragmentBlends.emplace(id,blend);uniformSizes[id]=uniformSizes.at(a[1]);if(gxm::texture_fragment(it->second))texturedFragments.insert(id);if(gxm::dual_texture_fragment(it->second))dualTextureFragments.insert(id);if(gxm::color_fragment(it->second))colorFragments.insert(id);put(a[6],id);return 0;
 }
 case 0x277794C4:{
   auto it=programAddresses.find(a[0]);require(it!=programAddresses.end(),"unregistered GXP parameter lookup");
   std::string name;for(unsigned i=0;i<128;++i){auto c=mem.view(a[1]+i,1)[0];if(!c)break;name+=char(c);}
   const auto& p=programs.at(it->second);auto table=uint64_t(a[0])+40+word(a[0]+40);
   for(size_t i=0;i<p.parameters.size();++i)if(p.parameters[i].name==name){
     require(table+i*16<=UINT32_MAX,"parameter pointer overflow");auto addr=uint32_t(table+i*16);mem.view(addr,16);uniformParameters[addr]=p.parameters[i];return int32_t(addr);
   }return 0;
 }
 case 0x65DD0C84:{
   auto it=uniformParameters.find(a[1]);require(it!=uniformParameters.end(),"invalid uniform parameter");
   const auto& p=it->second;uint64_t count=uint64_t(p.components)*p.arraySize;
   require(p.category==1&&p.type==0&&p.container==14&&p.components>=1&&p.components<=4&&count<=65536&&a[2]<=count&&a[3]<=count-a[2],"invalid default float uniform range");
   uint64_t start=uint64_t(a[0])+4ull*(uint64_t(p.resource)+a[2]);
   require(a[0]&&start+4ull*a[3]<=UINT32_MAX,"uniform range");
   if(!a[3])return 0;
   if(a[0]==fragmentUniform&&fs)require(4ull*(uint64_t(p.resource)+a[2]+a[3])<=uniformSizes.at(fs),"fragment uniform reservation");
   auto src=mem.view(a[4],4*a[3]),dst=mem.view(uint32_t(start),4*a[3]);
   std::memmove(dst.data(),src.data(),src.size());return 0;
 }
 case 0xC697CAE5:require(context&&a[0]==context,"invalid default uniform context");mem.view(a[1],64);defaultUniform=a[1];return 0;
 case 0xED0F6E25:{
   if(a.size()<9||!a[0]||!a[8])return invalidPointer;
   // Linear RGBA8888, 32-bit output, without MSAA scaling. Preserve
   // independent surface descriptors and row pitch (including padded rows).
   if(a[1]||a[2]||a[3]||a[4])return unsupportedValue;
   uint32_t w=a[5],h=a[6],pitch=a[7];
   if(!w||!h||w>960||h>544||pitch<w||pitch>4096)return invalidValue;
   if((a[0]&3)||(a[8]&3)||(pitch&7))return invalidAlignment;
   if(colorSurfaces.size()>=64&&!colorSurfaces.contains(a[0]))return int32_t(0x805b0002u);
   if((scene||ended)&&surface==a[0])return int32_t(0x805b0007u);
   try{
     size_t size=size_t(pitch)*h*4;
     mem.view(a[8],size);
     if(!mappings[0].empty()){
       auto it=mappings[0].upper_bound(a[8]);
       if(it==mappings[0].begin())return invalidPointer;--it;
       if(!(it->second.attributes&2)||uint64_t(a[8])+size>uint64_t(it->first)+it->second.size||
          !mem.allocation_contains(a[8],size))return invalidPointer;
     }
     auto b=mem.view(a[0],48);
     // Opaque hardware PBE words are not interpreted in the host backend.
     // Track the real address, dimensions and pitch in the surface registry.
     colorSurfaces[a[0]]={a[8],w,h,pitch};
     std::fill(b.begin(),b.end(),0);
     return 0;
   }catch(const std::out_of_range&){return invalidPointer;}
 }
 // Public ABI and enums: VitaSDK include/psp2/gxm.h, db/360/SceGxm.yml.
 case 0xCA9D41D1:{
   if(a.size()<6||!a[0]||!a[4])return invalidPointer;
   // Describe packed S8D24 and float depth storage without claiming that
   // the renderer can yet consume packed stencil or write tiled GPU memory.
   if((a[1]!=0x00044000u&&a[1]!=0x01266000u)||(a[2]!=0&&a[2]!=0x11000u)||a[5])return unsupportedValue;
   if(!a[3]||a[3]>4096||(a[2]&&(a[3]&31)))return invalidValue;
   if((a[0]|a[4])&3u)return invalidAlignment;
   if(depthSurfaces.size()>=64&&!depthSurfaces.contains(a[0]))return int32_t(0x805b0002u);
   try{
     auto b=mem.view(a[0],20);size_t bytes=size_t(a[3])*4;
     if(target){auto rows=a[2]?(height+31u)&~31u:height;bytes*=rows;}
     mem.view(a[4],bytes);
     if(!mappings[0].empty()){
       auto it=mappings[0].upper_bound(a[4]);if(it==mappings[0].begin())return invalidPointer;--it;
       if(!(it->second.attributes&2)||uint64_t(a[4])+bytes>uint64_t(it->first)+it->second.size||!mem.allocation_contains(a[4],bytes))return invalidPointer;
     }
     depthSurfaces[a[0]]={a[4],a[3],a[1],a[2],1.f};
     std::fill(b.begin(),b.end(),0);put(a[0]+4,a[4]);put(a[0]+12,0x3f800000u);return 0;
   }catch(const std::out_of_range&){return invalidPointer;}
 }
 case 0x32F280F0:{
   auto it=depthSurfaces.find(a[0]);float clear=std::bit_cast<float>(a[1]);
   require(it!=depthSurfaces.end()&&std::isfinite(clear)&&clear>=0&&clear<=1,"invalid depth clear");
   it->second.clear=clear;put(a[0]+12,a[1]);return 0;
 }
 case 0x14BD831F:require(context&&a[0]==context&&!(a[1]&~0x01c00000u),"invalid front depth function");depthCompare=a[1]>>22;return 0;
 case 0xF32CBF34:require(context&&a[0]==context&&(a[1]==0||a[1]==0x00100000u),"invalid depth write enable");depthWrite=a[1]==0;return 0;
 case 0x6A6013E1:{require(syncs.size()<16,"sync limit");mem.view(a[0],4);auto id=handle();syncs.insert(id);put(a[0],id);return 0;}
 case 0x31FF8ABD:require(context&&a[0]==context&&vertices.contains(a[1]),"invalid vertex binding");vs=a[1];return 0;
 case 0xAD2F48D9:require(context&&a[0]==context&&fragments.contains(a[1]),"invalid fragment binding");fs=a[1];return 0;
 case 0x29C34DF5:{
   require(context&&a[0]==context&&a[1]<=1,"only fragment texture units 0 and 1 supported");mem.view(a[2],16);
   std::array<uint32_t,4> words{};for(unsigned i=0;i<4;++i)words[i]=word(a[2]+4*i);
   auto d=gxm::texture_desc(words);require(d.format==0x0c000000||d.format==0x0c001000||d.format==0x80000000u||d.format==0x81000000u||d.format==0x80004000u||d.format==0x81004000u,"sampled upload format unsupported");
   require(((words[0]>>10)&3)<=1&&((words[0]>>12)&3)<=1&&((words[0]>>3)&7)<=2&&((words[0]>>6)&7)<=2&&(words[3]>>31),"unsupported sampler state");
   mem.view(words[2]&~3u,gxm::texture_bytes(d));if(a[1]){texture1=words;texture1Bound=true;}else{texture=words;textureBound=true;}return 0;
 }
 case 0x895DF2E9:require(context&&a[0]==context&&a[1]==0,"invalid vertex stream");mem.view(a[2],16);stream=a[2];return 0;
 case 0x8734FF4E:case 0xDBA33160:
   require(context&&a[0]==context&&!scene&&!ended&&a[1]==0&&target&&a[2]==target&&a[3]==0&&a[4]==0&&syncs.contains(a[5]),"unsupported scene");
   {auto it=colorSurfaces.find(a[6]);require(it!=colorSurfaces.end()&&it->second.width==width&&it->second.height==height,"invalid scene color surface");
    auto& color=it->second;size_t length=size_t(color.stride)*color.height*4;mem.view(color.address,length);
    if(!mappings[0].empty()){auto region=mappings[0].upper_bound(color.address);require(region!=mappings[0].begin(),"unmapped scene color surface");--region;
      require((region->second.attributes&2)&&uint64_t(color.address)+length<=uint64_t(region->first)+region->second.size&&mem.allocation_contains(color.address,length),"invalid color surface mapping");}}
   surface=a[6];
   if(a[7]){auto it=depthSurfaces.find(a[7]);require(it!=depthSurfaces.end()&&it->second.stride>=width,"invalid depth surface");
     auto& d=it->second;auto rows=d.layout?(height+31u)&~31u:height;size_t bytes=size_t(d.stride)*rows*4;mem.view(d.address,bytes);
     if(!mappings[0].empty()){auto region=mappings[0].upper_bound(d.address);require(region!=mappings[0].begin(),"unmapped depth surface");--region;
       require((region->second.attributes&2)&&uint64_t(d.address)+bytes<=uint64_t(region->first)+region->second.size&&mem.allocation_contains(d.address,bytes),"invalid depth mapping");}
     if(d.format!=0x00044000u||d.layout)return unsupportedValue; // packed/tiled rendering not implemented
   }
   sceneDepth=a[7];scene=true;sceneSync=a[5];for(auto& ring:uniformRings)ring.used=0;fragmentUniform=0;draw={};return 0;
 case 0xBC059AFC:{
   if(cullMode||stencil[0]!=0x0e000000u||stencil[1]||stencil[2]||stencil[3])return unsupportedValue; // renderer must consume state before drawing
   require(scene&&a[0]==context&&a[1]==0&&a[2]==0&&a[4]>=3&&a[4]<=65535&&a[4]%3==0&&vs&&fs&&stream&&draw.indices.empty(),"unsupported indexed draw");
   auto b=mem.view(a[3],size_t(a[4])*2);std::vector<uint16_t> idx;idx.reserve(a[4]);uint16_t max=0;
   for(unsigned i=0;i<a[4];++i){uint16_t k=uint16_t(b[2*i])|uint16_t(b[2*i+1])<<8;require(k<64000,"vertex index range");idx.push_back(k);max=std::max(max,k);}
   auto stride=strides.at(vs);bool sampled=texturedFragments.contains(fs);
   require(!sampled||((stride==24||stride==20)&&textureBound&&!offsetVertices.contains(vs)),"shader interface or texture mismatch");
   require(!dualTextureFragments.contains(fs)||(sampled&&texture1Bound),"missing second fragment texture");
   require(!colorFragments.contains(fs)||colorVertices.contains(vs),"missing vertex color varying");
   auto data=mem.view(stream,size_t(max+1)*stride);std::vector<float> v;v.reserve(size_t(max+1)*stride/4);
   for(size_t i=0;i<data.size();i+=4){uint32_t x=0;for(unsigned j=0;j<4;++j)x|=uint32_t(data[i+j])<<(j*8);float f=std::bit_cast<float>(x);require(std::isfinite(f),"nonfinite vertex");v.push_back(f);}
   draw={vertices.at(vs),fragments.at(fs),std::move(v),std::move(idx),width,height,false};draw.stride=stride;draw.blend=fragmentBlends.at(fs);
   if(offsetVertices.contains(vs)){
    require(defaultUniform,"missing offset vertex uniform");mem.view(defaultUniform,16);draw.offsetVertex=true;
    for(unsigned i=0;i<4;++i){auto f=std::bit_cast<float>(word(defaultUniform+i*4));require(std::isfinite(f),"nonfinite vertex offset uniform");draw.vertexOffsetUniform[i]=f;}
   }
   if(matrixPrograms.contains(vs)){
    require(defaultUniform,"missing matrix uniform");mem.view(defaultUniform,64);draw.matrixEnabled=true;
    for(unsigned i=0;i<16;++i){auto f=std::bit_cast<float>(word(defaultUniform+i*4));require(std::isfinite(f),"nonfinite matrix");draw.matrix[i]=f;}
   }
   if(auto bytes=uniformSizes.at(fs);bytes){
     require((bytes==16||bytes==32||bytes==48)&&fragmentUniform,"missing or unsupported fragment uniform");mem.view(fragmentUniform,bytes);
     draw.fragmentUniformBytes=bytes;
     for(unsigned i=0;i<bytes/4;++i)draw.fragmentUniform[i]=std::bit_cast<float>(word(fragmentUniform+4*i));
      if(auto it=fragmentSecondary.find(fs);it!=fragmentSecondary.end()){
        auto input=std::span<const float>(draw.fragmentUniform).first(bytes/4);
        if(dualTextureFragments.contains(fs)){
          auto regs=gxm::secondary_push_registers(it->second);
          auto packed=gxm::secondary_push_values(it->second,input);
          draw.fragmentUniform=packed;draw.fragmentUniformBytes=uint32_t((regs.size()+3)/4*16);
        }else{
          auto sa=gxm::run_secondary_uniforms(it->second,input);
          for(unsigned i=0;i<bytes/4;++i)draw.fragmentUniform[i]=sa[i];
        }
      }
   }
   if(sceneDepth){draw.depthEnabled=true;draw.depthCompare=depthCompare;draw.depthWrite=depthWrite;draw.clearDepth=depthSurfaces.at(sceneDepth).clear;}
   if(sampled){
    auto d=gxm::texture_desc(texture);auto rgba=gxm::decode_texture(d,mem.view(texture[2]&~3u,gxm::texture_bytes(d)));
    draw.texWidth=d.width;draw.texHeight=d.height;draw.minFilter=(texture[0]>>10)&3;draw.magFilter=(texture[0]>>12)&3;draw.uAddr=(texture[0]>>6)&7;draw.vAddr=(texture[0]>>3)&7;
    draw.texRgba.reserve(rgba.size());for(float f:rgba)draw.texRgba.push_back(uint8_t(std::lround(std::clamp(f,0.f,1.f)*255.f)));
   }
   if(dualTextureFragments.contains(fs)){
     auto d=gxm::texture_desc(texture1);auto rgba=gxm::decode_texture(d,mem.view(texture1[2]&~3u,gxm::texture_bytes(d)));
     auto& t=draw.texture1;t.width=d.width;t.height=d.height;t.minFilter=(texture1[0]>>10)&3;t.magFilter=(texture1[0]>>12)&3;t.uAddr=(texture1[0]>>6)&7;t.vAddr=(texture1[0]>>3)&7;
     t.rgba.reserve(rgba.size());for(float f:rgba)t.rgba.push_back(uint8_t(std::lround(std::clamp(f,0.f,1.f)*255.f)));
   }return 0;
 }
 case 0xFE300E2F:require(scene&&a[0]==context&&!a[1]&&!a[2]&&!draw.indices.empty(),"invalid EndScene");scene=false;ended=true;return 0;
 case 0xEC5C26B5:if(init.callback)return unsupportedValue; // callback delivery not yet implemented
   require(ended&&!draw.queued&&syncs.contains(a[0])&&a[1]==sceneSync&&!a[2],"unsupported display queue entry");draw.queued=true;if(draw.matrixEnabled){require(capturedFrames.size()<32,"matrix capture limit");capturedFrames.push_back(draw);ended=false;}return 0;
 default:return invalid;
 }
}
}
