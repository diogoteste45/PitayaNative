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
 uint32_t alloc[]={4,8};auto ptr=uint32_t(k.imports.invoke(0xE7EC3D0B,alloc));if(!ptr)return 8;
 auto z=k.memory.view(ptr,32);for(auto v:z)if(v)return 9;z[0]=65;z[1]=0;
 uint32_t cp[]={p,ptr};if(uint32_t(k.imports.invoke(0x85B924B7,cp))!=p||b[0]!=65||b[1]!=0)return 10;
 if(k.imports.invoke(0x1B58FA3B,cp))return 11;
 uint32_t fr[]={ptr};if(k.imports.invoke(0x5B9BB802,fr)||!k.imports.invoke(0x5B9BB802,fr))return 12;
 std::cout<<"SceCtrl 32-byte ABI, RTC and libc helpers verified\n";
}
