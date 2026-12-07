#include "cfg.hpp"
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::MappedElf image;image.entry=0x1001;
 // cmp r0,#0; ite eq; moveq r1,#7; movne r1,#9; mov r0,r1; MLS r2,r3,r4,r5; bx lr
 pitaya::Region r{0x1000,5,{0x00,0x28,0x0c,0xbf,0x07,0x21,0x09,0x21,0x08,0x46,0x03,0xfb,0x14,0x52,0x70,0x47}};
 image.regions.push_back(std::move(r));pitaya::generate_cfg(image,argv[1]);
}
