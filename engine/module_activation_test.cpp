#include "local_guest.hpp"
#include <algorithm>
#include <iostream>
using namespace pitaya;
using namespace pitaya::engine;
static VitaModule root(){
 VitaModule m;m.image.entry=0x1000;
 // Main: PUSH LR; BL 0x1010; POP PC. The stub is resolved at runtime.
 m.image.regions={{0x1000,5,{0x00,0x40,0x2d,0xe9,0x01,0x00,0x00,0xeb,0x00,0x80,0xbd,0xe8,0,0,0,0,0xf0,0,0xf0,0xe7}}};
 m.symbols={{0x1357,0x2468,0x1010,true,false}};
 return link_modules({m});
}
static VitaModule library(uint32_t base,bool fail=false){
 VitaModule m;m.image.entry=base;m.moduleNid=0x1234;
 // Start writes 7 into R0 temporarily, then returns zero (or one for failure).
 // Function returns 42; stop returns zero.
 m.image.regions={{base,5,{7,0,0xa0,0xe3,uint8_t(fail),0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1,
  42,0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1,0,0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1}}};
 m.symbols={{0x1357,0x2468,base+12,false,false},{0,0x79f8e492,base+20,false,false}};
 return m;
}
int main(){
 LocalGuest guest(root());Bridge bridge([](const std::string&){});guest.attach(bridge);
 auto arena=bridge.kernel.memory.allocate(4096,4096),stack=bridge.kernel.memory.allocate(4096,16);
 auto run=[&](uint32_t pc,uint32_t& result){uint32_t r[16]{},f=0;r[13]=stack+4096-16;r[14]=0xffffffffu;int rc=bridge.execute(r,&f,1000,pc);result=r[0];return rc;};
 uint32_t result=0;
 if(run(0x1000,result)!=-6)return 1;
 auto uid=guest.activate_module(bridge,library(arena),arena,4096);
 if(!uid||!guest.activeModules.back().started||run(0x1000,result)||result!=42)return 2;
 if(guest.activate_module(bridge,library(arena),arena,4096))return 3;
 if(guest.deactivate_module(bridge,*uid+1))return 4;
 if(!guest.deactivate_module(bridge,*uid)||!guest.activeModules.empty()||run(0x1000,result)!=-6)return 5;
 if(run(arena,result)!=-3)return 6;
 auto bytes=bridge.kernel.memory.view(arena,28);if(!std::all_of(bytes.begin(),bytes.end(),[](auto b){return !b;}))return 7;
 auto bad=library(arena);bad.tls.memorySize=4;if(guest.activate_module(bridge,std::move(bad),arena,4096))return 8;
 if(guest.activate_module(bridge,library(arena,true),arena,4096)||!bridge.moduleTransitionFault||run(0x1000,result)!=-4)return 9;
 std::cout<<"Guest module activation: start, imported ARM call, stop, removal and failure verified\n";
}
