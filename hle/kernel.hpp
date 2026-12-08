#pragma once
#include "runtime.hpp"
#include "gxm_runtime.hpp"
#include "audio.hpp"
#include <memory>
#include <stdexcept>
#include <fstream>
namespace pitaya::hle {
// Prototype subset of user-mode NIDs, not a complete Vita kernel ABI.
class Kernel {
  struct Mutex {std::mutex guard;std::condition_variable cv;std::thread::id owner;bool locked=false,deleted=false;};
  struct LwMutex {
    uint32_t uid, attr, count, owner, waiting=0;
    bool deleted=false;
    std::condition_variable cv;
  };
  struct LwWaiter { bool signaled=false; std::condition_variable cv; };
  struct LwCond {
    uint32_t uid, mutex;
    bool deleted=false;
    std::vector<std::shared_ptr<LwWaiter>> waiters;
  };
  std::mutex lwGuard;
  uint32_t lwNext=1;
  std::unordered_map<uint32_t,std::shared_ptr<LwMutex>> lwMutexes;
  std::unordered_map<uint32_t,std::shared_ptr<LwCond>> lwConds;
  static thread_local uint32_t lwThread;
  void sync_lw(uint32_t address,const LwMutex& m);
  void install_lw_sync();
  struct MemBlock {uint32_t address,size,type;};
  std::unordered_map<uint32_t,std::shared_ptr<MemBlock>> blocks;
  std::unordered_map<uint32_t,size_t> heap;
  std::map<std::thread::id,uint32_t> errnoSlots;
  uint32_t errno_slot();
  std::mutex guard;uint32_t next=1;
  std::unordered_map<uint32_t,std::shared_ptr<Semaphore>> semas;
  std::unordered_map<uint32_t,std::shared_ptr<Event>> events;
  std::unordered_map<uint32_t,std::shared_ptr<Mutex>> mutexes;
  struct File {std::mutex lock;int fd;explicit File(int f):fd(f){}~File();};
  struct Directory {std::mutex lock;size_t pos=0;std::vector<std::filesystem::directory_entry> entries;bool external=false;std::vector<AppEntry> remote;};
  std::unique_ptr<Filesystem> filesystem;
  std::unordered_map<uint32_t,std::shared_ptr<File>> files;
  std::unordered_map<uint32_t,std::shared_ptr<Directory>> directories;
  void fill_stat(std::span<uint8_t> out,const std::filesystem::path& path);
  std::string guest_string(uint32_t address);
  template<class T> uint32_t insert(std::unordered_map<uint32_t,std::shared_ptr<T>>& map,std::shared_ptr<T> value){
    std::lock_guard lk(guard);if(next>=0x7fffffffu||map.size()>=4096)throw std::runtime_error("handle limit");auto id=next++;map.emplace(id,std::move(value));return id;
  }
  template<class T> std::shared_ptr<T> get(std::unordered_map<uint32_t,std::shared_ptr<T>>& map,uint32_t id){
    std::lock_guard lk(guard);auto it=map.find(id);if(it==map.end())throw std::runtime_error("invalid handle");return it->second;
  }
  template<class T> int32_t remove(std::unordered_map<uint32_t,std::shared_ptr<T>>& map,uint32_t id){
    std::lock_guard lk(guard);return map.erase(id)?0:unsupported;
  }
public:
  static void set_guest_thread(uint32_t id){lwThread=id;}
  Imports imports;
  Memory memory;
  Gxm gxm;
  Audio audio;
  Controller controller;
  struct TouchPoint {uint8_t id,force;uint16_t x,y;};
  struct TouchPanel {std::mutex guard;bool sampling=false;std::vector<TouchPoint> points;};
  std::array<TouchPanel,2> touch;
  void clear_thread_errno();
  void set_touch(unsigned port,std::span<const TouchPoint> points);
  Display display;
  struct Frame {uint32_t width=0,height=0;std::vector<uint8_t> rgba;};
  Frame frame;
  int64_t seek(uint32_t fd,int64_t offset,uint32_t whence);
  void mount(std::filesystem::path app,std::filesystem::path data,std::string titleId={},AppBackend source={}){filesystem=std::make_unique<Filesystem>(std::move(app),std::move(data),std::move(titleId),std::move(source));}
  explicit Kernel(size_t bytes,std::function<void(const std::string&)> logger={});
};
}
