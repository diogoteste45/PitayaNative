#include "kernel.hpp"
#include <algorithm>
#include <climits>

namespace pitaya::hle {
namespace {
constexpr int32_t err(uint32_t n){return static_cast<int32_t>(n);}
constexpr auto badArg=err(0x80020005),badAttr=err(0x8002000e),badCount=err(0x8002000f);
constexpr auto unknownMutex=err(0x80028181),recursive=err(0x80028182),overflow=err(0x80028183);
constexpr auto underflow=err(0x80028184),busy=err(0x80028185),notOwner=err(0x80028186);
constexpr auto unknownCond=err(0x800281c1),deletedMutex=err(0x800281c2),deletedCond=err(0x800281c3),timeout=err(0x80028005);
constexpr uint32_t recursiveAttr=2,priorityAttr=0x2000,maxWait=5000000;
uint32_t read32(Memory& m,uint32_t p){
  auto b=m.view(p,4);uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(b[i])<<(8*i);return v;
}
void write32(std::span<uint8_t> b,size_t off,uint32_t v){
  for(unsigned i=0;i<4;++i)b[off+i]=uint8_t(v>>(8*i));
}
void remaining(Memory& m,uint32_t p,uint32_t us,std::chrono::steady_clock::time_point start){
  if(!p)return;
  auto used=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
  write32(m.view(p,4),0,used>=us?0:us-uint32_t(used));
}
}
thread_local uint32_t Kernel::lwThread=1;
void Kernel::sync_lw(uint32_t address,const LwMutex& m){
  auto b=memory.view(address,32);
  write32(b,0,m.owner);write32(b,4,m.waiting);write32(b,8,m.count);
  write32(b,12,m.attr);write32(b,16,m.uid);
}
void Kernel::install_lw_sync(){
  auto bind=[this](uint32_t nid,const char* name,size_t argc,auto fn){
    imports.name(nid,name);
    imports.bind(nid,[=](std::span<const uint32_t> a)->int32_t{
      if(a.size()<argc)return badArg;
      try{return fn(a);}catch(const std::exception&){return badArg;}
    });
  };
  // Guest addresses identify the work areas, not host pointers. Host ownership
  // uses the same guest thread ID returned by sceKernelGetThreadId.
  auto findMutex=[this](uint32_t p)->std::shared_ptr<LwMutex>{
    auto it=lwMutexes.find(p);
    if(it==lwMutexes.end()||read32(memory,p+16)!=it->second->uid)return {};
    return it->second;
  };
  auto findCond=[this](uint32_t p)->std::shared_ptr<LwCond>{
    auto it=lwConds.find(p);
    if(it==lwConds.end()||read32(memory,p)!=it->second->uid)return {};
    return it->second;
  };
  bind(0xDA6EC8EF,"sceKernelCreateLwMutex",5,[this](auto a)->int32_t{
    if(!a[0]||(a[0]&7)||!a[1])return badArg;
    if(a[2]&~(recursiveAttr|priorityAttr))return badAttr;
    if(a[3]>INT32_MAX||(!(a[2]&recursiveAttr)&&a[3]>1))return badCount;
    if(a[4]&&read32(memory,a[4])!=4)return badArg;
    if(guest_string(a[1]).size()>31)return badArg;
    auto b=memory.view(a[0],32);
    std::lock_guard lock(lwGuard);
    if(lwMutexes.contains(a[0])||lwMutexes.size()>=4096||lwNext>=0x7fffffffu)return badArg;
    auto m=std::make_shared<LwMutex>();
    m->uid=lwNext++;m->attr=a[2];m->count=a[3];m->owner=a[3]?lwThread:0;
    lwMutexes.emplace(a[0],m);
    std::fill(b.begin(),b.end(),0);sync_lw(a[0],*m);return 0;
  });
  bind(0x46E7BE7B,"sceKernelLockLwMutex",3,[this,findMutex](auto a)->int32_t{
    auto us=a[2]?read32(memory,a[2]):maxWait;
    if(us>maxWait)return badArg;
    std::unique_lock lock(lwGuard);auto m=findMutex(a[0]);if(!m)return unknownMutex;
    if(!a[1]||a[1]>INT32_MAX||(!(m->attr&recursiveAttr)&&a[1]!=1))return badCount;
    if(m->owner==lwThread){
      if(!(m->attr&recursiveAttr))return recursive;
      if(a[1]>uint32_t(INT32_MAX)-m->count)return overflow;
      m->count+=a[1];sync_lw(a[0],*m);return 0;
    }
    auto start=std::chrono::steady_clock::now();
    if(m->owner){
      ++m->waiting;sync_lw(a[0],*m);
      bool ready=m->cv.wait_for(lock,std::chrono::microseconds(us),[&]{return m->deleted||!m->owner;});
      --m->waiting;if(!m->deleted)sync_lw(a[0],*m);
      remaining(memory,a[2],us,start);
      if(m->deleted)return deletedMutex;
      if(!ready)return timeout;
    }
    m->owner=lwThread;m->count=a[1];sync_lw(a[0],*m);return 0;
  });
  bind(0x91FA6614,"sceKernelUnlockLwMutex",2,[this,findMutex](auto a)->int32_t{
    std::lock_guard lock(lwGuard);auto m=findMutex(a[0]);if(!m)return unknownMutex;
    if(!a[1]||a[1]>INT32_MAX||(!(m->attr&recursiveAttr)&&a[1]!=1))return badCount;
    if(m->owner!=lwThread)return notOwner;
    if(a[1]>m->count)return underflow;
    m->count-=a[1];if(!m->count){m->owner=0;m->cv.notify_all();}
    sync_lw(a[0],*m);return 0;
  });
  bind(0x244E76D2,"sceKernelDeleteLwMutex",1,[this,findMutex](auto a)->int32_t{
    std::lock_guard lock(lwGuard);auto m=findMutex(a[0]);if(!m)return unknownMutex;
    if(m->owner)return busy;
    for(const auto& [p,c]:lwConds)if(c->mutex==a[0])return busy;
    m->deleted=true;lwMutexes.erase(a[0]);auto b=memory.view(a[0],32);
    std::fill(b.begin(),b.end(),0);m->cv.notify_all();return 0;
  });
  bind(0x48C7EAE6,"sceKernelCreateLwCond",5,[this,findMutex](auto a)->int32_t{
    if(!a[0]||(a[0]&7)||!a[1])return badArg;
    if(a[2]&~priorityAttr)return badAttr;
    if(a[4]&&read32(memory,a[4])!=4)return badArg;
    if(guest_string(a[1]).size()>31)return badArg;
    auto b=memory.view(a[0],16);
    std::lock_guard lock(lwGuard);auto m=findMutex(a[3]);if(!m)return unknownMutex;
    if(lwConds.contains(a[0])||lwConds.size()>=4096||lwNext>=0x7fffffffu)return badArg;
    auto c=std::make_shared<LwCond>();c->uid=lwNext++;c->mutex=a[3];lwConds.emplace(a[0],c);
    std::fill(b.begin(),b.end(),0);write32(b,0,c->uid);write32(b,4,m->uid);return 0;
  });
  bind(0x721F6CB3,"sceKernelDeleteLwCond",1,[this,findCond](auto a)->int32_t{
    std::lock_guard lock(lwGuard);auto c=findCond(a[0]);if(!c)return unknownCond;
    c->deleted=true;lwConds.erase(a[0]);auto b=memory.view(a[0],16);std::fill(b.begin(),b.end(),0);
    for(auto& w:c->waiters)w->cv.notify_one();return 0;
  });
  auto signal=[this,findCond](auto a,bool all)->int32_t{
    std::lock_guard lock(lwGuard);auto c=findCond(a[0]);if(!c)return unknownCond;
    for(auto& w:c->waiters)if(!w->signaled){w->signaled=true;w->cv.notify_one();if(!all)break;}
    return 0;
  };
  bind(0x3AC63B9A,"sceKernelSignalLwCond",1,[signal](auto a){return signal(a,false);});
  bind(0xE5241A0C,"sceKernelSignalLwCondAll",1,[signal](auto a){return signal(a,true);});
  bind(0xE1878282,"sceKernelWaitLwCond",2,[this,findMutex,findCond](auto a)->int32_t{
    auto us=a[1]?read32(memory,a[1]):maxWait;if(us>maxWait)return badArg;
    std::unique_lock lock(lwGuard);auto c=findCond(a[0]);if(!c)return unknownCond;
    auto m=findMutex(c->mutex);if(!m)return unknownMutex;
    if(m->owner!=lwThread)return notOwner;
    auto count=m->count;auto w=std::make_shared<LwWaiter>();
    c->waiters.push_back(w);
    m->owner=0;m->count=0;sync_lw(c->mutex,*m);m->cv.notify_all();
    auto start=std::chrono::steady_clock::now();
    bool ready=w->cv.wait_for(lock,std::chrono::microseconds(us),[&]{return w->signaled||c->deleted;});
    c->waiters.erase(std::remove(c->waiters.begin(),c->waiters.end(),w),c->waiters.end());
    // Reacquire even on condition timeout. Bound the separate wait to avoid
    // hanging the current prototype if a guest never releases its mutex.
    if(m->owner&&!m->deleted){
      ++m->waiting;sync_lw(c->mutex,*m);
      bool got=m->cv.wait_for(lock,std::chrono::microseconds(maxWait),[&]{return !m->owner||m->deleted;});
      --m->waiting;if(!m->deleted)sync_lw(c->mutex,*m);
      if(!got){remaining(memory,a[1],us,start);return busy;}
    }
    remaining(memory,a[1],us,start);
    if(m->deleted)return deletedMutex;
    m->owner=lwThread;m->count=count;sync_lw(c->mutex,*m);
    return c->deleted?deletedCond:ready?0:timeout;
  });
}
}
