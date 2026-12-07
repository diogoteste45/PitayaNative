#pragma once
#include "gxp.hpp"
#include <filesystem>
namespace pitaya::gxm {
// App-private cache; never use guest-writable or imported directories.
// Bump the schema whenever translation semantics or shader ABI change.
std::vector<uint32_t> cached_spirv(const Program&,const std::filesystem::path&,bool& hit);
}
