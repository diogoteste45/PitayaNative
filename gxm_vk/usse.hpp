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
enum class UsseContext {sample_stream,secondary_program,fragment_interface,vertex_interface,incomplete_program};
inline const char* context_name(UsseContext type){
 switch(type){case UsseContext::sample_stream:return "sample_stream";case UsseContext::secondary_program:return "secondary_program";case UsseContext::fragment_interface:return "fragment_interface";case UsseContext::vertex_interface:return "vertex_interface";case UsseContext::incomplete_program:return "incomplete_program";}
 return "unknown";
}
struct UsseContextUnsupported:std::runtime_error{
 UsseContext category;
 explicit UsseContextUnsupported(UsseContext value):std::runtime_error(context_name(value)),category(value){}
};
// Deliberately bounded shader subset: unpredicated identity VMOV to position
// or literal-backed fragment RGBA; all other opcodes/modes are explicit errors.
bool matrix_vertex(const Program& program);
bool color_matrix_vertex(const Program& program);
bool color_fragment(const Program& program);
bool position3_vertex(const Program& program);
bool offset_vertex(const Program& program);
bool texture_vertex(const Program& program);
bool texture_fragment(const Program& program);
bool dual_texture_fragment(const Program& program);
std::vector<uint32_t> translate_spirv(const Program& program);
}
