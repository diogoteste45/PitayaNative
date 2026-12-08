#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <map>
#include <span>
#include <thread>
#include <unordered_map>
#include <vector>
namespace pitaya::hle {
constexpr int32_t unsupported=-1;
class Imports {
  std::unordered_map<uint32_t,std::function<int32_t(std::span<const uint32_t>)>> handlers;
  std::unordered_map<uint32_t,std::string> names;
  std::function<void(const std::string&)> sink;
public:
  void set_logger(std::function<void(const std::string&)> logger){sink=std::move(logger);}
  void name(uint32_t nid,std::string label){names[nid]=std::move(label);}
  void bind(uint32_t nid,std::function<int32_t(std::span<const uint32_t>)> fn);
  int32_t invoke(uint32_t nid,std::span<const uint32_t> args) const;
  bool bound(uint32_t nid)const{return handlers.contains(nid);}
  std::string label(uint32_t nid)const{auto it=names.find(nid);return it==names.end()?std::string{}:it->second;}
};
class Memory {
  std::vector<uint8_t> bytes; std::span<uint8_t> external; uint32_t base=0; size_t next=0x1000,limit=0; std::mutex lock;
  std::map<size_t,size_t> live,freeRanges;
public:
  explicit Memory(size_t size):bytes(size){}
  void attach(std::span<uint8_t> data,uint32_t guestBase,size_t heapStart,size_t reserve=0);
  uint32_t allocate(size_t size,size_t alignment);
  void release(uint32_t address);
  std::span<uint8_t> view(uint32_t address,size_t size);
  bool allocation_contains(uint32_t address,size_t size);
};
class Semaphore {
  std::mutex m; std::condition_variable cv; unsigned count, maximum;
public:
  Semaphore(unsigned initial,unsigned max);
  bool wait(unsigned n,std::chrono::milliseconds timeout);
  bool signal(unsigned n);
};
class Event {
  std::mutex m; std::condition_variable cv; uint32_t bits=0; bool deleted=false,multiple=false; unsigned waiting=0;
public:
  explicit Event(bool multi=false):multiple(multi){}
  int32_t wait(uint32_t mask,uint32_t mode,uint32_t& matched,std::chrono::microseconds timeout,bool poll=false);
  void destroy();
  void set(uint32_t mask);
  void clear(uint32_t keep);
  uint32_t snapshot();
  bool wait_all(uint32_t mask,std::chrono::milliseconds timeout);
};
struct Controller { std::atomic<uint32_t> mode{1};std::atomic<uint32_t> buttons{0}; std::atomic<uint8_t> lx{128},ly{128},rx{128},ry{128}; };
struct AppEntry {std::string name;bool directory{};uint64_t size{};int64_t modified{};};
struct AppBackend {
 std::function<int(const std::string&)> open;
 std::function<int(const std::string&,AppEntry&)> stat;
 std::function<int(const std::string&,std::vector<AppEntry>&)> list;
};
class Filesystem {
  std::filesystem::path app,data,savedata;
  std::string title;
  AppBackend backend;
public:
  Filesystem(std::filesystem::path a,std::filesystem::path d,std::string titleId={},AppBackend source={});
  bool external_app()const{return bool(backend.open);}
  std::string app_relative(const std::string& guest)const;
  bool is_app(const std::string& guest)const;
  int open_app(const std::string& guest)const;
  int stat_app(const std::string& guest,AppEntry& out)const;
  int list_app(const std::string& guest,std::vector<AppEntry>& out)const;
  bool writable(const std::string& guest) const;
  std::filesystem::path resolve(const std::string& guest) const;
  std::filesystem::path mutation_path(const std::string& guest) const;
  std::vector<uint8_t> read(const std::string& guest,size_t max) const;
};
struct Display { static constexpr unsigned width=960,height=544; std::atomic<uint64_t> frames{0}; };
}
