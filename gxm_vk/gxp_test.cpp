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
 // Independent container metadata fixture, including fallback DATA and
 // explicit literal-buffer precedence when both containers are present.
 b.assign(240,0);w(0,0x00505847);b[4]=1;b[5]=5;w(8,b.size());
 w(144,2);w(148,20); // container records start at 168
 w(168,14,2);w(172,0,2);w(174,4,2);
 w(176,19,2);w(180,4,2);w(182,8,2);
 w(100,4);w(0x70,1);w(0x74,84); // literal starts at 200
 w(200,1);w(204,0x3f800000);
 p=pitaya::gxm::parse_gxp(b);
 if(p.literalBase!=4||p.literalContainerWords!=8||p.literals.at(1)!=0x3f800000||p.defaultUniformBase!=0||p.defaultContainerWords!=4)return 3;
 w(144,3);w(184,16,2);w(188,20,2);w(190,4,2);
 p=pitaya::gxm::parse_gxp(b);if(p.literalBase!=20||p.literalContainerWords!=4)return 4;
 w(144,4);w(192,16,2);try{pitaya::gxm::parse_gxp(b);return 5;}catch(const std::exception&){}
 // A dependent sampler in DATA contains four consecutive control words.
 w(144,3);w(128,4);w(132,88); // records start at 220
 for(unsigned i=0;i<4;++i){w(220+4*i,4+i,2);w(222+4*i,i,2);}
 p=pitaya::gxm::parse_gxp(b);if(p.dependentSamplers.size()!=4||p.dependentSamplers.at(4)!=4||p.dependentSamplers.at(7)!=7)return 6;
 w(226,0,2);try{pitaya::gxm::parse_gxp(b);return 7;}catch(const std::exception&){}
 w(226,8,2);try{pitaya::gxm::parse_gxp(b);return 8;}catch(const std::exception&){}

 std::cout<<"GXP header, instruction words and parameter bounds verified\n";
}
