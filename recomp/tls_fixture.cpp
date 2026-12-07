#include "cfg.hpp"
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::VitaModule m;m.image.entry=0x81000000;m.tls.memorySize=16;m.tls.initial={42,0,0,0};
 pitaya::Region r{0x81000000,5,{}};
 // MRC p15,0,r1,c13,c0,3; LDR r0,[r1]; ADD r2,r0,#1; STR r2,[r1]; BX LR.
 for(uint32_t word:{0xee1d1f70u,0xe5910000u,0xe2802001u,0xe5812000u,0xe12fff1eu,0xeafffffeu})
   for(unsigned i=0;i<4;i++)r.data.push_back(uint8_t(word>>(8*i)));
 m.image.regions.push_back(std::move(r));
 m.symbols.push_back({1,2,0x81000014,false,false});
 pitaya::generate_module(m,argv[1]);return 0;
}
