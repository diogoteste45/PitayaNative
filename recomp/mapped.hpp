#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include <string>
namespace pitaya {
struct Region {uint32_t base,flags;std::vector<uint8_t> data;uint32_t segmentIndex=UINT32_MAX,fileSize=UINT32_MAX;};
struct MappedElf {
  uint32_t entry{};
  std::vector<Region> regions;
  std::span<uint8_t> at(uint32_t address,size_t length);
  uint32_t read32(uint32_t address);
  void write32(uint32_t address,uint32_t value);
};
MappedElf map_plain_elf(std::span<const uint8_t> bytes,uint32_t bias=0);
}
