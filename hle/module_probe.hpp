#pragma once
#include "runtime.hpp"
namespace pitaya::hle {
// Diagnostic only: never maps, decrypts, relocates or executes a file.
std::string inspect_module_request(const Filesystem&,const std::string& guest);
}
