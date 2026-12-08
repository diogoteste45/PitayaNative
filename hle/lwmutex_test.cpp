#include "kernel.hpp"
#include <atomic>
#include <algorithm>
using namespace pitaya::hle;
int main(){
 Kernel k(65536);auto call=[&](uint32_t n,std::initializer_list<uint32_t> a){return uint32_t(k.imports.invoke(n,{a.begin(),a.size()}));};
 auto word=[&](uint32_t p){auto b=k.memory.view(p,4);return uint32_t(b[0])|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;};
 auto work=k.memory.allocate(48,8),name=k.memory.allocate(8,4),time=k.memory.allocate(4,4);
 k.memory.view(name,2)[0]='m';k.memory.view(name,2)[1]=0;auto area=k.memory.view(work,48);std::fill(area.begin(),area.end(),0xaa);
 if(call(0xDA6EC8EF,{work,name,0x2000,0,0})||word(work)||word(work+8)||word(work+12)!=0x2000||!word(work+16)||word(work+32)!=0xaaaaaaaau)return 1;
 if(call(0x46E7BE7B,{work,1,0})||word(work)!=1||word(work+8)!=1||call(0xA6A2C915,{work,1})!=0x80028182u)return 2;
 std::atomic<bool> ok=false;
 std::thread t([&]{Kernel::guestThreadId=2;k.memory.view(time,4)[0]=100;
   ok=call(0xA6A2C915,{work,1})==0x80028185u&&call(0x91FA6614,{work,1})==0x80028186u&&call(0x46E7BE7B,{work,1,time})==0x80028005u;});t.join();
 if(!ok||word(time)||call(0x91FA6614,{work,1})||word(work)||word(work+8))return 3;
 if(call(0x244E76D2,{work})||call(0xA6A2C915,{work,1})!=0x80028181u)return 4;
 if(call(0xB84EF718,{work,name,2,2,0})||word(work+8)!=2||call(0xA6A2C915,{work,3})||word(work+8)!=5||call(0x120AFC8C,{work,6})!=0x80028184u||call(0x120AFC8C,{work,5})||word(work))return 5;
 if(call(0x244E76D2,{work})||!call(0xDA6EC8EF,{work+1,name,0,0,0})||!call(0xDA6EC8EF,{work,name,0,0,time}))return 6;
 if(call(0xDA6EC8EF,{work,name,0,1,0}))return 7;
 std::atomic<bool> entered=false;ok=false;
 std::thread waiter([&]{Kernel::guestThreadId=3;entered=true;ok=call(0x46E7BE7B,{work,1,0})==0&&call(0x91FA6614,{work,1})==0;});
 while(!entered)std::this_thread::yield();
 auto release=call(0x91FA6614,{work,1});waiter.join();
 if(release||!ok||word(work)||call(0x244E76D2,{work}))return 8;
 auto cond=k.memory.allocate(24,8);auto guard=k.memory.view(cond,24);std::fill(guard.begin(),guard.end(),0xaa);
 if(call(0xDA6EC8EF,{work,name,2,0,0})||call(0x48C7EAE6,{cond,name,0,work,0})||word(cond+4)!=word(work+16)||word(cond+16)!=0xaaaaaaaau)return 9;
 if(call(0xE1878282,{cond,0})!=0x80028186u)return 10;
 if(call(0x46E7BE7B,{work,2,0})||call(0xE1878282,{cond,time})!=0x80028005u||word(work)!=1||word(work+8)!=2||call(0x91FA6614,{work,2}))return 11;
 entered=false;ok=false;
 std::thread condWaiter([&]{Kernel::guestThreadId=4;auto locked=call(0x46E7BE7B,{work,2,0});entered=true;
   if(!locked)ok=call(0xE1878282,{cond,0})==0&&word(work)==4&&word(work+8)==2&&call(0x91FA6614,{work,2})==0;});
 while(!entered)std::this_thread::yield();
 auto locked=call(0x46E7BE7B,{work,1,0});auto sig=call(0x3AC63B9A,{cond});auto unlocked=call(0x91FA6614,{work,1});condWaiter.join();
 if(locked||sig||unlocked||!ok||call(0x721F6CB3,{cond})||call(0x3AC63B9A,{cond})!=0x800281c1u||call(0x244E76D2,{work}))return 12;
}
