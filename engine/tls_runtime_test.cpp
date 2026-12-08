#include "bridge.hpp"
#include <vector>
#include <iostream>
using namespace pitaya::engine;
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size(),pitaya_guest_heap(),pitaya_guest_tls_size();
extern "C" bool pitaya_guest_init(uint8_t*,size_t),pitaya_guest_tls_init(uint8_t*,size_t);
extern "C" void pitaya_guest_set_tls(uint32_t),pitaya_guest_set_watchdog_ms(uint32_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
int main(){
 Bridge bridge([](const std::string&){});std::vector<uint8_t> mem(pitaya_guest_size());auto base=pitaya_guest_base();
 if(!pitaya_guest_init(mem.data(),mem.size()))return 1;
 bridge.attach(mem.data(),base,mem.size(),pitaya_guest_heap());bridge.run=pitaya_guest_run;
 if(!bridge.configure_tls(pitaya_guest_tls_size(),pitaya_guest_tls_init,pitaya_guest_set_tls))return 2;
 auto run=[&](){uint32_t r[16]{},f=0;r[14]=0xffffffff;auto rc=pitaya_guest_run(r,&f,mem.data(),base,mem.size(),100,0,Bridge::call,&bridge);return rc?uint32_t(-1):r[0];};
 if(run()!=42||run()!=43)return 3;
 auto bytes=bridge.kernel.memory.view(bridge.mainModuleTls,16);if(bytes[0]!=44)return 4;
 for(unsigned i=4;i<16;i++)if(bytes[i])return 5;
 uint32_t create[7]{0,base,64,4096,0,0,0};int32_t id=bridge.thread_call(0xC5C11EE7,create);if(id<=1)return 6;
 uint32_t mainKey[1]{3},workerKey[2]{uint32_t(id),3};
 auto key1=uint32_t(bridge.thread_call(0xB295EB61,mainKey));auto key2=uint32_t(bridge.thread_call(0xBACA6891,workerKey));
 if(!key1||!key2||key1==key2||bridge.kernel.memory.view(key1,4)[0]||bridge.kernel.memory.view(key2,4)[0])return 12;
 bridge.kernel.memory.view(key2,4)[0]=99;
 if(bridge.kernel.memory.view(key1,4)[0]||uint32_t(bridge.thread_call(0xBACA6891,workerKey))!=key2)return 13;
 uint32_t start[3]{uint32_t(id),0,0};if(bridge.thread_call(0xF08DE149,start))return 7;
 auto result=bridge.kernel.memory.allocate(4,4);uint32_t wait[3]{uint32_t(id),result,0};if(bridge.thread_call(0xDDB395A9,wait)||bridge.kernel.memory.view(result,4)[0]!=42)return 8;
 uint32_t del[1]{uint32_t(id)};if(bridge.thread_call(0x1BBDE3D9,del)||run()!=44)return 9;
 if(bridge.thread_call(0xBACA6891,workerKey)!=0)return 14;
 uint32_t regs[16]{},flags=0;regs[14]=0xffffffff;
 if(bridge.execute(regs,&flags,100,base+25)||regs[0]!=45)return 15;
 std::string fault;bridge.fault=[&](const std::string& s){fault=s;};
 if(bridge.execute(regs,&flags,1000,base+20)!=-1||regs[15]!=base+20||fault.find("status=-1 thread=1 pc=0x81000014")==std::string::npos)return 10;
 pitaya_guest_set_watchdog_ms(1);
 if(bridge.execute(regs,&flags,UINT32_MAX,base+20)!=-5||fault.find("status=-5 thread=1 pc=0x81000014")==std::string::npos)return 11;
 pitaya_guest_set_watchdog_ms(100);
 if(bridge.execute(regs,&flags,UINT32_MAX,base+32)!=-5||fault.find("pc=0x81000024")==std::string::npos||fault.find("nid=0xdeadbeef")==std::string::npos||fault.find("library=0x11223344")==std::string::npos)return 16;
 if(fault.find(" r10=0x")==std::string::npos||fault.find(" r11=0x")==std::string::npos||fault.find(" r12=0x")==std::string::npos||fault.find(" ra=0x")!=std::string::npos)return 17;
 pitaya_guest_set_watchdog_ms(10000);
 std::cout<<"TLS initialization, zero fill, TPIDRURO, independent worker storage and bounded loop verified\n";return 0;
}
