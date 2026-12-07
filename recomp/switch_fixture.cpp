#include "cfg.hpp"
#include "vita.hpp"
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::VitaModule m;m.image.entry=0x1001;
 pitaya::Region r{0x1000,5,std::vector<uint8_t>(0x50)};
 auto half=[&](unsigned off,uint16_t h){r.data.at(off)=uint8_t(h);r.data.at(off+1)=uint8_t(h>>8);};
 auto emit=[&](unsigned off,std::initializer_list<uint16_t> words){for(auto h:words){half(off,h);off+=2;}};
 // cmp r0,#1; bhi default; tbb [pc,r0]; two byte offsets;
 // each case returns its own value.
 emit(0,{0x2801,0xd806,0xe8df,0xf000,0x0301,0x200a,0x4770,0x2014,0x4770,0x201e,0x4770});
 // Same independent switch using a halfword table.
 emit(0x20,{0x2801,0xd807,0xe8df,0xf010,0x0002,0x0004,0x2028,0x4770,0x2032,0x4770,0x203c,0x4770});
 // add.w r0,r1,r2,lsl #2; orr.w r3,r1,r2,lsl #1; bx lr.
 emit(0x40,{0xeb01,0x0082,0xea41,0x0342,0x4770});
 m.image.regions.push_back(std::move(r));
 m.symbols.push_back({1,1,0x1021,false,false});m.symbols.push_back({1,2,0x1041,false,false});
 pitaya::generate_module(m,argv[1]);
}
