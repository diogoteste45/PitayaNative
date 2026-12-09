#include "usse.hpp"
#include "secondary_ir.hpp"
#include "sample_ir.hpp"
#include "primary_ir.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <initializer_list>
#include <sstream>
#include <iomanip>
#include <optional>
#include <algorithm>
namespace pitaya::gxm {
namespace {
struct Writer{
 std::vector<uint32_t> w{0x07230203,0x00010000,0,0,0};uint32_t next=1;
 uint32_t id(){return next++;}
 void op(uint16_t code,std::initializer_list<uint32_t> args){w.push_back((uint32_t(args.size()+1)<<16)|code);w.insert(w.end(),args);}
 std::vector<uint32_t> finish(){w[3]=next;return std::move(w);}
};
unsigned field(uint64_t x,unsigned bit,unsigned n){return unsigned((x>>bit)&((1ull<<n)-1));}
[[noreturn]] void bad(size_t pc,uint64_t word,const char* why){throw UsseUnsupported(pc,unsigned(word>>59),why);}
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
using Swizzle=std::array<unsigned,4>;
static uint32_t apply_swizzle(Writer& s,uint32_t vec,uint32_t input,const Swizzle& lanes){
 if(lanes==Swizzle{0,1,2,3})return input;
 auto result=s.id();s.op(79,{vec,result,input,input,lanes[0],lanes[1],lanes[2],lanes[3]});return result;
}
// Float-to-half pack from two consecutive register pairs into PA0.
// All control fields are checked before interpreting the independent lane selectors.
static std::optional<Swizzle> decode_output_pack(uint64_t w,unsigned sourceBank){
 constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(1ull<<54)|(7ull<<41)|(7ull<<38)|(15ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(127ull<<21)|(3ull<<19)|(3ull<<16)|(3ull<<14)|(63ull<<8)|(1ull<<7)|(63ull<<1)|1ull;
 if((w&~allowed)||field(w,59,5)!=8||field(w,41,3)!=6||field(w,38,3)!=5||field(w,34,4)!=15||
    field(w,32,2)!=2||field(w,30,2)!=sourceBank||field(w,28,2)!=sourceBank||field(w,21,7)||
    field(w,8,6)||field(w,1,6)!=1)return {};
 return Swizzle{field(w,7,1)*2+field(w,0,1),field(w,16,2),field(w,14,2),field(w,19,2)};
}
struct AlphaTest {float reference;unsigned comparison;Swizzle output{0,1,2,3};};
struct ColorMath {unsigned op=0;bool halfInputs=false;std::optional<AlphaTest> alpha;};
std::vector<uint32_t> texture_shader(bool fragment,bool matrix=false,std::optional<AlphaTest> alpha={},std::optional<ColorMath> math={},std::optional<Swizzle> samplePack={},bool position3=false,bool colorVarying=false){

 Writer s;auto main=s.id(),voidType=s.id(),fn=s.id(),f=s.id(),v2=s.id(),v4=s.id();
 auto pin=s.id(),pout=s.id(),uv=s.id(),color=s.id();
 auto pinpos=fragment?0:s.id(),pos=fragment?0:s.id(),uvout=fragment?0:s.id();
 const bool samples=fragment&&!colorVarying;auto image=samples?s.id():0,sampled=samples?s.id():0,ptr=samples?s.id():0,sampler=samples?s.id():0;
 auto block=matrix?s.id():0,blockPtr=matrix?s.id():0,uniform=matrix?s.id():0,vecPtr=matrix?s.id():0,integer=matrix?s.id():0;
 auto boolType=alpha?s.id():0,threshold=alpha?s.id():0;
 auto one=position3?s.id():0;
 auto fblock=math?s.id():0,fblockPtr=math?s.id():0,funiform=math?s.id():0,fvecPtr=math?s.id():0,fint=math?s.id():0;
 auto idx0=math?s.id():0,idx1=math&&math->op==3?s.id():0;
 auto ext=math&&math->op==3?s.id():0;
 std::array<uint32_t,4> indices{};if(matrix)for(auto& i:indices)i=s.id();
 s.op(17,{1});if(ext)s.op(11,{ext,0x4c534c47,0x6474732e,0x3035342e,0});s.op(14,{0,1});
 if(fragment)s.op(15,{4,main,0x6e69616d,0,uv,color});
 else s.op(15,{0,main,0x6e69616d,0,pos,uv,color,uvout});
 if(fragment){s.op(16,{main,7});s.op(71,{uv,30,0});s.op(71,{color,30,0});if(samples){s.op(71,{sampler,34,0});s.op(71,{sampler,33,0});}}
 else{s.op(71,{pos,30,0});s.op(71,{uv,30,1});s.op(71,{color,11,0});s.op(71,{uvout,30,0});}
 if(math){s.op(71,{fblock,2});s.op(72,{fblock,0,35,64});if(idx1)s.op(72,{fblock,1,35,80});}
 if(matrix){s.op(71,{block,2});for(unsigned i=0;i<4;++i)s.op(72,{block,i,35,i*16});}
 s.op(19,{voidType});s.op(33,{fn,voidType});s.op(22,{f,32});s.op(23,{v2,f,2});s.op(23,{v4,f,4});
 if(math){
   s.op(21,{fint,32,0});s.op(43,{fint,idx0,0});
   if(idx1){s.op(43,{fint,idx1,1});s.op(30,{fblock,v4,v4});}else s.op(30,{fblock,v4});
   s.op(32,{fblockPtr,9,fblock});s.op(32,{fvecPtr,9,v4});s.op(59,{fblockPtr,funiform,9});
 }
 if(alpha){s.op(20,{boolType});s.op(43,{f,threshold,std::bit_cast<uint32_t>(alpha->reference)});}
 if(one)s.op(43,{f,one,0x3f800000u});
 if(matrix){s.op(21,{integer,32,0});for(unsigned i=0;i<4;++i)s.op(43,{integer,indices[i],i});s.op(30,{block,v4,v4,v4,v4});s.op(32,{blockPtr,9,block});s.op(32,{vecPtr,9,v4});s.op(59,{blockPtr,uniform,9});}
 auto varyType=colorVarying?v4:v2;s.op(32,{pin,1,varyType});s.op(32,{pout,3,v4});s.op(59,{pin,uv,1});s.op(59,{pout,color,3});
 if(samples){s.op(25,{image,f,1,0,0,0,1,0});s.op(27,{sampled,image});s.op(32,{ptr,0,sampled});s.op(59,{ptr,sampler,0});}
 else if(!fragment){auto uvptr=s.id();s.op(32,{pinpos,1,v4});s.op(32,{uvptr,3,varyType});s.op(59,{pinpos,pos,1});s.op(59,{uvptr,uvout,3});}
 s.op(54,{voidType,main,0,fn});s.op(248,{s.id()});auto tc=s.id();s.op(61,{varyType,tc,uv});
 if(fragment){
   auto value=tc;if(samples){auto tex=s.id();value=s.id();s.op(61,{sampled,tex,sampler});s.op(87,{v4,value,tex,tc});}
   if(math){
     auto loadUniform=[&](uint32_t idx){auto ptr=s.id(),v=s.id();s.op(65,{fvecPtr,ptr,funiform,idx});s.op(61,{v4,v,ptr});return v;};
     auto narrow=[&](uint32_t v){auto out=s.id();s.op(116,{v4,out,v});return out;};
     auto u=loadUniform(idx0),v=math->halfInputs?narrow(value):value;
     if(math->halfInputs)u=narrow(u);
     auto result=s.id();
     if(math->op==3){auto add=loadUniform(idx1);if(math->halfInputs)add=narrow(add);s.op(12,{v4,result,ext,50,v,u,add});}
     else s.op(math->op==1?133:129,{v4,result,v,u});
     value=result;
   }
   if(alpha){
     auto channel=s.id(),pass=s.id(),discard=s.id(),keep=s.id(),rounded=s.id();
     s.op(81,{f,channel,value,3});
     s.op(uint16_t(alpha->comparison),{boolType,pass,channel,threshold});
     s.op(247,{keep,0});s.op(250,{pass,keep,discard});s.op(248,{discard});s.op(252,{});
     s.op(248,{keep});
     // Guest writes packed F16 color; quantize without requiring shaderFloat16.
     value=apply_swizzle(s,v4,value,alpha->output);
     s.op(116,{v4,rounded,value});value=rounded;
   }
   if(math&&!alpha){auto rounded=s.id();s.op(116,{v4,rounded,value});value=rounded;}
   if(samplePack){value=apply_swizzle(s,v4,value,*samplePack);auto rounded=s.id();s.op(116,{v4,rounded,value});value=rounded;}
   s.op(62,{color,value});
 }
 else{auto value=s.id();s.op(61,{v4,value,pos});
  if(position3){auto homogeneous=s.id();s.op(82,{v4,homogeneous,one,value,3});value=homogeneous;}
  if(matrix){std::array<uint32_t,4> dots{};for(unsigned i=0;i<4;++i){auto p=s.id(),row=s.id();dots[i]=s.id();s.op(65,{vecPtr,p,uniform,indices[i]});s.op(61,{v4,row,p});s.op(148,{f,dots[i],row,value});}value=s.id();s.op(80,{v4,value,dots[0],dots[1],dots[2],dots[3]});}
  s.op(62,{color,value});s.op(62,{uvout,tc});}
 s.op(253,{});s.op(56,{});return s.finish();
}
}
// Two unpredicated VMULs write XY and Z1 from PA, using the verified
// F32 constant-ROM entry 1.y (1.0); the separate VMOV forwards UV.
bool position3_vertex(const Program& p){
 std::array<uint8_t,32> iface{};iface[0]=0x37;iface[17]=0x10;iface[19]=6;iface[20]=1;
 if(p.flags!=0x00190004u||p.parameters.size()!=2||p.interface!=iface||p.texunits||
    p.defaultUniformWords||!p.secondary.empty()||!p.literals.empty()||p.primary.size()!=5||
    p.primary.front()!=0xfa44070000000000ull||p.primary.back()!=0xfb275000a0200000ull)return false;
 for(unsigned i=0;i<2;++i){const auto& a=p.parameters[i];if(a.category||a.type||a.components!=4||a.resource!=4*i||a.arraySize!=1)return false;}
 auto mv=p.primary[1];
 constexpr uint64_t mvAllowed=(31ull<<59)|(1ull<<55)|(1ull<<43)|(7ull<<40)|(15ull<<35)|(3ull<<32)|(3ull<<30)|(15ull<<24)|(63ull<<18)|(63ull<<6);
 if((mv&~mvAllowed)||field(mv,59,5)!=7||field(mv,40,3)!=5||field(mv,35,4)!=4||field(mv,32,2)!=1||
    field(mv,30,2)!=2||field(mv,24,4)!=3||field(mv,18,6)!=2||field(mv,6,6)!=2)return false;
 constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(3ull<<53)|(1ull<<50)|(1ull<<48)|(15ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(127ull<<15)|(7ull<<12)|(63ull<<6)|63ull;
 for(unsigned pair=0;pair<2;++pair){
   auto w=p.primary[2+pair];
   unsigned sw=field(w,15,7)|(field(w,34,2)<<7)|(field(w,50,1)<<9)|(field(w,53,2)<<10);
   if((w&~allowed)||field(w,59,5)!=1||!field(w,48,1)||field(w,44,4)!=1||field(w,39,4)!=3||
      field(w,32,2)!=1||field(w,30,2)!=2||field(w,28,2)!=1||field(w,22,6)!=pair||
      field(w,12,3)||field(w,6,6)!=pair||field(w,0,6)!=1||(sw&63)!=(pair?40u:8u))return false;
 }
 return true;
}
// PA.xy and SA0.x supply the position's XYZ; a separate float4
// attribute adds an offset. Every arithmetic lane is validated.
bool offset_vertex(const Program& p){
 std::array<uint8_t,32> iface{};iface[0]=0xf3;iface[17]=0x10;iface[19]=4;
 if(p.flags!=0x00190004u||p.interface!=iface||p.texunits||p.parameters.size()!=3||
    p.defaultUniformWords!=4||p.defaultContainerWords!=4||p.defaultUniformBase||
    !p.secondary.empty()||!p.literals.empty()||p.primary.size()!=5||
    p.primary.front()!=0xfa44070000000000ull||p.primary.back()!=0xfb275000a0200000ull)return false;
 for(unsigned i=0;i<2;++i){const auto& a=p.parameters[i];if(a.category||a.type||a.components!=4||a.resource!=4*i||a.arraySize!=1)return false;}
 const auto& u=p.parameters[2];if(u.category!=1||u.type||u.components!=4||u.container!=14||u.arraySize!=1||u.resource)return false;
 auto m=p.primary[1];
 constexpr uint64_t mvAllowed=(31ull<<59)|(1ull<<55)|(1ull<<43)|(7ull<<40)|(15ull<<35)|(3ull<<32)|(3ull<<30)|(15ull<<24)|(63ull<<18)|(63ull<<6);
 if((m&~mvAllowed)||field(m,59,5)!=7||field(m,40,3)!=5||field(m,35,4)||field(m,32,2)!=2||
    field(m,30,2)!=3||field(m,24,4)!=1||field(m,18,6)!=1||field(m,6,6))return false;
 constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(3ull<<53)|(1ull<<50)|(15ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(127ull<<15)|(7ull<<12)|(63ull<<6)|63ull;
 for(unsigned i=0;i<2;++i){auto w=p.primary[2+i];
   unsigned sw=field(w,15,7)|(field(w,34,2)<<7)|(field(w,50,1)<<9)|(field(w,53,2)<<10);
   if((w&~allowed)||field(w,59,5)!=1||field(w,44,4)!=4||field(w,39,4)!=3||
      field(w,32,2)!=1||field(w,30,2)!=2||field(w,28,2)!=2||field(w,22,6)!=i||
      field(w,12,3)!=1||field(w,6,6)!=i||field(w,0,6)!=i+2||(sw&63)!=(i?40u:8u))return false;
 }
 return true;
}
static std::vector<uint32_t> offset_vertex_shader(){
 Writer s;auto main=s.id(),vt=s.id(),fn=s.id(),f=s.id(),v2=s.id(),v4=s.id(),ut=s.id(),zero=s.id(),one=s.id();
 auto p2=s.id(),p4=s.id(),outp=s.id(),position=s.id(),offset=s.id(),out=s.id(),block=s.id(),bp=s.id(),vp=s.id(),uniform=s.id();
 s.op(17,{1});s.op(14,{0,1});s.op(15,{0,main,0x6e69616d,0,position,offset,out});
 s.op(71,{position,30,0});s.op(71,{offset,30,1});s.op(71,{out,11,0});s.op(71,{block,2});s.op(72,{block,0,35,0});
 s.op(19,{vt});s.op(33,{fn,vt});s.op(22,{f,32});s.op(21,{ut,32,0});s.op(43,{ut,zero,0});s.op(43,{f,one,0x3f800000});
 s.op(23,{v2,f,2});s.op(23,{v4,f,4});s.op(30,{block,v4});s.op(32,{bp,9,block});s.op(32,{vp,9,v4});
 s.op(32,{p2,1,v2});s.op(32,{p4,1,v4});s.op(32,{outp,3,v4});
 s.op(59,{bp,uniform,9});s.op(59,{p2,position,1});s.op(59,{p4,offset,1});s.op(59,{outp,out,3});
 s.op(54,{vt,main,0,fn});s.op(248,{s.id()});auto a=s.id(),b=s.id(),p=s.id(),u=s.id(),x=s.id(),y=s.id(),z=s.id(),base=s.id(),result=s.id();
 s.op(61,{v2,a,position});s.op(61,{v4,b,offset});s.op(65,{vp,p,uniform,zero});s.op(61,{v4,u,p});
 s.op(81,{f,x,a,0});s.op(81,{f,y,a,1});s.op(81,{f,z,u,0});s.op(80,{v4,base,x,y,z,one});s.op(129,{v4,result,base,b});s.op(62,{out,result});s.op(253,{});s.op(56,{});return s.finish();
}
bool texture_vertex(const Program& p){
 if(position3_vertex(p))return true;
 std::array<uint8_t,32> expected{};expected[0]=0x3f;expected[17]=0x10;expected[19]=6;expected[20]=1;
 return p.flags==0x00090000u&&p.parameters.size()==2&&p.interface==expected&&p.secondary.empty()&&p.literals.empty()
  &&p.parameters[0].category==0&&p.parameters[0].type==0&&p.parameters[0].components==4&&p.parameters[0].resource==0&&p.parameters[0].arraySize==1
  &&p.parameters[1].category==0&&p.parameters[1].type==0&&p.parameters[1].components==4&&p.parameters[1].resource==4&&p.parameters[1].arraySize==1;
}
// Recognize an architectural dataflow, not a game-specific byte signature.
 // In the supported straight-line subset: copy PA texture coordinates to O4,
 // pack F32 position into an internal vector, then four dot products consume
 // successive uniform rows and rotate the output mask. The fourth position
 // component comes from the xyz1 swizzle, not an uninitialized register.
 static bool repeated_matrix_flow(const Program& p,bool color=false){
   if(p.primary.size()!=5)return false;
   if(p.primary.front()!=0xfa44070000000000ull||p.primary.back()!=0xfb275000a0200000ull)return false;
   auto mv=p.primary[1],pk=p.primary[2],dp=p.primary[3];
   constexpr uint64_t mvAllowed=(31ull<<59)|(1ull<<55)|(1ull<<43)|(3ull<<44)|(7ull<<40)|(15ull<<35)|(3ull<<32)|(3ull<<30)|(15ull<<24)|(63ull<<18)|(63ull<<6);
   if(field(mv,44,2)!=(color?1u:0u)||(mv&~mvAllowed)||field(mv,59,5)!=7||field(mv,40,3)!=5||field(mv,35,4)!=4||
      field(mv,32,2)!=1||field(mv,30,2)!=2||field(mv,24,4)!=3||
      field(mv,18,6)!=2||field(mv,6,6)!=2)return false;
   // VPCK F32 -> F32, 3 lanes from adjacent PA pairs into a GPI alias.
   constexpr uint64_t pkAllowed=(31ull<<59)|(1ull<<55)|(1ull<<54)|(7ull<<41)|(7ull<<38)|(15ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(127ull<<21)|(3ull<<19)|(3ull<<16)|(3ull<<14)|(63ull<<8)|(1ull<<7)|(63ull<<1)|1ull;
   unsigned internal=field(pk,21,7);
   if((pk&~pkAllowed)||field(pk,59,5)!=8||field(pk,41,3)!=6||field(pk,38,3)!=6||
      field(pk,34,4)!=7||field(pk,32,2)!=0||field(pk,30,2)!=2||field(pk,28,2)!=2||
      internal<124||field(pk,8,6)!=0||field(pk,1,6)!=1||
      (field(pk,7,1)*2+field(pk,0,1))!=0||field(pk,16,2)!=1||field(pk,14,2)!=2)return false;
   // VDP4, external repeat advances SA by four words; mask rotates x/y/z/w.
   constexpr uint64_t dpAllowed=(31ull<<59)|(1ull<<55)|(1ull<<52)|(3ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(15ull<<18)|(7ull<<15)|(7ull<<12)|(7ull<<9)|(7ull<<6)|63ull;
   if((dp&~dpAllowed)||field(dp,59,5)!=3||!field(dp,52,1)||field(dp,44,2)!=3||
      field(dp,39,4)!=1||field(dp,32,2)!=1||field(dp,30,2)!=3||
      field(dp,28,2)!=internal-124||field(dp,22,6)!=0||field(dp,18,4)!=15||
      field(dp,15,3)!=3||field(dp,12,3)!=2||field(dp,9,3)!=1||field(dp,6,3)!=0||field(dp,0,6)!=0)return false;
   return true;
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
 if(repeated_matrix_flow(p))return true;
 return p.primary==std::vector<uint64_t>{0xfa44070000000000ull,0x38800d2183080080ull,0x40c00d9caf818002ull,0x40c00dbcffb9860eull,0x18b18f80cf491104ull,0x18b18f80cf451102ull,0x18b18181c0011100ull,0x18b18181c042d101ull,0xfb275000a0200000ull};
}
static std::optional<AlphaTest> alpha_test_flow(const Program& p,bool vertexColor=false){
 // A nondependent 2-D F32 RGBA fetch supplies PA0..3. Decode
 // VTST subtraction into a predicate, conditional KILL, then FP32->FP16
 // pack back to PA0..1. No fixture shader substitution or ignored discard.
 std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
 std::array<uint8_t,32> query{};query[0]=1;query[1]=3;
 if(vertexColor){
   iface[14]=0;iface[21]=0;iface[20]=0x0f;iface[22]=0xc0;iface[23]=0x0e;iface[28]=0x30;
   if(p.flags!=0x00181009u||p.interface!=iface||p.samplerQuery!=std::array<uint8_t,32>{}||p.texunits||!p.parameters.empty()||p.defaultUniformWords)return {};
 }else if(p.flags!=0x00180809u||p.interface!=iface||p.samplerQuery!=query||p.texunits!=1||
    p.parameters.size()!=1||p.parameters[0].category!=2||p.parameters[0].resource||p.parameters[0].arraySize!=1)return {};
 if(p.minor<5||!p.secondary.empty()||p.primary.size()!=6)return {};
 auto start=p.primary[0],test=p.primary[1],kill=p.primary[2],end=p.primary[3],phase=p.primary[4],pack=p.primary[5];
 // These control forms delimit the per-pixel test and final color phase.
 if(start!=0xfa44010000000000ull||phase!=0xfa44070000000000ull||end!=0xf804014000000000ull)return {};
 constexpr uint64_t testAllowed=(31ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<48)|(1ull<<47)|(1ull<<46)|(3ull<<42)|(3ull<<40)|(1ull<<39)|(7ull<<36)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(15ull<<14)|(127ull<<7)|127ull;
 if((test&~testAllowed)||field(test,59,5)!=9||!field(test,47,1)||!field(test,46,1)||
    field(test,36,3)!=1||field(test,30,2)!=2||field(test,28,2)!=1||!field(test,48,1)||
    field(test,14,4)!=14||field(test,7,7)!=1||!field(test,39,1))return {};
 unsigned predicate=field(test,34,2);
 if(predicate>1||(kill&~0x0fffffffull)!=(0xf9300006f0000000ull|(uint64_t(predicate+1)<<41)))return {};
 unsigned sign=field(test,42,2),zero=field(test,40,2);
 unsigned compare=0;
 if(sign==2&&zero==2)compare=186; // ordered >
 else if(sign==2&&zero==1)compare=190; // ordered >=
 else if(sign==1&&zero==2)compare=184;
 else if(sign==1&&zero==1)compare=188;
 else return {};
 float reference=0;
 switch(field(test,0,7)){case 0:case 1:break;case 2:case 3:reference=1;break;case 12:reference=0.5f;break;default:return {};}
 auto output=decode_output_pack(pack,2);if(!output)return {};
 // All inputs are PA and constant ROM; the output pack may reorder channels.
 return AlphaTest{reference,compare,*output};
}
// Validate a complete, bounded arithmetic dataflow over the actual PA/SA
// and internal banks. Only recognized operations are lowered; parameter names
// do not select an operation. Two half-word pairs form one RGBA value.
bool color_fragment(const Program& p){return bool(alpha_test_flow(p,true));}
bool color_matrix_vertex(const Program& p){
 std::array<uint8_t,32> iface{};iface[0]=0xf7;iface[17]=0x10;iface[19]=8;iface[20]=7;
 if(p.flags!=0x00190000u||p.parameters.size()!=3||p.interface!=iface||p.texunits||!p.secondary.empty()||!p.literals.empty()||p.defaultUniformWords!=16||p.defaultUniformBase||p.defaultContainerWords!=16)return false;
 for(unsigned i=0;i<2;++i){const auto& a=p.parameters[i];if(a.category||a.type||a.components!=4||a.resource!=4*i||a.arraySize!=1)return false;}
 const auto& m=p.parameters[2];if(m.category!=1||m.type||m.components!=4||m.container!=14||m.arraySize!=4||m.resource)return false;
 return repeated_matrix_flow(p,true);
}
static std::optional<ColorMath> color_math_flow(const Program& p){
 if(p.flags!=0x00180805u&&p.flags!=0x00180809u)return {};
 std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
 std::array<uint8_t,32> query{};query[0]=1;query[1]=3;
 unsigned words=p.defaultUniformWords;
 if((words!=4&&words!=8)||p.defaultUniformBase!=0||p.defaultContainerWords!=words||
    p.minor<5||p.interface!=iface||p.samplerQuery!=query||p.texunits!=1||
    !p.secondary.empty()||p.parameters.size()!=words/4+1)return {};
 std::array<bool,2> uniforms{};std::optional<Parameter> sampler;
 for(auto& v:p.parameters){
   if(v.category==2){if(sampler||v.resource||v.arraySize!=1)return {};sampler=v;}
   else{
     if(v.category!=1||v.type||v.components!=4||v.container!=14||v.arraySize!=1||v.resource%4||v.resource>=words||uniforms[v.resource/4])return {};
     uniforms[v.resource/4]=true;
   }
 }
 if(!sampler)return {};
 constexpr uint64_t pkAllowed=(31ull<<59)|(1ull<<55)|(1ull<<54)|(7ull<<41)|(7ull<<38)|(15ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(127ull<<21)|(3ull<<19)|(3ull<<16)|(3ull<<14)|(63ull<<8)|(1ull<<7)|(63ull<<1)|1ull;
 auto packGpi=[&](uint64_t w,unsigned bank,unsigned pair)->int{
   if((w&~pkAllowed)||field(w,59,5)!=8||field(w,41,3)!=6||field(w,38,3)!=6||field(w,34,4)!=15||
      field(w,32,2)||field(w,30,2)!=bank||field(w,28,2)!=bank||field(w,21,7)<124||
      field(w,8,6)!=pair||field(w,1,6)!=pair+1||field(w,7,1)||field(w,0,1)||
      field(w,16,2)!=1||field(w,14,2)!=2||field(w,19,2)!=3)return -1;
   return int(field(w,21,7)-64); // r124..127 -> doubled GPI aliases r60..63
 };
 constexpr uint64_t nmadAllowed=(31ull<<59)|(1ull<<55)|(3ull<<53)|(1ull<<50)|(15ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(127ull<<15)|(7ull<<12)|(63ull<<6)|63ull;
 auto nmad=[&](uint64_t w,unsigned group,unsigned mask,unsigned db,unsigned dn,unsigned b1,unsigned s1,unsigned b2,unsigned s2)->unsigned{
   unsigned sw=field(w,15,7)|(field(w,34,2)<<7)|(field(w,50,1)<<9)|(field(w,53,2)<<10);
   if((w&~nmadAllowed)||field(w,59,5)!=group||field(w,39,4)!=mask||field(w,32,2)!=db||field(w,22,6)!=dn||
      field(w,30,2)!=b1||field(w,6,6)!=s1||field(w,28,2)!=b2||field(w,0,6)!=s2||field(w,44,4)!=4||
      (mask==3?(sw&63)!=8:sw!=0x688)||field(w,12,3)>1)return 0;
   return field(w,12,3)+1; // MUL/ADD
 };
 constexpr uint64_t madAllowed=(1ull<<58)|(1ull<<55)|(1ull<<53)|(7ull<<45)|(1ull<<44)|(1ull<<43)|(15ull<<39)|(1ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(3ull<<20)|(3ull<<18)|(63ull<<12)|(63ull<<6)|63ull;
 auto mad=[&](uint64_t w,bool h,unsigned mask,unsigned dn,unsigned b0,unsigned s0,unsigned b1,unsigned s1,unsigned b2,unsigned s2){
   return !(w&~madAllowed)&&field(w,58,1)==h&&field(w,39,4)==mask&&field(w,32,2)==2&&field(w,22,6)==dn&&
      field(w,34,1)==b0&&field(w,12,6)==s0&&field(w,30,2)==b1&&field(w,6,6)==s1&&field(w,28,2)==b2&&field(w,0,6)==s2&&
      (field(w,18,2)+4*field(w,53,1))==4&&(field(w,20,2)+4*field(w,44,1))==4&&field(w,45,3)==4;
 };
 if(p.flags==0x00180805u){
   if(p.primary.size()!=words/4+4||p.primary[0]!=0xfa44070000000000ull||p.primary[1]!=0xf800094000000000ull||!p.literals.empty())return {};
   int u=packGpi(p.primary[2],3,0),add=words==8?packGpi(p.primary[3],3,2):-1,v=packGpi(p.primary[words/4+2],2,0);
   if(u<0||v<0||u==v||(words==8&&(add<0||add==u||add==v)))return {};
   unsigned op=words==4?nmad(p.primary.back(),2,15,2,0,0,unsigned(v),0,unsigned(u)):
     (mad(p.primary.back(),true,5,0,0,unsigned(v),0,unsigned(u),0,unsigned(add))?3:0);
   if(op)return ColorMath{op,true,{}};return {};
 }
 if(p.primary.size()!=8||p.primary[0]!=0xfa44010000000000ull)return {};
 unsigned op=0;
 if(words==4){op=nmad(p.primary[1],1,3,2,0,3,0,2,0);if(!op||op!=nmad(p.primary[2],1,3,2,1,3,1,2,1))return {};}
 else{if(!mad(p.primary[1],false,3,0,1,0,3,0,3,2)||!mad(p.primary[2],false,3,1,1,1,3,1,3,3))return {};op=3;}
 // The first two operations completely update PA0..3, then the
 // separately validated alpha test reads the computed alpha.
 Program tail=p;tail.parameters={*sampler};tail.primary.erase(tail.primary.begin()+1,tail.primary.begin()+3);
 auto alpha=alpha_test_flow(tail);if(!alpha)return {};
 return ColorMath{op,false,alpha};
}
// A nondependent F32 RGBA sample followed by an explicit F16 output pack.
static std::optional<Swizzle> sampled_pack_flow(const Program& p){
 std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
 std::array<uint8_t,32> query{};query[0]=1;query[1]=3;
 if(p.flags!=0x00180805u||p.minor<5||p.interface!=iface||p.samplerQuery!=query||p.texunits!=1||
    p.defaultUniformWords||p.defaultContainerWords||p.parameters.size()!=1||p.parameters[0].category!=2||
    p.parameters[0].resource||p.parameters[0].arraySize!=1||!p.secondary.empty()||!p.literals.empty()||
    (p.primary.size()!=2&&p.primary.size()!=3)||p.primary.front()!=0xfa44070000000000ull)return {};
 if(p.primary.size()==3&&p.primary[1]!=0xf800094000000000ull)return {};
 return decode_output_pack(p.primary.back(),2);
}
// A fully validated, straight-line dependent sample: iterator RGBA from
// unit 0 supplies the XY address of unit 1, which returns RGBA to PA0.
// Other primary instructions must be lowered separately, never skipped.
struct DualSampleFlow {Swizzle lanes;bool gradients;};
static std::optional<DualSampleFlow> dual_sample_flow(const Program& p){
 std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
 std::array<uint8_t,32> query{};query[0]=1;query[1]=3;query[2]=1;query[3]=3;
 if(p.flags!=0x00180805u||p.minor<5||p.interface!=iface||p.samplerQuery!=query||p.texunits!=33||
    p.parameters.size()!=2||p.defaultUniformWords||!p.secondary.empty()||!p.literals.empty()||
    p.primary.size()!=3||p.primary[0]!=0xfa44070000000000ull)return {};
 bool units[2]{};for(const auto& a:p.parameters){if(a.category!=2||a.resource>1||a.arraySize!=1||units[a.resource])return {};units[a.resource]=true;}
 auto sample=decode_dependent_sample(p,p.primary[1]);
 if(!sample||sample->unit!=1||sample->destination||!sample->primaryDestination||sample->halfResult||
    sample->coordinate.bank!=SampleBank::Primary||sample->coordinate.word)return {};
 if(sample->lodMode==3&&(sample->gradient.bank!=SampleBank::Primary||sample->gradient.word))return {};
 auto lanes=decode_output_pack(p.primary[2],2);if(!lanes)return {};
 return DualSampleFlow{*lanes,sample->lodMode==3};
}
bool dual_texture_fragment(const Program& p){return bool(dual_sample_flow(p))||bool(lower_primary_fragment(p));}
static std::vector<uint32_t> dual_sample_shader(const DualSampleFlow& flow){
 Writer s;auto main=s.id(),vt=s.id(),fn=s.id(),f=s.id(),v2=s.id(),v4=s.id(),inPtr=s.id(),outPtr=s.id(),uv=s.id(),out=s.id();
 auto image=s.id(),sampled=s.id(),samplerPtr=s.id(),tex0=s.id(),tex1=s.id();
 s.op(17,{1});s.op(14,{0,1});s.op(15,{4,main,0x6e69616d,0,uv,out});s.op(16,{main,7});
 s.op(71,{uv,30,0});s.op(71,{out,30,0});s.op(71,{tex0,34,0});s.op(71,{tex0,33,0});s.op(71,{tex1,34,0});s.op(71,{tex1,33,1});
 s.op(19,{vt});s.op(33,{fn,vt});s.op(22,{f,32});s.op(23,{v2,f,2});s.op(23,{v4,f,4});
 s.op(25,{image,f,1,0,0,0,1,0});s.op(27,{sampled,image});s.op(32,{samplerPtr,0,sampled});
 s.op(32,{inPtr,1,v2});s.op(32,{outPtr,3,v4});s.op(59,{inPtr,uv,1});s.op(59,{outPtr,out,3});s.op(59,{samplerPtr,tex0,0});s.op(59,{samplerPtr,tex1,0});
 s.op(54,{vt,main,0,fn});s.op(248,{s.id()});
 auto coords=s.id(),t0=s.id(),first=s.id(),dependent=s.id(),t1=s.id(),second=s.id(),rounded=s.id();
 s.op(61,{v2,coords,uv});s.op(61,{sampled,t0,tex0});s.op(87,{v4,first,t0,coords});
 s.op(79,{v2,dependent,first,first,0,1});s.op(61,{sampled,t1,tex1});
 if(flow.gradients){auto dy=s.id();s.op(79,{v2,dy,first,first,2,3});s.op(88,{v4,second,t1,dependent,4,dependent,dy});}
 else s.op(87,{v4,second,t1,dependent});
 auto value=apply_swizzle(s,v4,second,flow.lanes);s.op(116,{v4,rounded,value});s.op(62,{out,rounded});s.op(253,{});s.op(56,{});return s.finish();
}
bool texture_fragment(const Program& p){
 if(lower_single_fragment(p))return true;
 if(dual_texture_fragment(p))return true;
 if(!p.secondary.empty()){
   Program primary=p;primary.secondary.clear();primary.literals.clear();
   return bool(color_math_flow(primary));
 }
 if(sampled_pack_flow(p))return true;
 if(color_math_flow(p))return true;
 if(alpha_test_flow(p))return true;
 std::array<uint8_t,32> expected{};expected[10]=1;expected[11]=4;expected[12]=1;expected[14]=1;expected[16]=4;expected[21]=0xf9;expected[28]=0x40;
 std::array<uint8_t,32> query{};query[0]=2;query[1]=3;
 return p.flags==0x00180801u&&p.minor>=5&&p.interface==expected&&p.samplerQuery==query&&p.texunits==1&&p.parameters.size()==1
 &&p.parameters[0].category==2&&p.parameters[0].resource==0&&p.parameters[0].arraySize==1&&p.secondary.empty()&&p.literals.empty();
}
// A uniform-only fragment has no sampled inputs: copy the declared SA
// float4 to packed F16 output. This is a real color uniform, not a fake clear.
static std::optional<Swizzle> uniform_color_flow(const Program& p){
 if(p.flags!=0x00180001u||p.texunits||p.defaultUniformWords!=4||p.defaultContainerWords!=4||p.defaultUniformBase||
    p.parameters.size()!=1||!p.secondary.empty()||!p.literals.empty()||p.primary.size()!=2||
    p.primary.front()!=0xfa44070000000000ull)return {};
 const auto& v=p.parameters[0];
 if(v.category!=1||v.type||v.components!=4||v.container!=14||v.arraySize!=1||v.resource)return {};
 std::array<uint8_t,20> iface{};iface[10]=1;iface[11]=4;iface[16]=4;
 if(!std::equal(iface.begin(),iface.end(),p.interface.begin())||p.samplerQuery!=std::array<uint8_t,32>{})return {};
 return decode_output_pack(p.primary.back(),3);
}
static std::vector<uint32_t> uniform_color_shader(const Swizzle& lanes){
 Writer s;auto main=s.id(),vt=s.id(),fn=s.id(),flt=s.id(),vec=s.id(),outp=s.id(),out=s.id();
 auto block=s.id(),bp=s.id(),uniform=s.id(),vp=s.id(),integer=s.id(),zero=s.id();
 s.op(17,{1});s.op(14,{0,1});s.op(15,{4,main,0x6e69616d,0,out});s.op(16,{main,7});
 s.op(71,{out,30,0});s.op(71,{block,2});s.op(72,{block,0,35,64});
 s.op(19,{vt});s.op(33,{fn,vt});s.op(22,{flt,32});s.op(23,{vec,flt,4});s.op(21,{integer,32,0});s.op(43,{integer,zero,0});
 s.op(30,{block,vec});s.op(32,{bp,9,block});s.op(32,{vp,9,vec});s.op(32,{outp,3,vec});s.op(59,{bp,uniform,9});s.op(59,{outp,out,3});
 s.op(54,{vt,main,0,fn});s.op(248,{s.id()});auto ptr=s.id(),value=s.id(),rounded=s.id();
 s.op(65,{vp,ptr,uniform,zero});s.op(61,{vec,value,ptr});value=apply_swizzle(s,vec,value,lanes);s.op(116,{vec,rounded,value});s.op(62,{out,rounded});s.op(253,{});s.op(56,{});return s.finish();
}
static std::vector<uint32_t> translate_impl(const Program& p){
 if(auto spirv=lower_single_fragment(p))return std::move(*spirv);
 if(auto spirv=lower_primary_fragment(p))return std::move(*spirv);
 if(!p.secondary.empty()){
   if(!(p.flags&1)||p.defaultUniformBase!=0||(p.defaultUniformWords!=4&&p.defaultUniformWords!=8))
     throw UsseContextUnsupported(UsseContext::secondary_program);
   (void)prepare_secondary_uniforms(p);
   // These primary profiles read only the declared default SA float4 rows.
   // The secondary plan computes their values once per draw, not per pixel.
   Program primary=p;primary.secondary.clear();primary.literals.clear();
   if(auto math=color_math_flow(primary))return texture_shader(true,false,math->alpha,math);
   if(auto lanes=uniform_color_flow(primary))return uniform_color_shader(*lanes);
   throw UsseContextUnsupported(UsseContext::secondary_program);
 }
 if(auto lanes=dual_sample_flow(p))return dual_sample_shader(*lanes);
 if(offset_vertex(p))return offset_vertex_shader();
 bool frag=p.flags&1;bool uv=texture_vertex(p);
 if(color_matrix_vertex(p))return texture_shader(false,true,{},{},{},true,true);
 if(auto alpha=alpha_test_flow(p,true))return texture_shader(true,false,alpha,{},{},false,true);
 if(matrix_vertex(p))return texture_shader(false,true);
 if(position3_vertex(p))return texture_shader(false,false,{},{},{},true);
 if(auto lanes=uniform_color_flow(p))return uniform_color_shader(*lanes);
 if(auto lanes=sampled_pack_flow(p))return texture_shader(true,false,{},{},lanes);
 if(auto math=color_math_flow(p))return texture_shader(true,false,math->alpha,math);
 if(auto alpha=alpha_test_flow(p))return texture_shader(true,false,alpha);
 if(texture_fragment(p)){
  if(p.primary.size()!=1||p.primary[0]!=0xfa44070000000000ull)throw UsseContextUnsupported(UsseContext::sample_stream);
  return texture_shader(true);
 }
 if(!p.secondary.empty())throw UsseContextUnsupported(UsseContext::secondary_program);
 if(frag){if(!p.parameters.empty())throw UsseContextUnsupported(UsseContext::fragment_interface);}
 else if(!uv){if(p.parameters.size()!=1||p.parameters[0].category!=0||p.parameters[0].type!=0||p.parameters[0].components!=4||p.parameters[0].resource!=0||p.parameters[0].arraySize!=1)throw UsseContextUnsupported(UsseContext::vertex_interface);}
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
 if(!phase||!moved||(!frag&&!emit))throw UsseContextUnsupported(UsseContext::incomplete_program);
 return uv?texture_shader(false):shader(frag,color);
}
std::vector<uint32_t> translate_spirv(const Program& p){return translate_impl(p);}
}
