#include <cstdint>
#include <cstddef>
#include <iostream>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){
 uint32_t r[16]{},f=0;uint8_t mem[64]{};r[13]=0x2040;r[3]=0xffffffffu;r[5]=0xffffffffu;
 auto result=pitaya_guest_entry(r,&f,mem,0x2000,sizeof mem,128);
 if(result||r[0]!=0x3f800000u||r[1]!=0xc0000000u||r[2]!=0x3fc00000u||r[13]!=0x2040||r[3]!=0x80000000u||r[4]!=1||r[5]!=255||r[6]!=1||!(f&0x20000000u)){
  std::cerr<<"VFP fixture mismatch: status="<<result<<" flags="<<std::hex<<f;for(auto x:r)std::cerr<<" "<<x;return 1;
 }
 return 0;
}
