#pragma once
#include "vita.hpp"
#include "bridge.hpp"
namespace pitaya::engine {
struct LocalGuest {
 VitaModule module;
 std::vector<uint8_t> memory;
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
 static int run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
};
VitaModule load_local_modules(const std::filesystem::path& input,const std::filesystem::path& directory);
}
