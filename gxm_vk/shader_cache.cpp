#include "shader_cache.hpp"
#include "usse.hpp"
#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <unistd.h>
namespace pitaya::gxm {
namespace {
using Bytes=std::vector<uint8_t>;
constexpr uint64_t schema=12,limit=128*1024,slots=1024;
std::mutex cacheMutex;
std::atomic<uint64_t> serial{0};
void put(Bytes& b,uint64_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b.push_back(uint8_t(v>>(8*i)));}
uint64_t get(const Bytes& b,size_t p,unsigned n=4){uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(b[p+i])<<(8*i);return v;}
uint64_t checksum(std::span<const uint8_t> b){uint64_t h=14695981039346656037ull;for(auto v:b){h^=v;h*=1099511628211ull;}return h;}
Bytes key(const Program& p){
 Bytes b;put(b,schema,8);put(b,p.major);put(b,p.minor);put(b,p.sdk);put(b,p.flags);put(b,p.texunits);put(b,p.defaultUniformWords);put(b,p.defaultUniformBase);put(b,p.defaultContainerWords);put(b,p.literalBase);put(b,p.literalContainerWords);put(b,p.dependentSamplers.size());for(auto [sa,resource]:p.dependentSamplers){put(b,sa);put(b,resource);}
 for(const auto* s:{&p.primary,&p.secondary}){put(b,s->size());for(auto v:*s)put(b,v,8);}
 put(b,p.parameters.size());for(const auto& v:p.parameters){put(b,v.name.size());b.insert(b.end(),v.name.begin(),v.name.end());put(b,v.category);put(b,v.type);put(b,v.components);put(b,v.container);put(b,v.arraySize);put(b,v.resource);}
 put(b,p.literals.size());for(auto [a,v]:p.literals){put(b,a);put(b,v);}
 b.insert(b.end(),p.interface.begin(),p.interface.end());b.insert(b.end(),p.samplerQuery.begin(),p.samplerQuery.end());return b;
}
bool plausible(const std::vector<uint32_t>& w){
 if(w.size()<6||w[0]!=0x07230203||w[1]!=0x00010000||!w[3]||w[4])return false;
 for(size_t i=5;i<w.size();){size_t n=w[i]>>16;if(!n||n>w.size()-i)return false;i+=n;}return true;
}
}
std::vector<uint32_t> cached_spirv(const Program& p,const std::filesystem::path& dir,bool& hit){
 hit=false;if(dir.empty())return translate_spirv(p);
 auto k=key(p);if(k.size()>limit)return translate_spirv(p);
 std::lock_guard lock(cacheMutex);
 auto path=dir/("shader-"+std::to_string(checksum(k)%slots)+".bin");
 try{
  std::error_code ec;auto n=std::filesystem::file_size(path,ec);
  if(!ec&&n>=24&&n<=2*limit+24){
   Bytes b(n);std::ifstream f(path,std::ios::binary);
   if(f.read(reinterpret_cast<char*>(b.data()),b.size())&&get(b,0,8)==schema){
    auto kl=get(b,8),words=get(b,12);
    if(kl==k.size()&&words<=limit/4&&24+kl+words*4==b.size()&&std::equal(k.begin(),k.end(),b.begin()+24)){
     auto code=std::span<const uint8_t>(b).subspan(24+kl);
     if(checksum(code)==get(b,16,8)){
      std::vector<uint32_t> out;out.reserve(words);for(size_t i=0;i<words;++i)out.push_back(uint32_t(get(b,24+kl+4*i)));
      if(plausible(out)){hit=true;return out;}
     }
    }
   }
  }
 }catch(const std::exception&){}
 // Only a successful translation can populate the cache.
 auto out=translate_spirv(p);
 if(out.size()>limit/4||!plausible(out))return out;
 try{
  std::filesystem::create_directories(dir);
  Bytes code;for(auto w:out)put(code,w);
  Bytes b;put(b,schema,8);put(b,k.size());put(b,out.size());put(b,checksum(code),8);
  b.insert(b.end(),k.begin(),k.end());b.insert(b.end(),code.begin(),code.end());
  auto tmp=path;tmp+=".tmp-"+std::to_string(getpid())+"-"+std::to_string(serial++);
  std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f.write(reinterpret_cast<const char*>(b.data()),b.size());f.close();
  std::error_code ec;if(f)std::filesystem::rename(tmp,path,ec);if(!f||ec)std::filesystem::remove(tmp,ec);
 }catch(const std::exception&){}
 return out;
}
ShaderWarmup warm_shader_cache(std::span<const uint8_t> bytes,const std::filesystem::path& dir){
 ShaderWarmup result;
 if(dir.empty())return result;
 constexpr size_t maxScan=128*1024*1024,maxCandidates=1024;
 if(bytes.size()>maxScan){result.limited=true;return result;}
 for(size_t i=0;i+152<=bytes.size();++i){
   if(bytes[i]!='G'||bytes[i+1]!='X'||bytes[i+2]!='P'||bytes[i+3])continue;
   if(result.candidates>=maxCandidates){result.limited=true;break;}
   try{
     auto p=parse_gxp(bytes.subspan(i));
     ++result.candidates;bool hit=false;
     try{(void)cached_spirv(p,dir,hit);++result.translated;if(hit)++result.hits;}
     catch(const std::exception&){++result.rejected;}
   }catch(const std::exception&){}
 }
 return result;
}
ShaderWarmup warm_shader_cache_file(const std::filesystem::path& input,const std::filesystem::path& dir){
 ShaderWarmup result;
 if(dir.empty())return result;
 try{
   std::error_code ec;auto size=std::filesystem::file_size(input,ec);
   if(ec||size>128*1024*1024){result.limited=true;return result;}
   std::ifstream f(input,std::ios::binary);
   Bytes data(size);if(!f.read(reinterpret_cast<char*>(data.data()),data.size())){result.limited=true;return result;}
   return warm_shader_cache(data,dir);
 }catch(const std::exception&){result.limited=true;return result;}
}

}
