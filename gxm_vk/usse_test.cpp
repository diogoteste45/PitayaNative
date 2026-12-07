#include "usse.hpp"
#include "shader_cache.hpp"
#include <filesystem>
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
 Program tv=v;tv.flags=0x00090000;tv.parameters.push_back({"uv",0,0,4,0,1,4});tv.interface[0]=0x3f;tv.interface[17]=0x10;tv.interface[19]=6;tv.interface[20]=1;tv.primary[1]=mov(5,2,3,1,2);
 Program tf{1,5,0x0300,0x00180801};tf.parameters.push_back({"tex",2,0,4,0,1,0});tf.texunits=1;tf.primary={0xfa44070000000000ull};
 tf.interface[10]=1;tf.interface[11]=4;tf.interface[12]=1;tf.interface[14]=1;tf.interface[16]=4;tf.interface[21]=0xf9;tf.interface[28]=0x40;tf.samplerQuery[0]=2;tf.samplerQuery[1]=3;
 auto tvs=translate_spirv(tv),tfs=translate_spirv(tf);if(tvs==vs||tfs==fs)return 6;
 tf.interface[21]=0;try{translate_spirv(tf);return 7;}catch(const std::exception&){}

 if(vs[0]!=0x07230203||fs[0]!=0x07230203)return 1;
 f.literals[0]=0x3c000000u;if(fs==translate_spirv(f))return 2;
 f.primary[1]|=1ull<<56;try{translate_spirv(f);return 3;}catch(const UsseUnsupported& e){if(e.opcode!=7||e.index!=1||std::string(e.what()).find("0x")!=std::string::npos)return 13;std::cout<<e.what()<<"\n";}
 if(argc==2){
  auto cache=std::filesystem::path(argv[1])/"test-shader-cache";
  std::filesystem::remove_all(cache);bool hit=false;
  if(cached_spirv(v,cache,hit)!=vs||hit)return 8;
  if(cached_spirv(v,cache,hit)!=vs||!hit)return 9;
  for(auto& item:std::filesystem::directory_iterator(cache)){std::ofstream corrupt(item.path(),std::ios::binary|std::ios::trunc);corrupt<<"bad";}
  if(cached_spirv(v,cache,hit)!=vs||hit)return 10;
  if(cached_spirv(tv,cache,hit)!=tvs||hit)return 11;
  if(cached_spirv(tv,cache,hit)!=tvs||!hit)return 12;
  std::filesystem::remove_all(cache);
  std::string path=argv[1];for(auto [name,data]:{std::pair{"guest.vert.spv",&vs},std::pair{"guest.frag.spv",&fs},std::pair{"texture.vert.spv",&tvs},std::pair{"texture.frag.spv",&tfs}}){std::ofstream out(path+"/"+name,std::ios::binary);out.write(reinterpret_cast<const char*>(data->data()),data->size()*4);if(!out)return 4;}}
 std::cout<<"USSE VMOV fields -> SPIR-V (vertex input / literal fragment), mutation and rejection tests passed\n";
}
