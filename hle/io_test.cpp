#include "kernel.hpp"
#include <fstream>
#include <iostream>
#include <algorithm>
using namespace pitaya::hle;
int main(){
 auto dir=std::filesystem::temp_directory_path()/"pitaya-io-fixture";std::filesystem::remove_all(dir);std::filesystem::create_directories(dir);
 {std::ofstream f(dir/"hello.txt");f<<"pitaya";}
 Kernel k(65536);k.mount(dir,dir);
 auto put=[&](std::string s){auto a=k.memory.allocate(s.size()+1,4);auto b=k.memory.view(a,s.size()+1);std::copy(s.begin(),s.end(),b.begin());b.back()=0;return a;};
 auto call=[&](uint32_t nid,std::initializer_list<uint32_t> a){return k.imports.invoke(nid,{a.begin(),a.size()});};
 auto path=put("ux0:/app/hello.txt"),buf=k.memory.allocate(16,4);
 auto fd=call(0x6C60AC61,{path,1,0});if(fd<1)return 1;
 if(call(0xFDB32293,{uint32_t(fd),buf,16})!=6)return 2;
 auto b=k.memory.view(buf,6);if(std::string(b.begin(),b.end())!="pitaya")return 3;
 if(call(0xC70B8886,{uint32_t(fd)}))return 4;
 if(call(0x6C60AC61,{put("ux0:/app/../hello.txt"),1,0})!=unsupported)return 5;
 auto d=call(0xA9283DD0,{put("ux0:/app")});if(d<1||call(0x422A221A,{uint32_t(d)}))return 6;
 std::filesystem::remove_all(dir);std::cout<<"guest read-only IO, directory handles and path confinement verified\n";
}
