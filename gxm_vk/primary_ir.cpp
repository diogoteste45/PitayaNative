#include "primary_ir.hpp"
#include "usse.hpp"
#include "secondary_ir.hpp"
#include "sample_ir.hpp"
#include <array>
#include <bit>
#include <stdexcept>
#include <initializer_list>
#include <source_location>
namespace pitaya::gxm {
namespace {
using Id=uint32_t;
unsigned f(uint64_t w,unsigned s,unsigned n){return unsigned((w>>s)&((1ull<<n)-1));}
struct Unsupported{unsigned line;int bank=-1;unsigned word=0;};
void need(bool ok,std::source_location loc=std::source_location::current()){if(!ok)throw Unsupported{loc.line()};}
struct Writer{
 std::vector<uint32_t> w{0x07230203,0x00010000,0,0,0};Id next=1;
 Id id(){return next++;}
 void op(unsigned code,std::initializer_list<uint32_t> a){w.push_back((uint32_t(a.size()+1)<<16)|code);w.insert(w.end(),a);}
 std::vector<uint32_t> finish(){w[3]=next;return std::move(w);}
};
enum Bank{Temp,Out,PA,SA,GPI,ROM};
struct Ref{Bank bank;unsigned base;};
Ref reg(unsigned bank,unsigned n,bool ext=false,bool dest=false,unsigned bits=6,bool doubled=true){
 if(ext){need(!dest&&bank==1&&n<4);return {ROM,n};}
 need(!dest||bank!=3);
 if(bank==0&&n>=(1u<<bits)-4)return {GPI,4*(n-((1u<<bits)-4))};
 return {Bank(bank),doubled?2*n:n};
}
// USSE swizzle encodings from the public architecture notes.
constexpr unsigned tab4[16][4]={
 {0,0,0,0},{1,1,1,1},{2,2,2,2},{3,3,3,3},{0,1,2,3},{1,2,3,3},{0,1,2,2},{0,0,1,2},
 {0,1,0,1},{0,1,3,2},{2,0,1,3},{2,3,2,3},{1,2,0,2},{0,0,1,1},{0,2,3,3},{0,1,2,5}};
constexpr unsigned tab3[16][4]={
 {0,0,0,0},{1,1,1,0},{2,2,2,0},{3,3,3,0},{0,1,2,0},{1,2,3,0},{0,0,1,0},{0,1,0,0},
 {1,1,0,0},{1,1,2,0},{2,0,1,0},{0,2,1,0},{1,2,0,0},{2,1,0,0},{2,2,1,0},{0,1,5,0}};
constexpr unsigned ext3[11][4]={
 {0,1,1,0},{1,0,1,0},{0,0,2,0},{1,0,0,0},{0,1,4,0},{0,5,4,0},{4,4,4,0},{5,5,5,0},{7,7,7,0},{6,6,6,0},{0,4,4,0}};
constexpr unsigned ext4[16][4]={
 {1,2,0,3},{2,3,0,1},{0,2,3,1},{1,1,3,3},{3,1,2,3},{3,2,3,2},{0,1,2,0},{2,2,3,3},
 {0,3,2,0},{1,1,1,0},{1,1,1,2},{0,2,1,3},{0,0,0,1},{2,1,0,3},{1,1,2,2},{2,2,2,1}};
unsigned sw(unsigned code,bool ext,bool vec4,unsigned lane){
 need(code<16&&lane<4);
 if(ext&&!vec4){need(code<11);return ext3[code][lane];}
 return (vec4?(ext?ext4:tab4):tab3)[code][lane];
}
struct Lower {
 Writer s;
 Id main,ext,vt,ft,ut,bt,v2,v4,fn,uv,out,image,sampled,tex0,tex1,sptr,block,bptr,ptr,uniform,yes,no,keep=0;
 std::array<Id,4> constants{},indices{};
 std::array<Id,16> uniformIndex{};
 std::array<std::array<Id,256>,5> state{};
 std::array<Id,4> color{},predicate{};
 std::array<int,4> knownPredicate{-1,-1,-1,-1};
 bool sampledDependent=false,waiting=false,finished=false,killed=false;
 unsigned words;bool dual,branched;
 explicit Lower(std::span<const unsigned> regs,bool twoTextures=true,bool forwardBranches=false):words(unsigned((regs.size()+3)/4*4)),dual(twoTextures),branched(forwardBranches){
   unsigned n=words;
   main=s.id();ext=s.id();vt=s.id();ft=s.id();ut=s.id();bt=s.id();v2=s.id();v4=s.id();fn=s.id();uv=s.id();out=s.id();
   image=s.id();sampled=s.id();tex0=s.id();tex1=s.id();sptr=s.id();block=s.id();bptr=s.id();ptr=s.id();uniform=s.id();
   auto inPtr=s.id(),outPtr=s.id(),vecPtr=s.id();yes=s.id();no=s.id();
   for(auto& c:constants)c=s.id();for(auto& i:indices)i=s.id();for(auto& i:uniformIndex)i=s.id();
   s.op(17,{1});s.op(11,{ext,0x4c534c47,0x6474732e,0x3035342e,0});s.op(14,{0,1});
   s.op(15,{4,main,0x6e69616d,0,uv,out});s.op(16,{main,7});
   s.op(71,{uv,30,0});s.op(71,{out,30,0});s.op(71,{tex0,34,0});s.op(71,{tex0,33,0});if(dual){s.op(71,{tex1,34,0});s.op(71,{tex1,33,1});}
   s.op(71,{block,2});for(unsigned i=0;i<n/4;++i)s.op(72,{block,i,35,64+16*i});
   s.op(19,{vt});s.op(22,{ft,32});s.op(21,{ut,32,0});s.op(20,{bt});s.op(23,{v2,ft,2});s.op(23,{v4,ft,4});s.op(33,{fn,vt});
   const float values[]{0,1,2,.5f};for(unsigned i=0;i<4;++i){s.op(43,{ft,constants[i],std::bit_cast<uint32_t>(values[i])});s.op(43,{ut,indices[i],i});}
   s.op(41,{bt,yes});s.op(42,{bt,no});keep=yes;
   // Each member is a vec4 at an explicit Vulkan push-constant offset.
   if(n==4)s.op(30,{block,v4});else if(n==8)s.op(30,{block,v4,v4});else if(n==12)s.op(30,{block,v4,v4,v4});else if(n==16)s.op(30,{block,v4,v4,v4,v4});else need(false);
   s.op(32,{bptr,9,block});s.op(32,{ptr,9,v4});s.op(59,{bptr,uniform,9});
   s.op(25,{image,ft,1,0,0,0,1,0});s.op(27,{sampled,image});s.op(32,{sptr,0,sampled});
   s.op(32,{inPtr,1,v2});s.op(32,{outPtr,3,v4});s.op(59,{inPtr,uv,1});s.op(59,{outPtr,out,3});s.op(59,{sptr,tex0,0});if(dual)s.op(59,{sptr,tex1,0});
   s.op(54,{vt,main,0,fn});s.op(248,{s.id()});
   for(unsigned i=0;i<n/4;++i){auto p=s.id(),v=s.id();s.op(65,{ptr,p,uniform,indices[i]});s.op(61,{v4,v,p});
     for(unsigned j=0;j<4;++j)if(4*i+j<regs.size())state[SA][regs[4*i+j]]=extract(v,j);}
   auto tc=s.id(),t=s.id(),sample=s.id();s.op(61,{v2,tc,uv});s.op(61,{sampled,t,tex0});s.op(87,{v4,sample,t,tc});
   for(unsigned i=0;i<4;++i)state[PA][i]=extract(sample,i);
 }
 Id extract(Id v,unsigned i){auto r=s.id();s.op(81,{ft,r,v,i});return r;}
 Id unary(unsigned op,Id a){auto r=s.id();s.op(op,{ft,r,a});return r;}
 Id binary(unsigned op,Id a,Id b){auto r=s.id();s.op(op,{ft,r,a,b});return r;}
 Id glsl(unsigned op,Id a){auto r=s.id();s.op(12,{ft,r,ext,op,a});return r;}
 Id fma(Id a,Id b,Id c){auto r=s.id();s.op(12,{ft,r,ext,50,a,b,c});return r;}
 Id read(Ref r,unsigned lane,bool half=false){
   if(lane>=4){need(lane<8);return constants[lane-4];}
   Id id=0;
   if(r.bank==ROM){need(!half&&lane<2);constexpr unsigned rom[4][2]={{0,0},{0,1},{1,0},{1,1}};id=constants[rom[r.base][lane]];}
   else{need(r.base+lane<256&&(!half||r.bank==GPI));id=state[r.bank][r.base+lane];}
   if(!id)throw Unsupported{std::source_location::current().line(),int(r.bank),r.base+lane};
   return half?unary(116,id):id;
 }
 Id mod(Id a,unsigned m){if(m&2)a=glsl(4,a);if(m&1)a=unary(127,a);return a;}
 void write(Ref r,unsigned mask,const std::array<Id,4>& v,bool half=false){
   need(r.bank!=SA&&r.bank!=ROM);
   for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){
     need(v[i]&&r.base+i<256);
     if(half&&r.bank==PA){need(!r.base);color[i]=unary(116,v[i]);}
     else {need(!half||r.bank==GPI);state[r.bank][r.base+i]=half?unary(116,v[i]):v[i];}
   }
   if(half&&r.bank==PA){if(dual)for(auto i:color)need(i);finished=true;}
 }
 void nmad(uint64_t w,bool half){
   constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(3ull<<53)|(1ull<<51)|(1ull<<50)|(1ull<<49)|(1ull<<48)|(15ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<37)|(1ull<<36)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(127ull<<15)|(7ull<<12)|(63ull<<6)|63ull;
   // SYNCSTART is a scheduling marker for the read-only fragment ALU.
   // Forward paths are already evaluated in uniform order after WDF.
   need(!(w&~(allowed|(branched?(1ull<<52):0ull))));auto d=reg(f(w,32,2),f(w,22,6),f(w,51,1),true);
   auto a=reg(f(w,30,2),f(w,6,6),f(w,49,1)),b=reg(f(w,28,2),f(w,0,6),f(w,48,1));
   unsigned mask=f(w,39,4),op=f(w,12,3),full=f(w,15,7)|(f(w,34,2)<<7)|(f(w,50,1)<<9)|(f(w,53,2)<<10);
   bool derivative=op==3||op==4;
   need(mask&&(op<=2||(branched&&!half&&derivative&&!f(w,48,1)&&!f(w,36,1)))&&(half||d.bank==GPI||!(mask&12)));std::array<Id,4> result{};
   for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){
     auto x=mod(read(a,(full>>(3*i))&7,half),f(w,37,2));
     if(derivative){result[i]=unary(op==3?207:208,x);continue;}
     auto y=read(b,tab4[f(w,44,4)][i],half);if(f(w,36,1))y=glsl(4,y);
     result[i]=op==2?binary(131,x,glsl(8,y)):binary(op?129:133,x,y);
   }write(d,mask,result,half);
 }
 void mad(uint64_t w){
   need(!f(w,56,3)&&f(w,53,1)&&!f(w,44,2)&&!f(w,50,1));
   bool vec4=f(w,52,1);
   auto d=reg(f(w,32,2),f(w,22,6),f(w,51,1),true),a=Ref{GPI,4*f(w,28,2)},b=reg(f(w,30,2),f(w,0,6),f(w,49,1)),c=Ref{GPI,4*f(w,12,2)};
   unsigned mask=f(w,39,4);need(mask&&(vec4||!(mask&8)));std::array<Id,4> v{};
   for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){
     auto x=mod(read(a,sw(f(w,18,4),f(w,34,1),vec4,i)),2*f(w,46,1)+f(w,11,1));
     auto y=mod(read(b,sw(f(w,6,4),f(w,10,1),vec4,i)),2*f(w,37,1)+f(w,38,1));
     auto z=mod(read(c,sw(f(w,14,4),f(w,54,1),vec4,i)),2*f(w,35,1)+f(w,36,1));
     v[i]=fma(x,y,z);
   }write(d,mask,v);
 }
 void mad2(uint64_t w){
   constexpr uint64_t allowed=(1ull<<58)|(1ull<<55)|(1ull<<53)|(1ull<<52)|(1ull<<50)|(1ull<<49)|(1ull<<48)|(7ull<<45)|(1ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<37)|(3ull<<35)|(1ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(3ull<<20)|(3ull<<18)|(63ull<<12)|(63ull<<6)|63ull;
   need(!(w&~allowed));bool half=f(w,58,1);auto d=reg(f(w,32,2),f(w,22,6),false,true);
   auto a=reg(f(w,34,1)?2:0,f(w,12,6)),b=reg(f(w,30,2),f(w,6,6),f(w,49,1)),c=reg(f(w,28,2),f(w,0,6),f(w,48,1));
   unsigned sw0=f(w,18,2)|f(w,53,1)<<2,sw1=f(w,20,2)|f(w,44,1)<<2,sw2=f(w,45,3);
   constexpr unsigned t0[8][4]={{0,0,0,0},{1,1,1,1},{2,2,2,2},{3,3,3,3},{0,1,2,3},{1,2,0,3},{0,1,3,3},{2,3,0,1}};
   constexpr unsigned t1[8][4]={{0,0,0,0},{1,1,1,1},{2,2,2,2},{3,3,3,3},{0,1,2,3},{0,1,1,2},{1,1,3,3},{3,1,2,3}};
   constexpr unsigned t2[8][4]={{0,0,0,0},{1,1,1,1},{2,2,2,2},{3,3,3,3},{0,1,2,3},{0,2,3,3},{0,0,1,2},{0,1,2,2}};
   unsigned m=f(w,39,4),mask=d.bank==GPI?m:half?(((m&1)?3:0)|((m&4)?12:0)):(m&3);need(mask);
   std::array<Id,4> v{};for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){
     auto x=mod(read(a,t0[sw0][i],half),2*f(w,50,1));auto y=mod(read(b,t1[sw1][i],half),f(w,37,2));auto z=mod(read(c,t2[sw2][i],half),f(w,35,2));v[i]=fma(x,y,z);
   }write(d,mask,v,half);
 }
 // Unpredicated F32 scalar functions. The SGX instruction names FLOG2
 // and FEXP2 document base two; no NaN replacement or approximate pow.
 void component(uint64_t w){
   constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(1ull<<43)|(3ull<<41)|(3ull<<37)|(3ull<<35)|(3ull<<32)|(3ull<<30)|(127ull<<21)|(127ull<<7)|15ull;
   need(!(w&~allowed));
   auto d=reg(f(w,32,2),f(w,21,7),false,true,7),a=reg(f(w,30,2),f(w,7,7),false,false,7);
   auto x=mod(read(a,f(w,35,2)),f(w,37,2));unsigned op=f(w,41,2),mask=f(w,0,4);
   need(mask&&(d.bank==GPI||!(mask&12)));
   Id value=op==0?binary(136,constants[1],x):op==1?glsl(32,x):op==2?glsl(30,x):glsl(29,x);
   write(d,mask,{value,value,value,value});
 }
 // Scalar dual-issue subset: FEXP2(I0) and FMUL(US,I1), with
 // internal destination for op1 and unified destination for op2.
 // Both source snapshots are read before committing either write.
 void scalar_dual(uint64_t w){
   need((w>>59)==4&&!f(w,56,2)&&!f(w,53,1)&&f(w,54,1)&&f(w,44,3)==4&&
      f(w,43,1)&&f(w,18,3)==2&&!f(w,42,1)&&f(w,16,2)==1&&!f(w,15,1)&&!f(w,14,1)&&
      !f(w,52,1)&&f(w,7,3)==1);
   auto scalar=[&](unsigned code){need(code<8);return code;};
   Ref a{GPI,4*f(w,10,2)},b{GPI,4*f(w,12,2)};
   auto u=reg(f(w,30,2),f(w,0,7),false,false,7,false);
   auto x=read(a,scalar(f(w,38,4))),y=read(b,scalar(f(w,34,4))),z=read(u,scalar(f(w,48,4)));
   if(f(w,58,1))y=unary(127,y);if(f(w,47,1))z=unary(127,z);
   auto exp=glsl(29,x),mul=binary(133,y,z);
   Ref internal{GPI,4*f(w,28,2)};auto dest=reg(f(w,32,2),f(w,21,7),false,true,7,false);
   need(dest.bank!=GPI);write(internal,1,{exp,0,0,0});write(dest,1,{mul,0,0,0});
 }
 void pack(uint64_t w){
   constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(1ull<<54)|(7ull<<41)|(7ull<<38)|(15ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(127ull<<21)|(3ull<<19)|(3ull<<16)|(3ull<<14)|(63ull<<8)|(1ull<<7)|(63ull<<1)|1ull;
   unsigned mask=f(w,34,4);bool singleSource=(!dual||branched)&&f(w,48,1)&&f(w,28,2)==2&&!f(w,1,6);
   need(!(w&~(allowed|(singleSource?(1ull<<48):0ull)))&&f(w,41,3)==6&&(dual?mask==15:mask!=0)&&(f(w,38,3)==6||f(w,38,3)==5));
   auto d=reg(f(w,32,2),f(w,21,7),false,true,7,false);
   auto a=reg(f(w,30,2),f(w,8,6)),b=reg(f(w,28,2),f(w,1,6));
   need(a.bank!=ROM&&b.bank!=ROM);
   need(!finished||(singleSource&&a.bank==PA&&a.base>=2));
   unsigned sel[4]={2*f(w,7,1)+f(w,0,1),f(w,16,2),f(w,14,2),f(w,19,2)};
   std::array<Id,4> v{};for(unsigned i=0;i<4;++i)if(mask&(1u<<i))v[i]=singleSource?read(a,sel[i]):sel[i]<2?read(a,sel[i]):read(b,sel[i]-2);
   bool half=f(w,38,3)==5;need(half?d.bank==PA&&d.base==0:d.bank==GPI);write(d,mask,v,half);
 }
 void test(uint64_t w){
   // VTST bit 54 is unspecified in the instruction encoding (not an
   // operand, predicate, or write mode). Accept either encoding.
   constexpr uint64_t allowed=(31ull<<59)|(7ull<<56)|(1ull<<55)|(1ull<<54)|(1ull<<51)|(1ull<<50)|(1ull<<49)|(1ull<<48)|(1ull<<47)|(1ull<<46)|(3ull<<42)|(3ull<<40)|(1ull<<39)|(7ull<<36)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(15ull<<14)|(127ull<<7)|127ull;
   unsigned cond=f(w,56,3),chan=f(w,36,3),dest=f(w,34,2),sign=f(w,42,2),zero=f(w,40,2);
   need(!(w&~allowed)&&f(w,47,1)&&f(w,51,1)&&f(w,32,2)==1&&f(w,39,1)&&f(w,14,4)==14&&chan<4&&sign>=1&&sign<=2&&zero>=1&&zero<=2);
   need(!cond||(cond==dest+1&&dest<3&&predicate[dest]));
   auto a=reg(f(w,30,2),f(w,7,7),f(w,49,1),false,7),b=reg(f(w,28,2),f(w,0,7),f(w,48,1),false,7);
   auto x=read(a,chan),y=read(b,f(w,46,1)?0:chan);
   if(f(w,50,1))x=unary(127,x);
   unsigned op=sign==1?(zero==1?188:184):(zero==1?190:186);
   auto cmp=s.id();s.op(op,{bt,cmp,x,y});
   if(cond){auto joined=s.id();s.op(167,{bt,joined,predicate[dest],cmp});cmp=joined;}
   predicate[dest]=cmp;knownPredicate[dest]=-1;
 }
 // The bitwise VTST AND with two immediate operands defines a predicate
 // without reading a temporary or waiting for an asynchronous sample.
 bool constant_test(uint64_t w){
   if((w>>59)!=9||f(w,18,2)!=3||f(w,14,4)!=0)return false;
   constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(1ull<<54)|(1ull<<51)|(1ull<<49)|(1ull<<48)|(3ull<<40)|(1ull<<39)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(3ull<<18)|(127ull<<7)|127ull;
   need(branched&&!(w&~allowed)&&f(w,51,1)&&f(w,49,1)&&f(w,48,1)&&f(w,39,1)&&f(w,32,2)==1&&f(w,30,2)==2&&f(w,28,2)==2);
   auto z=f(w,40,2);need(z==1||z==2);auto p=f(w,34,2);
   bool value=(f(w,7,7)&f(w,0,7))!=0;if(z==1)value=!value;
   predicate[p]=value?yes:no;knownPredicate[p]=value?1:0;return true;
 }
 void kill(uint64_t w){
   need((w&~((3ull<<41)|0x0fffffffull))==0xf9300006f0000000ull&&!killed);
   unsigned pred=f(w,41,2);need((pred==1||pred==2)&&predicate[pred-1]);
   if(branched){keep=predicate[pred-1];killed=true;return;}
   auto keep=s.id(),discard=s.id();s.op(247,{keep,0});s.op(250,{predicate[pred-1],keep,discard});
   s.op(248,{discard});s.op(252,{});s.op(248,{keep});killed=true;
 }
 void sample(const Program& p,uint64_t w){
   auto q=decode_dependent_sample(p,w);need(bool(q)&&q->unit==1&&!sampledDependent);
   if(branched){
     // Only explicit 2D gradient, F32, read-only samples are speculated.
     need(q->lodMode==3&&!q->halfResult&&!q->primaryDestination&&q->destination<=120);
     auto ref=[](SampleOperand a)->Ref{switch(a.bank){case SampleBank::Temp:return {Temp,a.word};case SampleBank::Primary:return {PA,a.word};case SampleBank::Secondary:return {SA,a.word};case SampleBank::Output:return {Out,a.word};}throw Unsupported{0};};
     auto c=ref(q->coordinate),g=ref(q->gradient);auto xy=s.id(),dx=s.id(),dy=s.id(),t=s.id(),v=s.id();
     s.op(80,{v2,xy,read(c,0),read(c,1)});s.op(80,{v2,dx,read(g,0),read(g,1)});s.op(80,{v2,dy,read(g,2),read(g,3)});
     s.op(61,{sampled,t,tex1});s.op(88,{v4,v,t,xy,4,dx,dy});
     for(unsigned i=0;i<4;++i)state[Temp][q->destination+i]=extract(v,i);
     sampledDependent=true;waiting=true;return;
   }
   need(q->primaryDestination&&q->destination==0&&q->coordinate.bank==SampleBank::Primary&&q->lodMode==0);
   auto x=read({PA,q->coordinate.word},0),y=read({PA,q->coordinate.word},1),coord=s.id(),t=s.id(),v=s.id();
   s.op(80,{v2,coord,x,y});s.op(61,{sampled,t,tex1});s.op(87,{v4,v,t,coord});
   for(unsigned i=0;i<4;++i){auto id=extract(v,i);if(q->halfResult)color[i]=unary(116,id);else state[PA][i]=id;}
   sampledDependent=true;waiting=true;if(q->halfResult)finished=true;
 }
 struct Result {std::array<Id,4> color;Id keep;};
 struct Snapshot {decltype(state) stateValues;decltype(color) colorValues,predicates;decltype(knownPredicate) known;bool sampled,waiting,finished,killed;Id keep;};
 Snapshot snapshot()const{return {state,color,predicate,knownPredicate,sampledDependent,waiting,finished,killed,keep};}
 void restore(const Snapshot& a){state=a.stateValues;color=a.colorValues;predicate=a.predicates;knownPredicate=a.known;sampledDependent=a.sampled;waiting=a.waiting;finished=a.finished;killed=a.killed;keep=a.keep;}
 Result result(){need(sampledDependent&&!waiting&&finished);for(auto i:color)need(i);return {color,keep};}
 Result select(Id cond,const Result& a,const Result& b){
   Result result=a;
   for(unsigned i=0;i<4;++i)if(a.color[i]!=b.color[i]){result.color[i]=s.id();s.op(169,{ft,result.color[i],cond,a.color[i],b.color[i]});}
   if(a.keep!=b.keep){result.keep=s.id();s.op(169,{bt,result.keep,cond,a.keep,b.keep});}return result;
 }
 std::vector<uint32_t> finish_selected(const Result& r){
   if(r.keep!=yes){auto live=s.id(),discard=s.id();s.op(247,{live,0});s.op(250,{r.keep,live,discard});s.op(248,{discard});s.op(252,{});s.op(248,{live});}
   auto v=s.id();s.op(80,{v4,v,r.color[0],r.color[1],r.color[2],r.color[3]});s.op(62,{out,v});s.op(253,{});s.op(56,{});return s.finish();
 }
 std::vector<uint32_t> finish(){need((!dual||sampledDependent)&&!waiting&&finished);for(auto i:color)need(i);auto v=s.id();s.op(80,{v4,v,color[0],color[1],color[2],color[3]});s.op(62,{out,v});s.op(253,{});s.op(56,{});return s.finish();}
};
// Restricted forward CFG. Each path keeps its own initialized SSA registers.
// Read-only samples and arithmetic are emitted in uniform Vulkan control
// flow so derivatives never occur under a divergent SPIR-V branch. Only
// the chosen path's color and discard predicate become observable.
// No loops, indirect branches, stores, atomics or implicit LOD speculation.
Lower::Result walk_forward(Lower& l,const Program& p,size_t pc,bool alpha,bool phaseDone,unsigned depth,unsigned& steps,size_t& active){
 need(depth<=8);
 while(pc<p.primary.size()){
   active=pc;need(++steps<=512);auto w=p.primary[pc];
   if(w==0xf920000000000000ull||w==0xf920080000000000ull){need(l.waiting);l.waiting=false;++pc;continue;}
   if(!l.finished&&l.constant_test(w)){++pc;continue;}
   need(!l.waiting&&!l.finished);
   constexpr uint64_t branchFields=(7ull<<56)|(1ull<<55)|(1ull<<38)|0xfffffull;
   if((w&~branchFields)==0xf800000000000000ull){
     unsigned cond=f(w,56,3),delta=f(w,0,20);need(delta&&!(f(w,38,1)&&(delta&0x80000))&&delta<p.primary.size()-pc);
     size_t target=pc+delta;
     if(!cond){pc=target;continue;}
     need(cond<=6);
     unsigned index=cond<=4?cond-1:cond-5;bool invert=cond>=5;
     auto pred=l.predicate[index];need(pred);
     if(target==pc+1){++pc;continue;}
     int known=l.knownPredicate[index];
     if(known>=0){pc=(bool(known)!=invert)?target:pc+1;continue;}
     if(invert){auto neg=l.s.id();l.s.op(168,{l.bt,neg,pred});pred=neg;}
     auto saved=l.snapshot();
     auto taken=walk_forward(l,p,target,alpha,phaseDone,depth+1,steps,active);
     l.restore(saved);
     auto fall=walk_forward(l,p,pc+1,alpha,phaseDone,depth+1,steps,active);
     return l.select(pred,taken,fall);
   }
   if(alpha&&w==0xf804014000000000ull){need(l.killed&&!phaseDone&&pc+1<p.primary.size()&&p.primary[pc+1]==0xfa44070000000000ull);pc+=2;phaseDone=true;continue;}
   if(alpha&&(w&~((3ull<<41)|0x0fffffffull))==0xf9300006f0000000ull){need(!phaseDone);l.kill(w);++pc;continue;}
   if(w==0xf800094000000000ull){++pc;continue;}
   switch(w>>59){case 1:l.nmad(w,false);break;case 2:l.nmad(w,true);break;case 3:l.mad(w);break;case 0:l.mad2(w);break;case 8:l.pack(w);break;case 28:l.sample(p,w);break;case 9:l.test(w);break;default:need(false);}
   ++pc;
 }
 need(phaseDone&&(!alpha||l.killed));return l.result();
}
}
std::optional<std::vector<uint32_t>> lower_primary_fragment(const Program& p,PrimaryFailure* failure){
 size_t active=0;if(failure)*failure={};
 try{
   std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
   std::array<uint8_t,32> q{};q[0]=1;q[1]=3;q[2]=1;q[3]=3;auto qHalf=q;qHalf[2]=2;
   bool branched=p.flags==0x00180803u||p.flags==0x0018080bu;
   bool alpha=p.flags==0x00180809u||p.flags==0x0018080bu;
   need((p.flags==0x00180805u||alpha||branched)&&p.minor>=5&&p.interface==iface&&(p.samplerQuery==q||p.samplerQuery==qHalf)&&p.texunits==33&&
     p.defaultUniformBase==0&&(p.defaultUniformWords==4||p.defaultUniformWords==8||p.defaultUniformWords==12)&&
     !p.secondary.empty()&&p.primary.size()>=3&&p.primary.size()<=128&&p.primary.front()==(alpha?(branched?0xfa44210000000000ull:0xfa44010000000000ull):0xfa44070000000000ull));
   bool units[2]{};unsigned uniformMask=0;
   for(auto& a:p.parameters){if(a.category==2){need(a.resource<2&&a.arraySize==1&&!units[a.resource]);units[a.resource]=true;}
     else{need(a.category==1&&!a.type&&a.components==4&&a.container==14&&a.arraySize==1&&a.resource%4==0&&a.resource<p.defaultUniformWords);unsigned bit=1u<<(a.resource/4);need(!(uniformMask&bit));uniformMask|=bit;}}
   need(units[0]&&units[1]&&uniformMask==(1u<<(p.defaultUniformWords/4))-1);
   auto plan=prepare_secondary_uniforms(p);
   auto regs=secondary_push_registers(plan);
   Lower l(regs,true,branched);
   if(branched){unsigned steps=0;auto result=walk_forward(l,p,1,alpha,!alpha,0,steps,active);return l.finish_selected(result);}
   bool phaseDone=!alpha;
   for(size_t pc=1;pc<p.primary.size();++pc){
     active=pc;auto w=p.primary[pc];if(w==0xf920000000000000ull||w==0xf920080000000000ull){need(l.waiting);l.waiting=false;continue;}
     need(!l.waiting&&!l.finished);
     if(alpha&&w==0xf804014000000000ull){need(l.killed&&!phaseDone&&pc+1<p.primary.size()&&p.primary[pc+1]==0xfa44070000000000ull);++pc;phaseDone=true;continue;}
     if(alpha&&(w&~((3ull<<41)|0x0fffffffull))==0xf9300006f0000000ull){need(!phaseDone);l.kill(w);continue;}
     switch(w>>59){case 1:l.nmad(w,false);break;case 2:l.nmad(w,true);break;case 3:l.mad(w);break;case 0:l.mad2(w);break;case 8:l.pack(w);break;case 28:l.sample(p,w);break;case 9:need(alpha&&!phaseDone);l.test(w);break;default:need(false);}
   }
   need(phaseDone&&(!alpha||l.killed));return l.finish();
 }catch(const Unsupported& e){if(failure)*failure={active,e.line,e.bank,e.word};return {};}
 catch(const UsseContextUnsupported&){if(failure)failure->instruction=active;return {};}
 catch(const std::runtime_error&){if(failure)failure->instruction=active;return {};}

}
std::optional<std::vector<uint32_t>> lower_single_fragment(const Program& p){
 try{
   std::array<uint8_t,32> iface{};iface[10]=1;iface[11]=4;iface[12]=1;iface[14]=1;iface[16]=4;iface[21]=0xf9;iface[28]=0xc0;
   std::array<uint8_t,32> q{};q[0]=1;q[1]=3;
   need(p.flags==0x00180801u&&p.minor>=5&&p.interface==iface&&p.samplerQuery==q&&p.texunits==1&&p.defaultUniformBase==0&&p.defaultUniformWords==4&&p.defaultContainerWords==4&&p.parameters.size()==2&&p.secondary.empty()&&p.literals.empty()&&p.dependentSamplers.empty()&&p.primary.size()>=2&&p.primary.size()<=128&&p.primary.front()==0xfa44070000000000ull);
   bool tex=false,uni=false;
   for(const auto& a:p.parameters){
     if(a.category==2){need(!tex&&!a.resource&&a.arraySize==1);tex=true;}
     else{need(!uni&&a.category==1&&!a.type&&a.components==4&&a.container==14&&a.arraySize==1&&!a.resource);uni=true;}
   }
   need(tex&&uni);std::array<unsigned,4> regs{0,1,2,3};Lower l(regs,false);
   for(size_t pc=1;pc<p.primary.size();++pc){auto w=p.primary[pc];unsigned op=w>>59;
     need(!l.finished||op==8);
     switch(op){case 1:l.nmad(w,false);break;case 4:l.scalar_dual(w);break;case 6:l.component(w);break;case 8:l.pack(w);break;default:need(false);}
   }
   return l.finish();
 }catch(const Unsupported&){return {};}catch(const std::runtime_error&){return {};}
}

}
