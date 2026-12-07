#include "texture.hpp"
#include <cmath>
#include <stdexcept>
using namespace pitaya::gxm;
int main(){
 TextureDesc d{3,2,0x0c000000,Layout::Linear};std::vector<uint8_t> p(texture_bytes(d));p[0]=255;p[3]=255;p[32+1]=255;p[32+3]=255;
 auto c=decode_texture(d,p);if(c[0]!=1||c[3]!=1||c[13]!=1||c[15]!=1)return 1;
 d={4,2,0,Layout::Swizzled};p={0,1,2,3,4,5,6,7};c=decode_texture(d,p);
 const unsigned order[]={0,2,4,6,1,3,5,7};for(unsigned i=0;i<8;++i)if(std::abs(c[i*4]-order[i]/255.f)>1e-6)return 2;
 d={33,2,0,Layout::Tiled};p.assign(texture_bytes(d),0);p[1024]=255;p[32]=128;c=decode_texture(d,p);if(c[32*4]!=1||std::abs(c[33*4]-128/255.f)>1e-6)return 3;
 d={1,1,0x05001000,Layout::Linear};p.assign(texture_bytes(d),0);p[1]=0xf8;c=decode_texture(d,p);if(c[0]!=1||c[2]!=0)return 4;
 d.format=0x0b000000;p.assign(texture_bytes(d),0);p[1]=0x40;c=decode_texture(d,p);if(c[0]!=2)return 5;
 d.format=0x12000000;p.assign(texture_bytes(d),0);p[3]=0xc0;c=decode_texture(d,p);if(c[0]!=-2)return 6;
 auto words=texture_words({4,2,0x0c001000,Layout::Swizzled},0x1000);auto desc=texture_desc(words);
 if(desc.width!=4||desc.height!=2||desc.format!=0x0c001000||desc.layout!=Layout::Swizzled||words[2]!=0x1000)return 9;
 // Constant opaque red A and blue B, with independent modulation checks.
 for(auto fmt:{0x80000000u,0x81000000u}){
   unsigned bw=fmt==0x80000000u?8:4;TextureDesc v{bw*2,8,fmt,Layout::Swizzled};
   auto encoded=texture_words(v,0x2000);if(texture_desc(encoded).format!=fmt||texture_bytes(v)!=32)return 10;
   auto blocks=[&](uint32_t mod,uint32_t colors){std::vector<uint8_t> data(32);for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j){data[i*8+j]=uint8_t(mod>>(8*j));data[i*8+4+j]=uint8_t(colors>>(8*j));}return data;};
   auto redBlue=0x801ffc00u;
   auto pixels=decode_texture(v,blocks(0,redBlue));for(size_t i=0;i<pixels.size();i+=4)if(pixels[i]!=1||pixels[i+1]!=0||pixels[i+2]!=0||pixels[i+3]!=1)return 11;
   pixels=decode_texture(v,blocks(0xffffffffu,redBlue));for(size_t i=0;i<pixels.size();i+=4)if(pixels[i]!=0||pixels[i+2]!=1||pixels[i+3]!=1)return 12;
   if(bw==4){
     pixels=decode_texture(v,blocks(0xaaaaaaaau,redBlue|1));if(pixels[0]!=127.f/255||pixels[2]!=127.f/255||pixels[3]!=0)return 13;
     pixels=decode_texture(v,blocks(0x55555555u,redBlue));if(pixels[0]!=159.f/255||pixels[2]!=95.f/255)return 14;
   }else{
     pixels=decode_texture(v,blocks(0xaaaaaaaau,redBlue|1));if(pixels[0]!=1*0.f||pixels[2]!=1)return 15;
     // Checkerboard stored code 0 except (0,0) is also zero.
     pixels=decode_texture(v,blocks(0,redBlue|1));if(pixels[4]!=1||pixels[6]!=0)return 16;
   }
   // Neighbor endpoint interpolation: two red words followed by two blue words.
   auto varied=blocks(0,redBlue);for(unsigned i=2;i<4;++i){varied[i*8+4]=0x1e;varied[i*8+5]=0x80;}
   pixels=decode_texture(v,varied);if(pixels[4*(2*v.width+bw/2)]!=1||pixels[4*(2*v.width+bw+bw/2)+2]!=1||pixels[4*(2*v.width+bw)]==0||pixels[4*(2*v.width+bw)]==1)return 17;
 }
 // Independently chosen packed pixel channels, descriptor round trip, three layouts.
 for(auto layout:{Layout::Linear,Layout::Swizzled,Layout::Tiled})for(auto fmt:{0x02000000u,0x02001000u,0x04000000u,0x04001000u}){
   TextureDesc packed{2,2,fmt,layout};auto words=texture_words(packed,0x4000);
   auto desc=texture_desc(words);if(desc.width!=2||desc.height!=2||desc.format!=fmt||desc.layout!=layout)return 18;
   std::vector<uint8_t> raw(texture_bytes(desc),0);
   bool four=(fmt&0x0f000000u)==0x02000000u,reverse=fmt&0x1000u;
   uint16_t value=four?0xa753u:0xc0e3u;raw[0]=uint8_t(value);raw[1]=uint8_t(value>>8);
   auto pixels=decode_texture(desc,raw);
   float r=four?3.f/15:3.f/31,g=four?5.f/15:7.f/31,b=four?7.f/15:16.f/31,alpha=four?10.f/15:1.f;
   if(pixels[reverse?2:0]!=r||pixels[1]!=g||pixels[reverse?0:2]!=b||pixels[3]!=alpha)return 19;
   for(size_t i=4;i<pixels.size();++i)if(pixels[i]!=0)return 20;
   raw.pop_back();try{decode_texture(desc,raw);return 21;}catch(const std::runtime_error&){}
 }
 try{decode_texture(d,{});return 7;}catch(const std::runtime_error&){}
 try{texture_bytes({3,2,0,Layout::Swizzled});return 8;}catch(const std::runtime_error&){}
}
