#include "gxp.hpp"
#include "usse.hpp"
#include "secondary_ir.hpp"
#include "sample_ir.hpp"
#include "primary_ir.hpp"
#include "shader_cache.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <exception>
#include <cstring>
using namespace pitaya::gxm;
int main(int argc,char** argv){
 if(argc!=2&&argc!=3){std::cerr<<"usage: pitaya-gxp-audit <local plaintext file> [private-cache-dir]\n";return 2;}
 std::ifstream f(argv[1],std::ios::binary|std::ios::ate);
 if(!f){std::cerr<<"cannot read local input\n";return 2;}
 auto n=f.tellg();if(n<0||n>512ll*1024*1024){std::cerr<<"input size limit\n";return 2;}
 std::vector<uint8_t> bytes(static_cast<size_t>(n));f.seekg(0);
 if(!f.read(reinterpret_cast<char*>(bytes.data()),n)){std::cerr<<"read failed\n";return 2;}
 unsigned total=0,translated=0,secondary=0,decoded=0,prepared=0,samples=0,samplesDecoded=0;
 auto describe=[&](const Program& p,unsigned ordinal,uint32_t size,const char* reason,PrimaryFailure why){
   std::cout<<"shader_rejected ordinal="<<ordinal<<" stage="<<((p.flags&1)?"fragment":"vertex")<<" bytes="<<size<<" flags="<<p.flags<<" primary_count="<<p.primary.size()<<" secondary_count="<<p.secondary.size()<<" default_uniform_words="<<p.defaultUniformWords<<" reason="<<reason<<" instruction="<<why.instruction<<" check="<<why.sourceLine;
   if(why.instruction<p.primary.size())std::cout<<" opcode_class="<<(p.primary[why.instruction]>>59);
   if(why.registerBank>=0)std::cout<<" register_bank="<<why.registerBank<<" register_word="<<why.registerWord;
   std::cout<<"\\n";
 };
 std::map<std::string,unsigned> blocked;
 std::map<std::pair<size_t,unsigned>,unsigned> primaryFailures;
 for(size_t i=0;i+156<=bytes.size();++i){
   if(std::memcmp(bytes.data()+i,"GXP\0",4))continue;
   Program p{};try{p=parse_gxp(std::span(bytes).subspan(i));}catch(const std::exception&){continue;}
   ++total;
   if(!p.secondary.empty()){
     ++secondary;
     try{(void)decode_secondary(p.secondary);++decoded;}catch(const std::exception&){}
     try{(void)prepare_secondary_uniforms(p);++prepared;}catch(const std::exception&){}
   }
   for(auto w:p.primary)if((w>>59)==28){++samples;if(decode_dependent_sample(p,w))++samplesDecoded;}
   try{(void)translate_spirv(p);++translated;}
   catch(const UsseContextUnsupported& e){++blocked[context_name(e.category)];PrimaryFailure why;if(e.category==UsseContext::secondary_program&&!lower_primary_fragment(p,&why))++primaryFailures[{why.instruction,why.sourceLine}];describe(p,total,uint32_t(bytes[i+8])|(uint32_t(bytes[i+9])<<8)|(uint32_t(bytes[i+10])<<16)|(uint32_t(bytes[i+11])<<24),context_name(e.category),why);}
   catch(const UsseUnsupported& e){++blocked["opcode_class_"+std::to_string(e.opcode)];describe(p,total,uint32_t(bytes[i+8])|(uint32_t(bytes[i+9])<<8)|(uint32_t(bytes[i+10])<<16)|(uint32_t(bytes[i+11])<<24),"opcode",{e.index,0});}
   catch(const std::exception&){++blocked["other"];}
 }
 std::cout<<"gxp_candidates="<<total<<"\ntranslated="<<translated<<"\nsecondary_total="<<secondary
          <<"\nsecondary_decoded="<<decoded<<"\nsecondary_prepared="<<prepared<<"\n";
 std::cout<<"dependent_samples="<<samples<<"\ndependent_samples_decoded="<<samplesDecoded<<"\n";
 for(auto [k,v]:blocked)std::cout<<"blocked_"<<k<<"="<<v<<"\n";
 for(auto [k,v]:primaryFailures)std::cout<<"primary_failure_pc_"<<k.first<<"_check_"<<k.second<<"="<<v<<"\n";
 if(argc==3){auto warm=warm_shader_cache(bytes,argv[2]);std::cout<<"cache_warm_translated="<<warm.translated<<"\ncache_warm_hits="<<warm.hits<<"\ncache_warm_limited="<<warm.limited<<"\n";}
 return total?0:1;
}
