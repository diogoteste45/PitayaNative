#include "cfg.hpp"
#include <iostream>
using namespace pitaya;
int main(int argc,char** argv){
  if(argc!=2)return 1;
  std::vector<uint8_t> b(128);
  auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=uint8_t(v>>(8*i));};
  w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,2,2);w(18,40,2);w(20,1);w(24,0x1000);w(28,52);w(40,52,2);w(42,32,2);w(44,1,2);
  w(52,1);w(56,96);w(60,0x1000);w(68,20);w(72,20);w(76,5);
  // CMP r0,#0; MOVEQ r0,#42; ADDNE r0,r0,#1; STR r0,[r1]; BX LR
  size_t p=96;for(uint32_t opcode:{0xe3500000u,0x03a0002au,0x12800001u,0xe5810000u,0xe12fff1eu}){w(p,opcode);p+=4;}
  auto m=map_plain_elf(b);generate_cfg(m,argv[1]);std::cout<<"mapped ELF and emitted conditional ARM fixture\n";
}
