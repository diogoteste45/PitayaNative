#include "kernel.hpp"
#include <iostream>
using namespace pitaya::hle;
int main(){
 std::string log;Kernel k(65536,[&](auto s){log=s;});
 auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return k.imports.invoke(n,{a.begin(),a.size()});};
 auto sem=call(0x0D76458E,{0,0,0,2,0});if(sem<=0)return 1;
 auto time=k.memory.allocate(4,4);auto data=k.memory.view(time,4);data[0]=0;
 if(call(0xE6B761D1,{uint32_t(sem),1})||call(0x45389B6B,{uint32_t(sem),1,time})||call(0x45389B6B,{uint32_t(sem),1,time})!=int32_t(0x80028005u))return 2;
 if(call(0xDB32948A,{uint32_t(sem)}))return 3;
 auto m=call(0x92667AE5,{0,0,0,0});if(m<=0||call(0x7FA945AD,{uint32_t(m),1,0})||call(0x1A372EC8,{uint32_t(m),1}))return 4;
 auto e=call(0x38AA5E8E,{0,0,1,0});if(e<=0||call(0xEC94DFF7,{uint32_t(e),2})||call(0x4CB87CA7,{uint32_t(e),0}))return 5;
 if(call(0xFF082DF0,{})!=unsupported||log.find("sceTouchPeek")==std::string::npos)return 6;
 std::cout<<"prototype NID dispatch, handles and named stub log verified\n";
}
