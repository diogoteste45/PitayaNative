#include "bridge.hpp"
#include <iostream>
#include <filesystem>
#include <vector>
#include <cstdlib>
using namespace pitaya::engine;
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size(),pitaya_guest_heap();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
int main(){
 auto root=std::filesystem::temp_directory_path()/"pitaya-abi-XXXXXX";auto name=root.string();if(!mkdtemp(name.data()))return 1;root=name;
 struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code ec;std::filesystem::remove_all(p,ec);}}cleanup{root};
 std::filesystem::create_directories(root/"app");std::filesystem::create_directories(root/"data"/"savedata");
 std::string logs;Bridge bridge([&](auto s){logs+=s+"\n";});bridge.kernel.mount(root/"app",root/"data");
 std::vector<uint8_t> memory(pitaya_guest_size());if(!pitaya_guest_init(memory.data(),memory.size()))return 2;
 auto base=pitaya_guest_base();bridge.attach(memory.data(),base,memory.size(),pitaya_guest_heap());bridge.run=pitaya_guest_run;
 uint32_t r[16]{},f=0;r[13]=base+uint32_t(memory.size())-16;r[14]=0xffffffffu;
 auto status=pitaya_guest_run(r,&f,memory.data(),base,memory.size(),1000000,0,Bridge::call,&bridge);bridge.finish_threads();
 std::cout<<logs<<"Independent SDK C ABI fixture status="<<status<<" r0="<<r[0]<<"\n";
 return status||r[0]||logs.find("unimplemented NID")!=std::string::npos||std::filesystem::exists(root/"data"/"savedata"/"abi-test.txt")||std::filesystem::exists(root/"data"/"savedata"/"abi-dir");
}
