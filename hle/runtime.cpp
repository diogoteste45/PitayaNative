#include "runtime.hpp"
#include <cerrno>
#include <system_error>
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
  external=data;base=guestBase;next=heapStart;limit=data.size()-reserve;live.clear();freeRanges.clear();
}
uint32_t Memory::allocate(size_t n,size_t a){
  std::lock_guard guard(lock);
  if(!n||!a||(a&(a-1))||a>1024*1024)throw std::runtime_error("invalid allocation");
  auto len=external.empty()?bytes.size():limit;
  auto aligned=[&](size_t p){return size_t(((uint64_t(base)+p+a-1)&~uint64_t(a-1))-base);};
  auto claim=[&](size_t p){live.emplace(p,n);auto b=external.empty()?std::span<uint8_t>(bytes):external;std::fill_n(b.data()+p,n,0);return base+uint32_t(p);};
  for(auto it=freeRanges.begin();it!=freeRanges.end();++it){
    size_t begin=it->first,end=begin+it->second,p=aligned(begin);
    if(p>end||n>end-p)continue;
    freeRanges.erase(it);if(p>begin)freeRanges.emplace(begin,p-begin);if(p+n<end)freeRanges.emplace(p+n,end-p-n);return claim(p);
  }
  size_t p=aligned(next);
  if(p>len||n>len-p||uint64_t(base)+p+n>UINT32_MAX)throw std::bad_alloc();
  if(p>next)freeRanges.emplace(next,p-next);next=p+n;return claim(p);
}
void Memory::release(uint32_t a){
  std::lock_guard guard(lock);if(a<base)throw std::out_of_range("invalid allocation");
  size_t p=a-base;auto it=live.find(p);if(it==live.end())throw std::out_of_range("invalid allocation");
  size_t n=it->second;live.erase(it);
  auto b=external.empty()?std::span<uint8_t>(bytes):external;std::fill_n(b.data()+p,n,0);
  auto after=freeRanges.lower_bound(p);
  if(after!=freeRanges.begin()){auto before=std::prev(after);if(before->first+before->second==p){p=before->first;n+=before->second;freeRanges.erase(before);}}
  after=freeRanges.lower_bound(p);if(after!=freeRanges.end()&&p+n==after->first){n+=after->second;freeRanges.erase(after);}
  freeRanges.emplace(p,n);
}
bool Memory::allocation_contains(uint32_t a,size_t n){
  std::lock_guard guard(lock);
  if(a<base||!n)return false;
  size_t p=a-base;auto it=live.upper_bound(p);
  if(it==live.begin())return false;--it;
  return p-it->first<it->second&&n<=it->second-(p-it->first);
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
int32_t Event::wait(uint32_t mask,uint32_t mode,uint32_t& matched,std::chrono::microseconds timeout,bool poll){
 if(!mask)return int32_t(0x8002000du);
 if((mode&~7u)||(mode&6u)==6u)return int32_t(0x80020005u);
 std::unique_lock g(m);if(deleted)return int32_t(0x80028006u);
 if(!multiple&&waiting)return int32_t(0x800280e2u);
 auto ready=[&]{return deleted||((mode&1)?(bits&mask)!=0:(bits&mask)==mask);};
 if(!ready()){
  if(poll)return int32_t(0x800280e3u);
  ++waiting;bool ok=cv.wait_for(g,timeout,ready);--waiting;
  if(!ok)return int32_t(0x80028005u);
 }
 if(deleted)return int32_t(0x80028006u);
 matched=bits;if(mode&2)bits=0;else if(mode&4)bits&=~mask;return 0;
}
void Event::destroy(){std::lock_guard g(m);deleted=true;cv.notify_all();}
void Event::set(uint32_t mask){std::lock_guard lk(m);bits|=mask;cv.notify_all();}
void Event::clear(uint32_t keep){std::lock_guard lk(m);bits&=keep;}
uint32_t Event::snapshot(){std::lock_guard lk(m);return bits;}
bool Event::wait_all(uint32_t mask,std::chrono::milliseconds t){
  if(!mask)return false;std::unique_lock lk(m);return cv.wait_for(lk,t,[&]{return (bits&mask)==mask;});
}
namespace {
std::string lower_ascii(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c=char(c-'A'+'a');return s;}
[[noreturn]] void fs_error(int code){throw std::system_error(code,std::generic_category());}
std::filesystem::path checked_relative(const std::string& rel){
 if(rel.size()>1024||rel.find('\\')!=std::string::npos||rel.find(char(0))!=std::string::npos)fs_error(EINVAL);
 std::filesystem::path p(rel);if(p.is_absolute())fs_error(EACCES);
 for(const auto& part:p)if(part=="..")fs_error(EACCES);
 return p;
}
std::filesystem::path insensitive(const std::filesystem::path& root,const std::string& rel){
 auto current=root;for(const auto& part:checked_relative(rel)){
   if(part.empty()||part==".")continue;
   std::error_code ec;auto exact=current/part;
   std::filesystem::path selected;unsigned matches=0;
   if(std::filesystem::is_directory(current,ec)){
     for(auto& entry:std::filesystem::directory_iterator(current)){
       if(lower_ascii(entry.path().filename().string())==lower_ascii(part.string())){selected=entry.path();if(++matches>1)fs_error(EINVAL);}
     }
   }
   current=matches?selected:exact;
   auto status=std::filesystem::symlink_status(current,ec);if(std::filesystem::is_symlink(status))fs_error(EACCES);
 }
 return current;
}
}
Filesystem::Filesystem(std::filesystem::path a,std::filesystem::path d,std::string titleId,AppBackend source):app(std::filesystem::weakly_canonical(a)),data(std::filesystem::weakly_canonical(d)),savedata(data/"savedata"),title(lower_ascii(std::move(titleId))),backend(std::move(source)){
 if(!title.empty()&&(title.size()!=9||title.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789")!=std::string::npos))fs_error(EINVAL);
 if(std::filesystem::is_symlink(std::filesystem::symlink_status(savedata)))fs_error(EACCES);
}
bool Filesystem::is_app(const std::string& guest)const{
 auto g=lower_ascii(guest);return g.starts_with("app0:")||g=="ux0:/app"||g.starts_with("ux0:/app/");
}
std::string Filesystem::app_relative(const std::string& guest)const{
 auto g=lower_ascii(guest);std::string rel;
 if(g=="app0:"||g=="app0:/")return {};
 if(g.starts_with("app0:"))rel=guest.substr(g.starts_with("app0:/")?6:5);
 else if(g=="ux0:/app"||g=="ux0:/app/"){if(!title.empty())fs_error(ENOENT);return {};}
 else if(g.starts_with("ux0:/app/")){
   rel=guest.substr(9);
   if(!title.empty()){
      auto slash=rel.find('/');if(lower_ascii(rel.substr(0,slash))!=title)fs_error(ENOENT);
      rel=slash==std::string::npos?std::string{}:rel.substr(slash+1);
   }
 }else fs_error(ENOENT);
 // Normalize benign dot segments and trailing separators consistently for local and SAF backends.
 auto checked=checked_relative(rel);std::string normalized;
 for(const auto& part:checked){if(part.empty()||part==".")continue;if(!normalized.empty())normalized+='/';normalized+=part.string();}
 return normalized;
}
int Filesystem::open_app(const std::string& guest)const{
 auto rel=app_relative(guest);if(rel.empty())return -EISDIR;
 return backend.open?backend.open(rel):-ENOSYS;
}
int Filesystem::stat_app(const std::string& guest,AppEntry& out)const{return backend.stat?backend.stat(app_relative(guest),out):-ENOSYS;}
int Filesystem::list_app(const std::string& guest,std::vector<AppEntry>& out)const{return backend.list?backend.list(app_relative(guest),out):-ENOSYS;}
bool Filesystem::writable(const std::string& guest)const{auto g=lower_ascii(guest);return g.starts_with("ux0:/data/")||g.starts_with("savedata0:");}
std::filesystem::path Filesystem::resolve(const std::string& guest) const {
  auto g=lower_ascii(guest);
  if(is_app(guest)){if(external_app())fs_error(ENOSYS);return insensitive(app,app_relative(guest));}
  if(g=="ux0:/data")return data;
  if(g.starts_with("ux0:/data/"))return insensitive(data,guest.substr(10));
  if(g=="savedata0:/"||g=="savedata0:")return savedata;
  if(g.starts_with("savedata0:"))return insensitive(savedata,guest.substr(g.starts_with("savedata0:/")?11:10));
  fs_error(ENOENT);
}
std::filesystem::path Filesystem::mutation_path(const std::string& guest)const{
  if(!writable(guest))throw std::runtime_error("read-only mount");
  auto path=resolve(guest);
  // Never rename/remove either mount root, even through '.' or a symlink alias.
  if(path==data||path==savedata)throw std::runtime_error("mount root mutation");
  return path;
}
std::vector<uint8_t> Filesystem::read(const std::string& guest,size_t max) const {
  std::ifstream f(resolve(guest),std::ios::binary|std::ios::ate);
  if(!f)throw std::runtime_error("open failed");
  auto n=f.tellg();if(n<0 || static_cast<uint64_t>(n)>max)throw std::runtime_error("file too large");
  std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);
  if(!f.read(reinterpret_cast<char*>(b.data()),n))throw std::runtime_error("read failed");return b;
}
}
