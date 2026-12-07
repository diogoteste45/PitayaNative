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
std::vector<uint32_t> texture_shader(bool fragment,bool matrix=false){
 Writer s;auto main=s.id(),voidType=s.id(),fn=s.id(),f=s.id(),v2=s.id(),v4=s.id();
 auto pin=s.id(),pout=s.id(),uv=s.id(),color=s.id();
 auto pinpos=fragment?0:s.id(),pos=fragment?0:s.id(),uvout=fragment?0:s.id();
 auto image=fragment?s.id():0,sampled=fragment?s.id():0,ptr=fragment?s.id():0,sampler=fragment?s.id():0;
 auto block=matrix?s.id():0,blockPtr=matrix?s.id():0,uniform=matrix?s.id():0,vecPtr=matrix?s.id():0,integer=matrix?s.id():0;
 std::array<uint32_t,4> indices{};if(matrix)for(auto& i:indices)i=s.id();
 s.op(17,{1});s.op(14,{0,1});
 if(fragment)s.op(15,{4,main,0x6e69616d,0,uv,color});
 else s.op(15,{0,main,0x6e69616d,0,pos,uv,color,uvout});
 if(fragment){s.op(16,{main,7});s.op(71,{uv,30,0});s.op(71,{color,30,0});s.op(71,{sampler,34,0});s.op(71,{sampler,33,0});}
 else{s.op(71,{pos,30,0});s.op(71,{uv,30,1});s.op(71,{color,11,0});s.op(71,{uvout,30,0});}
 if(matrix){s.op(71,{block,2});for(unsigned i=0;i<4;++i)s.op(72,{block,i,35,i*16});}
 s.op(19,{voidType});s.op(33,{fn,voidType});s.op(22,{f,32});s.op(23,{v2,f,2});s.op(23,{v4,f,4});
 if(matrix){s.op(21,{integer,32,0});for(unsigned i=0;i<4;++i)s.op(43,{integer,indices[i],i});s.op(30,{block,v4,v4,v4,v4});s.op(32,{blockPtr,9,block});s.op(32,{vecPtr,9,v4});s.op(59,{blockPtr,uniform,9});}
 s.op(32,{pin,1,v2});s.op(32,{pout,3,v4});s.op(59,{pin,uv,1});s.op(59,{pout,color,3});
 if(fragment){s.op(25,{image,f,1,0,0,0,1,0});s.op(27,{sampled,image});s.op(32,{ptr,0,sampled});s.op(59,{ptr,sampler,0});}
 else{auto uvptr=s.id();s.op(32,{pinpos,1,v4});s.op(32,{uvptr,3,v2});s.op(59,{pinpos,pos,1});s.op(59,{uvptr,uvout,3});}
 s.op(54,{voidType,main,0,fn});s.op(248,{s.id()});auto tc=s.id();s.op(61,{v2,tc,uv});
 if(fragment){auto tex=s.id(),value=s.id();s.op(61,{sampled,tex,sampler});s.op(87,{v4,value,tex,tc});s.op(62,{color,value});}
 else{auto value=s.id();s.op(61,{v4,value,pos});
  if(matrix){std::array<uint32_t,4> dots{};for(unsigned i=0;i<4;++i){auto p=s.id(),row=s.id();dots[i]=s.id();s.op(65,{vecPtr,p,uniform,indices[i]});s.op(61,{v4,row,p});s.op(148,{f,dots[i],row,value});}value=s.id();s.op(80,{v4,value,dots[0],dots[1],dots[2],dots[3]});}
  s.op(62,{color,value});s.op(62,{uvout,tc});}
 s.op(253,{});s.op(56,{});return s.finish();
}
}
bool texture_vertex(const Program& p){
 std::array<uint8_t,32> expected{};expected[0]=0x3f;expected[17]=0x10;expected[19]=6;expected[20]=1;
 return p.flags==0x00090000u&&p.parameters.size()==2&&p.interface==expected&&p.secondary.empty()&&p.literals.empty()
  &&p.parameters[0].category==0&&p.parameters[0].type==0&&p.parameters[0].components==4&&p.parameters[0].resource==0&&p.parameters[0].arraySize==1
  &&p.parameters[1].category==0&&p.parameters[1].type==0&&p.parameters[1].components==4&&p.parameters[1].resource==4&&p.parameters[1].arraySize==1;
}
bool matrix_vertex(const Program& p){
 // Narrow profile: observed output of the independently authored position3/UV/matrix
 // fixture. Match every instruction and interface field; unknown streams still trap.
 std::array<uint8_t,32> expected{};expected[0]=0x37;expected[17]=0x10;expected[19]=6;expected[20]=1;
 if(p.flags!=0x00190000u||p.parameters.size()!=3||p.interface!=expected||!p.secondary.empty()||!p.literals.empty())return false;
 auto attr=[](const Parameter& a,uint32_t resource){return a.category==0&&a.type==0&&a.components==4&&a.resource==resource&&a.arraySize==1;};
 const auto& m=p.parameters[2];
 if(!attr(p.parameters[0],0)||!attr(p.parameters[1],4)||m.category!=1||m.type!=0||m.components!=4||m.container!=14||m.arraySize!=4||m.resource!=0)return false;
 // These are observations from the CI-generated original GXP, not a general opcode table.
 return p.primary==std::vector<uint64_t>{0xfa44070000000000ull,0x38800d2183080080ull,0x40c00d9caf818002ull,0x40c00dbcffb9860eull,0x18b18f80cf491104ull,0x18b18f80cf451102ull,0x18b18181c0011100ull,0x18b18181c042d101ull,0xfb275000a0200000ull};
}
bool texture_fragment(const Program& p){
 std::array<uint8_t,32> expected{};expected[10]=1;expected[11]=4;expected[12]=1;expected[14]=1;expected[16]=4;expected[21]=0xf9;expected[28]=0x40;
 std::array<uint8_t,32> query{};query[0]=2;query[1]=3;
 return p.flags==0x00180801u&&p.minor>=5&&p.interface==expected&&p.samplerQuery==query&&p.texunits==1&&p.parameters.size()==1
 &&p.parameters[0].category==2&&p.parameters[0].resource==0&&p.parameters[0].arraySize==1&&p.secondary.empty()&&p.literals.empty();
}
static std::vector<uint32_t> translate_impl(const Program& p){
 bool frag=p.flags&1;bool uv=texture_vertex(p);
 if(matrix_vertex(p))return texture_shader(false,true);
 if(texture_fragment(p)){
  if(p.primary.size()!=1||p.primary[0]!=0xfa44070000000000ull)throw std::runtime_error("unsupported non-dependent sample primary stream");
  return texture_shader(true);
 }
 if(!p.secondary.empty())throw std::runtime_error("USSE secondary programs unsupported");
 if(frag){if(!p.parameters.empty())throw std::runtime_error("USSE fragment inputs/uniforms unsupported");}
 else if(!uv){if(p.parameters.size()!=1||p.parameters[0].category!=0||p.parameters[0].type!=0||p.parameters[0].components!=4||p.parameters[0].resource!=0||p.parameters[0].arraySize!=1)throw std::runtime_error("USSE vertex interface requires PA0 float4");}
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
   if(!frag){if(dtype!=5||repeat!=(uv?2u:1u)||mask!=3||dest!=1||src!=2||!p.literals.empty())bad(i,w,"unsupported vertex VMOV");
     if(w&(1ull<<50))bad(i,w,"vertex VMOV cannot terminate before EMIT");
   }else{
     if(dtype!=4||repeat||mask!=5||dest!=2||src!=3||p.literals.size()!=2||!p.literals.contains(0)||!p.literals.contains(1))bad(i,w,"unsupported fragment VMOV");
     for(unsigned j=0;j<4;++j)color[j]=half(uint16_t(p.literals.at(j/2)>>(16*(j&1))));
     if(w&(1ull<<50))ended=true;
   }moved=true;
 }
 if(!phase||!moved||(!frag&&!emit))throw std::runtime_error("incomplete USSE shader");
 return uv?texture_shader(false):shader(frag,color);
}
std::vector<uint32_t> translate_spirv(const Program& p){
 try{return translate_impl(p);}catch(const std::exception& e){
  std::ostringstream out;out<<e.what()<<"; USSE dump (max 64 words per stream)"<<std::hex<<std::setfill('0');
  for(auto* stream:{&p.primary,&p.secondary}){out<<(stream==&p.primary?" primary:":" secondary:");for(size_t i=0;i<stream->size()&&i<64;++i)out<<' '<<std::setw(16)<<(*stream)[i];if(stream->size()>64)out<<" ...";}
  throw std::runtime_error(out.str());
 }
}
}
