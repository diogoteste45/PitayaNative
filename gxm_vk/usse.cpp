#include "usse.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <initializer_list>
#include <sstream>
#include <iomanip>
namespace pitaya::gxm {
namespace {
struct Writer{
 std::vector<uint32_t> w{0x07230203,0x00010000,0,0,0};uint32_t next=1;
 uint32_t id(){return next++;}
 void op(uint16_t code,std::initializer_list<uint32_t> args){w.push_back((uint32_t(args.size()+1)<<16)|code);w.insert(w.end(),args);}
 std::vector<uint32_t> finish(){w[3]=next;return std::move(w);}
};
unsigned field(uint64_t x,unsigned bit,unsigned n){return unsigned((x>>bit)&((1ull<<n)-1));}
[[noreturn]] void bad(size_t pc,uint64_t word,const char* why){char b[160];std::snprintf(b,sizeof b,"USSE word %zu 0x%016llx: %s",pc,(unsigned long long)word,why);throw std::runtime_error(b);}
float half(uint16_t bits){unsigned exp=(bits>>10)&31,frac=bits&1023;float v=exp==31?(frac?NAN:INFINITY):exp==0?std::ldexp(float(frac),-24):std::ldexp(float(frac+1024),int(exp)-25);return bits&0x8000?-v:v;}
std::vector<uint32_t> shader(bool fragment,const std::array<float,4>& color){
 Writer s;auto main=s.id(),voidType=s.id(),fn=s.id(),f=s.id(),vec=s.id(),outPtr=s.id(),out=s.id();auto inPtr=fragment?0:s.id(),in=fragment?0:s.id();
 s.op(17,{1});s.op(14,{0,1}); // Shader; Logical GLSL450
 if(fragment)s.op(15,{4,main,0x6e69616d,0,out});else s.op(15,{0,main,0x6e69616d,0,in,out});
 if(fragment){s.op(16,{main,7});s.op(71,{out,30,0});}
 else{s.op(71,{in,30,0});s.op(71,{out,11,0});}
 s.op(19,{voidType});s.op(33,{fn,voidType});s.op(22,{f,32});s.op(23,{vec,f,4});s.op(32,{outPtr,3,vec});s.op(59,{outPtr,out,3});
 uint32_t value=0;
 if(fragment){std::array<uint32_t,4> c{};for(unsigned i=0;i<4;++i){c[i]=s.id();s.op(43,{f,c[i],std::bit_cast<uint32_t>(color[i])});}value=s.id();s.op(44,{vec,value,c[0],c[1],c[2],c[3]});}
 else{s.op(32,{inPtr,1,vec});s.op(59,{inPtr,in,1});}
 s.op(54,{voidType,main,0,fn});s.op(248,{s.id()});if(!fragment){value=s.id();s.op(61,{vec,value,in});}
 s.op(62,{out,value});s.op(253,{});s.op(56,{});return s.finish();
}
}
static std::vector<uint32_t> translate_impl(const Program& p){
 bool frag=p.flags&1;
 if(!p.secondary.empty())throw std::runtime_error("USSE secondary programs unsupported");
 if(frag){if(!p.parameters.empty())throw std::runtime_error("USSE fragment inputs/uniforms unsupported");}
 else {if(p.parameters.size()!=1||p.parameters[0].category!=0||p.parameters[0].type!=0||p.parameters[0].components!=4||p.parameters[0].resource!=0||p.parameters[0].arraySize!=1)throw std::runtime_error("USSE vertex interface requires PA0 float4");}
 bool phase=false,moved=false,emit=false,ended=false;std::array<float,4> color{};
 for(size_t i=0;i<p.primary.size();++i){auto w=p.primary[i];
   if(ended)bad(i,w,"instruction after END");
   if(w==0xfa44070000000000ull&&!phase&&!moved){phase=true;continue;}
   if((w&~((1ull<<43)|(1ull<<50)))==(0xf800094000000000ull&~((1ull<<43)|(1ull<<50)))){if(w&(1ull<<50))ended=true;continue;}
   if(w==0xfb275000a0200000ull&&!frag&&moved&&!emit){emit=true;ended=true;continue;}
   if((w>>59)!=7||!phase||moved)bad(i,w,"unsupported opcode or phase");
   // VMOV fields from public USSE research; reject predication, conditional
   // moves, extensions, unsupported swizzles and control modes.
   unsigned pred=field(w,56,3),dtype=field(w,40,3),repeat=field(w,44,2),mask=field(w,24,4),sw=field(w,35,4),dest=field(w,32,2),src=field(w,30,2),dn=field(w,18,6),sn=field(w,6,6);
   constexpr uint64_t known=(0x1full<<59)|(1ull<<55)|(1ull<<50)|(3ull<<44)|(1ull<<43)|(7ull<<40)|(15ull<<35)|(3ull<<32)|(3ull<<30)|(15ull<<24)|(63ull<<18)|(63ull<<6);
   if((w&~known)||pred||sw!=4||dn||sn)bad(i,w,"unsupported VMOV fields");
   if(!frag){if(dtype!=5||repeat!=1||mask!=3||dest!=1||src!=2||!p.literals.empty())bad(i,w,"unsupported vertex VMOV");
     if(w&(1ull<<50))bad(i,w,"vertex VMOV cannot terminate before EMIT");
   }else{
     if(dtype!=4||repeat||mask!=5||dest!=2||src!=3||p.literals.size()!=2||!p.literals.contains(0)||!p.literals.contains(1))bad(i,w,"unsupported fragment VMOV");
     for(unsigned j=0;j<4;++j)color[j]=half(uint16_t(p.literals.at(j/2)>>(16*(j&1))));
     if(w&(1ull<<50))ended=true;
   }moved=true;
 }
 if(!phase||!moved||(!frag&&!emit))throw std::runtime_error("incomplete USSE shader");
 return shader(frag,color);
}
std::vector<uint32_t> translate_spirv(const Program& p){
 try{return translate_impl(p);}catch(const std::exception& e){
  std::ostringstream out;out<<e.what()<<"; USSE dump (max 64 words per stream)"<<std::hex<<std::setfill('0');
  for(auto* stream:{&p.primary,&p.secondary}){out<<(stream==&p.primary?" primary:":" secondary:");for(size_t i=0;i<stream->size()&&i<64;++i)out<<' '<<std::setw(16)<<(*stream)[i];if(stream->size()>64)out<<" ...";}
  throw std::runtime_error(out.str());
 }
}
}
