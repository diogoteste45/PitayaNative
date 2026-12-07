#include "gxp.hpp"
#include <iostream>
#include <stdexcept>
int main(){
 std::vector<uint8_t> b(192);
 auto w=[&](size_t p,uint64_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=uint8_t(v>>(8*i));};
 w(0,0x00505847);b[4]=1;b[5]=4;w(8,b.size());w(36,1);w(40,124);w(60,1);w(64,92);
 w(156,0x1122334455667788ULL,8);w(164,16);b[168]=0x21;b[169]=0x34;w(172,1);w(176,3);b[180]='x';
 auto p=pitaya::gxm::parse_gxp(b);
 if(p.primary.size()!=1||p.primary[0]!=0x1122334455667788ULL||p.parameters.size()!=1||p.parameters[0].name!="x"||p.parameters[0].resource!=3)return 1;
 w(40,0xffffffff);try{pitaya::gxm::parse_gxp(b);return 2;}catch(const std::exception&){}
 std::cout<<"GXP header, instruction words and parameter bounds verified\n";
}
