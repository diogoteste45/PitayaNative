#pragma once
#include "vita.hpp"
#include <string>
namespace pitaya::engine {
std::string compatibility_report(VitaModule& module);
std::string compatibility_file(const std::filesystem::path& input);
}
