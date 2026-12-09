#include "bridge.hpp"
#include <array>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <sstream>
#include <iomanip>
namespace pitaya::engine {
thread_local uint32_t Bridge::currentThread=1;
thread_local Bridge* Bridge::executingBridge=nullptr;
thread_local uint32_t Bridge::threadLastNid=0,Bridge::threadLastLibrary=0;
namespace {
constexpr int32_t invalid=int32_t(0x80020005u),unknown=int32_t(0x80028021u),notDormant=int32_t(0x80028028u),timeout=int32_t(0x80028005u),noMemory=int32_t(0x8002710bu);
uint32_t word(hle::Memory& memory,uint32_t p){auto b=memory.view(p,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(b[i])<<(8*i);return x;}
void put(hle::Memory& memory,uint32_t p,uint32_t x){auto b=memory.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(x>>(8*i));}
}
Bridge::~Bridge(){finish_threads();if(moduleTlsSet)moduleTlsSet(0);}
bool Bridge::begin_module_transition(bool fromGuest){
 std::scoped_lock lock(executionGate,threadLock);
 if(moduleTransitionFault||(fromGuest?(activeExecutions!=1||executingBridge!=this):activeExecutions!=0)||transitionOwner!=std::thread::id{}||!threads.empty()||closing||exited||currentThread!=1)return false;
 transitionOwner=std::this_thread::get_id();return true;
}
void Bridge::fault_module_transition(){std::lock_guard lock(executionGate);moduleTransitionFault=true;}
void Bridge::end_module_transition(){
 std::lock_guard lock(executionGate);
 if(transitionOwner==std::this_thread::get_id())transitionOwner={};
}
int Bridge::execute(uint32_t* regs,uint32_t* flags,uint32_t budget,uint32_t start){
 if(!run||!regs||!flags)return -4;
 {
   std::lock_guard lock(executionGate);
   if(moduleTransitionFault||(transitionOwner!=std::thread::id{}&&transitionOwner!=std::this_thread::get_id()))return -4;
   ++activeExecutions;
 }
 struct ExecutionScope{Bridge& b;Bridge* previous;~ExecutionScope(){Bridge::executingBridge=previous;std::lock_guard lock(b.executionGate);--b.activeExecutions;}} scope{*this,executingBridge};
 executingBridge=this;
 threadLastNid=threadLastLibrary=0;
 int status=-4;try{status=run(regs,flags,guestMemory,guestBase,guestSize,budget,start,call,this);}catch(...){status=-4;}
 if(status<0&&fault){
   std::ostringstream s;s<<"status="<<status<<" thread="<<currentThread<<" pc=0x"<<std::hex<<regs[15]<<" library=0x"<<threadLastLibrary<<" nid=0x"<<threadLastNid<<" flags=0x"<<*flags;
   for(unsigned i=0;i<13;i++)s<<" r"<<std::dec<<i<<"=0x"<<std::hex<<regs[i];
   s<<" sp=0x"<<regs[13]<<" lr=0x"<<regs[14];fault(s.str());
 }
 return status;
}
std::optional<uint32_t> Bridge::invoke_guest_callback(uint32_t address,std::array<uint32_t,4> args){
 // Local nested guest call, on the calling guest thread/TLS, with an
 // independent bounded stack and architectural register context.
 static thread_local bool active=false;
 if(!localGuest||!address||active||exited)return {};
 struct Scope {bool& active;~Scope(){active=false;}} scope{active};
 active=true;constexpr size_t stackBytes=64*1024;
 uint32_t stack=0;auto oldNid=threadLastNid,oldLibrary=threadLastLibrary;
 std::optional<uint32_t> result;
 try{
   stack=kernel.memory.allocate(stackBytes,16);
   uint32_t regs[16]{},flags=0;std::copy(args.begin(),args.end(),regs);
   regs[13]=stack+stackBytes-16;regs[14]=0xffffffffu;
   int status=execute(regs,&flags,1000000,address);
   if(status==0)result=regs[0];
   else record("[CALLBACK] guest callback failed status="+std::to_string(status));
 }catch(const std::exception&){record("[CALLBACK] stack or execution failure");}
 if(stack)kernel.memory.release(stack);
 threadLastNid=oldNid;threadLastLibrary=oldLibrary;
 return result;
}
uint32_t Bridge::allocate_module_tls(){
 if(!moduleTlsSize)return 0;
 auto p=kernel.memory.allocate(moduleTlsSize,16);
 try{auto bytes=kernel.memory.view(p,moduleTlsSize);if(localGuest){std::fill(bytes.begin(),bytes.end(),0);std::copy(localTlsInitial.begin(),localTlsInitial.end(),bytes.begin());}
 else if(!moduleTlsInit(bytes.data(),bytes.size()))throw std::runtime_error("TLS initialization rejected");}
 catch(...){kernel.memory.release(p);throw;}return p;
}
bool Bridge::configure_tls(size_t size,TlsInit init,TlsSet set){
 if(size>1024*1024||(!init&&size)||(!set&&size)||mainModuleTls||!threads.empty())return false;
 moduleTlsSize=size;moduleTlsInit=init;moduleTlsSet=set;
 try{mainModuleTls=allocate_module_tls();if(set)set(mainModuleTls);return true;}catch(...){return false;}
}
bool Bridge::configure_local_tls(size_t size,std::vector<uint8_t> initial,TlsSet set){
 if(size>1024*1024||initial.size()>size||!localGuest||!set||mainModuleTls||!threads.empty())return false;
 localTlsInitial=std::move(initial);moduleTlsSize=size;moduleTlsSet=set;
 try{mainModuleTls=allocate_module_tls();set(mainModuleTls);return true;}catch(...){return false;}
}
void Bridge::finish_threads(){
  // Close creation/start under the same map lock before joining all workers.
  std::vector<std::shared_ptr<Thread>> all;
  {std::lock_guard g(threadLock);closing=true;for(auto& [id,t]:threads)all.push_back(t);}
  for(auto& t:all){
    std::thread host;
    {std::lock_guard g(t->lock);if(t->host.joinable())host=std::move(t->host);}
    if(host.joinable())host.join();
    else {std::unique_lock g(t->lock);if(t->started)t->cv.wait(g,[&]{return t->done;});}
  }
}
int32_t Bridge::thread_call(uint32_t nid,std::span<const uint32_t> a){
 try{
  if(nid==0xC53A9848){
    record("[HLE] call sceKernelGetThreadCurrentPriority");
    if(currentThread==1)return 96; // default guest main-thread priority
    std::lock_guard mapLock(threadLock);auto it=threads.find(currentThread);if(it==threads.end())return unknown;
    std::lock_guard lk(it->second->lock);return int32_t(it->second->priority);
  }
  if(nid==0xD4C367B2||nid==0xADCA94E5){
    const bool send=nid==0xD4C367B2;
    record(send?"[HLE] call sceKernelSendSignal":"[HLE] call sceKernelWaitSignal");
    const uint32_t id=send?a[0]:currentThread;
    if(!id)return invalid;
    auto signal=[&](std::mutex& lock,std::condition_variable& cv,bool& pending,const bool* done)->int32_t{
      std::unique_lock lk(lock);if(done&&*done)return notDormant;
      if(send){if(pending)return invalid;pending=true;cv.notify_all();return 0;}
      uint32_t ptr=a[2],us=ptr?word(kernel.memory,ptr):5000000;
      // Bounded waits match the current bridge watchdog policy.
      if(us>5000000)return invalid;
      auto now=std::chrono::steady_clock::now();
      bool ready=cv.wait_for(lk,std::chrono::microseconds(us),[&]{return pending||(done&&*done);});
      if(ptr){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();put(kernel.memory,ptr,elapsed>=us?0:us-uint32_t(elapsed));}
      if(!ready)return timeout;if(done&&*done)return notDormant;
      pending=false;return 0;
    };
    if(id==1)return signal(mainSignalLock,mainSignalCv,mainSignalPending,nullptr);
    std::shared_ptr<Thread> t;{std::lock_guard lk(threadLock);auto it=threads.find(id);if(it==threads.end())return unknown;t=it->second;}
    return signal(t->lock,t->cv,t->signalPending,&t->done);
  }
  if(nid==0x0FB972F9){record("[HLE] call sceKernelGetThreadId");return int32_t(currentThread);}
  if(nid==0xB295EB61||nid==0xBACA6891){
    bool specified=nid==0xBACA6891;record(specified?"[HLE] call sceKernelGetThreadTLSAddr":"[HLE] call sceKernelGetTLSAddr");
    uint32_t thread=specified?a[0]:currentThread,key=specified?a[1]:a[0];if(key>=64)return 0;
    std::lock_guard g(threadLock);uint32_t* tls=&mainTls;
    if(thread!=1){auto it=threads.find(thread);if(it==threads.end())return 0;tls=&it->second->tls;}
    if(!*tls){*tls=kernel.memory.allocate(256,16);auto b=kernel.memory.view(*tls,256);std::fill(b.begin(),b.end(),0);}
    return int32_t(*tls+key*4);
  }
  if(nid==0xC5C11EE7||nid==0xC0FAF6A3){
    record("[HLE] call sceKernelCreateThread");
    if(!run||!a[1]||a[3]<4096||a[3]>512*1024||a[4]||a[5]||a[6])return invalid;
    std::lock_guard g(threadLock);
    if(closing)return invalid;
    {std::lock_guard gate(executionGate);if(transitionOwner!=std::thread::id{})return invalid;}
    if(threads.size()>=16)return noMemory;
    auto t=std::make_shared<Thread>();t->address=a[1];t->stackSize=(a[3]+15)&~15u;t->priority=a[2];t->stack=kernel.memory.allocate(t->stackSize,16);
    auto b=kernel.memory.view(t->stack,t->stackSize);std::fill(b.begin(),b.end(),0);
    try{t->moduleTls=allocate_module_tls();t->tls=kernel.memory.allocate(256,16);auto slots=kernel.memory.view(t->tls,256);std::fill(slots.begin(),slots.end(),0);}
    catch(...){if(t->moduleTls)kernel.memory.release(t->moduleTls);if(t->tls)kernel.memory.release(t->tls);kernel.memory.release(t->stack);throw;}
    auto id=nextThread++;threads.emplace(id,t);return int32_t(id);
  }
  std::shared_ptr<Thread> t;
  {std::lock_guard g(threadLock);auto it=threads.find(a[0]);if(it==threads.end())return unknown;t=it->second;}
  if(nid==0xF08DE149||nid==0xC30B1745){
    record("[HLE] call sceKernelStartThread");
    std::unique_lock mapLock(threadLock);if(closing||!threads.contains(a[0]))return invalid;
    std::lock_guard g(t->lock);if(t->started)return notDormant;
    if(a[1]>t->stackSize/2)return invalid;
    auto argp=t->stack+t->stackSize-((a[1]+15)&~15u);
    if(a[1]){auto src=kernel.memory.view(a[2],a[1]);auto dest=kernel.memory.view(argp,a[1]);std::memmove(dest.data(),src.data(),a[1]);}
    uint32_t id=a[0],len=a[1];
    t->started=true;
    try{t->host=std::thread([this,t,id,len,argp]{
      currentThread=id;uint32_t r[16]{},f=0;r[0]=len;r[1]=len?argp:0;r[13]=argp-16;r[14]=0xffffffffu;
      if(moduleTlsSet)moduleTlsSet(t->moduleTls);
      int status=execute(r,&f,1000000,t->address);
      if(moduleTlsSet)moduleTlsSet(0);
      kernel.clear_thread_errno();
      record("[HLE] guest worker completed status="+std::to_string(status));
      {std::lock_guard g(t->lock);t->result=(status==0||status==2)?int32_t(r[0]):status;t->done=true;}
      t->cv.notify_all();
    });}catch(...){t->started=false;throw;}return 0;
  }
  if(nid==0xD5DC26C4){
    record("[HLE] call sceKernelGetThreadExitStatus");
    std::lock_guard g(t->lock);
    if(!t->started||!t->done)return int32_t(0x80028027u);
    return t->result;
  }
  if(nid==0xDDB395A9||nid==0xEA5C52F5){
    record("[HLE] call sceKernelWaitThreadEnd");if(a[0]==currentThread)return invalid;
    std::unique_lock g(t->lock);if(!t->started)return int32_t(0x80028027u);
    uint32_t us=a[2]?word(kernel.memory,a[2]):5000000;
    if(us>5000000)return invalid;
    auto now=std::chrono::steady_clock::now();
    bool ok=t->cv.wait_for(g,std::chrono::microseconds(us),[&]{return t->done;});
    if(a[2]){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();put(kernel.memory,a[2],elapsed>=us?0:us-uint32_t(elapsed));}
    if(!ok)return timeout;if(a[1])put(kernel.memory,a[1],uint32_t(t->result));return 0;
  }
  if(nid==0x1BBDE3D9){
    record("[HLE] call sceKernelDeleteThread");
    std::unique_lock mapLock(threadLock);
    if(!threads.contains(a[0]))return unknown;
    std::unique_lock g(t->lock);
    if(t->started&&!t->done)return notDormant;
    std::thread host=std::move(t->host);
    threads.erase(a[0]);g.unlock();mapLock.unlock();
    if(host.joinable())host.join();
    kernel.memory.release(t->stack);if(t->tls)kernel.memory.release(t->tls);if(t->moduleTls)kernel.memory.release(t->moduleTls);return 0;
  }
  if(nid==0xBD0139F2){record("[HLE] call sceKernelChangeThreadPriority");return invalid;} // no pretend OS priority mapping
  return invalid;
 }catch(const std::bad_alloc&){return noMemory;}catch(const std::exception& e){record(std::string("[HLE] thread error: ")+e.what());return invalid;}
}

const char* Bridge::direct_import_status(uint32_t nid){
 switch(nid){
 case 0x37691BF8:return "hle"; // stack canary failure is a non-returning guest fault
 case 0xBD0139F2:return "stub"; // explicitly rejects priority change
 case 0xD4C367B2:case 0xADCA94E5:case 0xC53A9848:
 case 0x9E45DA09:case 0x2BE3E066:case 0x1DD808D1:case 0x61C4AAC4:
 case 0x9DCB4B7A:case 0xCD248267:case 0xB110C123:case 0x4C4672BF:case 0xE9F973B1:case 0xD5DC26C4:
 case 0xA604764A:case 0x99BA173E:case 0xF4EE4FA9:case 0x7595D9AA:case 0xC053DC6B:case 0x0C8A38E1:
 case 0xC5C11EE7:case 0xC0FAF6A3:case 0xF08DE149:case 0xC30B1745:case 0xDDB395A9:case 0xEA5C52F5:case 0x1BBDE3D9:case 0x0FB972F9:case 0xB295EB61:case 0xBACA6891:return "hle";
 default:return nullptr;
 }
}
int Bridge::call(void* ctx,uint32_t library,uint32_t nid,uint32_t* r,uint8_t*,uint32_t,size_t){
  if(!ctx||!r)return -4;
  auto& self=*static_cast<Bridge*>(ctx);
  self.lastNid.store(nid);self.lastLibrary.store(library);threadLastNid=nid;threadLastLibrary=library;
  try{
  if(self.audit)self.audit(library,nid,currentThread);
  hle::Kernel::guestThreadId=currentThread;
  std::array<uint32_t,12> args{};for(unsigned i=0;i<4;++i)args[i]=r[i];
  // AAPCS stack argument words, read only for signatures that need them.
  unsigned extra=(nid==0xA604764A||nid==0x99BA173E)?1:(nid==0xC5C11EE7||nid==0xC0FAF6A3)?3:((nid==0x0D76458E||nid==0x1BD67366)?1:0);
  switch(nid){case 0x702425D5:case 0x3B2CBA09:case 0x2415F8A4:case 0x2DCC4AFA:case 0x52315AD7:case 0x8FFFF5A8:case 0x1DD808D1:extra=2;break;case 0x61C4AAC4:extra=3;break;case 0x65DD0C84:extra=1;break;case 0xCA9D41D1:extra=2;break;case 0xFCE2F728:case 0x83C0E2AF:extra=1;break;case 0x4811AECB:case 0xD572D547:case 0xE6F0DB27:extra=2;break;case 0xED0F6E25:extra=5;break;case 0xB8645A9A:case 0xB7BBA6D5:case 0x4ED2E49D:extra=3;break;case 0x8734FF4E:case 0xDBA33160:extra=4;break;case 0xBC059AFC:case 0xDA6EC8EF:case 0xB84EF718:case 0x48C7EAE6:extra=1;break;}
  try{for(unsigned i=0;i<extra;++i){if(uint64_t(r[13])+4*i>UINT32_MAX)return -2;auto b=self.kernel.memory.view(r[13]+4*i,4);for(unsigned j=0;j<4;++j)args[4+i]|=uint32_t(b[j])<<(8*j);}}
  catch(const std::exception&){return -2;}
  if(nid==0xA604764A||nid==0x99BA173E){self.record("[HLE] call sceIoLseek");auto result=uint64_t(self.kernel.seek(args[0],int64_t(uint64_t(args[2])|(uint64_t(args[3])<<32)),args[4]));r[0]=uint32_t(result);r[1]=uint32_t(result>>32);return 0;}
  if(library==0xc2ed82d7u&&(nid==0x1dd808d1u||nid==0x61c4aac4u)){
    // The isolated guest currently has no dynamic Fios overlays. Its
    // app/save mounts are provided separately by the confined filesystem.
    // Do not claim that an overlay was added or expose a host path.
    auto fail=[&](){r[0]=uint32_t(invalid);return 0;};
    if(args[0]!=guestProcessId)return fail();
    try{
      if(nid==0x1dd808d1u){
        self.record("[HLE] call sceFiosOverlayGetList02");
        if(args[1]>args[2])return fail();
        // There are no entries, so no ID bytes are written. Count is optional.
        if(args[5])put(self.kernel.memory,args[5],0);
      }else{
        self.record("[HLE] call sceFiosOverlayResolveWithRangeSync02");
        if(args[1]>1||args[5]>args[6]||!args[2]||!args[3]||!args[4]||args[4]>4096)return fail();
        // Resolve the identity mapping in the empty overlay namespace.
        // The subsequent I/O still uses the existing guest path confinement.
        std::string path;bool terminated=false;
        for(unsigned i=0;i<4096;++i){
          if(uint64_t(args[2])+i>UINT32_MAX)return fail();
          auto ch=self.kernel.memory.view(args[2]+i,1)[0];
          if(!ch){terminated=true;break;}path.push_back(char(ch));
        }
        if(!terminated||path.empty()||path.size()>=args[4])return fail();
        auto out=self.kernel.memory.view(args[3],path.size()+1);
        std::copy(path.begin(),path.end(),out.begin());out[path.size()]=0;
      }
    }catch(const std::exception&){return fail();}
    r[0]=0;return 0;
  }
  if(library==0x2dd91812u&&nid==0x9e45da09u){
    self.record("[HLE] call sceKernelLibcClock");
    auto ticks=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-self.started).count());
    r[0]=uint32_t(ticks);r[1]=uint32_t(ticks>>32);return 0;
  }
  if(library==0x2dd91812u&&nid==0x2be3e066u){
    self.record("[HLE] call sceKernelGetProcessParam");
    // The return is the guest pointer to the main executable's relocated
    // process parameter block, not the nested libc parameter or host memory.
    // A missing or unrecognized block has no usable pointer.
    r[0]=self.processParamAddress;return 0;
  }
  if(nid==0x9DCB4B7A||nid==0xCD248267){
    self.record("[HLE] call sceKernelGetProcessId");r[0]=guestProcessId;return 0;
  }
  if(nid==0xB110C123||nid==0x4C4672BF||nid==0xE9F973B1){
    auto us=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-self.started).count());
    if(nid==0x4C4672BF){
      if(!r[0]){r[0]=uint32_t(invalid);return 0;}
      auto out=self.kernel.memory.view(r[0],8);
      for(unsigned i=0;i<8;++i)out[i]=uint8_t(us>>(8*i));
      r[0]=0;
    }else{
      r[0]=uint32_t(us);
      if(nid==0xB110C123)r[1]=uint32_t(us>>32);
    }
    self.record("[HLE] call sceKernelGetProcessTime");return 0;
  }
  if(nid==0xF4EE4FA9){
    auto us=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-self.started).count());
    r[0]=uint32_t(us);r[1]=uint32_t(us>>32);self.record("[HLE] call sceKernelGetSystemTimeWide");return 0;
  }
  if(library==0xcae9ace6u&&nid==0x37691bf8u){self.record("[HLE] stack guard check failed");return -10;}
  if(nid==0x7595D9AA||nid==0xC053DC6B){self.record("[HLE] call sceKernelExitProcess");self.exited=true;self.exitCode=int32_t(r[0]);return 1;}
  if(nid==0x0C8A38E1){self.record("[HLE] call sceKernelExitThread");return 2;}
  switch(nid){
    case 0xD4C367B2:case 0xADCA94E5:case 0xC53A9848:
    case 0xD5DC26C4:
    case 0xC5C11EE7:case 0xC0FAF6A3:case 0xF08DE149:case 0xC30B1745:case 0xDDB395A9:case 0xEA5C52F5:case 0x1BBDE3D9:case 0xBD0139F2:case 0x0FB972F9:case 0xB295EB61:case 0xBACA6891:r[0]=uint32_t(self.thread_call(nid,args));return 0;
  }
  if(library==0xeaed1616u&&(nid==0xf5798c7cu||nid==0x36585dafu||nid==0x2ef2581fu)&&self.moduleCall)return self.moduleCall(nid,args,r[14],r[0]);
  if(library==0xcae9ace6u&&(nid==0xbbe82155u||nid==0x702425d5u||nid==0x3b2cba09u||nid==0x1987920eu)&&self.moduleCall)return self.moduleCall(nid,args,r[14],r[0]);
  if(library==0xcae9ace6u&&nid==0x2415f8a4u&&self.moduleCall)return self.moduleCall(nid,args,r[14],r[0]);
  if(library==0xcae9ace6u&&nid==0x2dcc4afau){
    if(self.moduleCall)return self.moduleCall(nid,args,r[14],r[0]);
    self.record("[MODULE] "+self.kernel.module_load_report(args));return -6;
  }
  if(self.strictImports&&!self.kernel.imports.bound(nid)){std::ostringstream out;out<<"[HLE] unimplemented NID 0x"<<std::hex<<std::setw(8)<<std::setfill('0')<<nid<<"; guest boot stopped";self.record(out.str());return -6;}
  (void)library; // NID-only prototype; namespace collisions not yet resolved.
  r[0]=uint32_t(self.kernel.imports.invoke(nid,args));
  if(nid==0xb9d5ebdeu){std::ostringstream out;out<<"[MEMBLOCK] allocate type=0x"<<std::hex<<args[1]<<std::dec<<" bytes="<<args[2]<<" options="<<(args[3]?"present":"none")<<" result=0x"<<std::hex<<r[0];self.record(out.str());}
  else if(nid==0xb8ef5818u||nid==0xa91e15eeu){std::ostringstream out;out<<"[MEMBLOCK] "<<(nid==0xb8ef5818u?"base":"free")<<" uid=0x"<<std::hex<<args[0]<<" result=0x"<<r[0];self.record(out.str());}
  return 0;
  }catch(...){return -4;}
}

}
