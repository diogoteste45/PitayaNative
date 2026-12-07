#include "cfg.hpp"
#include <iostream>
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::MappedElf image;image.entry=0x1000;pitaya::Region r{0x1000,5,{}};
 // MOV r0,#3; MOV r1,#4; MUL r2,r0,r1; LSL r2,r2,#2; STMIA r3!,{r0-r2};
 // SUB r3,r3,#12; LDMIA r3!,{r4-r6}; MOV r0,r6; BX LR
 for(uint32_t w:{0xe3a00003u,0xe3a01004u,0xe0020190u,0xe1a02102u,0xe8a30007u,0xe243300cu,0xe8b30070u,0xe1a00006u,0xe1500000u,0xe3100901u,0xe2a07000u,0xe1500000u,0xe3100001u,0xe2a08000u,0xe3100102u,0xe2a09000u,0xe1a0a003u,0xe5aa0004u,0xe49ab004u,0xe06c6594u,0xe0624596u,0xe12fff1eu})
   for(unsigned i=0;i<4;++i)r.data.push_back(uint8_t(w>>(8*i)));
 image.regions.push_back(std::move(r));pitaya::generate_cfg(image,argv[1]);std::cout<<"ARM ISA fixture generated\n";
}
