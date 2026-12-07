#include "kernel.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace pitaya::hle;
int main(){
 auto dir=std::filesystem::temp_directory_path()/"pitaya-io-fixture";std::filesystem::remove_all(dir);std::filesystem::create_directories(dir/"savedata");
 {std::ofstream f(dir/"hello.txt");f<<"pitaya";}
 Kernel k(65536);k.mount(dir,dir);
 auto put=[&](std::string s){auto a=k.memory.allocate(s.size()+1,4);auto b=k.memory.view(a,s.size()+1);std::copy(s.begin(),s.end(),b.begin());b.back()=0;return a;};
 auto call=[&](uint32_t nid,std::initializer_list<uint32_t> a){return k.imports.invoke(nid,{a.begin(),a.size()});};
 auto path=put("ux0:/app/hello.txt"),buf=k.memory.allocate(16,4);
 auto fd=call(0x6C60AC61,{path,1,0});if(fd<1)return 1;
 if(call(0xFDB32293,{uint32_t(fd),buf,16})!=6)return 2;
 auto b=k.memory.view(buf,6);if(std::string(b.begin(),b.end())!="pitaya")return 3;
 if(call(0xC70B8886,{uint32_t(fd)}))return 4;
 if(call(0x6C60AC61,{put("ux0:/app/../hello.txt"),1,0})!=int32_t(0x8001000du))return 5;
 auto d=call(0xA9283DD0,{put("ux0:/app")});if(d<1||call(0x422A221A,{uint32_t(d)}))return 6;
 auto save=put("ux0:/data/save.bin");
 auto wf=call(0x6C60AC61,{save,0x603,0600});if(wf<=0)return 7;
 if(call(0x34EFD876,{uint32_t(wf),buf,6})!=6||k.seek(wf,0,0)!=0)return 8;
 std::fill(b.begin(),b.end(),0);if(call(0xFDB32293,{uint32_t(wf),buf,6})!=6||std::string(b.begin(),b.end())!="pitaya")return 9;
 if(call(0xC70B8886,{uint32_t(wf)}))return 10;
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
 for(auto p:{"app0:/data/test.txt","UX0:/APP/test00001/DATA/TEST.TXT"}){
   auto h=call(0x6C60AC61,{put(p),1,0});if(h<1||call(0xFDB32293,{uint32_t(h),buf,7})!=7||call(0xC70B8886,{uint32_t(h)}))return 23;
 }
 if(call(0x6C60AC61,{put("ux0:/app/TEST00002/data/test.txt"),1,0})!=int32_t(0x80010002u))return 24;
 if(call(0x6C60AC61,{put("app0:/data/test.txt"),0x402,0})!=int32_t(0x8001000du))return 25;
 if(call(0x6C60AC61,{put("app0:/data/missing.txt"),1,0})!=int32_t(0x80010002u))return 26;
 std::filesystem::remove_all(dir);std::cout<<"guest read-only IO, directory handles and path confinement verified\n";
}
