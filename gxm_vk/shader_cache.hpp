#pragma once
#include "gxp.hpp"
#include <filesystem>
#include <span>
namespace pitaya::gxm {
// App-private cache; never use guest-writable or imported directories.
// Bump the schema whenever translation semantics or shader ABI change.
struct ShaderWarmup {unsigned candidates=0,translated=0,hits=0,rejected=0;bool limited=false;};
// Scan only explicitly supplied plaintext input. Cache stays app-private.
// No proprietary shader blobs are emitted to logs or CI.
ShaderWarmup warm_shader_cache(std::span<const uint8_t>,const std::filesystem::path&);
ShaderWarmup warm_shader_cache_file(const std::filesystem::path&,const std::filesystem::path&);
std::vector<uint32_t> cached_spirv(const Program&,const std::filesystem::path&,bool& hit);
}
