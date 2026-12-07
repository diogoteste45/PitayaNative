#pragma once
#include "vita.hpp"
#include "bridge.hpp"
namespace pitaya::engine {
struct LocalGuest {
 VitaModule module;
 std::vector<uint8_t> memory;
 uint32_t base=0;
 size_t heap=0;
 explicit LocalGuest(VitaModule input);
 void attach(Bridge& bridge);
 static int run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
};
VitaModule load_local_modules(const std::filesystem::path& input,const std::filesystem::path& directory);
}
