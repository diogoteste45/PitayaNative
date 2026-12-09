#include "module_probe.hpp"
#include "kernel.hpp"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <vector>
#include <iostream>
using namespace pitaya::hle;
int main(){
 namespace fs=std::filesystem;
 auto root=fs::temp_directory_path()/("pitaya-module-probe-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
 fs::create_directories(root/"app"/"Modules");fs::create_directories(root/"save");
 Filesystem mount(root/"app",root/"save","TEST00001");
 std::vector<uint8_t> b(256);
 auto put=[&](size_t off,uint64_t value,unsigned n){for(unsigned i=0;i<n;++i)b.at(off+i)=uint8_t(value>>(8*i));};
 auto write=[&](const char* name){std::ofstream f(root/"app"/"Modules"/name,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());};
 put(0,0x00454353,4);put(4,3,4);put(10,1,2);put(64,128,8);put(72,180,8);put(88,212,8);
 put(128,0x464c457f,4);put(132,0x010101,3);put(146,40,2);put(170,32,2);put(172,1,2);
 put(180,1,4);put(196,4,4);put(212,244,8);put(220,4,8);put(228,1,8);put(236,2,8);write("Plain.suprx");
 auto plain=inspect_module_request(mount,"app0:/modules/plain.suprx");
 if(plain.find("protection=marked_plaintext")==std::string::npos||plain.find("size=256")==std::string::npos)return 1;
 put(236,1,8);write("Protected.suprx");
 if(inspect_module_request(mount,"ux0:/app/TEST00001/modules/protected.suprx").find("protection=marked_protected")==std::string::npos)return 2;
 put(236,99,8);write("Unknown.suprx");
 if(inspect_module_request(mount,"Modules/Unknown.suprx").find("protection=unknown")==std::string::npos)return 3;
 if(inspect_module_request(mount,"app0:/missing").find("state=absent")==std::string::npos)return 4;
 if(inspect_module_request(mount,"app0:/../secret").find("secret")!=std::string::npos)return 5;
 put(212,UINT64_MAX,8);write("Malformed.suprx");
 if(inspect_module_request(mount,"Modules/Malformed.suprx").find("invalid_SELF_segment")==std::string::npos)return 6;
 Kernel kernel(65536);kernel.mount(root/"app",root/"save","TEST00001");
 auto addr=kernel.memory.allocate(64,4);auto dst=kernel.memory.view(addr,64);std::string path="app0:/Modules/Plain.suprx";
 for(size_t i=0;i<path.size();++i)dst[i]=uint8_t(path[i]);dst[path.size()]=0;
 std::array<uint32_t,6> args{addr,0,0,7,0,0};
 auto opt=kernel.memory.allocate(4,4);auto optBytes=kernel.memory.view(opt,4);optBytes[0]=4;optBytes[1]=optBytes[2]=optBytes[3]=0;args[4]=opt;
 auto report=kernel.module_load_report(args);
 if(report.find("option_size=4")==std::string::npos||report.find("flags=7")==std::string::npos||report.find("action=not_loaded")==std::string::npos||kernel.imports.bound(0x2dcc4afa))return 7;
 if(report.find(root.string())!=std::string::npos)return 8;
 std::cout<<"Module metadata diagnostics: plaintext/protected/unknown/missing/malformed; no dynamic load\n";
}
