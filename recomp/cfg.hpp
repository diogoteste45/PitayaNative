#pragma once
#include "mapped.hpp"
#include "vita.hpp"
#include <filesystem>
#include <map>
#include <cstdint>
namespace pitaya {
struct CfgAnalysis {
 uint64_t decoded=0,lifted=0,executableBytes=0,coveredBytes=0,blockedTargets=0;
 bool truncated=false;
 std::map<std::string,uint64_t> unsupported;
};
CfgAnalysis analyze_cfg(VitaModule& module);
std::string lift_cfg(MappedElf& image);
void generate_module(VitaModule& module,const std::filesystem::path& dir);
void generate_cfg(MappedElf& image,const std::filesystem::path& dir);
}
