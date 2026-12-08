#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include <map>
#include <array>
namespace pitaya::gxm {
struct Parameter {std::string name;uint8_t category,type,components,container;uint32_t arraySize,resource;};
struct Program {uint8_t major,minor;uint16_t sdk;uint32_t flags;std::vector<uint64_t> primary,secondary;std::vector<Parameter> parameters;std::map<uint32_t,uint32_t> literals;std::array<uint8_t,32> interface{},samplerQuery{};uint32_t texunits=0,defaultUniformWords=0,defaultUniformBase=UINT32_MAX,defaultContainerWords=0;uint32_t literalBase=UINT32_MAX,literalContainerWords=0;std::map<uint32_t,uint32_t> dependentSamplers;};
Program parse_gxp(std::span<const uint8_t> bytes);
}
