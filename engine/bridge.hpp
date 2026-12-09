#pragma once
#include "kernel.hpp"
#include <cstddef>
#include <memory>
#include <mutex>
#include <unordered_map>
namespace pitaya::engine {
struct Bridge {
  std::mutex logLock;
  // Gate metadata changes against running guest code. A transition may
  // call guest lifecycle code on its owning host thread only.
  std::mutex executionGate;
  unsigned activeExecutions=0;
  bool moduleTransitionFault=false;
  void fault_module_transition();
  std::thread::id transitionOwner;
  static thread_local Bridge* executingBridge;
  bool begin_module_transition(bool fromGuest=false);
  void end_module_transition();

  std::function<void(const std::string&)> logger;
  std::function<void(uint32_t,uint32_t,uint32_t)> audit;
  std::function<void(const std::string&)> fault;
  int execute(uint32_t* regs,uint32_t* flags,uint32_t budget,uint32_t start=0);
  std::optional<uint32_t> invoke_guest_callback(uint32_t address,std::array<uint32_t,4> args);
  static thread_local uint32_t threadLastNid,threadLastLibrary;
  // Module start is invoked as a synchronous guest call. A real successful
  // exit of its module-start thread completes it, not the guest process.
  static bool initializer_completed(int status,uint32_t result){return !result&&(status==0||(status==2&&threadLastLibrary==0x5e8d0e22u&&threadLastNid==0x0c8a38e1u));}
  hle::Kernel kernel;
  std::chrono::steady_clock::time_point started=std::chrono::steady_clock::now();
  std::atomic<uint32_t> lastNid=0,lastLibrary=0;
  bool strictImports=false;
  std::atomic<bool> exited=false;std::atomic<int32_t> exitCode=0;
  static const char* direct_import_status(uint32_t nid);
  static int call(void* ctx,uint32_t library,uint32_t nid,uint32_t* regs,uint8_t* mem,uint32_t base,size_t size);
  using Entry=int(*)(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&call),void*);
  struct Thread {
    std::mutex lock;std::condition_variable cv;std::thread host;
    uint32_t address=0,stack=0,stackSize=0,tls=0,moduleTls=0,priority=0;
    bool started=false,done=false,signalPending=false;
    int32_t result=0;
  };
  std::mutex mainSignalLock;
  std::condition_variable mainSignalCv;
  bool mainSignalPending=false;
  std::mutex threadLock;
  std::unordered_map<uint32_t,std::shared_ptr<Thread>> threads;
  uint32_t nextThread=2,mainTls=0,mainModuleTls=0;
  // One isolated guest process namespace per Bridge, independent of Android PID.
  static constexpr uint32_t guestProcessId=0x10000u;
  uint32_t processParamAddress=0;
  using TlsInit=bool(*)(uint8_t*,size_t);
  using TlsSet=void(*)(uint32_t);
  size_t moduleTlsSize=0;TlsInit moduleTlsInit=nullptr;TlsSet moduleTlsSet=nullptr;
  bool configure_tls(size_t size,TlsInit init,TlsSet set);
  uint32_t allocate_module_tls();
  void* localGuest=nullptr;
  std::function<int(uint32_t,std::span<const uint32_t>,uint32_t,uint32_t&)> moduleCall;
  std::vector<uint8_t> localTlsInitial;
  bool configure_local_tls(size_t size,std::vector<uint8_t> initial,TlsSet set);
  bool closing=false;
  Entry run=nullptr;uint8_t* guestMemory=nullptr;uint32_t guestBase=0;size_t guestSize=0;
  static thread_local uint32_t currentThread;
  explicit Bridge(std::function<void(const std::string&)> sink):logger(std::move(sink)),kernel(0,[this](const std::string& s){record(s);}){}
  ~Bridge();
  void finish_threads();
  void record(const std::string& s){std::lock_guard g(logLock);if(logger)logger(s);}
  void attach(uint8_t* mem,uint32_t base,size_t size,size_t heapStart){guestMemory=mem;guestBase=base;guestSize=size;kernel.memory.attach({mem,size},base,heapStart,65536);}
  int32_t thread_call(uint32_t nid,std::span<const uint32_t> args);
};
}
