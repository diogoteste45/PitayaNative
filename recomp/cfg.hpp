#pragma once
#include "mapped.hpp"
#include "vita.hpp"
#include <filesystem>
namespace pitaya {
std::string lift_cfg(MappedElf& image);
void generate_module(VitaModule& module,const std::filesystem::path& dir);
void generate_cfg(MappedElf& image,const std::filesystem::path& dir);
}
