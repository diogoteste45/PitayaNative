#include "secondary_ir.hpp"
#include "usse.hpp"
#include <array>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <iostream>
using namespace pitaya::gxm;
static uint64_t nmad(unsigned dst,unsigned a,unsigned b,unsigned mask,unsigned op,unsigned mod=0,unsigned sw2=4,unsigned sw1=0x688){
 return (1ull<<59)|(1ull<<55)|(uint64_t((sw1>>10)&3)<<53)|(uint64_t((sw1>>9)&1)<<50)|(uint64_t(sw2)<<44)|
  (uint64_t(mask)<<39)|(uint64_t(mod)<<37)|(uint64_t((sw1>>7)&3)<<34)|(2ull<<32)|(2ull<<30)|(2ull<<28)|
  (uint64_t(dst)<<22)|(uint64_t(sw1&127)<<15)|(uint64_t(op)<<12)|(uint64_t(a)<<6)|b;
}
static uint64_t vcomp(unsigned dst,unsigned src,unsigned mask,unsigned op,unsigned comp,bool end){
 return (6ull<<59)|(1ull<<55)|(uint64_t(end)<<50)|(uint64_t(op)<<41)|(uint64_t(comp)<<35)|(2ull<<32)|(2ull<<30)|
  (uint64_t(dst)<<21)|(uint64_t(src)<<7)|mask;
}
int main(int argc,char** argv){
 std::array<uint64_t,2> words{nmad(5,1,3,3,1,1),vcomp(8,5,1,0,0,true)};
 std::array<float,SecondaryIR::registers> input{};input.fill(99);
 input[2]=2;input[3]=4;input[6]=6;input[7]=12;
 auto ir=decode_secondary(words);auto out=evaluate_secondary(ir,input);
 if(out[10]!=4||out[11]!=8||out[16]!=.25f||out[17]!=99||out[2]!=2)return 1;
 std::array<uint64_t,2> alias{nmad(1,1,3,3,0,0,4,0x681),vcomp(4,1,2,1,1,true)};
 // First instruction swaps the two source lanes before writing either.
 input[2]=4;input[3]=9;input[6]=1;input[7]=1;
 auto aliasIr=decode_secondary(alias);out=evaluate_secondary(aliasIr,input);
 if(out[2]!=9||out[3]!=4||out[9]!=.5f||out[8]!=99)return 2;
 auto bad=[&](auto mutated){try{decode_secondary(mutated);return false;}catch(const std::exception&){return true;}};
 auto wrong=words;wrong[0]|=1ull<<56;if(!bad(wrong))return 3;
 wrong=words;wrong[1]&=~(1ull<<50);if(!bad(wrong))return 4;
 wrong=words;wrong[1]|=1ull<<39;if(!bad(wrong))return 5;
 wrong=words;wrong[0]|=1ull<<49;if(!bad(wrong))return 6;
 std::array<uint64_t,3> endNop{vcomp(8,5,2,0,0,false),nmad(5,1,3,1,1,1),0xf804014000000000ull};
 out=evaluate_secondary(decode_secondary(endNop),input);if(out[10]!=-3||std::fabs(out[17]-1.f/99.f)>1e-6)return 7;
 if(argc==2){auto spirv=secondary_compute_spirv(ir);std::ofstream f(std::string(argv[1])+"/secondary.comp.spv",std::ios::binary);f.write(reinterpret_cast<const char*>(spirv.data()),spirv.size()*4);if(!f)return 8;}
 std::cout<<"Secondary IR arithmetic, lane aliasing and strict rejection passed\n";
}
