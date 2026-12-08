#pragma once
#include "mapped.hpp"
#include "vita.hpp"
#include <filesystem>
#include <map>
#include <cstdint>
#include <vector>
namespace pitaya {
struct CfgAnalysis {
 uint64_t decoded=0,lifted=0,executableBytes=0,coveredBytes=0,blockedTargets=0;
 bool truncated=false;
 std::map<std::string,uint64_t> unsupported;
 // Bounded samples: full counts above, no raw opcodes or operands.
 std::map<std::string,std::vector<uint32_t>> unsupportedAddresses;
};
CfgAnalysis analyze_cfg(VitaModule& module,bool expanded=true);
std::string lift_cfg(MappedElf& image);
void generate_module(VitaModule& module,const std::filesystem::path& dir,bool firstBoot=false);
void generate_cfg(MappedElf& image,const std::filesystem::path& dir);
}
