#include "kernel.hpp"
#include <thread>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return k.imports.invoke(n,{a.begin(),a.size()});};
 auto id=call(0x8516D040,{0,0x1000,0,0});if(id<=0)return 1;uint32_t e=id;
 auto p=k.memory.allocate(8,4);auto b=k.memory.view(p,8);
 if(call(0x1FBB0FE1,{e,2,0,p})!=int32_t(0x800280e3u))return 2;
 std::thread producer([&]{std::this_thread::sleep_for(std::chrono::milliseconds(3));call(0xEC94DFF7,{e,6});});
 auto status=call(0x83C0E2AF,{e,2,5,p,0});producer.join();
 if(status||b[0]!=6)return 3;
 if(call(0x1FBB0FE1,{e,4,2,p})||b[0]!=4)return 4;
 if(call(0x1FBB0FE1,{e,4,0,p})!=int32_t(0x800280e3u))return 5;
 b[4]=1;if(call(0xFCE2F728,{e,1,0,p,p+4})!=int32_t(0x80028005u)||b[4])return 6;
 if(call(0x5840162C,{e})||call(0x1FBB0FE1,{e,1,0,p})!=int32_t(0x800280e1u))return 7;
}
