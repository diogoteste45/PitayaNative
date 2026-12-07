#include "kernel.hpp"
#include <iostream>
using namespace pitaya::hle;
int main(){
 Kernel k(1024*1024);auto a=k.memory.allocate(512*272*4,256),p=k.memory.allocate(24,4);
 auto b=k.memory.view(p,24);uint32_t words[]={24,a,512,0,480,272};
 for(unsigned i=0;i<6;++i)for(unsigned j=0;j<4;++j)b[i*4+j]=uint8_t(words[i]>>(j*8));
 auto pixels=k.memory.view(a,512*272*4);pixels[0]=123;pixels[512*4]=45;
 uint32_t args[]={p,1,0};
 if(k.imports.invoke(0xF51523CB,args)||k.frame.rgba.size()!=480*272*4||k.frame.rgba[0]!=123||k.frame.rgba[480*4]!=45)return 1;
 args[1]=0;if(k.imports.invoke(0xF51523CB,args)==0)return 2;
 std::cout<<"SceDisplay guest framebuffer captured with pitch handling\n";
}
