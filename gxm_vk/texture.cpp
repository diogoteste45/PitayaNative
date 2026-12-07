#include "texture.hpp"
#include <bit>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace pitaya::gxm {
namespace {
bool pvrtc(uint32_t f){return f==0x80000000u||f==0x81000000u||f==0x80004000u||f==0x81004000u;}
unsigned blockWidth(uint32_t f){return (f&0x01000000u)?4:8;}
unsigned bpp(uint32_t f){
 switch(f){case 0x00000000:case 0x00005000:return 1;case 0x02000000:case 0x02001000:case 0x04000000:case 0x04001000:case 0x05000000:case 0x05001000:case 0x0b000000:return 2;case 0x0c000000:case 0x0c001000:case 0x12000000:return 4;default:throw std::runtime_error("unsupported texture format");}
}
unsigned align(unsigned x,unsigned a){return (x+a-1)&~(a-1);}
size_t pixel(TextureDesc d,unsigned x,unsigned y){
 if(d.layout==Layout::Linear)return size_t(y)*align(d.width,8)+x;
 if(d.layout==Layout::Tiled)return (size_t(y/32)*(align(d.width,32)/32)+x/32)*1024+(y%32)*32+x%32;
 unsigned n=std::min(d.width,d.height),k=std::countr_zero(n);size_t p=0;
 for(unsigned i=0;i<k;++i){p|=size_t((y>>i)&1)<<(2*i);p|=size_t((x>>i)&1)<<(2*i+1);}
 return p+(size_t(d.width>=d.height?x/n:y/n)*n*n);
}
// PVRTC1, independently implemented from Khronos Data Format 1.4, sections 24.2–24.3.
// Word colors live on a coarse periodic grid; modulation lives on the texel grid.
using Color=std::array<unsigned,4>;
struct PvWord {uint32_t mod,colors;};
Color endpoint(uint16_t v,bool b){
 if(v&0x8000u){
   unsigned blue=b?(v&31):((v>>1)&15);
   if(!b)blue=(blue<<1)|(blue>>3);
   return {(v>>10)&31u,(v>>5)&31u,blue,15};
 }
 auto expand4=[](unsigned x){return (x<<1)|(x>>3);};
 unsigned blue=b?expand4(v&15):(((v>>1)&7)<<2)|(((v>>1)&7)>>1);
 return {expand4((v>>8)&15),expand4((v>>4)&15),blue,((v>>12)&7u)*2};
}
int wrap(int x,int n){x%=n;return x<0?x+n:x;}
std::vector<float> decodePvrtc(TextureDesc d,std::span<const uint8_t> input){
 int bw=blockWidth(d.format),bh=4;
 int nx=std::max(1,int(d.width)/bw),ny=std::max(1,int(d.height)/bh);
 int sx=std::max(2,nx),sy=std::max(2,ny);
 TextureDesc grid{uint32_t(sx),uint32_t(sy),0,Layout::Swizzled};
 auto word=[&](int x,int y){
   size_t off=8*pixel(grid,unsigned(wrap(x,nx)),unsigned(wrap(y,ny)));
   PvWord w{};for(unsigned i=0;i<4;++i){w.mod|=uint32_t(input[off+i])<<(8*i);w.colors|=uint32_t(input[off+4+i])<<(8*i);}return w;
 };
 auto interp=[&](int x,int y,bool b){
   int rx=wrap(x-bw/2,bw),ry=wrap(y-2,bh),lx=(x-bw/2-rx)/bw,ly=(y-2-ry)/bh;
   Color sum{};
   for(int j=0;j<2;++j)for(int i=0;i<2;++i){auto w=word(lx+i,ly+j);auto c=endpoint(uint16_t(b?w.colors>>16:w.colors),b);unsigned wgt=(i?rx:bw-rx)*(j?ry:bh-ry);for(int k=0;k<4;++k)sum[k]+=c[k]*wgt;}
   for(int k=0;k<4;++k){unsigned v=sum[k];sum[k]=k==3?(bw==4?v+v/16:v/2+v/32):(bw==4?v/2+v/64:v/4+v/128);}
   return sum;
 };
 constexpr unsigned weights[]={0,3,5,8};
 auto directWeight=[&](int x,int y){
   x=wrap(x,nx*bw);y=wrap(y,ny*bh);auto w=word(x/bw,y/bh);unsigned u=x%bw,v=y%bh;
   if(!(w.colors&1))return ((w.mod>>(v*8+u))&1)*8;
   if((u+v)&1)throw std::runtime_error("PVRTC checkerboard parity");
   unsigned i=v*4+u/2;
   // Two flag positions replace the low bit of a stored 2-bit sample.
   if(i==0||(i==10&&(w.mod&1)))return ((w.mod>>(2*i+1))&1)*8;
   return weights[(w.mod>>(2*i))&3];
 };
 std::vector<float> out(size_t(d.width)*d.height*4);
 for(int y=0;y<int(d.height);++y)for(int x=0;x<int(d.width);++x){
   auto w=word(x/bw,y/bh);unsigned weight=0;bool transparent=false;
   if(bw==4){unsigned m=(w.mod>>(2*((y%4)*4+x%4)))&3;
     if(w.colors&1){weight=m==0?0:m==3?8:4;transparent=m==2;}else weight=weights[m];
   }else if(!(w.colors&1)||!((x+y)&1)){weight=directWeight(x,y);}
   else{
     bool directional=w.mod&1,vertical=w.mod&(1u<<20);
     unsigned sum=0,count=0;
     if(!directional||!vertical){sum+=directWeight(x-1,y)+directWeight(x+1,y);count+=2;}
     if(!directional||vertical){sum+=directWeight(x,y-1)+directWeight(x,y+1);count+=2;}
     weight=(sum+count/2)/count;
   }
   auto a=interp(x,y,false),b=interp(x,y,true);
   auto p=out.data()+4*(size_t(y)*d.width+x);
   for(int k=0;k<4;++k)p[k]=float((a[k]*(8-weight)+b[k]*weight)/8)/255.f;
   if(transparent)p[3]=0;if(d.format&0x4000u)p[3]=1;
 }
 return out;
}
float half(uint16_t h){unsigned e=(h>>10)&31,f=h&1023;float v=e==31?(f?NAN:INFINITY):e?std::ldexp(float(1024+f),int(e)-25):std::ldexp(float(f),-24);return h&0x8000?-v:v;}
}
std::array<uint32_t,4> texture_words(TextureDesc d,uint32_t data){
 texture_bytes(d);if(!data||(data&3))throw std::runtime_error("texture address alignment");
 uint32_t type=d.layout==Layout::Linear?0x60000000u:d.layout==Layout::Tiled?0x80000000u:0u;
 uint32_t wh=d.layout==Layout::Swizzled?(std::countr_zero(d.width)<<16)|std::countr_zero(d.height):((d.width-1)<<12)|(d.height-1);
 return {(2u<<3)|(2u<<6)|(31u<<21)|(d.format&0x80000000u),type|(d.format&0x1f000000u)|wh,data,0x80000000u|((d.format&0x7000u)<<16)};
}
TextureDesc texture_desc(std::array<uint32_t,4> w){
 auto type=w[1]&0xe0000000u;
 if(type!=0&&type!=0x60000000u&&type!=0x80000000u)throw std::runtime_error("texture layout unsupported");
 if((w[0]>>17&15)!=0)throw std::runtime_error("mip chain unsupported");
 TextureDesc d{(w[1]>>12&4095)+1,(w[1]&4095)+1,(w[1]&0x1f000000u)|(w[0]&0x80000000u)|((w[3]>>16)&0x7000u),type==0?Layout::Swizzled:type==0x60000000u?Layout::Linear:Layout::Tiled};
 if(type==0){d.width=1u<<(w[1]>>16&15);d.height=1u<<(w[1]&15);}
 texture_bytes(d);return d;
}
size_t texture_bytes(TextureDesc d){
 if(!d.width||!d.height||d.width>4096||d.height>4096)throw std::runtime_error("texture size");
 if(d.layout==Layout::Swizzled&&(!std::has_single_bit(d.width)||!std::has_single_bit(d.height)))throw std::runtime_error("non-power-of-two swizzled texture");
 if(pvrtc(d.format)){
   if(d.layout!=Layout::Swizzled)throw std::runtime_error("PVRTC1 requires Morton word layout");
   return size_t(std::max(2u,d.width/blockWidth(d.format)))*std::max(2u,d.height/4)*8;
 }
 size_t pixels=d.layout==Layout::Linear?size_t(align(d.width,8))*d.height:d.layout==Layout::Tiled?size_t(align(d.width,32))*align(d.height,32):size_t(d.width)*d.height;
 if(pixels*bpp(d.format)>64*1024*1024)throw std::runtime_error("texture input limit");
 return pixels*bpp(d.format);
}
std::vector<float> decode_texture(TextureDesc d,std::span<const uint8_t> bytes){
 if(bytes.size()<texture_bytes(d))throw std::runtime_error("truncated texture");
 if(size_t(d.width)*d.height>4*1024*1024)throw std::runtime_error("decoded texture limit");
 if(pvrtc(d.format))return decodePvrtc(d,bytes);
 std::vector<float> out(size_t(d.width)*d.height*4);const auto stride=bpp(d.format);
 for(unsigned y=0;y<d.height;++y)for(unsigned x=0;x<d.width;++x){
 auto p=bytes.data()+pixel(d,x,y)*stride;auto q=out.data()+(size_t(y)*d.width+x)*4;
 q[3]=1;uint32_t v=0;for(unsigned i=0;i<stride;++i)v|=uint32_t(p[i])<<(8*i);
 switch(d.format){
 case 0: q[0]=p[0]/255.f;break;
 case 0x5000:q[0]=q[1]=q[2]=p[0]/255.f;break;
 case 0x0c000000:case 0x0c001000:{bool rev=d.format==0x0c001000;q[0]=p[rev?2:0]/255.f;q[1]=p[1]/255.f;q[2]=p[rev?0:2]/255.f;q[3]=p[3]/255.f;break;}
 case 0x02000000:case 0x02001000:{
  bool rev=d.format==0x02001000;
  q[rev?2:0]=(v&15)/15.f;q[1]=((v>>4)&15)/15.f;q[rev?0:2]=((v>>8)&15)/15.f;q[3]=((v>>12)&15)/15.f;break;
 }
 case 0x04000000:case 0x04001000:{
  bool rev=d.format==0x04001000;
  q[rev?2:0]=(v&31)/31.f;q[1]=((v>>5)&31)/31.f;q[rev?0:2]=((v>>10)&31)/31.f;q[3]=float((v>>15)&1);break;
 }
 case 0x05000000:case 0x05001000:{bool rev=d.format==0x05001000;q[rev?2:0]=(v&31)/31.f;q[1]=((v>>5)&63)/63.f;q[rev?0:2]=((v>>11)&31)/31.f;break;}
 case 0x0b000000:q[0]=half(uint16_t(v));break;
 case 0x12000000:q[0]=std::bit_cast<float>(v);break;
 }
 }
 return out;
}
}
