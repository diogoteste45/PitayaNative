#include "module_probe.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <array>
#include <stdexcept>
namespace pitaya::hle {
namespace {
struct Fd {int value=-1;~Fd(){if(value>=0)::close(value);}};
bool read_at(int fd,uint64_t size,uint64_t at,std::span<uint8_t> out){
 if(at>size||out.size()>size-at||at>INT64_MAX)return false;
 size_t done=0;while(done<out.size()){
   auto n=::pread(fd,out.data()+done,out.size()-done,static_cast<off_t>(at+done));
   if(n<0&&errno==EINTR)continue;if(n<=0)return false;done+=size_t(n);
 }return true;
}
uint64_t le(std::span<const uint8_t> b,size_t at,unsigned n){
 uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(b[at+i])<<(8*i);return v;
}
bool safe_log(const std::string& path){
 if(path.empty()||path.size()>512)return false;
 for(unsigned char c:path)if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c=='/'))return false;
 return true;
}
}
std::string inspect_module_request(const Filesystem& fs,const std::string& guest){
 std::string report="module_load ";
 try{
   auto path=guest.find(':')==std::string::npos?"app0:/"+guest:guest;
   auto rel=fs.app_relative(path);
   if(!safe_log(rel))return report+"state=invalid_path";
   report+="name="+std::filesystem::path(rel).filename().string()+" path=app0:/"+rel;
   Fd fd;
   if(fs.external_app()){
     fd.value=fs.open_app(path);
     if(fd.value<0)return report+(fd.value==-ENOENT?" state=absent":" state=unreadable");
   }else{
     fd.value=::open(fs.resolve(path).c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
     if(fd.value<0)return report+(errno==ENOENT?" state=absent":" state=unreadable");
   }
   struct stat st{};if(::fstat(fd.value,&st)||!S_ISREG(st.st_mode)||st.st_size<0)return report+" state=not_regular_or_unreadable";
   auto size=uint64_t(st.st_size);report+=" state=present size="+std::to_string(size);
   std::array<uint8_t,128> header{};
   if(!read_at(fd.value,size,0,std::span(header).first(4)))return report+" format=truncated";
   const auto magic=le(header,0,4);
   if(magic==0x464c457f){
     if(!read_at(fd.value,size,0,std::span(header).first(52)))return report+" format=truncated_elf";
     bool arm=header[4]==1&&header[5]==1&&header[6]==1&&le(header,18,2)==40;
     return report+(arm?" format=ELF32_ARM protection=not_indicated":" format=unsupported_ELF protection=unknown");
   }
   if(magic!=0x00454353)return report+" format=unknown protection=unknown";
   if(!read_at(fd.value,size,0,header)||le(header,4,4)!=3||le(header,10,2)!=1)return report+" format=unsupported_SELF protection=unknown";
   uint64_t elfAt=le(header,64,8),phAt=le(header,72,8),infoAt=le(header,88,8);
   std::array<uint8_t,52> elf{};
   if(!read_at(fd.value,size,elfAt,elf)||le(elf,0,4)!=0x464c457f||elf[4]!=1||elf[5]!=1||elf[6]!=1||le(elf,18,2)!=40)return report+" format=invalid_SELF_ELF protection=unknown";
   unsigned count=unsigned(le(elf,44,2));if(!count||count>16||le(elf,42,2)!=32||phAt>size||infoAt>size||count*32ull>size-phAt||count*32ull>size-infoAt)return report+" format=invalid_SELF_table protection=unknown";
   unsigned plain=0,protectedCount=0,unknown=0,compressed=0,unknownCompression=0;
   for(unsigned i=0;i<count;++i){
     std::array<uint8_t,32> ph{},info{};
     if(!read_at(fd.value,size,phAt+i*32ull,ph)||!read_at(fd.value,size,infoAt+i*32ull,info))return report+" format=invalid_SELF_table protection=unknown";
     auto type=le(ph,0,4);if((type!=1&&type!=0x60000000)||!le(ph,16,4))continue;
     auto off=le(info,0,8),len=le(info,8,8);if(off>size||len>size-off)return report+" format=invalid_SELF_segment protection=unknown";
     auto enc=le(info,24,8),comp=le(info,16,8);
     if(enc==2)++plain;else if(enc==1)++protectedCount;else ++unknown;
     if(comp==2)++compressed;else if(comp!=1)++unknownCompression;
   }
   return report+" format=SELFv3_ARM segments="+std::to_string(count)+" plaintext_segments="+std::to_string(plain)+" protected_segments="+std::to_string(protectedCount)+" unknown_protection_segments="+std::to_string(unknown)+" compressed_segments="+std::to_string(compressed)+" unknown_compression_segments="+std::to_string(unknownCompression)+" protection="+(protectedCount?"marked_protected":unknown||!plain?"unknown":"marked_plaintext");
 }catch(const std::exception&){return report+" state=invalid_or_unreadable";}
}
}
