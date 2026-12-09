#pragma once
#include "gxp.hpp"
#include <optional>
namespace pitaya::gxm {
// Returns no match for unsupported metadata, control flow or uninitialized
// register reads. Never substitutes a color or omits an unknown operation.
std::optional<std::vector<uint32_t>> lower_primary_fragment(const Program&);
}
