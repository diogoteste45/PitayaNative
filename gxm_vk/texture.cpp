#include "texture.hpp"
#include <bit>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace pitaya::gxm {
namespace {
unsigned bpp(uint32_t f){
 switch(f){case 0x00000000:case 0x00005000:return 1;case 0x05000000:case 0x05001000:case 0x0b000000:return 2;case 0x0c000000:case 0x0c001000:case 0x12000000:return 4;default:throw std::runtime_error("unsupported texture format");}
}
unsigned align(unsigned x,unsigned a){return (x+a-1)&~(a-1);}
size_t pixel(TextureDesc d,unsigned x,unsigned y){
 if(d.layout==Layout::Linear)return size_t(y)*align(d.width,8)+x;
 if(d.layout==Layout::Tiled)return (size_t(y/32)*(align(d.width,32)/32)+x/32)*1024+(y%32)*32+x%32;
 unsigned n=std::min(d.width,d.height),k=std::countr_zero(n);size_t p=0;
 for(unsigned i=0;i<k;++i){p|=size_t((y>>i)&1)<<(2*i);p|=size_t((x>>i)&1)<<(2*i+1);}
 return p+(size_t(d.width>=d.height?x/n:y/n)*n*n);
}
float half(uint16_t h){unsigned e=(h>>10)&31,f=h&1023;float v=e==31?(f?NAN:INFINITY):e?std::ldexp(float(1024+f),int(e)-25):std::ldexp(float(f),-24);return h&0x8000?-v:v;}
}
size_t texture_bytes(TextureDesc d){
 if(!d.width||!d.height||d.width>4096||d.height>4096)throw std::runtime_error("texture size");
 if(d.layout==Layout::Swizzled&&(!std::has_single_bit(d.width)||!std::has_single_bit(d.height)))throw std::runtime_error("non-power-of-two swizzled texture");
 size_t pixels=d.layout==Layout::Linear?size_t(align(d.width,8))*d.height:d.layout==Layout::Tiled?size_t(align(d.width,32))*align(d.height,32):size_t(d.width)*d.height;
 if(pixels*bpp(d.format)>64*1024*1024)throw std::runtime_error("texture input limit");
 return pixels*bpp(d.format);
}
std::vector<float> decode_texture(TextureDesc d,std::span<const uint8_t> bytes){
 if(bytes.size()<texture_bytes(d))throw std::runtime_error("truncated texture");
 if(size_t(d.width)*d.height>4*1024*1024)throw std::runtime_error("decoded texture limit");
 std::vector<float> out(size_t(d.width)*d.height*4);
 for(unsigned y=0;y<d.height;++y)for(unsigned x=0;x<d.width;++x){
 auto p=bytes.data()+pixel(d,x,y)*bpp(d.format);auto q=out.data()+(size_t(y)*d.width+x)*4;
 q[3]=1;uint32_t v=0;for(unsigned i=0;i<bpp(d.format);++i)v|=uint32_t(p[i])<<(8*i);
 switch(d.format){
 case 0: q[0]=p[0]/255.f;break;
 case 0x5000:q[0]=q[1]=q[2]=p[0]/255.f;break;
 case 0x0c000000:case 0x0c001000:{bool rev=d.format==0x0c001000;q[0]=p[rev?2:0]/255.f;q[1]=p[1]/255.f;q[2]=p[rev?0:2]/255.f;q[3]=p[3]/255.f;break;}
 case 0x05000000:case 0x05001000:{bool rev=d.format==0x05001000;q[rev?2:0]=(v&31)/31.f;q[1]=((v>>5)&63)/63.f;q[rev?0:2]=((v>>11)&31)/31.f;break;}
 case 0x0b000000:q[0]=half(uint16_t(v));break;
 case 0x12000000:q[0]=std::bit_cast<float>(v);break;
 }
 }
 return out;
}
}
