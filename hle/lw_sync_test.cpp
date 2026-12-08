#include "kernel.hpp"
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
using namespace pitaya::hle;
int main(){
  Kernel k(65536);
  auto call=[&](uint32_t nid,std::initializer_list<uint32_t> a){return k.imports.invoke(nid,{a.begin(),a.size()});};
  auto m=k.memory.allocate(32,8),c=k.memory.allocate(16,8),name=k.memory.allocate(16,8),time=k.memory.allocate(4,4);
  std::memcpy(k.memory.view(name,16).data(),"sync",5);
  auto word=[&](uint32_t p){auto b=k.memory.view(p,4);return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);};
  auto setTime=[&](uint32_t us){auto b=k.memory.view(time,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(us>>(8*i));};
  constexpr uint32_t create=0xda6ec8ef,lock=0x46e7be7b,unlock=0x91fa6614,del=0x244e76d2;
  Kernel::set_guest_thread(1);
  if(call(create,{m,name,0x2002,0,0})||!word(m+16)||word(m+12)!=0x2002)return 1;
  if(call(lock,{m,1,0})||call(lock,{m,2,0})||word(m)!=1||word(m+8)!=3)return 2;
  std::atomic<int32_t> result{0};
  setTime(0);
  std::thread blocked([&]{Kernel::set_guest_thread(2);result=call(lock,{m,1,time});});
  blocked.join();
  if(result!=int32_t(0x80028005u)||word(m+8)!=3)return 3;
  if(call(unlock,{m,3})||word(m)||word(m+8))return 4;
  if(call(0x48c7eae6,{c,name,0,m,0})||word(c+4)!=word(m+16))return 5;
  if(call(lock,{m,1,0}))return 6;
  std::thread notifier([&]{Kernel::set_guest_thread(2);auto status=call(lock,{m,1,0});if(!status){status=call(0x3ac63b9a,{c});if(!status)status=call(unlock,{m,1});}result=status;});
  setTime(1000000);
  auto waited=call(0xe1878282,{c,time});notifier.join();
  if(waited||result||word(m)!=1||word(m+8)!=1)return 7;
  setTime(0);if(call(0xe1878282,{c,time})!=int32_t(0x80028005u)||word(m)!=1)return 8;
  if(call(unlock,{m,1})||call(0x721f6cb3,{c})||call(del,{m})||word(m+16))return 9;
  if(call(lock,{m,1,0})!=int32_t(0x80028181u))return 10;
  if(call(create,{m,name,0,1,0})||call(lock,{m,1,0})!=int32_t(0x80028182u)||call(unlock,{m,1})||call(del,{m}))return 11;
  return 0;
}
