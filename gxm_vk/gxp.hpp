#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>
namespace pitaya::gxm {
struct Parameter {std::string name;uint8_t category,type,components,container;uint32_t arraySize,resource;};
struct Program {uint8_t major,minor;uint16_t sdk;uint32_t flags;std::vector<uint64_t> primary,secondary;std::vector<Parameter> parameters;};
Program parse_gxp(std::span<const uint8_t> bytes);
}
