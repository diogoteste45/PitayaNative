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
 // Draw-time SA setup: DATA-relative literal and ordinary TEMP source
 // are both remapped to their real secondary register addresses.
 Program p{1,5,0x300,0x00180001};p.defaultUniformWords=p.defaultContainerWords=4;
 p.defaultUniformBase=0;p.literalBase=4;p.literalContainerWords=4;p.literals.emplace(1,0x3f800000);
 p.parameters.push_back({"value",1,0,4,14,1,0});p.interface[10]=1;p.interface[11]=4;p.interface[16]=4;
 uint64_t pack=(8ull<<59)|(1ull<<55)|(6ull<<41)|(5ull<<38)|(15ull<<34)|(2ull<<32)|(3ull<<30)|(3ull<<28)|(3ull<<19)|(1ull<<16)|(2ull<<14)|(1ull<<1);
 p.primary={0xfa44070000000000ull,pack};
 p.secondary={nmad(0,0,2,1,1,1,1),vcomp(1,0,1,0,0,true)&~(3ull<<30)};
 auto plan=prepare_secondary_uniforms(p);
 std::array<float,4> uniform{.75f,.5f,.25f,1.f};
 auto prepared=run_secondary_uniforms(plan,uniform);
 if(prepared[0]!=.25f||prepared[2]!=4.f||prepared[1]!=.5f||prepared[5]!=1.f)return 9;
 auto compiled=translate_spirv(p);Program plain=p;plain.secondary.clear();plain.literals.clear();
 if(compiled!=translate_spirv(plain)||texture_fragment(p))return 10;
 uniform[0]=.5f;prepared=run_secondary_uniforms(plan,uniform);if(prepared[0]!=.5f||prepared[2]!=2.f)return 11;
 auto invalid=p;invalid.literals.clear();try{prepare_secondary_uniforms(invalid);return 12;}catch(const std::exception&){}
 invalid=p;invalid.literalBase=0;try{prepare_secondary_uniforms(invalid);return 13;}catch(const std::exception&){}
 invalid=p;invalid.secondary[0]|=1ull<<49;try{translate_spirv(invalid);return 14;}catch(const std::exception&){}
 // Register 10 is outside the default uniform window; register 5 is
 // a literal. The push ABI must carry both, not substitute zero or expose holes.
 auto external=p;external.secondary={nmad(5,0,2,1,1,1,1),vcomp(1,5,1,0,0,true)};
 auto extended=prepare_secondary_uniforms(external);
 auto mapping=secondary_push_registers(extended);
 if(mapping!=std::vector<unsigned>{0,1,2,3,5,10})return 15;
 auto packed=secondary_push_values(extended,std::array<float,4>{.75f,.5f,.25f,1.f});
 if(packed[2]!=4.f||packed[4]!=1.f||packed[5]!=.25f||packed[6]!=0.f)return 16;
 if(argc==2){auto spirv=secondary_compute_spirv(ir);std::ofstream f(std::string(argv[1])+"/secondary.comp.spv",std::ios::binary);f.write(reinterpret_cast<const char*>(spirv.data()),spirv.size()*4);if(!f)return 8;}
 std::cout<<"Secondary IR arithmetic, lane aliasing and strict rejection passed\n";
}
