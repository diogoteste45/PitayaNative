#include "kernel.hpp"
#include <iostream>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);auto p=k.memory.allocate(64,8);
 k.controller.buttons=0x4100;k.controller.lx=220;k.controller.ry=45;
 uint32_t a[]={0,p,1};
 if(k.imports.invoke(0xA9C3CED6,a)!=1)return 1;
 auto b=k.memory.view(p,32);if(b[8]!=0||b[9]!=0x41||b[12]!=220||b[15]!=45||b[20]!=255||b[26]!=255)return 2;
 uint32_t mode[]={0};if(k.imports.invoke(0xA497B150,mode)!=1)return 3;
 if(k.imports.invoke(0x67E7AB83,a)!=1||b[12]!=128||b[15]!=128)return 4;
 uint32_t tick[]={p};if(k.imports.invoke(0x247EE33B,tick))return 5;
 uint64_t t=0;for(unsigned i=0;i<8;++i)t|=uint64_t(b[i])<<(8*i);if(t<62135596800000000ULL)return 6;
 uint32_t set[]={p,0xab,32};if(uint32_t(k.imports.invoke(0x6DC1F0D8,set))!=p||b[0]!=0xab||b[31]!=0xab)return 7;
 std::cout<<"SceCtrl 32-byte ABI, RTC and libc helpers verified\n";
}
