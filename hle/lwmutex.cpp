#include "kernel.hpp"
#include <algorithm>
#include <limits>
namespace pitaya::hle {
thread_local uint32_t Kernel::guestThreadId=1;
namespace {
constexpr int32_t error(uint32_t x){return int32_t(x);}
constexpr int32_t invalid=error(0x80020005),badAttr=error(0x8002000e),unknown=error(0x80028181),recursive=error(0x80028182),overflow=error(0x80028183),underflow=error(0x80028184),busy=error(0x80028185),notOwner=error(0x80028186),deleted=error(0x800281c2),timeout=error(0x80028005);
uint32_t word(Memory& memory,uint32_t p){auto b=memory.view(p,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(b[i])<<(i*8);return x;}
void put(Memory& memory,uint32_t p,uint32_t x){auto b=memory.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(x>>(8*i));}
}
void Kernel::publish_lwmutex(const LwMutex& m){
 put(memory,m.work,m.owner);put(memory,m.work+4,m.waiters);put(memory,m.work+8,m.count);put(memory,m.work+12,m.attr);put(memory,m.work+16,m.uid);
}
void Kernel::bind_lwmutex(){
 auto bind=[&](uint32_t nid,const char* name,size_t argc,auto fn){
   imports.name(nid,name);imports.bind(nid,[=](std::span<const uint32_t> a)->int32_t{
     if(a.size()<argc)return invalid;
     try{return fn(a);}catch(const std::exception&){return invalid;}
   });
 };
 auto create=[this](uint32_t work,uint32_t name,uint32_t attr,uint32_t count,uint32_t opt)->int32_t{
   if(!work||(work&7)||!name||count>INT32_MAX)return invalid;
   if(attr&~0x2002u)return badAttr;
   if(!(attr&2)&&count>1)return invalid;
   bool terminated=false;for(unsigned i=0;i<32;++i){if(!memory.view(name+i,1)[0]){terminated=true;break;}}
   if(!terminated||(opt&&word(memory,opt)!=4))return invalid;
   auto area=memory.view(work,32);std::unique_lock lock(lwGuard);
   if(lwMutexes.contains(work)||lwMutexes.size()>=4096||nextLwUid>=0x7fffffffu)return invalid;
   auto m=std::make_shared<LwMutex>();m->work=work;m->uid=nextLwUid++;m->attr=attr;m->count=count;m->owner=count?guestThreadId:0;
   lwMutexes.emplace(work,m);std::fill(area.begin(),area.end(),0);publish_lwmutex(*m);return 0;
 };
 bind(0xDA6EC8EF,"sceKernelCreateLwMutex",5,[=](auto a){return create(a[0],a[1],a[2],a[3],a[4]);});
 bind(0xB84EF718,"_sceKernelCreateLwMutex",5,[=](auto a){return create(a[0],a[1],a[2],a[3],a[4]);});
 auto lookup=[this](uint32_t work)->std::shared_ptr<LwMutex>{
   if(!work||(work&7))return {};auto it=lwMutexes.find(work);
   if(it==lwMutexes.end()||word(memory,work+16)!=it->second->uid)return {};
   return it->second;
 };
 auto lock=[this,lookup](auto a,bool poll)->int32_t{
   uint32_t count=a[1],ptr=poll?0:a[2];if(!count||count>INT32_MAX)return invalid;
   uint32_t us=ptr?word(memory,ptr):5000000;
   if(us>5000000)return invalid;
   std::unique_lock guard(lwGuard);auto m=lookup(a[0]);if(!m)return unknown;
   if(!(m->attr&2)&&count!=1)return invalid;
   if(m->owner==guestThreadId){
     if(!(m->attr&2))return recursive;
     if(count>uint32_t(INT32_MAX)-m->count)return overflow;
     m->count+=count;publish_lwmutex(*m);return 0;
   }
   if(m->owner){
     if(poll)return busy;
     auto start=std::chrono::steady_clock::now();++m->waiters;publish_lwmutex(*m);
     bool ready=m->cv.wait_for(guard,std::chrono::microseconds(us),[&]{return !m->owner||m->deleted;});
     --m->waiters;
     if(ptr){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();put(memory,ptr,elapsed>=us?0:us-uint32_t(elapsed));}
     if(m->deleted)return deleted;
     if(!ready){publish_lwmutex(*m);return timeout;}
   }
   m->owner=guestThreadId;m->count=count;publish_lwmutex(*m);return 0;
 };
 bind(0x46E7BE7B,"sceKernelLockLwMutex",3,[=](auto a){return lock(a,false);});
 bind(0xA6A2C915,"sceKernelTryLockLwMutex",2,[=](auto a){return lock(a,true);});
 auto unlock=[this,lookup](auto a)->int32_t{
   if(!a[1]||a[1]>INT32_MAX)return invalid;
   std::lock_guard guard(lwGuard);auto m=lookup(a[0]);if(!m)return unknown;
   if(m->owner!=guestThreadId)return notOwner;
   if(a[1]>m->count)return underflow;
   m->count-=a[1];if(!m->count)m->owner=0;
   publish_lwmutex(*m);if(!m->count)m->cv.notify_all();return 0;
 };
 bind(0x91FA6614,"sceKernelUnlockLwMutex",2,unlock);
 bind(0x120AFC8C,"sceKernelUnlockLwMutex2",2,unlock);
 bind(0x244E76D2,"sceKernelDeleteLwMutex",1,[this,lookup](auto a)->int32_t{
   std::lock_guard guard(lwGuard);auto m=lookup(a[0]);if(!m)return unknown;
   m->deleted=true;lwMutexes.erase(m->work);auto area=memory.view(m->work,32);std::fill(area.begin(),area.end(),0);m->cv.notify_all();return 0;
 });
}
}
