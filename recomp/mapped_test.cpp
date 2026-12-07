#include "mapped.hpp"
#include <iostream>
#include <stdexcept>
using namespace pitaya;
int main(){
  std::vector<uint8_t> b(320);
  auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=uint8_t(v>>(i*8));};
  w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,3,2);w(18,40,2);w(20,1);w(24,0x1000);w(28,52);w(32,160);
  w(40,52,2);w(42,32,2);w(44,1,2);w(46,40,2);w(48,3,2);
  w(52,1);w(56,96);w(60,0x1000);w(68,8);w(72,32);w(76,7);
  w(96,0xe12fff1e);w(100,0x1000);
  w(204,1);w(208,2); // allocated target section
  w(244,9);w(256,280);w(260,8);w(268,1);w(276,8);
  w(280,0x1004);w(284,23);
  auto m=map_plain_elf(b,0x2000);
  if(m.entry!=0x3000||m.read32(0x3004)!=0x3000||m.read32(0x3008)!=0)return 1;
  bool rejected=false;w(284,99);try{map_plain_elf(b,0x2000);}catch(const std::exception&){rejected=true;}
  if(!rejected)return 2;
  std::cout<<"mapped ELF, BSS and R_ARM_RELATIVE verified\n";
}
