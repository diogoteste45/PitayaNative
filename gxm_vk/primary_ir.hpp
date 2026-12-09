#pragma once
#include "gxp.hpp"
#include <optional>
namespace pitaya::gxm {
// Returns no match for unsupported metadata, control flow or uninitialized
// register reads. Never substitutes a color or omits an unknown operation.
struct PrimaryFailure {size_t instruction=0;unsigned sourceLine=0;int registerBank=-1;unsigned registerWord=0;};
std::optional<std::vector<uint32_t>> lower_primary_fragment(const Program&,PrimaryFailure* failure=nullptr);
std::optional<std::vector<uint32_t>> lower_single_fragment(const Program&);
}
