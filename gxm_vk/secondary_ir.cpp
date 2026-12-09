#include "secondary_ir.hpp"
#include "usse.hpp"
#include <bit>
#include <cmath>
#include <initializer_list>
#include <stdexcept>
namespace pitaya::gxm {
namespace {
unsigned bits(uint64_t w,unsigned n,unsigned k){return unsigned((w>>n)&((1ull<<k)-1));}
struct Builder{
 SecondaryIR ir;
 std::array<uint32_t,SecondaryIR::registers> current;
 Builder(){current.fill(SecondaryIR::invalid);ir.outputs.fill(SecondaryIR::invalid);}
 uint32_t node(SecondaryOp op,uint32_t a=0,uint32_t b=0,float c=0){
   if(ir.nodes.size()>=65536)throw std::runtime_error("secondary IR node limit");
   ir.nodes.push_back({op,a,b,c});return uint32_t(ir.nodes.size()-1);
 }
 uint32_t read(unsigned reg){
   if(reg>=current.size())throw std::runtime_error("secondary register range");
   auto& v=current[reg];if(v==SecondaryIR::invalid)v=node(SecondaryOp::Input,reg);return v;
 }
 uint32_t lane(unsigned reg,unsigned n){
   if(n<4)return read(reg+n);
   constexpr float constants[]{0,1,2,.5f};return node(SecondaryOp::Constant,0,0,constants[n-4]);
 }
 uint32_t modify(uint32_t x,unsigned mod){
   if(mod&2)x=node(SecondaryOp::Abs,x);if(mod&1)x=node(SecondaryOp::Negate,x);return x;
 }
 void write(unsigned reg,uint32_t v){
   if(reg>=current.size())throw std::runtime_error("secondary destination range");
   current[reg]=ir.outputs[reg]=v;
 }
};
constexpr unsigned swizzle[16][4]={
 {0,0,0,0},{1,1,1,1},{2,2,2,2},{3,3,3,3},{0,1,2,3},{1,2,3,3},{0,1,2,2},{0,0,1,2},
 {0,1,0,1},{0,1,3,2},{2,0,1,3},{2,3,2,3},{1,2,0,2},{0,0,1,1},{0,2,3,3},{0,1,2,5}};
struct Writer{
 std::vector<uint32_t> w{0x07230203,0x00010000,0,0,0};uint32_t next=1;
 uint32_t id(){return next++;}
 void op(unsigned code,std::initializer_list<uint32_t> a){w.push_back((uint32_t(a.size()+1)<<16)|code);w.insert(w.end(),a);}
 std::vector<uint32_t> finish(){w[3]=next;return std::move(w);}
};
}
SecondaryIR decode_secondary(std::span<const uint64_t> words){
 if(words.empty()||words.size()>4096)throw std::runtime_error("secondary instruction count");
 Builder b;bool ended=false;
 for(size_t pc=0;pc<words.size();++pc){
   const auto w=words[pc];unsigned group=bits(w,59,5);
   auto reject=[&](const char* reason){throw UsseUnsupported(pc,group,reason);};
   if(ended)reject("secondary instruction after END");
   if(w==0xf804014000000000ull){ended=true;continue;}
   if(w==0xf800094000000000ull)continue;
   if(group==1){
     constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(3ull<<53)|(1ull<<50)|(15ull<<44)|(1ull<<43)|(15ull<<39)|(3ull<<37)|(1ull<<36)|(3ull<<34)|(3ull<<32)|(3ull<<30)|(3ull<<28)|(63ull<<22)|(127ull<<15)|(7ull<<12)|(63ull<<6)|63ull;
     unsigned dest=bits(w,22,6),s1=bits(w,6,6),s2=bits(w,0,6),mask=bits(w,39,4),op=bits(w,12,3);
     // All normal non-indexed banks are SA in the secondary phase.
     // High TEMP numbers may alias GPI; reject them instead of folding them into SA.
     if((w&~allowed)||bits(w,32,2)==3||(bits(w,30,2)==0&&s1>=60)||(bits(w,28,2)==0&&s2>=60)||
        (bits(w,32,2)==0&&dest>=60)||!mask||(mask&12)||op>1)reject("secondary VNMAD fields");
     unsigned full=bits(w,15,7)|(bits(w,34,2)<<7)|(bits(w,50,1)<<9)|(bits(w,53,2)<<10);
     auto tab=swizzle[bits(w,44,4)];std::array<uint32_t,4> result{};
     for(unsigned i=0;i<4;++i)if(mask&(1u<<i)){
       auto a=b.modify(b.lane(2*s1,(full>>(3*i))&7),bits(w,37,2));
       auto c=b.lane(2*s2,tab[i]);if(bits(w,36,1))c=b.node(SecondaryOp::Abs,c);
       result[i]=b.node(op?SecondaryOp::Add:SecondaryOp::Multiply,a,c);
     }
     for(unsigned i=0;i<4;++i)if(mask&(1u<<i))b.write(2*dest+i,result[i]);
   }else if(group==6){
     constexpr uint64_t allowed=(31ull<<59)|(1ull<<55)|(1ull<<50)|(1ull<<43)|(3ull<<41)|(3ull<<37)|(3ull<<35)|(3ull<<32)|(3ull<<30)|(127ull<<21)|(127ull<<7)|15ull;
     unsigned dest=bits(w,21,7),src=bits(w,7,7),mask=bits(w,0,4),op=bits(w,41,2);
     if((w&~allowed)||bits(w,32,2)==3||(bits(w,30,2)==0&&src>=124)||(bits(w,32,2)==0&&dest>=124)||
        !mask||(mask&12)||op>1||dest>=127||src>=127)reject("secondary VCOMP fields");
     auto value=b.modify(b.read(2*src+bits(w,35,2)),bits(w,37,2));
     auto result=b.node(op?SecondaryOp::Rsqrt:SecondaryOp::Reciprocal,value);
     for(unsigned i=0;i<4;++i)if(mask&(1u<<i))b.write(2*dest+i,result);
     ended=bits(w,50,1);
   }else reject("unsupported secondary opcode");
 }
 if(!ended)throw std::runtime_error("secondary missing END");
 return std::move(b.ir);
}
std::array<float,SecondaryIR::registers> evaluate_secondary(const SecondaryIR& ir,const std::array<float,SecondaryIR::registers>& input){
 std::vector<float> values;values.reserve(ir.nodes.size());
 for(const auto& n:ir.nodes){float v=0;switch(n.op){
   case SecondaryOp::Input:v=input.at(n.a);break;
   case SecondaryOp::Constant:v=n.constant;break;
   case SecondaryOp::Negate:v=-values.at(n.a);break;
   case SecondaryOp::Abs:v=std::fabs(values.at(n.a));break;
   case SecondaryOp::Add:v=values.at(n.a)+values.at(n.b);break;
   case SecondaryOp::Multiply:v=values.at(n.a)*values.at(n.b);break;
   case SecondaryOp::Reciprocal:v=1.f/values.at(n.a);break;
   case SecondaryOp::Rsqrt:v=1.f/std::sqrt(values.at(n.a));break;
 }values.push_back(v);}
 auto out=input;for(unsigned i=0;i<out.size();++i)if(ir.outputs[i]!=SecondaryIR::invalid)out[i]=values.at(ir.outputs[i]);
 return out;
}
SecondaryUniformPlan prepare_secondary_uniforms(const Program& p){
 SecondaryUniformPlan plan;plan.ir=decode_secondary(p.secondary);
 constexpr unsigned regs=SecondaryIR::registers;
 if(p.defaultUniformWords){
   if(p.defaultUniformBase==UINT32_MAX||p.defaultContainerWords!=p.defaultUniformWords||
      p.defaultUniformBase>=regs||p.defaultUniformWords>regs-p.defaultUniformBase)
     throw UsseContextUnsupported(UsseContext::secondary_program);
   plan.uniformBase=p.defaultUniformBase;plan.uniformWords=p.defaultUniformWords;
 }
 if(!p.literals.empty()){
   if(p.literalBase>=regs||!p.literalContainerWords||p.literalContainerWords>regs-p.literalBase)
     throw UsseContextUnsupported(UsseContext::secondary_program);
   for(auto [offset,raw]:p.literals){
     if(offset>=p.literalContainerWords)throw UsseContextUnsupported(UsseContext::secondary_program);
     unsigned reg=p.literalBase+offset;
     if(reg>=plan.uniformBase&&reg-plan.uniformBase<plan.uniformWords)
       throw UsseContextUnsupported(UsseContext::secondary_program);
     plan.literalBits.emplace(reg,raw);
   }
 }
 for(const auto& n:plan.ir.nodes)if(n.op==SecondaryOp::Input){
   bool uniform=n.a>=plan.uniformBase&&n.a-plan.uniformBase<plan.uniformWords;
   if(!uniform&&!plan.literalBits.contains(n.a))
     throw UsseContextUnsupported(UsseContext::secondary_program);
 }
 return plan;
}
std::array<float,SecondaryIR::registers> run_secondary_uniforms(
 const SecondaryUniformPlan& plan,std::span<const float> uniforms){
 if(uniforms.size()!=plan.uniformWords)throw std::runtime_error("secondary uniform count");
 std::array<float,SecondaryIR::registers> sa{};
 for(unsigned i=0;i<uniforms.size();++i)sa[plan.uniformBase+i]=uniforms[i];
 for(auto [reg,raw]:plan.literalBits)sa.at(reg)=std::bit_cast<float>(raw);
 return evaluate_secondary(plan.ir,sa);
}
std::vector<unsigned> secondary_push_registers(const SecondaryUniformPlan& plan){
 if(plan.uniformBase||!plan.uniformWords||plan.uniformWords>16)throw UsseContextUnsupported(UsseContext::secondary_program);
 std::vector<unsigned> regs;
 for(unsigned i=0;i<plan.uniformWords;++i)regs.push_back(i);
 for(unsigned i=plan.uniformWords;i<SecondaryIR::registers;++i)
   if(plan.literalBits.contains(i)||plan.ir.outputs[i]!=SecondaryIR::invalid)regs.push_back(i);
 if(regs.size()>16)throw UsseContextUnsupported(UsseContext::secondary_program);
 return regs;
}
std::array<float,16> secondary_push_values(const SecondaryUniformPlan& plan,std::span<const float> uniforms){
 auto regs=secondary_push_registers(plan);auto sa=run_secondary_uniforms(plan,uniforms);
 std::array<float,16> result{};for(unsigned i=0;i<regs.size();++i)result[i]=sa[regs[i]];
 return result;
}
std::vector<uint32_t> secondary_compute_spirv(const SecondaryIR& ir){
 Writer s;auto main=s.id(),ext=s.id(),vt=s.id(),ft=s.id(),ut=s.id(),fn=s.id(),len=s.id(),arr=s.id(),block=s.id(),bp=s.id(),fp=s.id(),buf=s.id(),one=s.id();
 std::array<uint32_t,SecondaryIR::registers> indices{};for(auto& i:indices)i=s.id();
 std::vector<uint32_t> v(ir.nodes.size());for(auto& id:v)id=s.id();
 s.op(17,{1});s.op(11,{ext,0x4c534c47,0x6474732e,0x3035342e,0});s.op(14,{0,1});
 s.op(15,{5,main,0x6e69616d,0});s.op(16,{main,17,1,1,1});
 s.op(71,{arr,6,4});s.op(71,{block,3});s.op(72,{block,0,35,0});s.op(71,{buf,34,0});s.op(71,{buf,33,0});
 s.op(19,{vt});s.op(22,{ft,32});s.op(21,{ut,32,0});s.op(33,{fn,vt});s.op(43,{ut,len,SecondaryIR::registers});
 for(unsigned i=0;i<indices.size();++i)s.op(43,{ut,indices[i],i});
 s.op(43,{ft,one,0x3f800000});s.op(28,{arr,ft,len});s.op(30,{block,arr});s.op(32,{bp,2,block});s.op(32,{fp,2,ft});s.op(59,{bp,buf,2});
 for(size_t i=0;i<v.size();++i)if(ir.nodes[i].op==SecondaryOp::Constant)s.op(43,{ft,v[i],std::bit_cast<uint32_t>(ir.nodes[i].constant)});
 s.op(54,{vt,main,0,fn});s.op(248,{s.id()});
 for(size_t i=0;i<v.size();++i){const auto& n=ir.nodes[i];auto id=v[i];switch(n.op){
   case SecondaryOp::Input:{auto ptr=s.id();s.op(65,{fp,ptr,buf,indices[0],indices.at(n.a)});s.op(61,{ft,id,ptr});break;}
   case SecondaryOp::Constant:break;
   case SecondaryOp::Negate:s.op(127,{ft,id,v.at(n.a)});break;
   case SecondaryOp::Abs:s.op(12,{ft,id,ext,4,v.at(n.a)});break;
   case SecondaryOp::Add:s.op(129,{ft,id,v.at(n.a),v.at(n.b)});break;
   case SecondaryOp::Multiply:s.op(133,{ft,id,v.at(n.a),v.at(n.b)});break;
   case SecondaryOp::Reciprocal:s.op(136,{ft,id,one,v.at(n.a)});break;
   case SecondaryOp::Rsqrt:s.op(12,{ft,id,ext,32,v.at(n.a)});break;
 }}
 for(unsigned i=0;i<ir.outputs.size();++i)if(ir.outputs[i]!=SecondaryIR::invalid){
   auto ptr=s.id();s.op(65,{fp,ptr,buf,indices[0],indices[i]});s.op(62,{ptr,v.at(ir.outputs[i])});
 }
 s.op(253,{});s.op(56,{});return s.finish();
}
}
