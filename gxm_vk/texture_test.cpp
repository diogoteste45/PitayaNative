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
 try{decode_texture(d,{});return 7;}catch(const std::runtime_error&){}
 try{texture_bytes({3,2,0,Layout::Swizzled});return 8;}catch(const std::runtime_error&){}
}
