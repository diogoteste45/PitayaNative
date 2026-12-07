#pragma once
#include "vita.hpp"
#include <string>
namespace pitaya::engine {
std::string compatibility_report(VitaModule& module);
std::string compatibility_file(const std::filesystem::path& input,const std::filesystem::path& moduleDirectory={});
std::string module_inventory(const VitaModule& main,const std::vector<VitaModule>& libraries);
}
