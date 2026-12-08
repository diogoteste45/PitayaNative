#include "kernel.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <fcntl.h>
#include <cerrno>
using namespace pitaya::hle;
int main(){
 auto dir=std::filesystem::temp_directory_path()/"pitaya-io-fixture";std::filesystem::remove_all(dir);std::filesystem::create_directories(dir/"savedata");
 {std::ofstream f(dir/"hello.txt");f<<"pitaya";}
 Kernel k(65536);k.mount(dir,dir);
 auto put=[&](std::string s){auto a=k.memory.allocate(s.size()+1,4);auto b=k.memory.view(a,s.size()+1);std::copy(s.begin(),s.end(),b.begin());b.back()=0;return a;};
 auto call=[&](uint32_t nid,std::initializer_list<uint32_t> a){return k.imports.invoke(nid,{a.begin(),a.size()});};
 // Firmware revision validation is stateless, including repeated requests.
 if(call(0x50F2F2AA,{0x01800001u})||call(0x50F2F2AA,{0x02100002u})||call(0x50F2F2AA,{0x02100002u}))return 81;
 for(auto revision:{0u,0x017fffffu,0x01800000u,0x02100000u})
   if(call(0x50F2F2AA,{revision})!=int32_t(0x80020005u))return 82;
 auto path=put("ux0:/app/hello.txt"),buf=k.memory.allocate(16,4);
 // RTC date conversion and clock API regressions.
 auto dt=k.memory.allocate(16,4),ticks=k.memory.allocate(8,8);
 auto read32=[&](uint32_t p){auto v=k.memory.view(p,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(v[i])<<(8*i);return x;};
 if(call(0x811313B3,{})!=1000000||call(0x23F79274,{ticks})||!read32(ticks+4))return 60;
 if(call(0xA6C36B6A,{dt,0,0,0})||read32(dt)!=0x000107b2u||call(0xC995DE02,{dt,ticks})||read32(ticks)||read32(ticks+4))return 61;
 if(call(0xA6C36B6A,{dt,0,951782400,0})||call(0xC995DE02,{dt,ticks})||read32(ticks)!=951782400)return 62;
 if(call(0x70FDE8F1,{dt,0})||call(0x4B879059,{ticks,0})||read32(ticks+4)>=1000000)return 63;
 auto now=call(0x0039BE45,{ticks});if(now<=0||uint32_t(now)!=read32(ticks))return 64;
 auto tm=k.memory.allocate(36,4);auto seconds=k.memory.allocate(4,4);auto put32=[&](uint32_t p,uint32_t v){auto bytes=k.memory.view(p,4);for(unsigned i=0;i<4;++i)bytes[i]=uint8_t(v>>(8*i));};
 put32(seconds,951782400);
 if(uint32_t(call(0xBCA437CD,{seconds,tm}))!=tm||read32(tm+12)!=29||read32(tm+16)!=1||read32(tm+20)!=100)return 67;
 if(uint32_t(call(0x94F041ED,{seconds,tm}))!=tm||call(0x890BDC39,{tm,seconds,ticks})||read32(seconds)!=951782400||read32(ticks)!=951782400||read32(ticks+4))return 68;
 put32(tm,60);
 if(call(0x890BDC39,{tm,seconds,ticks})||read32(seconds)!=951782460||read32(tm)!=0||read32(tm+4)!=1)return 69;
 auto src=put("abc");if(uint32_t(call(0xC458D60A,{buf,src,8}))!=buf||read32(buf)!=0x00636261u||read32(buf+4))return 65;
 if(uint32_t(call(0x2E3B02A1,{buf,src,3}))!=buf||read32(buf)!=0x00636261u)return 66;
 auto input=call(0xC1727F59,{}),output=call(0xE5AA625C,{}),error=call(0xFA5E3ADA,{});
 if(input<=0||output<=0||error<=0||input==output||output==error||input==error)return 70;
 if(call(0xFDB32293,{uint32_t(input),buf,8})||call(0x34EFD876,{uint32_t(output),src,3})!=3||call(0x34EFD876,{uint32_t(error),src,2})!=2||k.stdio_snapshot(1)!="abc"||k.stdio_snapshot(2)!="ab")return 71;
 if(k.seek(output,0,0)!=int32_t(0x8001001du)||call(0x34EFD876,{uint32_t(input),src,3})!=int32_t(0x80010009u))return 72;
 if(call(0xC70B8886,{uint32_t(output)})||call(0x34EFD876,{uint32_t(output),src,3})!=int32_t(0x80010009u))return 73;
 // Public mutex aliases, recursive count, ownership and nonblocking wait.
 Kernel::guestThreadId=1;auto mx=call(0xED53334A,{0,2,1,0});if(mx<=0)return 74;
 if(call(0x1D8D7945,{uint32_t(mx),2,0})||call(0x1A372EC8,{uint32_t(mx),4})!=int32_t(0x80028144u))return 75;
 Kernel::guestThreadId=2;
 if(call(0x72FC1F54,{uint32_t(mx),1})!=int32_t(0x80028145u)||call(0x1A372EC8,{uint32_t(mx),1})!=int32_t(0x80028146u))return 76;
  auto waitWord=k.memory.allocate(4,4);put32(waitWord,1000);
 if(call(0x1D8D7945,{uint32_t(mx),1,waitWord})!=int32_t(0x80028005u)||read32(waitWord)!=0)return 80;
 Kernel::guestThreadId=1;
 if(call(0x1A372EC8,{uint32_t(mx),3}))return 77;
 Kernel::guestThreadId=2;
 if(call(0x72FC1F54,{uint32_t(mx),1})||call(0x1A372EC8,{uint32_t(mx),1})||call(0xCB78710D,{uint32_t(mx)}))return 78;
 if(call(0x72FC1F54,{uint32_t(mx),1})!=int32_t(0x80028141u))return 79;
 Kernel::guestThreadId=1;
 auto fd=call(0x6C60AC61,{path,1,0});if(fd<1)return 1;
 if(call(0xFDB32293,{uint32_t(fd),buf,16})!=6)return 2;
 auto b=k.memory.view(buf,6);if(std::string(b.begin(),b.end())!="pitaya")return 3;
 // Position-independent reads must not modify the current file position.
 auto fdStat=k.memory.allocate(0x58,8);
 if(call(0x57F8CD25,{uint32_t(fd),fdStat})||k.memory.view(fdStat+8,1)[0]!=6)return 37;
 if(call(0x52315AD7,{uint32_t(fd),buf,2,0,2,0})!=2||std::string(b.begin(),b.begin()+2)!="ta"||k.seek(fd,0,1)!=6)return 38;
 if(call(0x52315AD7,{uint32_t(fd),buf,1,0,0,1})!=0||k.seek(fd,0,1)!=6)return 39;
 if(call(0x52315AD7,{uint32_t(fd),buf,2,0,0xffffffffu,0xffffffffu})!=int32_t(0x80010016u))return 40;
 if(k.seek(fd,0,0)!=0||call(0xFDB32293,{uint32_t(fd),buf,6})!=6||std::string(b.begin(),b.end())!="pitaya")return 45;
 if(call(0x8FFFF5A8,{uint32_t(fd),buf,1,0,0,0})!=int32_t(0x80010009u))return 46;
 if(call(0xC70B8886,{uint32_t(fd)}))return 4;
 if(call(0x57F8CD25,{uint32_t(fd),fdStat})!=int32_t(0x80010009u))return 41;
 if(call(0x6C60AC61,{put("ux0:/app/../hello.txt"),1,0})!=int32_t(0x8001000du))return 5;
 auto d=call(0xA9283DD0,{put("ux0:/app")});if(d<1||call(0x422A221A,{uint32_t(d)}))return 6;
 auto save=put("ux0:/data/save.bin");
 auto wf=call(0x6C60AC61,{save,0x603,0600});if(wf<=0)return 7;
 if(call(0x34EFD876,{uint32_t(wf),buf,6})!=6||k.seek(wf,0,0)!=0)return 8;
 std::fill(b.begin(),b.end(),0);if(call(0xFDB32293,{uint32_t(wf),buf,6})!=6||std::string(b.begin(),b.end())!="pitaya")return 9;
 auto patch=put("XY");
 if(call(0x8FFFF5A8,{uint32_t(wf),patch,2,0,2,0})!=2||k.seek(wf,0,1)!=6)return 47;
 if(call(0x16512F59,{uint32_t(wf),0})||call(0x16512F59,{uint32_t(wf),1})!=int32_t(0x80010016u))return 48;
 if(call(0x52315AD7,{uint32_t(wf),buf,6,0,0,0})!=6||std::string(b.begin(),b.end())!="piXYya")return 49;
 if(call(0x8FFFF5A8,{uint32_t(wf),patch,2,0,0xffffffffu,0xffffffffu})!=int32_t(0x80010016u))return 50;
 // Restore the buffer expected by the remaining original fixtures.
 std::copy_n("pitaya",6,b.begin());
 if(call(0xC70B8886,{uint32_t(wf)}))return 10;
 if(call(0x16512F59,{uint32_t(wf),0})!=int32_t(0x80010009u))return 51;
 auto st=k.memory.allocate(0x160,8);if(call(0xBCA5B623,{save,st})||k.memory.view(st+8,1)[0]!=6)return 11;
 if(call(0xE20ED0F3,{save})||std::filesystem::exists(dir/"save.bin"))return 12;
 if(call(0x6C60AC61,{path,0x402,0})>=0)return 13;
 auto sd=put("savedata0:/slot.bin");
 auto sf=call(0x6C60AC61,{sd,0x603,0600});if(sf<=0)return 14;
 if(call(0x34EFD876,{uint32_t(sf),buf,6})!=6||call(0xC70B8886,{uint32_t(sf)}))return 15;
 if(call(0x6C60AC61,{put("savedata0:/../escape.bin"),0x603,0600})>=0)return 16;
 auto renamed=put("savedata0:/renamed.bin");
 if(call(0xF737E369,{sd,renamed})||std::filesystem::exists(dir/"savedata"/"slot.bin")||!std::filesystem::exists(dir/"savedata"/"renamed.bin"))return 18;
 auto opt=k.memory.allocate(16,4);if(call(0x4912F748,{renamed,sd,opt})||call(0x4912F748,{sd,renamed,0})>=0)return 19;
 if(call(0xF737E369,{path,renamed})>=0||call(0xF737E369,{sd,save})>=0||call(0xF737E369,{sd,put("savedata0:/../escape")})>=0)return 20;
 auto folder=put("savedata0:/slotdir");
 if(call(0x9670D39F,{folder,0700})||call(0xFFFB4D76,{folder,0})>=0||call(0xFFFB4D76,{folder,opt}))return 21;
 if(call(0xE9F91EC8,{put("savedata0:/")})>=0||call(0xE9F91EC8,{put("savedata0:/." )})>=0||!std::filesystem::exists(dir/"savedata"))return 22;
 if(call(0xE20ED0F3,{sd}))return 17;
 std::filesystem::create_directories(dir/"app"/"Data");
 {std::ofstream f(dir/"app"/"Data"/"Test.TXT");f<<"fixture";}
 k.mount(dir/"app",dir,"TEST00001");
 for(auto p:{"app0:/data/test.txt","app0:data/test.txt","app0:/./Data//Test.TXT","UX0:/APP/test00001/DATA/TEST.TXT"}){
   auto h=call(0x6C60AC61,{put(p),1,0});if(h<1||call(0xFDB32293,{uint32_t(h),buf,7})!=7||call(0xC70B8886,{uint32_t(h)}))return 23;
 }
 if(call(0x6C60AC61,{put("ux0:/app/TEST00002/data/test.txt"),1,0})!=int32_t(0x80010002u))return 24;
 if(call(0x6C60AC61,{put("app0:/data/test.txt"),0x402,0})!=int32_t(0x8001000du))return 25;
 if(call(0x6C60AC61,{put("app0:/data/missing.txt"),1,0})!=int32_t(0x80010002u))return 26;
 // Independently exercise all read-only external backend callbacks and a private save mount.
 auto isolated=dir/"private-save";std::filesystem::create_directories(isolated/"savedata");
 AppBackend backend;
 backend.open=[&](const std::string& p){
   if(p!="data/TEST.TXT")return -ENOENT;
   int fd=::open((dir/"app"/"Data"/"Test.TXT").c_str(),O_RDONLY|O_CLOEXEC);return fd<0?-errno:fd;
 };
 backend.stat=[](const std::string& p,AppEntry& out){
   if(p.empty()){out={"",true,0,0};return 0;}
   if(p=="data/TEST.TXT"){out={"Test.TXT",false,7,0};return 0;}
   return -ENOENT;
 };
 backend.list=[](const std::string& p,std::vector<AppEntry>& out){
   if(p=="data/TEST.TXT")return -ENOTDIR;
   if(!p.empty())return -ENOENT;
   out={{"Data",true,0,0},{"eboot.bin",false,128,0}};return 0;
 };
 k.mount(dir/"app",isolated,"TEST00001",std::move(backend));
 auto remote=put("app0:data/./TEST.TXT");
 auto rf=call(0x6C60AC61,{remote,1,0});if(rf<1||call(0xFDB32293,{uint32_t(rf),buf,7})!=7||k.seek(rf,0,0)!=0)return 27;
 if(call(0x52315AD7,{uint32_t(rf),buf,2,0,1,0})!=2||k.memory.view(buf,2)[0]!='i'||k.seek(rf,0,1)!=0)return 42;
 if(call(0x57F8CD25,{uint32_t(rf),fdStat})||k.memory.view(fdStat+8,1)[0]!=7)return 43;
 if(call(0xFDB32293,{uint32_t(rf),buf,7})!=7)return 44;
 if(call(0x34EFD876,{uint32_t(rf),buf,7})!=int32_t(0x80010009u)||call(0xC70B8886,{uint32_t(rf)}))return 28;
 if(call(0xBCA5B623,{remote,st})||k.memory.view(st+8,1)[0]!=7)return 29;
 auto root=put("app0:/");if(call(0xBCA5B623,{root,st})||k.memory.view(st+4,1)[0]!=0x10)return 30;
 auto listing=call(0xA9283DD0,{root});if(listing<1||call(0x9C8B6624,{uint32_t(listing),st})!=1)return 31;
 auto entry=k.memory.view(st+0x58,4);if(std::string(entry.begin(),entry.end())!="Data")return 32;
 if(call(0x9C8B6624,{uint32_t(listing),st})!=1||call(0x9C8B6624,{uint32_t(listing),st})!=0||call(0x422A221A,{uint32_t(listing)}))return 33;
 if(call(0xA9283DD0,{remote})!=int32_t(0x80010014u))return 34;
 auto saveProbe=put("savedata0:/private.bin");auto pf=call(0x6C60AC61,{saveProbe,0x603,0600});
 if(pf<1||call(0x34EFD876,{uint32_t(pf),buf,7})!=7||call(0xC70B8886,{uint32_t(pf)})||!std::filesystem::is_regular_file(isolated/"savedata"/"private.bin"))return 35;
 if(std::filesystem::exists(dir/"app"/"private.bin")||call(0xE20ED0F3,{saveProbe}))return 36;
 std::filesystem::remove_all(dir);std::cout<<"guest read-only IO, directory handles and path confinement verified\n";
}
