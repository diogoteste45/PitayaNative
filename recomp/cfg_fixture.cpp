#include "cfg.hpp"
#include <iostream>
using namespace pitaya;
int main(int argc,char** argv){
  if(argc!=2)return 1;
  MappedElf m;m.entry=0x1000;
  // CMP r0,#0; MOVEQ r0,#42; ADDNE r0,r0,#1; STR r0,[r1]; BX LR
  Region r{0x1000,5,{}};
  for(uint32_t w:{0xe3500000u,0x03a0002au,0x12800001u,0xe5810000u,0xe12fff1eu})
    for(unsigned i=0;i<4;++i)r.data.push_back(uint8_t(w>>(8*i)));
  m.regions.push_back(std::move(r));
  generate_cfg(m,argv[1]);std::cout<<"emitted conditional ARM fixture\n";
}
