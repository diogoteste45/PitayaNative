#include "local_guest.hpp"
#include "pair_transfer.hpp"
#include "thumb_indexed.hpp"
#include <capstone/capstone.h>
#include <capstone/arm.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <random>
#include <atomic>
#include <set>
#include <map>
#include <stdexcept>
#include <chrono>
#include <sstream>
#include <string_view>
#include <new>
#include <cerrno>
#include <system_error>
#include <sys/mman.h>
namespace pitaya::engine {
GuestAddressSpace::~GuestAddressSpace(){if(ptr)munmap(ptr,bytes);}
void GuestAddressSpace::resize(size_t n){
 if(ptr||!n)throw std::runtime_error("guest address space size");
 void* region=mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
 if(region==MAP_FAILED)throw std::bad_alloc();
 ptr=static_cast<uint8_t*>(region);bytes=n;
}
VitaModule load_local_modules(const std::filesystem::path& input,const std::filesystem::path& directory){return load_module_group(input,directory);}
LocalGuest::LocalGuest(VitaModule input):module(std::move(input)){
 uint64_t low=UINT32_MAX,high=0;
 for(auto& region:module.image.regions){low=std::min(low,uint64_t(region.base));high=std::max(high,uint64_t(region.base)+region.data.size());}
 high=(high+4095)&~4095ULL;
 if(high<=low||high-low>64u*1024*1024||high+heapCapacity>UINT32_MAX)throw std::runtime_error("local guest memory layout");
 base=uint32_t(low);heap=size_t(high-low);memory.resize(heap+heapCapacity);
 if(module.moduleRecords.empty())module.moduleRecords.push_back(describe_module(module));
 for(auto& record:module.moduleRecords)record.uid=nextModuleUid++;
 for(auto& region:module.image.regions)std::copy(region.data.begin(),region.data.end(),memory.begin()+(region.base-base));
 for(auto range:module.mainExecutableRanges){if(!range.size)continue;mainRanges.push_back({range.base,range.size,size_t(mainExecutableBytes)});mainExecutableBytes+=range.size;}
 mainCoverage.resize((mainExecutableBytes+63)/64);
}
void LocalGuest::note_instruction(uint32_t address,unsigned width){
 for(const auto& range:mainRanges){
   if(address<range.base||uint64_t(address)-range.base+width>range.size)continue;
   size_t bit=range.bitOffset+address-range.base;
   for(unsigned i=0;i<width;++i){size_t pos=bit+i;__atomic_fetch_or(&mainCoverage[pos/64],uint64_t(1)<<(pos%64),__ATOMIC_RELAXED);}
   return;
 }
}
uint64_t LocalGuest::covered_main_bytes(){
 uint64_t count=0;for(auto& word:mainCoverage)count+=std::popcount(__atomic_load_n(&word,__ATOMIC_RELAXED));return count;
}
namespace {thread_local uint32_t localTls=0;void set_local_tls(uint32_t p){localTls=p;}}
void LocalGuest::attach(Bridge& bridge){
 if(module.stackGuardAddress){std::random_device rng;uint32_t value=(uint32_t(rng())&0xffffff00u)|0x100u;auto offset=module.stackGuardAddress-base;for(unsigned i=0;i<4;++i)memory.at(offset+i)=uint8_t(value>>(8*i));}
 bridge.attach(memory.data(),base,memory.size(),heap);bridge.localGuest=this;bridge.run=run;bridge.strictImports=true;bridge.processParamAddress=module.processParamAddress;
 bridge.moduleCall=[this,&bridge](uint32_t nid,std::span<const uint32_t> args,uint32_t caller,uint32_t& result){
   if(nid==0x2dcc4afau)return load_start_ordinary_module(bridge,args,result);
   if(nid==0x2415f8a4u)return stop_unload_ordinary_module(bridge,args,caller,result);
   if(nid==0xbbe82155u){std::array<uint32_t,6> load{args[0],0,0,args[1],args[2],0};return load_start_ordinary_module(bridge,load,result,false);}
   if(nid==0x702425d5u||nid==0x3b2cba09u||nid==0x1987920eu)return ordinary_module_lifecycle(bridge,nid,args,caller,result);
   return query_module(bridge,nid,args,result);
 };
 bridge.kernel.gxm.guestCallback=[&bridge](uint32_t address,std::array<uint32_t,4> args){return bridge.invoke_guest_callback(address,args);};
 if(!bridge.configure_local_tls(module.tls.memorySize,module.tls.initial,set_local_tls))throw std::runtime_error("local runtime TLS allocation failed");
}
std::optional<uint32_t> LocalGuest::activate_module(Bridge& bridge,VitaModule candidate,uint32_t arena,uint32_t size,bool fromGuest,std::array<uint32_t,4> startArgs,bool startNow){
 if(bridge.localGuest!=this||!bridge.begin_module_transition(fromGuest))return {};
 struct Guard{Bridge& b;~Guard(){b.end_module_transition();}} guard{bridge};
 // This first activation tier requires explicit lifecycle exports and a
 // host-owned, dedicated allocation. TLS growth and guest ABI are not
 // admitted here; arbitrary library unload is not safe yet.
 bool published=false;
 if(candidate.tls.memorySize||candidate.tlsImportCount||candidate.tlsExportCount||!candidate.image.entry||
    !size||!bridge.kernel.memory.allocation_contains(arena,size)||nextModuleUid>=0x60000000u)return {};
 try{
   uint32_t stop=0;
   for(const auto& n:candidate.symbols)if(n.main_export()&&!n.variable&&n.nid==0x79f8e492u){
     if(stop&&stop!=n.address)return {};
     stop=n.address;
   }
   if(!stop)return {};
   auto address=stop&~1u;auto width=stop&1u?2u:4u;
   if(!(stop&1u)&&(address&3u))return {};
   if(!std::any_of(candidate.image.regions.begin(),candidate.image.regions.end(),[&](const auto& r){return (r.flags&1)&&address>=r.base&&uint64_t(address)-r.base+width<=r.data.size();}))return {};
   auto plan=plan_module_link(module,std::move(candidate),arena,size);
   for(const auto& n:plan.candidate.symbols)if(n.imported&&!n.variable&&!n.target&&
      !bridge.kernel.imports.bound(n.nid)&&!Bridge::direct_import_status(n.nid))return {};
   auto entry=plan.candidate.image.entry;
   ActiveModule active{nextModuleUid++,arena,size,stop,module.image.regions.size(),module.symbols.size(),std::move(plan.pending),false,false};
   active.moduleNid=plan.candidate.moduleNid;active.entry=entry;active.logicalPath=plan.candidate.metadata.logicalPath;
   auto record=describe_module(plan.candidate);record.uid=active.uid;record.stop=stop;
   // Complete allocations before publishing. The guest memory belongs to
   // the arena for the whole session, and is not recycled on unload here.
   module.image.regions.reserve(module.image.regions.size()+plan.candidate.image.regions.size());
   module.symbols.reserve(module.symbols.size()+plan.candidate.symbols.size());
   module.symbolOwners.reserve(module.symbolOwners.size()+plan.candidate.symbols.size());
   activeModules.reserve(activeModules.size()+1);
   {std::lock_guard lock(moduleRecordsGuard);module.moduleRecords.reserve(module.moduleRecords.size()+1);}
   published=true;
   for(auto& region:plan.candidate.image.regions){
     auto dest=bridge.kernel.memory.view(region.base,region.data.size());
     std::copy(region.data.begin(),region.data.end(),dest.begin());
     module.image.regions.push_back(std::move(region));
   }
   for(auto& n:plan.candidate.symbols){module.symbols.push_back(std::move(n));module.symbolOwners.push_back(plan.owner);}
   for(auto binding:active.pending)module.symbols[binding.symbolIndex].target=binding.target;
   activeModules.push_back(std::move(active));
   {std::lock_guard lock(moduleRecordsGuard);module.moduleRecords.push_back(std::move(record));}
   ++moduleGeneration;
   if(startNow&&!start_active_module(bridge,activeModules.back(),startArgs))return {};
   return activeModules.back().uid;
 }catch(const std::exception&){if(published)bridge.fault_module_transition();return {};}
}
bool LocalGuest::deactivate_module(Bridge& bridge,uint32_t uid,bool fromGuest,std::array<uint32_t,4> stopArgs){
 if(bridge.localGuest!=this||!bridge.begin_module_transition(fromGuest))return false;
 struct Guard{Bridge& b;~Guard(){b.end_module_transition();}} guard{bridge};
 // Only a host-confirmed quiescent, last-added module can be stopped.
 // Never claim that arbitrary guest-held pointers are safe to reclaim.
 if(activeModules.empty()||activeModules.back().uid!=uid||!activeModules.back().started||activeModules.back().faulted||module.moduleRecords.empty()||module.moduleRecords.back().uid!=uid)return false;
 auto& active=activeModules.back();
 if(!stop_active_module(bridge,active,stopArgs))return false;
 try{remove_last_module(bridge);return true;}catch(const std::exception&){bridge.fault_module_transition();return false;}
}
void LocalGuest::remove_last_module(Bridge& bridge){
 auto& active=activeModules.back();
 for(auto binding:active.pending)module.symbols[binding.symbolIndex].target=0;
 for(size_t i=active.firstRegion;i<module.image.regions.size();++i){
   const auto& r=module.image.regions[i];auto dest=bridge.kernel.memory.view(r.base,r.data.size());std::fill(dest.begin(),dest.end(),0);
 }
 module.image.regions.resize(active.firstRegion);module.symbols.resize(active.firstSymbol);module.symbolOwners.resize(active.firstSymbol);
 activeModules.pop_back();{std::lock_guard lock(moduleRecordsGuard);module.moduleRecords.pop_back();}++moduleGeneration;
}
int LocalGuest::stop_unload_ordinary_module(Bridge& bridge,std::span<const uint32_t> a,uint32_t caller,uint32_t& result){
 auto fail=[&](uint32_t code){result=code;return 0;};
 if(a.size()<6||a[3]||a[1]>4096||(a[1]&&!a[2]))return fail(0x80020005u);
 if(Bridge::executingBridge!=&bridge||Bridge::currentThread!=1)return fail(0x8002d01du);
 auto it=std::find_if(activeModules.begin(),activeModules.end(),[&](const auto& m){return m.uid==a[0];});
 if(it==activeModules.end())return fail(0x8002d011u);
 if(it->logicalPath.empty()||it!=std::prev(activeModules.end())||!it->started||it->faulted)return fail(0x8002d002u);
 // Only a return into the initial executable is admitted, not self-unload
 // or a call from another dynamic module. Arenas are never recycled.
 auto pc=caller&~1u;
 if(!std::any_of(mainRanges.begin(),mainRanges.end(),[&](const auto& r){return pc>=r.base&&uint64_t(pc)-r.base<r.size;}))return fail(0x8002d002u);
 try{
   if(a[4]){auto b=bridge.kernel.memory.view(a[4],4);if(b[0]!=4||b[1]||b[2]||b[3])return fail(0x80020005u);}
   if(a[1])bridge.kernel.memory.view(a[2],a[1]);
   if(a[5]){
     bridge.kernel.memory.view(a[5],4);
     if(uint64_t(a[5])<uint64_t(it->arena)+it->size&&uint64_t(it->arena)<uint64_t(a[5])+4)return fail(0x80020005u);
   }
   if(!deactivate_module(bridge,a[0],true,{a[1],a[2],0,0})){
     if(bridge.moduleTransitionFault)return -6;return fail(0x8002d01du);
   }
   if(a[5]){auto b=bridge.kernel.memory.view(a[5],4);std::fill(b.begin(),b.end(),0);}
   result=0;bridge.record("[MODULE] ordinary module stop returned zero and mapping removed");return 0;
 }catch(const std::exception&){return fail(0x80020005u);}
}
int LocalGuest::load_start_ordinary_module(Bridge& bridge,std::span<const uint32_t> a,uint32_t& result,bool startNow){
 // A bounded initial ABI tier. The existing module probe handles external
 // loader paths and does not let a failed or unsupported start look successful.
 constexpr uint32_t invalid=0x80020005u,missing=0x8002d01cu,noexec=0x8002d01eu,
   busy=0x8002d01du,started=0x8002d014u,noMemory=0x8002d008u;
 auto fail=[&](uint32_t code){result=code;return 0;};
 if(a.size()<6||!a[0]||a[3]||a[1]>4096||(a[1]&&!a[2]))return fail(invalid);
 if(Bridge::executingBridge!=&bridge||Bridge::currentThread!=1)return fail(busy);
 auto report=bridge.kernel.module_load_report(a);
 std::optional<hle::Kernel::ModuleInput> input;
 try{
   if(a[4]){
     auto b=bridge.kernel.memory.view(a[4],4);
     if(b[0]!=4||b[1]||b[2]||b[3])return fail(invalid);
   }
   if(a[5])bridge.kernel.memory.view(a[5],4);
   if(a[1])bridge.kernel.memory.view(a[2],a[1]);
   input=bridge.kernel.read_ordinary_module(a[0]);
 }catch(const std::system_error& e){
   bridge.record("[MODULE] "+report);
   return fail(e.code().value()==ENOENT?missing:invalid);
 }catch(const std::exception&){bridge.record("[MODULE] "+report);return fail(invalid);}
 if(!input){bridge.record("[MODULE] "+report);return -6;}
 for(const auto& m:activeModules)if(m.logicalPath==input->logicalPath)return fail(m.started?started:0x8002d002u);
 if(activeModules.size()>=8)return fail(noMemory);
 uint32_t arena=0;bool retain=false;
 try{
   // Measure layout at a neutral aligned base, then relocate again at the
   // actual allocation. Both parses enforce plaintext and existing limits.
   constexpr uint32_t neutral=0x80000000u;
   auto probe=load_vita(input->bytes,neutral,true);
   if(probe.moduleNid&&(std::find(module.linkedModuleNids.begin(),module.linkedModuleNids.end(),probe.moduleNid)!=module.linkedModuleNids.end()||
      std::any_of(activeModules.begin(),activeModules.end(),[&](const auto& m){return m.moduleNid==probe.moduleNid;})))return fail(started);
   uint64_t high=neutral;
   for(const auto& region:probe.image.regions){
     if(region.base<neutral||uint64_t(region.base)+region.data.size()>uint64_t(neutral)+32*1024*1024)return fail(noexec);
     high=std::max(high,uint64_t(region.base)+region.data.size());
   }
   auto size=uint32_t((high-neutral+4095)&~4095ull);
   if(!size)return fail(noexec);
   arena=bridge.kernel.memory.allocate(size,1024*1024);
   auto candidate=load_vita(input->bytes,arena,true);candidate.metadata.logicalPath=input->logicalPath;
   auto uid=activate_module(bridge,std::move(candidate),arena,size,true,{a[1],a[2],0,0},startNow);
   if(!uid){
     retain=bridge.moduleTransitionFault;
     if(!retain)bridge.kernel.memory.release(arena);
     bridge.record("[MODULE] "+report+" reason=activation_rejected");
     return -6;
   }
   retain=true;
   if(startNow&&a[5]){auto status=bridge.kernel.memory.view(a[5],4);std::fill(status.begin(),status.end(),0);}
   result=*uid;bridge.record(startNow?"[MODULE] ordinary module start returned zero":"[MODULE] ordinary module mapped, not started");return 0;
 }catch(const std::bad_alloc&){if(arena&&!retain)bridge.kernel.memory.release(arena);return fail(noMemory);}
 catch(const std::exception& e){
   if(arena&&!retain)bridge.kernel.memory.release(arena);
   // Never return a successful load or inspect protected payload.
   bridge.record("[MODULE] "+report);
   if(std::string_view(e.what()).find("encrypted SELF")!=std::string_view::npos||retain)return -6;
   return fail(noexec);
 }
}
void LocalGuest::set_module_state(uint32_t uid,uint32_t state){
 std::lock_guard lock(moduleRecordsGuard);
 for(auto& rec:module.moduleRecords)if(rec.uid==uid){rec.state=state;return;}
 throw std::runtime_error("module record missing");
}
bool LocalGuest::start_active_module(Bridge& bridge,ActiveModule& active,std::array<uint32_t,4> args){
 if(active.started||active.faulted||!active.entry)return false;
 auto result=bridge.invoke_guest_callback(active.entry,args);
 if(!result||*result){
   // The lifecycle may have modified guest state: never pretend rollback
   // or permit execution to continue after a failed start.
   active.faulted=true;bridge.fault_module_transition();return false;
 }
 active.started=true;set_module_state(active.uid,6);return true;
}
bool LocalGuest::stop_active_module(Bridge& bridge,ActiveModule& active,std::array<uint32_t,4> args){
 if(!active.started||active.faulted||!active.stop)return false;
 {std::lock_guard lock(moduleRecordsGuard);
  for(const auto& rec:module.moduleRecords)if(rec.uid==active.uid&&(rec.attributes&1u))return false;}
 auto result=bridge.invoke_guest_callback(active.stop,args);
 if(!result||*result){active.faulted=true;bridge.fault_module_transition();return false;}
 active.started=false;set_module_state(active.uid,9);return true;
}
int LocalGuest::ordinary_module_lifecycle(Bridge& bridge,uint32_t nid,std::span<const uint32_t> a,uint32_t caller,uint32_t& result){
 constexpr uint32_t invalid=0x80020005u,busy=0x8002d01du,inUse=0x8002d002u,noModule=0x8002d011u,
   alreadyStarted=0x8002d014u,notStarted=0x8002d015u,notStopped=0x8002d016u;
 auto fail=[&](uint32_t code){result=code;return 0;};
 bool unload=nid==0x1987920eu,start=nid==0x702425d5u;
 if(a.size()<(unload?3u:6u)||(unload?a[1]:a[3])||(!unload&&(a[1]>4096||(a[1]&&!a[2]))))return fail(invalid);
 if(Bridge::executingBridge!=&bridge||Bridge::currentThread!=1)return fail(busy);
 auto it=std::find_if(activeModules.begin(),activeModules.end(),[&](const auto& m){return m.uid==a[0];});
 if(it==activeModules.end()){
   std::lock_guard lock(moduleRecordsGuard);
   for(const auto& rec:module.moduleRecords)if(rec.uid==a[0])return fail(inUse);
   return fail(noModule);
 }
 if(it->logicalPath.empty()||it!=std::prev(activeModules.end())||it->faulted)return fail(inUse);
 auto pc=caller&~1u;
 if(!std::any_of(mainRanges.begin(),mainRanges.end(),[&](const auto& r){return pc>=r.base&&uint64_t(pc)-r.base<r.size;}))return fail(inUse);
 if(start&&it->started)return fail(alreadyStarted);
 if(unload&&it->started)return fail(notStopped);
 if(!start&&!unload&&!it->started)return fail(notStarted);
 try{
   auto option=unload?a[2]:a[4];unsigned bytes=unload?4:16;
   if(option){
     auto b=bridge.kernel.memory.view(option,bytes);
     if(b[0]!=bytes||b[1]||b[2]||b[3])return fail(invalid);
   }
   if(!unload&&a[1])bridge.kernel.memory.view(a[2],a[1]);
   if(!unload&&a[5])bridge.kernel.memory.view(a[5],4);
 }catch(const std::exception&){return fail(invalid);}
 if(!bridge.begin_module_transition(true))return fail(busy);
 struct Guard{Bridge& b;~Guard(){b.end_module_transition();}} guard{bridge};
 try{
   if(unload){
     remove_last_module(bridge);bridge.record("[MODULE] ordinary stopped/ready module removed");
   }else{
     auto args=std::array<uint32_t,4>{a[1],a[2],0,0};
     bool ok=start?start_active_module(bridge,*it,args):stop_active_module(bridge,*it,args);
     if(!ok){if(bridge.moduleTransitionFault)return -6;return fail(inUse);}
     if(a[5]){auto b=bridge.kernel.memory.view(a[5],4);std::fill(b.begin(),b.end(),0);}
     bridge.record(start?"[MODULE] ordinary separate start returned zero":"[MODULE] ordinary separate stop returned zero");
   }
   result=0;return 0;
 }catch(const std::exception&){bridge.fault_module_transition();return -6;}
}
void LocalGuest::mark_module_started(size_t index){
 std::lock_guard lock(moduleRecordsGuard);
 if(index<module.moduleRecords.size())module.moduleRecords[index].state=6;
}
int LocalGuest::query_module(Bridge& bridge,uint32_t nid,std::span<const uint32_t> a,uint32_t& result){
 constexpr uint32_t invalid=0x80020005u,invalidSize=0x80020009u,unsupported=0x80020004u,noModule=0x8002d011u;
 auto fail=[&](uint32_t code){result=code;return 0;};
 auto read=[&](uint32_t address){if(!address||(address&3u))throw std::runtime_error("module query pointer");auto b=bridge.kernel.memory.view(address,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(b[i])<<(8*i);return x;};
 auto put=[](std::span<uint8_t> b,size_t off,uint32_t value,unsigned n=4){for(unsigned i=0;i<n;++i)b[off+i]=uint8_t(value>>(8*i));};
 std::lock_guard lock(moduleRecordsGuard);
 try{
   if(nid==0xf5798c7cu){
     if(a.empty()||!a[0])return fail(invalid);
     for(const auto& m:module.moduleRecords)for(const auto& r:m.segments)
       if(a[0]>=r.address&&uint64_t(a[0])-r.address<r.memorySize){result=m.uid;return 0;}
     return fail(noModule);
   }
   if(nid==0x2ef2581fu){
     if(a.size()<3)return fail(invalid);
     // Only the all-app-module filter is currently implemented. HLE
     // services do not invent mapped kernel/system modules.
     if(a[0]!=0xff)return fail(unsupported);
     auto capacity=read(a[2]);auto count=uint32_t(module.moduleRecords.size());
     if(a[1]){
       if(a[1]&3u)return fail(invalid);
       if(capacity<count)return fail(invalidSize);
       auto out=bridge.kernel.memory.view(a[1],size_t(count)*4);
       if(uint64_t(a[1])+size_t(count)*4>a[2]&&uint64_t(a[2])+4>a[1])return fail(invalid);
       for(unsigned i=0;i<count;++i)put(out,4*i,module.moduleRecords[i].uid);
     }
     put(bridge.kernel.memory.view(a[2],4),0,count);result=0;return 0;
   }
   if(nid==0x36585dafu){
     if(a.size()<2||!a[1]||(a[1]&3u))return fail(invalid);
     auto it=std::find_if(module.moduleRecords.begin(),module.moduleRecords.end(),[&](const auto& m){return m.uid==a[0];});
     if(it==module.moduleRecords.end())return fail(noModule);
     const auto& m=*it;
     if(read(a[1])!=0x1b8)return fail(invalidSize);
     // No fabricated path or segment length for synthetic/unavailable
     // metadata. Return unsupported rather than a partially fictional ABI.
     if(!m.infoComplete||m.logicalPath.empty()||m.logicalPath.size()>255||m.name.size()>27||m.segments.size()>4)return fail(unsupported);
     std::array<uint8_t,0x1b8> data{};
     put(data,0,0x1b8);put(data,4,m.uid);put(data,8,m.attributes,2);put(data,10,m.version,2);
     std::copy(m.name.begin(),m.name.end(),data.begin()+12);
     put(data,44,m.entry);put(data,48,m.stop);put(data,52,m.exit);
     put(data,56,m.exidxTop);put(data,60,m.exidxEnd);put(data,64,m.extabTop);put(data,68,m.extabEnd);
     put(data,72,m.tlsAddress);put(data,76,m.tlsFileSize);put(data,80,m.tlsMemorySize);
     std::copy(m.logicalPath.begin(),m.logicalPath.end(),data.begin()+84);
     for(unsigned i=0;i<m.segments.size();++i){
       const auto& r=m.segments[i];auto off=340+24*i;
       put(data,off,24);put(data,off+4,r.flags&7);put(data,off+8,r.address);put(data,off+12,r.memorySize);put(data,off+16,r.fileSize);
     }
     put(data,436,m.state);
     auto out=bridge.kernel.memory.view(a[1],data.size());std::copy(data.begin(),data.end(),out.begin());result=0;return 0;
   }
 }catch(const std::exception&){return fail(invalid);}
 return -6;
}
namespace {
struct Decoder {
 csh h{};cs_insn* ins=nullptr;
 explicit Decoder(bool thumb){if(cs_open(CS_ARCH_ARM,thumb?CS_MODE_THUMB:CS_MODE_ARM,&h)!=CS_ERR_OK)throw std::runtime_error("decoder");if(cs_option(h,CS_OPT_DETAIL,CS_OPT_ON)!=CS_ERR_OK||!(ins=cs_malloc(h))){cs_close(&h);throw std::runtime_error("decoder detail");}}
 ~Decoder(){cs_free(ins,1);cs_close(&h);}
};
unsigned reg(unsigned x){if(x>=ARM_REG_R0&&x<=ARM_REG_R12)return x-ARM_REG_R0;if(x==ARM_REG_SP)return 13;if(x==ARM_REG_LR)return 14;if(x==ARM_REG_PC)return 15;throw std::runtime_error("register");}
struct MemoryFault{};
struct Unsupported{};
struct FpReg{unsigned offset=0,width=0;};
FpReg fpreg(unsigned r){
 if(r>=ARM_REG_S0&&r<=ARM_REG_S31)return {4u*(r-ARM_REG_S0),4};
 if(r>=ARM_REG_D0&&r<=ARM_REG_D31)return {8u*(r-ARM_REG_D0),8};
 if(r>=ARM_REG_Q0&&r<=ARM_REG_Q15)return {16u*(r-ARM_REG_Q0),16};
 return {};
}
// One register file per guest execution, never a host register pointer.
// S/D/Q views alias the same 256 bytes. FPSCR comparison flags are separate
// from integer NZCV until VMRS transfers them.
struct FpContext{
 std::array<uint8_t,256> bytes{};
 uint32_t fpscr=0;
 uint64_t get(unsigned offset,unsigned width)const{
   if(width>8||offset+width>bytes.size())throw Unsupported{};
   uint64_t out=0;for(unsigned i=0;i<width;++i)out|=uint64_t(bytes[offset+i])<<(8*i);return out;
 }
 void put(unsigned offset,unsigned width,uint64_t value){
   if(width>8||offset+width>bytes.size())throw Unsupported{};
   for(unsigned i=0;i<width;++i)bytes[offset+i]=uint8_t(value>>(8*i));
 }
 void move(FpReg d,FpReg s){
   if(!d.width||d.width!=s.width||d.offset+d.width>bytes.size()||s.offset+s.width>bytes.size())throw Unsupported{};
   std::array<uint8_t,16> temp{};std::copy_n(bytes.begin()+s.offset,s.width,temp.begin());std::copy_n(temp.begin(),d.width,bytes.begin()+d.offset);
 }
 double scalar(FpReg r)const{
   if(r.width==4)return std::bit_cast<float>(uint32_t(get(r.offset,4)));
   if(r.width==8)return std::bit_cast<double>(get(r.offset,8));
   throw Unsupported{};
 }
 void scalar(FpReg r,double v){
   if(r.width==4)put(r.offset,4,std::bit_cast<uint32_t>(float(v)));
   else if(r.width==8)put(r.offset,8,std::bit_cast<uint64_t>(v));
   else throw Unsupported{};
 }
};
}
int LocalGuest::run(uint32_t* r,uint32_t* flags,uint8_t* mem,uint32_t base,size_t size,uint32_t budget,uint32_t start,decltype(&Bridge::call) call,void* ctx){
 if(!ctx||!r||!flags||!mem||!call)return -4;
 auto& bridge=*static_cast<Bridge*>(ctx);auto* guest=static_cast<LocalGuest*>(bridge.localGuest);if(!guest)return -4;
 auto& module=guest->module;
 Decoder arm(false),thumbDecoder(true);
 std::map<uint32_t,Nid> imports;
 auto refreshImports=[&](){imports.clear();for(auto& n:module.symbols)if(n.imported&&!n.variable){imports[n.address]=n;imports[n.address^1u]=n;}};
 refreshImports();auto generation=guest->moduleGeneration;
 uint32_t pc=start?start:module.image.entry;
 auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
 unsigned itstate=0;
 FpContext fp;
 std::set<uint32_t> indirectTargets;
 std::string mnemonic="decode",detail;const cs_insn* decoded=nullptr;
 struct TraceEntry {uint32_t pc;std::string mnemonic;};std::array<TraceEntry,8> recent{};size_t traced=0;
 auto unsupported=[&](){std::ostringstream out;out<<"[LOCAL] unsupported at "<<std::hex<<pc<<": "<<mnemonic;if(!detail.empty())out<<"\n[LOCAL] decode_detail "<<detail;
 if(decoded&&decoded->detail){const auto& a=decoded->detail->arm;out<<"\n[LOCAL] decode_detail mode="<<(pc&1?"thumb":"arm")<<" id="<<unsigned(decoded->id)<<" operands="<<unsigned(a.op_count)<<" cc="<<unsigned(a.cc)<<" flags="<<unsigned(a.update_flags);for(unsigned i=0;i<std::min<unsigned>(a.op_count,8);++i){const auto& o=a.operands[i];out<<" op"<<i<<"_type="<<unsigned(o.type);if(o.type==ARM_OP_REG)out<<" op"<<i<<"_reg="<<unsigned(o.reg);out<<" op"<<i<<"_shift="<<unsigned(o.shift.type);}}out<<"\n[LOCAL] recent_decode";for(size_t i=traced>recent.size()?traced-recent.size():0;i<traced;++i){const auto& entry=recent[i%recent.size()];out<<" 0x"<<std::hex<<entry.pc<<":"<<entry.mnemonic;}bridge.record(out.str());return -7;};
 bool n=*flags>>31,z=(*flags>>30)&1,c=(*flags>>29)&1,v=(*flags>>28)&1;
 auto finish=[&](int code){r[15]=pc;*flags=(*flags&0x0fffffffu)|(uint32_t(n)<<31)|(uint32_t(z)<<30)|(uint32_t(c)<<29)|(uint32_t(v)<<28);return code;};
 auto nz=[&](uint32_t x){n=x>>31;z=x==0;};
 auto add=[&](uint32_t a,uint32_t b,bool update){uint32_t x=a+b;if(update){nz(x);c=uint64_t(a)+b>UINT32_MAX;v=((~(a^b)&(a^x))>>31)!=0;}return x;};
 auto sub=[&](uint32_t a,uint32_t b,bool update){uint32_t x=a-b;if(update){nz(x);c=a>=b;v=(((a^b)&(a^x))>>31)!=0;}return x;};
 auto cond=[&](arm_cc cc){switch(cc){case ARM_CC_AL:return true;case ARM_CC_EQ:return z;case ARM_CC_NE:return !z;case ARM_CC_HS:return c;case ARM_CC_LO:return !c;case ARM_CC_MI:return n;case ARM_CC_PL:return !n;case ARM_CC_VS:return v;case ARM_CC_VC:return !v;case ARM_CC_HI:return c&&!z;case ARM_CC_LS:return !c||z;case ARM_CC_GE:return n==v;case ARM_CC_LT:return n!=v;case ARM_CC_GT:return !z&&n==v;case ARM_CC_LE:return z||n!=v;default:throw Unsupported{};}};
 auto checked=[&](uint32_t addr,unsigned width){if(addr<base||uint64_t(addr)-base+width>size)throw MemoryFault{};return mem+(addr-base);};
 auto bucket=[](uint32_t addr){return (addr>>2)&255u;};
 bool reserved=false;uint32_t reservedAddress=0;uint64_t reservedEpoch=0;uint32_t reservedValue=0;
 auto rawRead=[&](uint32_t addr,unsigned width){auto p=checked(addr,width);uint32_t result=0;for(unsigned i=0;i<width;++i)result|=uint32_t(p[i])<<(i*8);return result;};
 auto rawWrite=[&](uint32_t addr,unsigned width,uint32_t value){auto p=checked(addr,width);for(unsigned i=0;i<width;++i)p[i]=uint8_t(value>>(i*8));for(unsigned i=0;i<width;++i)++guest->storeEpoch[bucket(addr+i)];};
 auto read=[&](uint32_t addr,unsigned width){std::lock_guard lk(guest->memoryGuard);return rawRead(addr,width);};
 auto write=[&](uint32_t addr,unsigned width,uint32_t value){std::lock_guard lk(guest->memoryGuard);rawWrite(addr,width,value);};
 auto clearExclusive=[&](){reserved=false;};
 auto invalidate=[&](){std::lock_guard lk(guest->memoryGuard);for(auto& e:guest->storeEpoch)++e;};
 try{
 for(uint32_t ticks=0;ticks<budget;++ticks){
  if(pc==0xffffffffu)return finish(0);
  r[15]=pc;mnemonic="decode";detail.clear();decoded=nullptr;
  if(bridge.exited)return finish(1);
  if(!(ticks&1023)&&std::chrono::steady_clock::now()>=deadline)return finish(-5);
  if(auto it=imports.find(pc);it!=imports.end()){
   auto imp=it->second;if(imp.target){pc=imp.target;continue;}
   clearExclusive();invalidate();
   auto status=call(ctx,imp.library,imp.nid,r,mem,base,size);invalidate();if(status)return finish(status);
   if(generation!=guest->moduleGeneration){refreshImports();generation=guest->moduleGeneration;}
   pc=r[14];continue;
  }
  bool thumb=pc&1;uint32_t addr=pc&~1u;
  if(!thumb&&(addr&3))return finish(-3);
  size_t bytes=0;for(auto& region:module.image.regions)if((region.flags&1)&&addr>=region.base&&uint64_t(addr)-region.base<region.data.size()){bytes=std::min<size_t>(4,region.data.size()-(addr-region.base));break;}
  if(bytes<(thumb?2u:4u))return finish(-3);
  const uint8_t* data=checked(addr,unsigned(bytes));uint64_t loc=addr;auto& decoder=thumb?thumbDecoder:arm;
  if(!cs_disasm_iter(decoder.h,&data,&bytes,&loc,decoder.ins))return finish(unsupported());
  auto& ins=*decoder.ins;decoded=&ins;guest->note_instruction(addr,ins.size);auto& a=ins.detail->arm;auto id=ins.id;
  std::string_view name=ins.mnemonic;if(!name.empty()&&name.size()<=40&&name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")==std::string_view::npos)mnemonic=name;
  recent[traced%recent.size()]={pc,mnemonic};++traced;
  uint32_t next=(addr+ins.size)|uint32_t(thumb);
  // A32 SUB/SUBS: architectural operand fields, including S and condition.
  // Exclude extra-load/multiply encodings; never match by mnemonic alone.
  if(!thumb&&ins.size==4){
   uint32_t raw=uint32_t(ins.bytes[0])|(uint32_t(ins.bytes[1])<<8)|(uint32_t(ins.bytes[2])<<16)|(uint32_t(ins.bytes[3])<<24);
   unsigned condition=raw>>28;
   if(condition<15&&(raw&0x0de00000u)==0x00400000u&&((raw&(1u<<25))||(raw&0x90u)!=0x90u)){
    unsigned rn=(raw>>16)&15,rd=(raw>>12)&15;bool setFlags=raw&(1u<<20),immediate=raw&(1u<<25);
    if(!cond(static_cast<arm_cc>(unsigned(ARM_CC_EQ)+condition))){pc=next;continue;}
    auto readReg=[&](unsigned index){return index==15?addr+8:r[index];};
    uint32_t rhs=0;
    if(immediate)rhs=std::rotr(raw&255u,int(((raw>>8)&15)*2));
    else{
      unsigned rm=raw&15,kind=(raw>>5)&3,amount=(raw>>7)&31;
      bool byRegister=raw&16;if(byRegister){unsigned rs=(raw>>8)&15;if(rm==15||rs==15||rn==15||rd==15){detail="reason=invalid_register_shift_pc";return finish(unsupported());}amount=r[rs]&255;}
      uint32_t x=readReg(rm);rhs=x;
      if(!byRegister||amount){
       switch(kind){
        case 0:rhs=amount>=32?0u:x<<amount;break;
        case 1:if(!byRegister&&!amount)amount=32;rhs=amount>=32?0u:x>>amount;break;
        case 2:if(!byRegister&&!amount)amount=32;rhs=uint32_t(int32_t(x)>>std::min(amount,31u));break;
        case 3:rhs=!byRegister&&!amount?(uint32_t(c)<<31)|(x>>1):std::rotr(x,int(amount&31));break;
       }
      }
    }
    if(rd==15&&setFlags){detail="reason=privileged_exception_return";return finish(unsupported());}
    uint32_t out=sub(readReg(rn),rhs,setFlags);
    if(rd==15){
      if(out==0xffffffffu){pc=out;continue;}
      if(!(out&1u)&&(out&2u)){detail="reason=unaligned_arm_branch";return finish(-3);}
      pc=out;continue;
    }
    r[rd]=out;pc=next;continue;
   }
  }
  // Capstone may expose NOP as HINT instead of ARM_INS_NOP. Match only real NOP encodings.
  if(thumb&&((ins.size==2&&ins.bytes[0]==0x00&&ins.bytes[1]==0xbf)||(ins.size==4&&ins.bytes[0]==0xaf&&ins.bytes[1]==0xf3&&ins.bytes[2]==0x00&&ins.bytes[3]==0x80)))id=ARM_INS_NOP;
  if(id==ARM_INS_IT){
   if(!thumb||itstate||ins.size!=2)throw Unsupported{};
   unsigned mask=ins.bytes[0]&15,cc=ins.bytes[0]>>4;
   if(!mask||cc>=14)throw Unsupported{};
   itstate=(cc<<4)|mask;pc=next;continue;
  }
  bool insideIt=itstate!=0;
  if(insideIt&&!thumb)throw Unsupported{};
  auto cc=insideIt?static_cast<arm_cc>(unsigned(ARM_CC_EQ)+(itstate>>4)):a.cc;
  if(!insideIt&&(id==ARM_INS_CLREX||id==ARM_INS_PLD||id==ARM_INS_PLI))cc=ARM_CC_AL;
  if(!insideIt&&thumb&&(id==ARM_INS_NOP||id==ARM_INS_DMB||id==ARM_INS_BKPT||id==ARM_INS_TBB||id==ARM_INS_TBH))cc=ARM_CC_AL;
  if(insideIt){if((itstate&7)==0)itstate=0;else itstate=(itstate&0xe0)|((itstate<<1)&0x1f);}
  if(!cond(cc)){pc=next;continue;}
  // Narrow Thumb arithmetic uses implicit S only outside IT; comparison still sets flags.
  bool update=a.update_flags;
  if(insideIt&&ins.size==2&&id!=ARM_INS_CMP&&id!=ARM_INS_CMN&&id!=ARM_INS_TST&&id!=ARM_INS_TEQ)update=false;
  auto rr=[&](unsigned index){return index==15?(thumb?addr+4:addr+8):r[index];};
  auto shift=[&](uint32_t x,const cs_arm_op& o){unsigned amt=o.shift.value;switch(o.shift.type){
   case ARM_SFT_INVALID:return x;
   case ARM_SFT_LSL_REG:case ARM_SFT_LSR_REG:case ARM_SFT_ASR_REG:case ARM_SFT_ROR_REG:amt=rr(reg(amt))&255;break;default:break;}
   switch(o.shift.type){
   case ARM_SFT_LSL:case ARM_SFT_LSL_REG:return amt>=32?0u:x<<amt;
   case ARM_SFT_LSR:case ARM_SFT_LSR_REG:return amt>=32?0u:x>>amt;
   case ARM_SFT_ASR:case ARM_SFT_ASR_REG:return uint32_t(int32_t(x)>>std::min(amt,31u));
   case ARM_SFT_ROR:case ARM_SFT_ROR_REG:return std::rotr(x,int(amt&31));
   case ARM_SFT_RRX:return (uint32_t(c)<<31)|(x>>1);
   default:throw Unsupported{};}};
  auto value=[&](unsigned i){if(i>=a.op_count)throw Unsupported{};auto& o=a.operands[i];if(o.type==ARM_OP_IMM)return uint32_t(o.imm);if(o.type==ARM_OP_REG)return shift(rr(reg(o.reg)),o);throw Unsupported{};};
  auto dest=[&](unsigned i){if(i>=a.op_count||a.operands[i].type!=ARM_OP_REG)throw Unsupported{};return reg(a.operands[i].reg);};
  auto target=[&](uint32_t x){if(itstate)throw Unsupported{};if(indirectTargets.size()<64&&indirectTargets.insert(x).second){std::ostringstream out;out<<"[LOCAL] runtime branch target=0x"<<std::hex<<x;bridge.record(out.str());}next=x;};
  auto set=[&](unsigned d,uint32_t x){if(d==15)target(x);else r[d]=x;};
  auto fpOperand=[&](unsigned i){if(i>=a.op_count||a.operands[i].type!=ARM_OP_REG)throw Unsupported{};auto x=fpreg(a.operands[i].reg);if(!x.width)throw Unsupported{};return x;};
  auto raw32=[&](){if(ins.size!=4)throw Unsupported{};uint32_t w=0;for(unsigned i=0;i<4;++i)w|=uint32_t(ins.bytes[i])<<(8*i);return thumb?(w<<16)|(w>>16):w;};
  switch(id){
   case ARM_INS_VMOV:case ARM_INS_FCONSTS:case ARM_INS_FCONSTD:{
    uint32_t raw=raw32();
    // ARM VFP two-core-register transfers, including D16-D31 and odd S pairs.
    if(id==ARM_INS_VMOV&&(raw&0x0fe00ed0u)==0x0c400a10u){
      unsigned lo=(raw>>12)&15,hi=(raw>>16)&15,m=(raw>>5)&1,vm=raw&15;
      bool toCore=raw&(1u<<20),doubleReg=raw&(1u<<8);
      unsigned fpIndex=doubleReg?(vm+16*m)*8:(2*vm+m)*4;
      if(lo==15||hi==15||(toCore&&lo==hi)||(!doubleReg&&fpIndex>120))throw Unsupported{};
      if(toCore){auto bits=fp.get(fpIndex,8);r[lo]=uint32_t(bits);r[hi]=uint32_t(bits>>32);}
      else fp.put(fpIndex,8,uint64_t(r[lo])|(uint64_t(r[hi])<<32));
      break;
    }
    if(a.op_count!=2)throw Unsupported{};
    bool scalarImm=(raw&0x0fb00ef0u)==0x0eb00a00u;
    bool vectorImm=thumb&&(raw&0xefb80fb0u)==0xef800f10u;
    if(scalarImm||vectorImm){
      unsigned imm=scalarImm?(((raw>>16)&15)*16+(raw&15)):(((raw>>28)&1)*128+((raw>>16)&7)*16+(raw&15));
      unsigned vd=(raw>>12)&15,hi=(raw>>22)&1;
      FpReg d=scalarImm?((raw&256)?FpReg{8*(16*hi+vd),8}:FpReg{4*(2*vd+hi),4}):FpReg{8*(16*hi+vd),(raw&64)?16u:8u};
      if(d.offset+d.width>256||(vectorImm&&d.width==16&&(vd&1)))throw Unsupported{};
      unsigned b=(imm>>6)&1,sign=imm>>7;
      if(vectorImm||d.width==4){
        uint32_t bits=(sign<<31)|((1-b)<<30)|((b?31u:0u)<<25)|((imm&63)<<19);
        for(unsigned i=0;i<d.width;i+=4)fp.put(d.offset+i,4,bits);
      }else fp.put(d.offset,8,(uint64_t(sign)<<63)|(uint64_t(1-b)<<62)|(uint64_t(b?255u:0u)<<54)|(uint64_t(imm&63)<<48));
      break;
    }
    // Architectural single-register transfer, independent of Capstone's
    // aliases for S registers. Preserve exact IEEE payload (including NaN).
    if((raw&0x0fe00f7fu)==0x0e000a10u){
      unsigned rt=(raw>>12)&15, sn=2*((raw>>16)&15)+((raw>>7)&1);
      if(rt==15)throw Unsupported{};
      if(raw&(1u<<20))r[rt]=uint32_t(fp.get(4*sn,4));
      else fp.put(4*sn,4,r[rt]);
      break;
    }
    if(a.operands[0].type!=ARM_OP_REG||a.operands[1].type!=ARM_OP_REG)throw Unsupported{};
    auto d=fpreg(a.operands[0].reg),s=fpreg(a.operands[1].reg);
    if(a.operands[0].neon_lane>=0||a.operands[1].neon_lane>=0)throw Unsupported{};
    if(d.width&&s.width)fp.move(d,s);else throw Unsupported{};
    break;}
   case ARM_INS_VDUP:{
    if(a.op_count!=2||a.operands[1].type!=ARM_OP_REG)throw Unsupported{};
    auto d=fpOperand(0);if(d.width!=8&&d.width!=16)throw Unsupported{};
    unsigned lane=name.ends_with(".8")?1:name.ends_with(".16")?2:name.ends_with(".32")?4:0;
    if(!lane)throw Unsupported{};
    auto src=fpreg(a.operands[1].reg);uint64_t element;
    if(!src.width){auto rt=dest(1);if(rt==15)throw Unsupported{};element=r[rt];}
    else{
      // The scalar-element form encodes the element size and lane in imm4.
      // Read before writing, including when the destination aliases the source.
      uint32_t w=raw32();unsigned imm=(w>>16)&15,encoded=imm&1?1:imm&2?2:imm&4?4:0;
      if(src.width!=8||encoded!=lane)throw Unsupported{};
      unsigned index=imm/(2*lane);if(index>=8/lane)throw Unsupported{};
      element=fp.get(src.offset+index*lane,lane);
    }
    for(unsigned off=0;off<d.width;off+=lane)fp.put(d.offset+off,lane,element);
    break;}
   case ARM_INS_VAND:case ARM_INS_VORR:case ARM_INS_VEOR:case ARM_INS_VBIC:
   case ARM_INS_VORN:case ARM_INS_VMVN:case ARM_INS_VBSL:case ARM_INS_VBIT:case ARM_INS_VBIF:{
    bool unary=id==ARM_INS_VMVN;
    if(a.op_count!=(unary?2:3))throw Unsupported{};
    auto d=fpOperand(0),x=fpOperand(1),y=unary?x:fpOperand(2);
    if((d.width!=8&&d.width!=16)||x.width!=d.width||y.width!=d.width)throw Unsupported{};
    for(unsigned off=0;off<d.width;off+=8){
      auto l=fp.get(x.offset+off,8),h=fp.get(y.offset+off,8),old=fp.get(d.offset+off,8);
      uint64_t result;
      switch(id){
        case ARM_INS_VAND:result=l&h;break;
        case ARM_INS_VORR:result=l|h;break;
        case ARM_INS_VEOR:result=l^h;break;
        case ARM_INS_VBIC:result=l&~h;break;
        case ARM_INS_VORN:result=l|~h;break;
        case ARM_INS_VMVN:result=~l;break;
        case ARM_INS_VBSL:result=(old&l)|(~old&h);break;
        case ARM_INS_VBIT:result=(h&l)|(~h&old);break;
        default:result=(~h&l)|(h&old);break;
      }
      fp.put(d.offset+off,8,result);
    }break;}
   case ARM_INS_VLD1:case ARM_INS_VST1:{
    // Full, contiguous register-list structure transfer, including architectural
    // post-index modes. Do not mistake element or replicate forms for full lists.
    uint32_t w=raw32();
    if((thumb?(w&0xff800000u)!=0xf9000000u:(w&0xff800000u)!=0xf4000000u))throw Unsupported{};
    unsigned type=(w>>8)&15,count=type==7?1:type==10?2:type==6?3:type==2?4:0;
    unsigned first=(((w>>22)&1)*16)+((w>>12)&15),rn=(w>>16)&15,rm=w&15;
    unsigned alignCode=(w>>4)&3;
    bool load=id==ARM_INS_VLD1;
    if(!count||first+count>32||rn==15||bool(w&(1u<<21))!=load)throw Unsupported{};
    unsigned length=count*8,at=r[rn];
    if(alignCode){unsigned alignment=4u<<alignCode;if(alignment>length)throw Unsupported{};if(at&(alignment-1))throw MemoryFault{};}
    checked(at,length);
    uint32_t increment=rm==13?length:rm==15?0:r[rm];
    std::lock_guard lk(guest->memoryGuard);
    for(unsigned off=0;off<length;off+=4){
      if(load)fp.put(first*8+off,4,rawRead(at+off,4));
      else rawWrite(at+off,4,uint32_t(fp.get(first*8+off,4)));
    }
    if(rm!=15)r[rn]=at+increment;
    break;}
   case ARM_INS_VEXT:{
    if(a.op_count!=4||a.operands[3].type!=ARM_OP_IMM)throw Unsupported{};
    auto d=fpOperand(0),x=fpOperand(1),y=fpOperand(2);
    unsigned lane=name.ends_with(".8")?1:name.ends_with(".16")?2:name.ends_with(".32")?4:name.ends_with(".64")?8:0;
    if(!lane||(d.width!=8&&d.width!=16)||x.width!=d.width||y.width!=d.width||a.operands[3].imm<0||unsigned(a.operands[3].imm)>=d.width/lane)throw Unsupported{};
    unsigned start=unsigned(a.operands[3].imm)*lane;std::array<uint8_t,16> result{};
    for(unsigned i=0;i<d.width;++i){unsigned j=start+i;result[i]=uint8_t(j<d.width?fp.get(x.offset+j,1):fp.get(y.offset+j-d.width,1));}
    for(unsigned i=0;i<d.width;++i)fp.put(d.offset+i,1,result[i]);
    break;}
   case ARM_INS_VZIP:case ARM_INS_VUZP:case ARM_INS_VTRN:{
    if(a.op_count!=2)throw Unsupported{};
    auto x=fpOperand(0),y=fpOperand(1);
    unsigned lane=name.ends_with(".8")?1:name.ends_with(".16")?2:name.ends_with(".32")?4:0;
    if(!lane||(x.width!=8&&x.width!=16)||x.width!=y.width||x.offset==y.offset)throw Unsupported{};
    unsigned count=x.width/lane;std::array<uint64_t,32> result{};
    auto get=[&](unsigned pos){return pos<count?fp.get(x.offset+pos*lane,lane):fp.get(y.offset+(pos-count)*lane,lane);};
    for(unsigned i=0;i<count;++i){
      if(id==ARM_INS_VZIP){result[2*i]=get(i);result[2*i+1]=get(count+i);}
      else if(id==ARM_INS_VUZP){result[i]=get(2*i);result[count+i]=get(2*i+1);}
      else{unsigned j=i&~1u;result[i]=get((i&1?count:0)+j);result[count+i]=get((i&1?count:0)+j+1);}
    }
    for(unsigned i=0;i<count;++i){fp.put(x.offset+i*lane,lane,result[i]);fp.put(y.offset+i*lane,lane,result[count+i]);}
    break;}
   case ARM_INS_VADD:case ARM_INS_VSUB:case ARM_INS_VMUL:case ARM_INS_VDIV:
   case ARM_INS_VSQRT:case ARM_INS_VABS:case ARM_INS_VNEG:{
    bool unary=id==ARM_INS_VSQRT||id==ARM_INS_VABS||id==ARM_INS_VNEG;
    if(a.op_count!=(unary?2:3))throw Unsupported{};
    auto d=fpOperand(0),x=fpOperand(1),y=unary?x:fpOperand(2);
    if(d.width!=x.width||d.width!=y.width)throw Unsupported{};
    for(unsigned i=0;i<a.op_count;++i)if(a.operands[i].neon_lane>=0)throw Unsupported{};
    auto calc=[&](auto lhs,auto rhs){
      using T=decltype(lhs);
      switch(id){case ARM_INS_VADD:return T(lhs+rhs);case ARM_INS_VSUB:return T(lhs-rhs);case ARM_INS_VMUL:return T(lhs*rhs);case ARM_INS_VDIV:return T(lhs/rhs);case ARM_INS_VSQRT:return T(std::sqrt(lhs));case ARM_INS_VABS:return T(std::abs(lhs));default:return T(-lhs);}
    };
    bool scalar=d.width==4||(d.width==8&&a.vector_data==ARM_VECTORDATA_F64);
    if(scalar){if(d.width==4)fp.scalar(d,calc(float(fp.scalar(x)),float(fp.scalar(y))));else fp.scalar(d,calc(fp.scalar(x),fp.scalar(y)));break;}
    if(unary||id==ARM_INS_VDIV)throw Unsupported{};
    unsigned lane=0;bool floats=a.vector_data==ARM_VECTORDATA_F32;
    switch(a.vector_data){case ARM_VECTORDATA_I8:case ARM_VECTORDATA_S8:case ARM_VECTORDATA_U8:lane=1;break;
      case ARM_VECTORDATA_I16:case ARM_VECTORDATA_S16:case ARM_VECTORDATA_U16:lane=2;break;
      case ARM_VECTORDATA_I32:case ARM_VECTORDATA_S32:case ARM_VECTORDATA_U32:case ARM_VECTORDATA_F32:lane=4;break;
      case ARM_VECTORDATA_I64:lane=8;break;default:throw Unsupported{};}
    std::array<uint64_t,16> result{};
    for(unsigned i=0;i<d.width;i+=lane){
      auto l=fp.get(x.offset+i,lane),h=fp.get(y.offset+i,lane);
      if(floats)result[i/lane]=std::bit_cast<uint32_t>(calc(std::bit_cast<float>(uint32_t(l)),std::bit_cast<float>(uint32_t(h))));
      else result[i/lane]=id==ARM_INS_VADD?l+h:id==ARM_INS_VSUB?l-h:l*h;
    }
    for(unsigned i=0;i<d.width;i+=lane)fp.put(d.offset+i,lane,result[i/lane]);break;}
   case ARM_INS_VLDR:case ARM_INS_VSTR:{
    if(a.op_count!=2||a.operands[1].type!=ARM_OP_MEM||a.writeback)throw Unsupported{};
    auto d=fpOperand(0);const auto& m=a.operands[1];
    if((d.width!=4&&d.width!=8)||m.mem.index!=ARM_REG_INVALID||m.shift.type!=ARM_SFT_INVALID)throw Unsupported{};
    auto rn=reg(m.mem.base);uint32_t origin=rr(rn);if(rn==15&&thumb)origin&=~3u;
    uint32_t at=origin+uint32_t(m.mem.disp);
    if(at&3)throw MemoryFault{};checked(at,d.width);
    std::lock_guard lk(guest->memoryGuard);
    for(unsigned i=0;i<d.width;i+=4){
      if(id==ARM_INS_VLDR)fp.put(d.offset+i,4,rawRead(at+i,4));
      else rawWrite(at+i,4,uint32_t(fp.get(d.offset+i,4)));
    }break;}
   case ARM_INS_VLDMIA:case ARM_INS_VLDMDB:case ARM_INS_VSTMIA:case ARM_INS_VSTMDB:{
    // Decode the architectural register list; double transfers count words.
    uint32_t w=raw32();
    bool load=id==ARM_INS_VLDMIA||id==ARM_INS_VLDMDB,db=id==ARM_INS_VLDMDB||id==ARM_INS_VSTMDB;
    bool wb=w&(1u<<21),p=w&(1u<<24),u=w&(1u<<23),d=w&(1u<<8);
    unsigned rn=(w>>16)&15,vd=(w>>12)&15,hi=(w>>22)&1,words=w&255;
    unsigned first=d?(vd+16*hi)*8:(2*vd+hi)*4,total=words*4;
    if((w&0x0e000e00u)!=0x0c000a00u||rn==15||bool(w&(1u<<20))!=load||p!=db||u==db||
       (db&&!wb)||!words||(d&&((words&1)||words>32))||(!d&&words>32)||first+total>(d?256u:128u))throw Unsupported{};
    uint32_t orig=r[rn],at=db?orig-total:orig;
    if(at&3)throw MemoryFault{};checked(at,total);
    std::lock_guard lk(guest->memoryGuard);
    for(unsigned i=0;i<total;i+=4){
      if(load)fp.put(first+i,4,rawRead(at+i,4));
      else rawWrite(at+i,4,uint32_t(fp.get(first+i,4)));
    }
    if(wb)r[rn]=db?at:orig+total;
    break;}
   case ARM_INS_VPUSH:case ARM_INS_VPOP:{
    if(!a.op_count)throw Unsupported{};
    std::array<FpReg,32> regs{};unsigned total=0;
    if(a.op_count>regs.size())throw Unsupported{};
    for(unsigned i=0;i<a.op_count;++i){
      auto x=fpOperand(i);if((x.width!=4&&x.width!=8)||(i&&(x.width!=regs[i-1].width||x.offset!=regs[i-1].offset+x.width)))throw Unsupported{};
      regs[i]=x;total+=x.width;
    }
    bool pop=id==ARM_INS_VPOP;uint32_t at=pop?r[13]:r[13]-total;
    if(at&3)throw MemoryFault{};checked(at,total);
    std::lock_guard lk(guest->memoryGuard);unsigned off=0;
    for(unsigned i=0;i<a.op_count;++i)for(unsigned j=0;j<regs[i].width;j+=4,off+=4){
      if(pop)fp.put(regs[i].offset+j,4,rawRead(at+off,4));
      else rawWrite(at+off,4,uint32_t(fp.get(regs[i].offset+j,4)));
    }
    r[13]=pop?at+total:at;break;}
   case ARM_INS_VCVT:{
    if(a.op_count!=2||a.operands[0].neon_lane>=0||a.operands[1].neon_lane>=0)throw Unsupported{};
    auto d=fpOperand(0),x=fpOperand(1);
    auto toInt=[](double v,bool sign)->uint32_t{
      if(std::isnan(v))return 0;
      if(sign){if(v>=2147483648.0)return 0x7fffffffu;if(v<=-2147483648.0)return 0x80000000u;return uint32_t(int32_t(v));}
      if(v<=0)return 0;if(v>=4294967296.0)return UINT32_MAX;return uint32_t(v);
    };
    switch(a.vector_data){
      case ARM_VECTORDATA_F32S32:case ARM_VECTORDATA_F32U32:case ARM_VECTORDATA_F64S32:case ARM_VECTORDATA_F64U32:{
        bool dbl=a.vector_data==ARM_VECTORDATA_F64S32||a.vector_data==ARM_VECTORDATA_F64U32;
        bool sign=a.vector_data==ARM_VECTORDATA_F32S32||a.vector_data==ARM_VECTORDATA_F64S32;
        if(dbl?(x.width!=4||d.width!=8):(d.width!=x.width))throw Unsupported{};
        unsigned count=dbl?1:d.width/4;
        for(unsigned i=0;i<count;++i){uint32_t v=uint32_t(fp.get(x.offset+4*i,4));double value=sign?double(std::bit_cast<int32_t>(v)):double(v);fp.scalar({d.offset+4*i,dbl?8u:4u},value);}
        break;}
      case ARM_VECTORDATA_S32F32:case ARM_VECTORDATA_U32F32:case ARM_VECTORDATA_S32F64:case ARM_VECTORDATA_U32F64:{
        bool dbl=a.vector_data==ARM_VECTORDATA_S32F64||a.vector_data==ARM_VECTORDATA_U32F64;
        bool sign=a.vector_data==ARM_VECTORDATA_S32F32||a.vector_data==ARM_VECTORDATA_S32F64;
        if(dbl?(d.width!=4||x.width!=8):(d.width!=x.width))throw Unsupported{};
        for(unsigned i=0;i<d.width/4;++i)fp.put(d.offset+4*i,4,toInt(fp.scalar({x.offset+4*i,dbl?8u:4u}),sign));
        break;}
      case ARM_VECTORDATA_F32F64:if(d.width!=4||x.width!=8)throw Unsupported{};fp.scalar(d,fp.scalar(x));break;
      case ARM_VECTORDATA_F64F32:if(d.width!=8||x.width!=4)throw Unsupported{};fp.scalar(d,fp.scalar(x));break;
      default:throw Unsupported{};
    }break;}
   case ARM_INS_VCMP:case ARM_INS_VCMPE:{
    if(a.op_count!=2)throw Unsupported{};
    auto d=fpOperand(0);if(d.width!=4&&d.width!=8)throw Unsupported{};
    double lhs=fp.scalar(d),rhs=0;
    if(a.operands[1].type==ARM_OP_REG){auto x=fpOperand(1);if(x.width!=d.width)throw Unsupported{};rhs=fp.scalar(x);}
    else if(a.operands[1].type!=ARM_OP_FP||a.operands[1].fp!=0)throw Unsupported{};
    uint32_t flags=std::isnan(lhs)||std::isnan(rhs)?0x30000000u:lhs==rhs?0x60000000u:lhs<rhs?0x80000000u:0x20000000u;
    fp.fpscr=(fp.fpscr&0x0fffffffu)|flags;break;}
   case ARM_INS_VMRS:case ARM_INS_FMSTAT:{
    uint32_t w=raw32();if((w&0x0fff0fffu)!=0x0ef10a10u)throw Unsupported{};
    unsigned rt=(w>>12)&15;
    if(rt==15){n=fp.fpscr>>31;z=(fp.fpscr>>30)&1;c=(fp.fpscr>>29)&1;v=(fp.fpscr>>28)&1;}
    else r[rt]=fp.fpscr;break;}
   case ARM_INS_MRC:{
    if(ins.size!=4)throw Unsupported{};
    uint32_t raw=uint32_t(ins.bytes[0])|(uint32_t(ins.bytes[1])<<8)|(uint32_t(ins.bytes[2])<<16)|(uint32_t(ins.bytes[3])<<24);
    if(thumb)raw=(raw<<16)|(raw>>16);
    if((raw&0x0fff0fffu)!=0x0e1d0f70u||((raw>>12)&15)==15)throw Unsupported{};
    uint32_t off=0;if(!module.tlsRanges.empty()){
      auto it=std::find_if(module.tlsRanges.begin(),module.tlsRanges.end(),[&](const auto& x){return addr>=x.base&&uint64_t(addr)-x.base<x.size;});
      if(it==module.tlsRanges.end()||!it->hasTemplate)throw Unsupported{};off=it->offset;
    }
    if(!localTls)throw MemoryFault{};r[(raw>>12)&15]=localTls+off;break;}
   case ARM_INS_CLREX:clearExclusive();break;
   case ARM_INS_LDREX:case ARM_INS_STREX:{
    bool store=id==ARM_INS_STREX;unsigned mi=store?2:1;
    if(a.op_count!=mi+1||a.operands[mi].type!=ARM_OP_MEM||a.writeback)throw Unsupported{};
    const auto& o=a.operands[mi];auto rn=reg(o.mem.base),rd=dest(0),rt=store?dest(1):rd;
    if(rn==15||rd==15||rt==15||o.mem.index!=ARM_REG_INVALID||o.shift.type!=ARM_SFT_INVALID||o.mem.disp<0||(!thumb&&o.mem.disp)||(thumb&&(o.mem.disp>1020||(o.mem.disp&3)))||(store&&(rd==rn||rd==rt)))throw Unsupported{};
    uint32_t at=r[rn]+uint32_t(o.mem.disp);
    if(at&3)throw MemoryFault{};checked(at,4);
    std::lock_guard lk(guest->memoryGuard);
    if(!store){r[rt]=reservedValue=rawRead(at,4);reservedAddress=at;reservedEpoch=guest->storeEpoch[bucket(at)];reserved=true;}
    else{
      bool success=reserved&&reservedAddress==at&&reservedEpoch==guest->storeEpoch[bucket(at)]&&rawRead(at,4)==reservedValue;
      clearExclusive();if(success)rawWrite(at,4,r[rt]);r[rd]=success?0:1;
    }break;}
   // Architectural prefetch hints need no memory access or visible CPU state change.
   case ARM_INS_PLD:case ARM_INS_PLI:case ARM_INS_NOP:break;
   case ARM_INS_DMB:std::atomic_thread_fence(std::memory_order_seq_cst);break;
   case ARM_INS_BKPT:return finish(-9);
   case ARM_INS_TBB:case ARM_INS_TBH:{
    if(!thumb||ins.size!=4)throw Unsupported{};
    unsigned first=unsigned(ins.bytes[0])|(unsigned(ins.bytes[1])<<8),second=unsigned(ins.bytes[2])|(unsigned(ins.bytes[3])<<8);
    unsigned rn=first&15,rm=second&15,width=id==ARM_INS_TBH?2:1;
    if((first&0xfff0)!=0xe8d0||(second&0xfff0)!=(width==2?0xf010:0xf000)||rn==13||rm==13||rm==15)throw Unsupported{};
    uint64_t at=uint64_t(rr(rn))+uint64_t(rr(rm))*width;if(at>UINT32_MAX)throw MemoryFault{};
    uint64_t dest=uint64_t(addr)+4+2ull*read(uint32_t(at),width);if(dest>UINT32_MAX)throw MemoryFault{};
    target(uint32_t(dest)|1u);break;}

   case ARM_INS_B:case ARM_INS_BL:case ARM_INS_BLX:case ARM_INS_BX:{
    if(a.op_count!=1)throw Unsupported{};auto x=value(0);
    if(id==ARM_INS_BL||id==ARM_INS_BLX)r[14]=next;
    if(a.operands[0].type==ARM_OP_IMM)x=(x&~1u)|uint32_t(id==ARM_INS_BLX?!thumb:thumb);
    target(x);break;}
   case ARM_INS_CBZ:case ARM_INS_CBNZ:if((value(0)==0)==(id==ARM_INS_CBZ))target(value(1)|1u);break;
   case ARM_INS_LSL:case ARM_INS_LSR:case ARM_INS_ASR:case ARM_INS_ROR:case ARM_INS_RRX:{
    auto d=dest(0);if(d==15)throw Unsupported{};
    unsigned kind=id==ARM_INS_LSL?0:id==ARM_INS_LSR?1:id==ARM_INS_ASR?2:id==ARM_INS_ROR?3:4;
    uint32_t x=0,count=0;bool byReg=false;
    if(kind==4&&a.op_count==2){x=value(1);count=1;}
    else if(a.op_count==3){if(dest(1)==15)throw Unsupported{};x=value(1);count=value(2);byReg=a.operands[2].type==ARM_OP_REG;}
    else if(a.op_count==2&&a.operands[1].type==ARM_OP_REG&&a.operands[1].shift.type!=ARM_SFT_INVALID){
      const auto& o=a.operands[1];if(dest(1)==15)throw Unsupported{};x=r[dest(1)];
      byReg=o.shift.type==ARM_SFT_LSL_REG||o.shift.type==ARM_SFT_LSR_REG||o.shift.type==ARM_SFT_ASR_REG||o.shift.type==ARM_SFT_ROR_REG;
      count=byReg?rr(reg(o.shift.value)):o.shift.value;
    }else if(a.op_count==2&&kind!=4){x=r[d];count=value(1);byReg=a.operands[1].type==ARM_OP_REG;}
    else throw Unsupported{};
    if(byReg)count&=255u;
    else if(!count&&(kind==1||kind==2))count=32;
    bool carry=c;uint32_t out=x;
    if(kind==4){out=(uint32_t(c)<<31)|(x>>1);carry=x&1;}
    else if(count){
     switch(kind){
      case 0:carry=count<=32?bool((x>>(32-count))&1):false;out=count<32?x<<count:0;break;
      case 1:carry=count<=32?bool((x>>(count-1))&1):false;out=count<32?x>>count:0;break;
      case 2:carry=count>=32?bool(x>>31):bool((x>>(count-1))&1);out=uint32_t(int32_t(x)>>std::min(count,31u));break;
      case 3:out=std::rotr(x,int(count&31));carry=out>>31;break;
     }
    }
    r[d]=out;if(update){nz(out);c=carry;}break;}
   case ARM_INS_BFI:case ARM_INS_BFC:case ARM_INS_UBFX:case ARM_INS_SBFX:{
    bool clear=id==ARM_INS_BFC;unsigned i=clear?1:2;
    if(a.op_count!=i+2||a.operands[i].type!=ARM_OP_IMM||a.operands[i+1].type!=ARM_OP_IMM||update)throw Unsupported{};
    auto d=dest(0);if(d==15||(!clear&&dest(1)==15))throw Unsupported{};
    unsigned l=a.operands[i].imm,w=a.operands[i+1].imm;if(l>=32||!w||w>32-l)throw Unsupported{};
    uint32_t mask=w==32?UINT32_MAX:(1u<<w)-1,x=clear?0:value(1);
    if(clear||id==ARM_INS_BFI)r[d]=(r[d]&~(mask<<l))|((x&mask)<<l);
    else{x=(x>>l)&mask;if(id==ARM_INS_SBFX){uint32_t sign=1u<<(w-1);x=(x^sign)-sign;}r[d]=x;}
    break;}
   case ARM_INS_MLA:case ARM_INS_MLS:case ARM_INS_UMULL:case ARM_INS_SMULL:
   case ARM_INS_UMLAL:case ARM_INS_SMLAL:case ARM_INS_UDIV:case ARM_INS_SDIV:{
    bool div=id==ARM_INS_UDIV||id==ARM_INS_SDIV;
    if(a.op_count!=(div?3:4))throw Unsupported{};
    for(unsigned i=0;i<a.op_count;++i)if(dest(i)==15||a.operands[i].shift.type!=ARM_SFT_INVALID)throw Unsupported{};
    auto d=dest(0),x=value(1),y=value(2);
    if(div){if(update)throw Unsupported{};r[d]=!y?0:id==ARM_INS_UDIV?x/y:uint32_t(int64_t(int32_t(x))/int64_t(int32_t(y)));}
    else if(id==ARM_INS_MLA||id==ARM_INS_MLS){if(id==ARM_INS_MLS&&update)throw Unsupported{};uint32_t z0=value(3),out=id==ARM_INS_MLA?x*y+z0:z0-x*y;r[d]=out;if(update)nz(out);}
    else{auto hi=dest(1);if(hi==d)throw Unsupported{};auto a0=value(2),b0=value(3);
      uint64_t product=(id==ARM_INS_SMULL||id==ARM_INS_SMLAL)?uint64_t(int64_t(int32_t(a0))*int64_t(int32_t(b0))):uint64_t(a0)*b0;
      if(id==ARM_INS_UMLAL||id==ARM_INS_SMLAL)product+=uint64_t(r[d])|(uint64_t(r[hi])<<32);
      r[d]=uint32_t(product);r[hi]=uint32_t(product>>32);if(update){n=product>>63;z=product==0;}
    }break;}
   case ARM_INS_ADC:case ARM_INS_SBC:{
    if(a.op_count!=2&&a.op_count!=3)throw Unsupported{};
    auto d=dest(0);if(d==15)throw Unsupported{};
    uint32_t x=value(a.op_count==2?0:1),y=value(a.op_count-1);
    if(id==ARM_INS_SBC)y=~y;
    auto wide=uint64_t(x)+y+uint32_t(c);auto signedWide=int64_t(int32_t(x))+int64_t(int32_t(y))+uint32_t(c);
    bool sf=thumb?(ins.size==4?bool(ins.bytes[0]&0x10u):update):bool(ins.bytes[2]&0x10u);
    r[d]=uint32_t(wide);if(sf){nz(r[d]);c=wide>UINT32_MAX;v=signedWide>INT32_MAX||signedWide<INT32_MIN;}break;}
   case ARM_INS_UXTB:case ARM_INS_UXTH:case ARM_INS_SXTB:case ARM_INS_SXTH:
   case ARM_INS_UXTB16:case ARM_INS_SXTB16:case ARM_INS_UXTAB:case ARM_INS_UXTAH:case ARM_INS_SXTAB:case ARM_INS_SXTAH:
   case ARM_INS_UXTAB16:case ARM_INS_SXTAB16:{
    bool acc=id==ARM_INS_UXTAB||id==ARM_INS_UXTAH||id==ARM_INS_SXTAB||id==ARM_INS_SXTAH||id==ARM_INS_UXTAB16||id==ARM_INS_SXTAB16;
    bool dual=id==ARM_INS_UXTB16||id==ARM_INS_SXTB16||id==ARM_INS_UXTAB16||id==ARM_INS_SXTAB16;
    bool sign=id==ARM_INS_SXTB||id==ARM_INS_SXTH||id==ARM_INS_SXTB16||id==ARM_INS_SXTAB||id==ARM_INS_SXTAH||id==ARM_INS_SXTAB16;
    bool half=id==ARM_INS_UXTH||id==ARM_INS_SXTH||id==ARM_INS_UXTAH||id==ARM_INS_SXTAH;
    if(a.op_count!=(acc?3:2)||update)throw Unsupported{};
    auto d=dest(0),src=dest(a.op_count-1);
    if(d==15||src==15||(acc&&dest(1)==15))throw Unsupported{};
    const auto& o=a.operands[a.op_count-1];
    if(o.shift.type!=ARM_SFT_INVALID&&(o.shift.type!=ARM_SFT_ROR||o.shift.value%8||o.shift.value>24))throw Unsupported{};
    uint32_t x=value(a.op_count-1),baseValue=acc?r[dest(1)]:0;
    auto extend=[&](uint32_t v,unsigned bits){uint32_t mask=(1u<<bits)-1,msb=1u<<(bits-1);v&=mask;return sign?((v^msb)-msb):v;};
    if(dual){uint32_t lo=(extend(x,8)+(baseValue&65535u))&65535u,hi=(extend(x>>16,8)+(baseValue>>16))&65535u;r[d]=lo|(hi<<16);}
    else r[d]=baseValue+extend(x,half?16:8);
    break;}
   case ARM_INS_CLZ:case ARM_INS_REV:case ARM_INS_REV16:case ARM_INS_REVSH:case ARM_INS_RBIT:{
    if(a.op_count!=2||update||dest(0)==15||dest(1)==15||a.operands[1].shift.type!=ARM_SFT_INVALID)throw Unsupported{};
    uint32_t x=value(1),out=0;
    auto swap=[](uint32_t v){return (v<<24)|((v&0xff00u)<<8)|((v>>8)&0xff00u)|(v>>24);};
    if(id==ARM_INS_CLZ)out=std::countl_zero(x);
    else if(id==ARM_INS_REV)out=swap(x);
    else if(id==ARM_INS_REV16)out=((x&0x00ff00ffu)<<8)|((x>>8)&0x00ff00ffu);
    else if(id==ARM_INS_REVSH){uint32_t h=((x&255u)<<8)|((x>>8)&255u);out=(h^0x8000u)-0x8000u;}
    else{x=((x&0x55555555u)<<1)|((x>>1)&0x55555555u);x=((x&0x33333333u)<<2)|((x>>2)&0x33333333u);x=((x&0x0f0f0f0fu)<<4)|((x>>4)&0x0f0f0f0fu);out=swap(x);}
    r[dest(0)]=out;break;}
   case ARM_INS_MOVW:case ARM_INS_MOVT:case ARM_INS_MOV:case ARM_INS_MVN:{
    auto d=dest(0),x=value(1);if(id==ARM_INS_MOVT)x=(r[d]&65535u)|(x<<16);if(id==ARM_INS_MVN)x=~x;
    if(update&&a.operands[1].shift.type!=ARM_SFT_INVALID)throw Unsupported{};
    if(update){if(d==15)throw Unsupported{};nz(x);}if(d==15)x=(x&~1u)|uint32_t(thumb);set(d,x);break;}
   case ARM_INS_ADD:case ARM_INS_SUB:case ARM_INS_RSB:case ARM_INS_AND:case ARM_INS_ORR:case ARM_INS_EOR:case ARM_INS_BIC:case ARM_INS_MUL:{
    if(a.op_count!=2&&a.op_count!=3)throw Unsupported{};auto d=dest(0),x=value(a.op_count==2?0:1),y=value(a.op_count-1);uint32_t out=0;
    if(d==15||update&&(id==ARM_INS_AND||id==ARM_INS_ORR||id==ARM_INS_EOR||id==ARM_INS_BIC)&&a.operands[a.op_count-1].shift.type!=ARM_SFT_INVALID)throw Unsupported{};
    switch(id){case ARM_INS_ADD:out=add(x,y,update);break;case ARM_INS_SUB:out=sub(x,y,update);break;case ARM_INS_RSB:out=sub(y,x,update);break;case ARM_INS_AND:out=x&y;break;case ARM_INS_ORR:out=x|y;break;case ARM_INS_EOR:out=x^y;break;case ARM_INS_BIC:out=x&~y;break;case ARM_INS_MUL:out=x*y;break;default:break;}
    if(update)nz(out);set(d,out);break;}
   case ARM_INS_CMP:case ARM_INS_CMN:case ARM_INS_TST:case ARM_INS_TEQ:{
    auto x=value(0),y=value(1);if(id==ARM_INS_CMP)sub(x,y,true);else if(id==ARM_INS_CMN)add(x,y,true);else{if(a.operands[1].shift.type!=ARM_SFT_INVALID)throw Unsupported{};nz(id==ARM_INS_TST?x&y:x^y);}break;}
   case ARM_INS_LDM:case ARM_INS_STM:case ARM_INS_LDMIB:case ARM_INS_STMIB:
   case ARM_INS_LDMDA:case ARM_INS_STMDA:case ARM_INS_LDMDB:case ARM_INS_STMDB:{
    if(a.op_count<2)throw Unsupported{};
    auto b=dest(0);if(b==15)throw Unsupported{};
    bool load=id==ARM_INS_LDM||id==ARM_INS_LDMIB||id==ARM_INS_LDMDA||id==ARM_INS_LDMDB;
    bool dec=id==ARM_INS_LDMDA||id==ARM_INS_LDMDB||id==ARM_INS_STMDA||id==ARM_INS_STMDB;
    bool before=id==ARM_INS_LDMIB||id==ARM_INS_LDMDB||id==ARM_INS_STMIB||id==ARM_INS_STMDB;
    unsigned count=a.op_count-1;uint32_t original=r[b],at=original+uint32_t(dec?-4*int(count)+(before?0:4):(before?4:0));
    unsigned previous=0;
    for(unsigned i=1;i<a.op_count;++i){auto d=dest(i);if((i>1&&d<=previous)||(a.writeback&&d==b)||(!load&&d==15)||(d==15&&i+1!=a.op_count))throw Unsupported{};previous=d;}
    if(at&3u)throw MemoryFault{};checked(at,count*4);
    std::lock_guard lk(guest->memoryGuard);
    if(load){
      std::array<uint32_t,16> values{};
      for(unsigned i=1;i<a.op_count;++i)values[i-1]=rawRead(at+4*(i-1),4);
      for(unsigned i=1;i<a.op_count;++i)if(dest(i)==15)set(15,values[i-1]);
      for(unsigned i=1;i<a.op_count;++i)if(dest(i)!=15)r[dest(i)]=values[i-1];
    }else for(unsigned i=1;i<a.op_count;++i)rawWrite(at+4*(i-1),4,r[dest(i)]);
    if(a.writeback)r[b]=original+uint32_t(dec?-4*int(count):4*int(count));break;}
   case ARM_INS_PUSH:case ARM_INS_POP:{
    bool pop=id==ARM_INS_POP;uint32_t ptr=pop?r[13]:r[13]-4*a.op_count;
    if(!a.op_count)throw Unsupported{};
    for(unsigned i=0;i<a.op_count;++i){auto d=dest(i);if(d==13||(!pop&&d==15))throw Unsupported{};}
    checked(ptr,4*a.op_count);
    for(unsigned i=0;i<a.op_count;++i){auto d=dest(i);if(pop)set(d,read(ptr+4*i,4));else write(ptr+4*i,4,r[d]);}
    r[13]=pop?ptr+4*a.op_count:ptr;break;}
   case ARM_INS_LDRD:case ARM_INS_STRD:{
    bool load=id==ARM_INS_LDRD;if(ins.size!=4)throw Unsupported{};
    uint32_t raw=uint32_t(ins.bytes[0])|(uint32_t(ins.bytes[1])<<8)|(uint32_t(ins.bytes[2])<<16)|(uint32_t(ins.bytes[3])<<24);
    if(thumb)raw=(raw<<16)|(raw>>16);
    PairTransfer p;if(!decode_pair_transfer(raw,thumb,load,p))throw Unsupported{};
    uint32_t orig=p.rn==15?(thumb?((addr+4)&~3u):addr+8):r[p.rn];
    uint32_t offset=p.regOffset?r[p.rm]:p.offset;uint32_t updated=p.up?orig+offset:orig-offset,at=p.pre?updated:orig;
    // Validate both words before changing any register or guest memory.
    if(at&3u)throw MemoryFault{};checked(at,8);
    std::lock_guard lk(guest->memoryGuard);
    if(load){auto lo=rawRead(at,4),hi=rawRead(at+4,4);r[p.rt]=lo;r[p.rt2]=hi;}
    else{rawWrite(at,4,r[p.rt]);rawWrite(at+4,4,r[p.rt2]);}
    if(p.wb)r[p.rn]=updated;break;}
   case ARM_INS_LDR:case ARM_INS_LDRB:case ARM_INS_LDRH:case ARM_INS_LDRSB:case ARM_INS_LDRSH:case ARM_INS_STR:case ARM_INS_STRB:case ARM_INS_STRH:{
    if(thumb&&ins.size==4&&a.writeback){
      uint32_t raw=(uint32_t(ins.bytes[1])<<24)|(uint32_t(ins.bytes[0])<<16)|(uint32_t(ins.bytes[3])<<8)|ins.bytes[2];
      ThumbIndexed x;if(!decode_thumb_indexed(raw,x))throw Unsupported{};
      uint32_t old=r[x.rn],updated=x.up?old+x.offset:old-x.offset,at=x.pre?updated:old;
      if(x.load){auto v=read(at,x.width);if(x.sign){uint32_t sign=1u<<(x.width*8-1);v=(v^sign)-sign;}r[x.rt]=v;}
      else write(at,x.width,r[x.rt]);
      r[x.rn]=updated;break;
    }
    if(a.op_count<2||a.op_count>3||a.operands[1].type!=ARM_OP_MEM)throw Unsupported{};
    auto d=dest(0);const auto& o=a.operands[1];auto b=reg(o.mem.base);uint32_t orig=rr(b);
    if(b==15&&thumb)orig&=~3u;
    uint32_t offset=uint32_t(o.mem.disp);
    if(o.mem.index!=ARM_REG_INVALID){auto ix=shift(rr(reg(o.mem.index)),o);offset+=o.subtracted?0u-ix:ix;}
    uint32_t at=orig+offset,wb=at;
    if(a.op_count==3){if(!a.writeback||offset)throw Unsupported{};auto post=value(2);wb=orig+(a.operands[2].subtracted?0u-post:post);at=orig;}
    if(a.writeback&&(b==15||b==d))throw Unsupported{};
    bool store=id==ARM_INS_STR||id==ARM_INS_STRB||id==ARM_INS_STRH;
    unsigned width=(id==ARM_INS_LDR||id==ARM_INS_STR)?4:(id==ARM_INS_LDRH||id==ARM_INS_LDRSH||id==ARM_INS_STRH)?2:1;
    if(d==15&&(store||width!=4))throw Unsupported{};
    if(store)write(at,width,r[d]);else{auto x=read(at,width);if(id==ARM_INS_LDRSB)x=uint32_t(int32_t(int8_t(x)));if(id==ARM_INS_LDRSH)x=uint32_t(int32_t(int16_t(x)));set(d,x);}
    if(a.writeback)r[b]=wb;break;}
   default:return finish(unsupported());
  }
  pc=next;
 }
 return finish(pc==0xffffffffu?0:-1);
 }catch(const MemoryFault&){return finish(-2);}catch(...){return finish(unsupported());}
}
}
