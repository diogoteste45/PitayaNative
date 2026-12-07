#pragma once
#include "mapped.hpp"
#include <filesystem>
namespace pitaya {
struct Nid {uint32_t library,nid,address;bool imported,variable;};
struct TlsTemplate {uint32_t address{},memorySize{};std::vector<uint8_t> initial;};
struct VitaModule {MappedElf image;std::string name;uint32_t moduleNid{};std::vector<Nid> symbols;TlsTemplate tls;};
VitaModule load_vita(std::span<const uint8_t> bytes);
VitaModule load_guest_file(const std::filesystem::path& path);
}
