#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>
namespace pitaya::gxm {
// Original scalar SSA: each node is immutable; writes are committed only
// after all source lanes of an instruction have been read.
enum class SecondaryOp { Input, Constant, Negate, Abs, Add, Multiply, Reciprocal, Rsqrt };
struct SecondaryNode {SecondaryOp op; uint32_t a=0,b=0; float constant=0;};
struct SecondaryIR {
 static constexpr unsigned registers=256;
 static constexpr uint32_t invalid=UINT32_MAX;
 std::vector<SecondaryNode> nodes;
 std::array<uint32_t,registers> outputs{};
};
// Strict straight-line F32 subset; rejects unsupported addressing, types,
// predication, derivatives, branch or control forms rather than guessing.
SecondaryIR decode_secondary(std::span<const uint64_t> words);
// CPU reference with caller-supplied initial SA state. No implicit zeros.
std::array<float,SecondaryIR::registers> evaluate_secondary(const SecondaryIR& ir,
 const std::array<float,SecondaryIR::registers>& input);
// Standalone compute backend for differential validation of the same IR.
// Binding 0 is a read/write 256-float SA buffer. Dispatch exactly 1x1x1.
std::vector<uint32_t> secondary_compute_spirv(const SecondaryIR& ir);
}
