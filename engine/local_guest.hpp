#pragma once
#include "vita.hpp"
#include "bridge.hpp"
namespace pitaya::engine {
// Reserve a stable address space; anonymous pages are committed on access.
class GuestAddressSpace {
 uint8_t* ptr=nullptr;size_t bytes=0;
public:
 GuestAddressSpace()=default;
 ~GuestAddressSpace();
 GuestAddressSpace(const GuestAddressSpace&)=delete;
 GuestAddressSpace& operator=(const GuestAddressSpace&)=delete;
 void resize(size_t n);
 uint8_t* data() const{return ptr;}
 uint8_t* begin() const{return ptr;}
 size_t size() const{return bytes;}
 uint8_t& at(size_t i) const{if(i>=bytes)throw std::out_of_range("guest address space");return ptr[i];}
};
struct LocalGuest {
 static constexpr size_t heapCapacity=256u*1024*1024;
 VitaModule module;
 GuestAddressSpace memory;
 uint32_t base=0;
 size_t heap=0;
 // Shared by interpreter workers; a hashed word epoch permits conservative
 // invalidation on colliding stores without allocating per guest byte.
 std::mutex memoryGuard;
 std::array<uint64_t,256> storeEpoch{};
 struct CoverageRange {uint32_t base,size;size_t bitOffset;};
 std::vector<CoverageRange> mainRanges;std::vector<uint64_t> mainCoverage;
 uint64_t mainExecutableBytes=0;
 void note_instruction(uint32_t address,unsigned width);
 uint64_t covered_main_bytes();
 explicit LocalGuest(VitaModule input);
 void attach(Bridge& bridge);
 // Quiescent activation of ordinary TLS-free modules. The guest ABI
 // permits only a single suspended main-thread interpreter invocation.
 struct ActiveModule {
   uint32_t uid{},arena{},size{},stop{};
   size_t firstRegion{},firstSymbol{};
   std::vector<PendingFunctionBinding> pending;
   bool started{},faulted{};
   uint32_t moduleNid{},entry{};std::string logicalPath;
 };
 std::vector<ActiveModule> activeModules;
 uint32_t nextModuleUid=0x50000000;
 uint64_t moduleGeneration=0;
 std::mutex moduleRecordsGuard;
 std::optional<uint32_t> activate_module(Bridge&,VitaModule candidate,uint32_t arena,uint32_t size,bool fromGuest=false,std::array<uint32_t,4> startArgs={},bool startNow=true);
 bool deactivate_module(Bridge&,uint32_t uid,bool fromGuest=false,std::array<uint32_t,4> stopArgs={});
 int stop_unload_ordinary_module(Bridge&,std::span<const uint32_t> args,uint32_t caller,uint32_t& result);
 int load_start_ordinary_module(Bridge&,std::span<const uint32_t> args,uint32_t& result,bool startNow=true);
 int ordinary_module_lifecycle(Bridge&,uint32_t nid,std::span<const uint32_t> args,uint32_t caller,uint32_t& result);
 bool start_active_module(Bridge&,ActiveModule&,std::array<uint32_t,4> args);
 bool stop_active_module(Bridge&,ActiveModule&,std::array<uint32_t,4> args);
 void remove_last_module(Bridge&);
 void set_module_state(uint32_t uid,uint32_t state);
 int query_module(Bridge&,uint32_t nid,std::span<const uint32_t> args,uint32_t& result);
 void mark_module_started(size_t index);

 static int run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
};
VitaModule load_local_modules(const std::filesystem::path& input,const std::filesystem::path& directory);
}
