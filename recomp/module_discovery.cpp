#include "vita.hpp"
#include <array>
#include <bit>
#include <fstream>
#include <algorithm>
#include <map>
#include <stdexcept>
namespace pitaya {
// Original implementation of FIPS 180-4 SHA-256; standard constants.
std::string sha256(std::span<const uint8_t> input){
 static constexpr uint32_t k[]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
 std::array<uint32_t,8> h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
 uint64_t len=input.size(), padded=((len+9+63)/64)*64, bits=len*8;
 for(uint64_t p=0;p<padded;p+=64){
   uint32_t w[64]{};
   for(unsigned i=0;i<64;++i){uint64_t at=p+i;uint8_t x=at<len?input[at]:at==len?0x80:at>=padded-8?uint8_t(bits>>((padded-1-at)*8)):0;w[i/4]=(w[i/4]<<8)|x;}
   for(unsigned i=16;i<64;++i){auto a=w[i-15],b=w[i-2];w[i]=w[i-16]+(std::rotr(a,7)^std::rotr(a,18)^(a>>3))+w[i-7]+(std::rotr(b,17)^std::rotr(b,19)^(b>>10));}
   auto [a,b,c,d,e,f,g,j]=h;
   for(unsigned i=0;i<64;++i){uint32_t t=j+(std::rotr(e,6)^std::rotr(e,11)^std::rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i];uint32_t u=(std::rotr(a,2)^std::rotr(a,13)^std::rotr(a,22))+((a&b)^(a&c)^(b&c));j=g;g=f;f=e;e=d+t;d=c;c=b;b=a;a=t+u;}
   std::array<uint32_t,8> next={a,b,c,d,e,f,g,j};for(unsigned i=0;i<8;++i)h[i]+=next[i];
 }
 std::string hex;for(auto x:h)for(int shift=28;shift>=0;shift-=4)hex+="0123456789abcdef"[(x>>shift)&15];return hex;
}
std::vector<ModuleCandidate> discover_modules(const std::filesystem::path& dir){
 std::vector<ModuleCandidate> result;std::vector<std::filesystem::path> paths;
 if(dir.empty()||!std::filesystem::is_directory(dir))return result;
 for(const auto& entry:std::filesystem::directory_iterator(dir)){
   if(entry.is_symlink()||!entry.is_regular_file())continue;
   auto ext=entry.path().extension().string();for(auto& c:ext)if(c>='A'&&c<='Z')c+=32;
   if(ext==".suprx"){if(paths.size()>=32)throw std::runtime_error("module candidate limit");paths.push_back(entry.path());}
 }
 std::sort(paths.begin(),paths.end());std::map<std::string,unsigned> seen;uint64_t total=0,uniqueBytes=0;
 for(const auto& path:paths){
   ModuleCandidate c;c.path=path;c.ordinal=unsigned(result.size()+1);c.basename=path.filename().string();c.source="folder";
   // The launcher stages safe basenames with an ordinal/source prefix.
   if(c.basename.size()>14&&c.basename.starts_with("module-")&&c.basename[9]=='-'){
     auto rest=c.basename.substr(10);
     for(auto src:{"saf-repeat","saf","folder"}){std::string prefix=std::string(src)+"-";if(rest.starts_with(prefix)){c.source=src;c.basename=rest.substr(prefix.size());break;}}
   }
   for(auto& ch:c.basename)if(!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='.'||ch=='-'||ch=='_'))ch='_';
   c.basename.resize(std::min<size_t>(c.basename.size(),128));
   c.size=std::filesystem::file_size(path);if(!c.size||c.size>64u*1024*1024||total+c.size>128u*1024*1024)throw std::runtime_error("guest file size limit");total+=c.size;
   std::vector<uint8_t> bytes(size_t(c.size));std::ifstream f(path,std::ios::binary);if(!f.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||f.peek()!=std::char_traits<char>::eof())throw std::runtime_error("guest read failed");
   c.digest=sha256(bytes);auto [it,fresh]=seen.emplace(c.digest,c.ordinal);
   if(!fresh)c.duplicateOf=it->second;
   else{uniqueBytes+=c.size;if(seen.size()>7||uniqueBytes>64u*1024*1024)throw std::runtime_error("module count or unique bytes limit");}
   result.push_back(std::move(c));
 }
 return result;
}
}
