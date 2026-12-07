#pragma once
#include "gxp.hpp"
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <string>
namespace pitaya::gxm {
struct UsseUnsupported : std::runtime_error {
 size_t index;unsigned opcode;
 UsseUnsupported(size_t i,unsigned op,const char* reason):std::runtime_error("USSE instruction "+std::to_string(i)+" opcode class "+std::to_string(op)+": "+reason),index(i),opcode(op){}
};
// Deliberately bounded shader subset: unpredicated identity VMOV to position
// or literal-backed fragment RGBA; all other opcodes/modes are explicit errors.
bool matrix_vertex(const Program& program);
bool texture_vertex(const Program& program);
bool texture_fragment(const Program& program);
std::vector<uint32_t> translate_spirv(const Program& program);
}
