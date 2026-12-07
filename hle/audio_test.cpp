#include "kernel.hpp"
#include <cmath>
#include <numbers>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);
 uint32_t a[]={0,64,48000,1};
 int id=k.imports.invoke(0x5BC341E4,a);if(id<0)return 1;
 auto addr=k.memory.allocate(256,16);auto b=k.memory.view(addr,256);
 std::vector<int16_t> expected;
 for(unsigned i=0;i<64;++i){auto v=int16_t(std::lround(20000*std::sin(2*std::numbers::pi*i/64)));for(unsigned c=0;c<2;++c){auto x=c?int16_t(-v):v;expected.push_back(x);b[4*i+2*c]=uint8_t(x);b[4*i+2*c+1]=uint8_t(uint16_t(x)>>8);}}
 uint32_t out[]={uint32_t(id),addr};if(k.imports.invoke(0x02DB3F5F,out)||k.audio.samples()!=expected)return 2;
 if(k.imports.invoke(0x9A5370C4,{out,1})!=0)return 6;
 auto volume=k.memory.allocate(8,4);auto v=k.memory.view(volume,8);v[1]=0x40;v[5]=0x80;
 uint32_t set[]={uint32_t(id),3,volume};if(k.imports.invoke(0x64167F11,set)||k.imports.invoke(0x02DB3F5F,out))return 7;
 for(size_t i=0;i<expected.size();i+=2)expected[i]=int16_t(expected[i]/2);
 if(k.audio.samples()!=expected)return 8;
 v[5]=0x81;if(k.imports.invoke(0x64167F11,set)!=int32_t(0x80260009u))return 9;
 out[1]=0;if(k.imports.invoke(0x02DB3F5F,out))return 3;
 if(k.imports.invoke(0x69E2E6B5,{out,1})||k.imports.invoke(0x02DB3F5F,out)!=int32_t(0x80260003u))return 4;
 a[1]=63;if(k.imports.invoke(0x5BC341E4,a)!=int32_t(0x80260006u))return 5;
}
