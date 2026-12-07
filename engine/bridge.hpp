#pragma once
#include "kernel.hpp"
#include <cstddef>
namespace pitaya::engine {
struct Bridge {
  hle::Kernel kernel;
  explicit Bridge(std::function<void(const std::string&)> logger):kernel(0,std::move(logger)){}
  void attach(uint8_t* mem,uint32_t base,size_t size,size_t heapStart){kernel.memory.attach({mem,size},base,heapStart);}
  static int call(void* ctx,uint32_t library,uint32_t nid,uint32_t* regs,uint8_t* mem,uint32_t base,size_t size);
};
}
