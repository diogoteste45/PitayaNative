#pragma once
#include "gxp.hpp"
#include <cstdint>
#include <vector>
namespace pitaya::gxm {
// Deliberately bounded shader subset: unpredicated identity VMOV to position
// or literal-backed fragment RGBA; all other opcodes/modes are explicit errors.
bool matrix_vertex(const Program& program);
bool texture_vertex(const Program& program);
bool texture_fragment(const Program& program);
std::vector<uint32_t> translate_spirv(const Program& program);
}
