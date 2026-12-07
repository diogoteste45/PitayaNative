#include "usse.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace pitaya::gxm;
static uint64_t mov(unsigned dtype,unsigned repeat,unsigned mask,unsigned dest,unsigned src,bool end=false){
 return (7ull<<59)|(1ull<<55)|(uint64_t(end)<<50)|(uint64_t(repeat)<<44)|(uint64_t(dtype)<<40)|(4ull<<35)|(uint64_t(dest)<<32)|(uint64_t(src)<<30)|(uint64_t(mask)<<24);
}
int main(int argc,char** argv){
 Program v{1,4,0x165,0};v.parameters.push_back({"position",0,0,4,0,1,0});v.primary={0xfa44070000000000ull,mov(5,1,3,1,2),0xfb275000a0200000ull};
 Program f{1,4,0x165,1};f.primary={0xfa44070000000000ull,mov(4,0,5,2,3,true)};f.literals={{0,0x00003c00u},{1,0x3c000000u}};
 auto vs=translate_spirv(v),fs=translate_spirv(f);
 if(vs[0]!=0x07230203||fs[0]!=0x07230203)return 1;
 f.literals[0]=0x3c000000u;if(fs==translate_spirv(f))return 2;
 f.primary[1]|=1ull<<56;try{translate_spirv(f);return 3;}catch(const std::exception& e){std::cout<<e.what()<<"\n";}
 if(argc==2){std::string path=argv[1];for(auto [name,data]:{std::pair{"guest.vert.spv",&vs},std::pair{"guest.frag.spv",&fs}}){std::ofstream out(path+"/"+name,std::ios::binary);out.write(reinterpret_cast<const char*>(data->data()),data->size()*4);if(!out)return 4;}}
 std::cout<<"USSE VMOV fields -> SPIR-V (vertex input / literal fragment), mutation and rejection tests passed\n";
}
