#pragma once
#include "vita.hpp"
#include <string>
#include <string_view>
namespace pitaya::engine {
std::string loader_rejection(std::string_view reason);
std::string compatibility_report(VitaModule& module,const LinkAudit* audit=nullptr);
std::string compatibility_file(const std::filesystem::path& input,const std::filesystem::path& moduleDirectory={});
std::string module_inventory(const VitaModule& main,const std::vector<VitaModule>& libraries);
}
