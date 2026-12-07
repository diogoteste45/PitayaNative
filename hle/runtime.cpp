#include "runtime.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <limits>
#include <stdexcept>
namespace pitaya::hle {
void Imports::bind(uint32_t nid,std::function<int32_t(std::span<const uint32_t>)> fn){handlers[nid]=std::move(fn);}
int32_t Imports::invoke(uint32_t nid,std::span<const uint32_t> a) const {
  auto it=handlers.find(nid);if(it!=handlers.end()){if(sink){auto n=names.find(nid);if(n!=names.end())sink("[HLE] call "+n->second);}return it->second(a);}
  char code[16];std::snprintf(code,sizeof code,"%08x",unsigned(nid));
  auto n=names.find(nid);std::string message="[HLE] unimplemented NID 0x";message+=code;
  if(n!=names.end())message+=" "+n->second;
  if(sink)sink(message);else std::fprintf(stderr,"%s\n",message.c_str());
  return unsupported;
}
void Memory::attach(std::span<uint8_t> data,uint32_t guestBase,size_t heapStart,size_t reserve){
  std::lock_guard guard(lock);if(data.empty()||reserve>data.size()||heapStart>data.size()-reserve||uint64_t(guestBase)+data.size()>0x100000000ULL)throw std::runtime_error("guest memory attach");
  external=data;base=guestBase;next=heapStart;limit=data.size()-reserve;
}
uint32_t Memory::allocate(size_t n,size_t a){
  std::lock_guard guard(lock);
  if(!n || !a || (a&(a-1)) || a>4096)throw std::runtime_error("invalid allocation");
  if(next>std::numeric_limits<size_t>::max()-(a-1))throw std::bad_alloc();
  size_t p=(next+a-1)&~(a-1);
  auto len=external.empty()?bytes.size():limit;
  if(p>len || n>len-p || uint64_t(base)+p+n>UINT32_MAX)throw std::bad_alloc();
  next=p+n;return base+static_cast<uint32_t>(p);
}
std::span<uint8_t> Memory::view(uint32_t a,size_t n){
  auto data=external.empty()?std::span<uint8_t>(bytes):external;
  if(a<base||uint64_t(a)-base>data.size()||n>data.size()-(a-base))throw std::out_of_range("guest memory");
  return data.subspan(a-base,n);
}
Semaphore::Semaphore(unsigned i,unsigned m):count(i),maximum(m){if(!m || i>m)throw std::invalid_argument("semaphore");}
bool Semaphore::wait(unsigned n,std::chrono::milliseconds t){
  if(!n || n>maximum)return false;
  std::unique_lock lk(m);if(!cv.wait_for(lk,t,[&]{return count>=n;}))return false;count-=n;return true;
}
bool Semaphore::signal(unsigned n){
  std::lock_guard lk(m);if(!n || n>maximum-count)return false;count+=n;cv.notify_all();return true;
}
void Event::set(uint32_t mask){std::lock_guard lk(m);bits|=mask;cv.notify_all();}
void Event::clear(uint32_t keep){std::lock_guard lk(m);bits&=keep;}
uint32_t Event::snapshot(){std::lock_guard lk(m);return bits;}
bool Event::wait_all(uint32_t mask,std::chrono::milliseconds t){
  if(!mask)return false;std::unique_lock lk(m);return cv.wait_for(lk,t,[&]{return (bits&mask)==mask;});
}
Filesystem::Filesystem(std::filesystem::path a,std::filesystem::path d):app(std::filesystem::weakly_canonical(a)),data(std::filesystem::weakly_canonical(d)){}
std::filesystem::path Filesystem::resolve(const std::string& guest) const {
  const std::filesystem::path* root=nullptr;std::string rel;
  if(guest=="ux0:/app"){root=&app;}else if(guest.starts_with("ux0:/app/")){root=&app;rel=guest.substr(9);}
  else if(guest=="ux0:/data"){root=&data;}else if(guest.starts_with("ux0:/data/")){root=&data;rel=guest.substr(10);}
  else throw std::runtime_error("unmapped mount");
  std::filesystem::path p(rel);
  if(p.is_absolute())throw std::runtime_error("absolute path");
  for(const auto& part:p)if(part=="..")throw std::runtime_error("path escape");
  auto resolved=std::filesystem::weakly_canonical(*root/p);
  auto [i,j]=std::mismatch(root->begin(),root->end(),resolved.begin(),resolved.end());
  if(i!=root->end())throw std::runtime_error("path escape");
  return resolved;
}
std::vector<uint8_t> Filesystem::read(const std::string& guest,size_t max) const {
  std::ifstream f(resolve(guest),std::ios::binary|std::ios::ate);
  if(!f)throw std::runtime_error("open failed");
  auto n=f.tellg();if(n<0 || static_cast<uint64_t>(n)>max)throw std::runtime_error("file too large");
  std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);
  if(!f.read(reinterpret_cast<char*>(b.data()),n))throw std::runtime_error("read failed");return b;
}
}
