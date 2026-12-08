#pragma once
#include "mapped.hpp"
#include <filesystem>
namespace pitaya {
struct DataRef {uint32_t address,code,addend;};
struct Nid {uint32_t library,nid,address;bool imported,variable;uint32_t target{};uint16_t version{};std::vector<DataRef> dataRefs;bool dataRefsValid{};};
struct TlsExport {uint32_t library,nid,offset;};
struct TlsTemplate {uint32_t address{},memorySize{};std::vector<uint8_t> initial;};
struct ModuleTlsRange {uint32_t base,size,offset;bool hasTemplate;};
struct VitaModule {MappedElf image;std::string name;uint32_t moduleNid{};std::vector<Nid> symbols;TlsTemplate tls;bool inspectionOnly{};uint32_t tlsImportCount{},tlsExportCount{};std::vector<uint32_t> initializers;std::vector<ModuleTlsRange> tlsRanges;std::vector<TlsExport> tlsExports;uint32_t stackGuardAddress{};uint32_t opaqueTlsExports{},exportHashRecords{},exportAlternateSetRecords{};};
VitaModule load_vita(std::span<const uint8_t> bytes,uint32_t relocationBase=0x81000000u,bool library=false,bool inspectionOnly=false);
VitaModule load_guest_file(const std::filesystem::path& path,uint32_t relocationBase=0x81000000u,bool library=false,bool inspectionOnly=false);
VitaModule link_modules(std::vector<VitaModule> modules);
VitaModule load_module_group(const std::filesystem::path& input,const std::filesystem::path& directory);
}
