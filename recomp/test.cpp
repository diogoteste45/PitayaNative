#include "recomp.hpp"
#include <stdexcept>
#include <iostream>
using namespace pitaya;
static Image fixture(bool thumb) {
  std::vector<uint8_t> b(128);
  auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=uint8_t(v>>(i*8));};
  w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,2,2);w(18,40,2);w(20,1);
  w(24,0x1000|unsigned(thumb));w(28,52);w(40,52,2);w(42,32,2);w(44,1,2);
  w(52,1);w(56,96);w(60,0x1000);w(68,8);w(72,8);w(76,5);
  if(thumb){w(96,0x4770,2);}else{w(96,0xe3a0002a);w(100,0xe12fff1e);}
  return load_elf(std::move(b));
}
int main(){
  auto arm=fixture(false), thumb=fixture(true);
  if(lift_leaf(arm,arm.entry).find("r[0] = 42u")==std::string::npos) return 1;
  if(lift_leaf(thumb,thumb.entry).find("return;")==std::string::npos) return 2;
  bool rejected=false;try{load_elf({1,2,3});}catch(const std::exception&){rejected=true;}
  if(!rejected)return 3;
  arm.bytes[96]=0;arm.bytes[97]=0;arm.bytes[98]=0;arm.bytes[99]=0;
  rejected=false;try{lift_leaf(arm,arm.entry);}catch(const std::exception&){rejected=true;}
  if(!rejected)return 4;
  std::cout<<"ARM/Thumb leaf tests passed\n";
}
