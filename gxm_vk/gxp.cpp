#include "gxp.hpp"
#include <stdexcept>
namespace pitaya::gxm {
namespace {
uint64_t read(std::span<const uint8_t> b,uint64_t pos,unsigned n){
 if(pos>b.size()||n>b.size()-pos)throw std::runtime_error("truncated GXP");
 uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(b[pos+i])<<(i*8);return v;
}
}
Program parse_gxp(std::span<const uint8_t> b){
 if(b.size()<152||read(b,0,4)!=0x00505847)throw std::runtime_error("invalid GXP header");
 auto length=read(b,8,4);if(length<152||length>b.size()||length>16*1024*1024)throw std::runtime_error("invalid GXP size");
 b=b.first(length);if(b[4]!=1||b[5]<4)throw std::runtime_error("unsupported GXP version");
 const size_t prefix=b[5]>=5?156:152;if(b.size()<prefix)throw std::runtime_error("truncated GXP versioned header");
 auto u=[&](size_t p){return uint32_t(read(b,p,4));};
 Program result{b[4],b[5],uint16_t(read(b,6,2)),u(20)};
 result.texunits=u(28);result.defaultUniformWords=u(100);
 uint32_t dataBase=UINT32_MAX,dataWords=0;
 auto containers=u(144);
 if(containers){
   uint64_t start=148ull+u(148);
   if(containers>256||start<prefix||start+uint64_t(containers)*8>b.size())throw std::runtime_error("GXP container table out of range");
   for(unsigned i=0;i<containers;++i){
     auto pos=start+i*8;
     auto index=read(b,pos,2);auto base=uint32_t(read(b,pos+4,2)),words=uint32_t(read(b,pos+6,2));
     if(index==16){if(result.literalBase!=UINT32_MAX)throw std::runtime_error("duplicate literal container");result.literalBase=base;result.literalContainerWords=words;}
     if(index==19){if(dataBase!=UINT32_MAX)throw std::runtime_error("duplicate data container");dataBase=base;dataWords=words;}
     if(index==14){
       if(result.defaultUniformBase!=UINT32_MAX)throw std::runtime_error("duplicate default uniform container");
       result.defaultUniformBase=uint32_t(read(b,pos+4,2));result.defaultContainerWords=uint32_t(read(b,pos+6,2));
     }
   }
 }
 if(auto count=u(128);count){
   uint64_t start=132ull+u(132);
   if(dataBase==UINT32_MAX||count>128||start<prefix||start+uint64_t(count)*4>b.size())throw std::runtime_error("GXP dependent sampler table out of range");
   for(unsigned i=0;i<count;++i){
     auto p=start+i*4;unsigned resource=read(b,p,2),offset=read(b,p+2,2);
     if(resource>=128||offset>=dataWords||dataBase+offset>=256)throw std::runtime_error("GXP dependent sampler entry out of range");
     if(!result.dependentSamplers.emplace(dataBase+offset,resource).second)throw std::runtime_error("duplicate dependent sampler SA word");
   }
 }
 if(result.literalBase==UINT32_MAX){result.literalBase=dataBase;result.literalContainerWords=dataWords;}
 auto table=[&](size_t offset,std::array<uint8_t,32>& out){
   if(!u(offset))return;auto start=uint64_t(offset)+u(offset);
   if(start<prefix||start+out.size()>b.size())throw std::runtime_error("GXP interface table out of range");
   for(size_t i=0;i<out.size();++i)out[i]=b[start+i];
 };
 table(44,result.interface);if(result.minor>=5)table(152,result.samplerQuery);
 auto instructions=[&](size_t countAt,size_t offsetAt,std::vector<uint64_t>& out){
   auto count=u(countAt);if(!count)return;
   auto start=uint64_t(offsetAt)+u(offsetAt);
   if(count>1048576||start<prefix||start+uint64_t(count)*8>b.size())throw std::runtime_error("GXP instruction table out of range");
   out.reserve(count);for(unsigned i=0;i<count;++i)out.push_back(read(b,start+uint64_t(i)*8,8));
 };
 instructions(60,64,result.primary);instructions(68,72,result.secondary);
 auto literalCount=u(0x70);if(literalCount){auto start=0x74ULL+u(0x74);if(literalCount>65536||start<prefix||start+uint64_t(literalCount)*8>b.size())throw std::runtime_error("GXP literal table out of range");for(unsigned i=0;i<literalCount;++i){auto p=start+uint64_t(i)*8;if(!result.literals.emplace(u(p),u(p+4)).second)throw std::runtime_error("duplicate GXP literal");}}
 auto count=u(36);if(!count)return result;
 auto start=40ULL+u(40);if(count>65536||start<prefix||start+uint64_t(count)*16>b.size())throw std::runtime_error("GXP parameter table out of range");
 for(unsigned i=0;i<count;++i){
   auto p=start+uint64_t(i)*16;
   auto name=static_cast<int64_t>(p)+static_cast<int32_t>(u(p));
   if(name<0||uint64_t(name)>=b.size())throw std::runtime_error("GXP parameter name out of range");
   auto end=uint64_t(name);while(end<b.size()&&b[end]&&end-uint64_t(name)<1024)++end;
   if(end==b.size()||b[end])throw std::runtime_error("unterminated GXP name");
   result.parameters.push_back({std::string(reinterpret_cast<const char*>(b.data()+name),end-name),uint8_t(b[p+4]&15),uint8_t(b[p+4]>>4),uint8_t(b[p+5]&15),uint8_t(b[p+5]>>4),u(p+8),u(p+12)});
 }
 return result;
}
}
