#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <unordered_map>
#include <vector>
namespace pitaya::hle {
constexpr int32_t unsupported=-1;
class Imports {
  std::unordered_map<uint32_t,std::function<int32_t(std::span<const uint32_t>)>> handlers;
public:
  void bind(uint32_t nid,std::function<int32_t(std::span<const uint32_t>)> fn);
  int32_t invoke(uint32_t nid,std::span<const uint32_t> args) const;
};
class Memory {
  std::vector<uint8_t> bytes; size_t next=0x1000; std::mutex lock;
public:
  explicit Memory(size_t size):bytes(size){}
  uint32_t allocate(size_t size,size_t alignment);
  std::span<uint8_t> view(uint32_t address,size_t size);
};
class Semaphore {
  std::mutex m; std::condition_variable cv; unsigned count, maximum;
public:
  Semaphore(unsigned initial,unsigned max);
  bool wait(unsigned n,std::chrono::milliseconds timeout);
  bool signal(unsigned n);
};
class Event {
  std::mutex m; std::condition_variable cv; uint32_t bits=0;
public:
  void set(uint32_t mask);
  bool wait_all(uint32_t mask,std::chrono::milliseconds timeout);
};
struct Controller { std::atomic<uint32_t> buttons{0}; std::atomic<uint8_t> lx{128},ly{128},rx{128},ry{128}; };
class Filesystem {
  std::filesystem::path app,data;
public:
  Filesystem(std::filesystem::path a,std::filesystem::path d);
  std::filesystem::path resolve(const std::string& guest) const;
  std::vector<uint8_t> read(const std::string& guest,size_t max) const;
};
struct Display { static constexpr unsigned width=960,height=544; std::atomic<uint64_t> frames{0}; };
}
