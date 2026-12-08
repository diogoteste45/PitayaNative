#include "kernel.hpp"
#include <array>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return uint32_t(k.imports.invoke(n,{a.begin(),a.size()}));};
 auto addr=call(0x775A0CB2,{192});if(!addr)return 1;
 auto b=k.memory.view(addr,192);std::fill(b.begin(),b.end(),0);
 auto w=[&](unsigned at,uint32_t v){for(unsigned i=0;i<4;++i)b[at+i]=uint8_t(v>>(8*i));};
 w(0,0x00505847);b[4]=1;b[5]=4;w(8,192);w(36,1);w(40,112);
 w(152,16);b[156]=0x21;b[157]=4;w(160,1);w(164,7);b[168]='u';b[169]=0;
 if(call(0xD5D5FCCD,{addr})!=1||call(0x06FF9151,{addr,1})!=0)return 2;
 auto p=call(0x06FF9151,{addr,0});if(p!=addr+152)return 3;
 if(call(0x1997DC17,{p})!=1||call(0x7B9023C3,{p})!=2||call(0x5C79D59A,{p})!=7||call(0x6AF88A5D,{p})!=addr+168)return 4;
 return 0;
}
