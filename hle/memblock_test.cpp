#include "kernel.hpp"
#include <iostream>
using namespace pitaya::hle;
int main(){
 Kernel k(4*1024*1024);
 auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return k.imports.invoke(n,{a.begin(),a.size()});};
 auto out=k.memory.allocate(4,4);
 auto block=call(0xB9D5EBDE,{0,0x09408060,262144,0});if(block<=0)return 1;
 if(call(0xB8EF5818,{uint32_t(block),out}))return 2;
 auto p=k.memory.view(out,4);uint32_t addr=0;for(unsigned i=0;i<4;++i)addr|=uint32_t(p[i])<<(8*i);
 if(addr%262144)return 3;
 k.memory.view(addr,4)[0]=42;
 if(call(0xA91E15EE,{uint32_t(block)}))return 4;
 auto next=call(0xB9D5EBDE,{0,0x09408060,262144,0});if(next<=0||call(0xB8EF5818,{uint32_t(next),out}))return 5;
 uint32_t addr2=0;for(unsigned i=0;i<4;++i)addr2|=uint32_t(p[i])<<(8*i);
 if(addr!=addr2||k.memory.view(addr2,1)[0])return 6;
 std::cout<<"Memblock CDRAM logical alignment, free, reuse and zeroing passed\n";
}
