#pragma once
#include "gxp.hpp"
#include <optional>
namespace pitaya::gxm {
enum class SampleBank { Temp, Primary, Secondary, Output };
struct SampleOperand {SampleBank bank;unsigned word;};
struct DependentSample {
 unsigned unit,destination,components,lodMode;
 bool primaryDestination,halfResult;
 SampleOperand coordinate,gradient;
};
// Strict normalized 2D F32 coordinate subset, implicit LOD or gradients.
// Resource selection is resolved from validated GXP dependent sampler state.
std::optional<DependentSample> decode_dependent_sample(const Program&,uint64_t);
}
