#pragma once
#include "mapped.hpp"
#include <filesystem>
namespace pitaya {
struct DataRef {uint32_t address,code,addend;};
struct Nid {uint32_t library,nid,address;bool imported,variable;uint32_t target{};uint16_t version{};std::vector<DataRef> dataRefs;bool dataRefsValid{};uint32_t tableOffset{},exportIndex{},entrySlot{},exportAttributes{},exportHashInfo{};bool exportUnavailable{},abiDataExport{};bool main_export()const{return !imported&&(library==0||(exportAttributes&0x8000u));}};
struct TlsExport {uint32_t library,nid,offset;};
struct TlsTemplate {uint32_t address{},memorySize{};std::vector<uint8_t> initial;};
struct ModuleTlsRange {uint32_t base,size,offset;bool hasTemplate;};
struct ExecutableRange {uint32_t base,size;};
struct ModuleSegment {uint32_t address{},memorySize{},fileSize=UINT32_MAX,flags{};};
struct ModuleRecord {
 std::string name,logicalPath;
 uint32_t uid{},nid{},entry{},stop{},exit{},attributes{},version{};
 uint32_t exidxTop{},exidxEnd{},extabTop{},extabEnd{},tlsAddress{},tlsFileSize{},tlsMemorySize{};
 uint32_t state=2;
 bool infoComplete=false;
 std::vector<ModuleSegment> segments;
};
struct VitaModule {MappedElf image;std::string name;uint32_t moduleNid{},headerStart{},exportStart{};uint8_t infoVersion{};std::vector<Nid> symbols;std::vector<uint32_t> symbolOwners,linkedModuleNids;TlsTemplate tls;bool inspectionOnly{};uint32_t tlsImportCount{},tlsExportCount{};std::vector<uint32_t> initializers,initializerModules;std::vector<ExecutableRange> mainExecutableRanges;std::vector<ModuleTlsRange> tlsRanges;std::vector<TlsExport> tlsExports;std::vector<std::string> exportIssues;uint32_t stackGuardAddress{},perfCapturePointer{},processParamAddress{};uint32_t opaqueTlsExports{},exportHashRecords{},exportAlternateSetRecords{};ModuleRecord metadata;std::vector<ModuleRecord> moduleRecords;};
VitaModule load_vita(std::span<const uint8_t> bytes,uint32_t relocationBase=0x81000000u,bool library=false,bool inspectionOnly=false);
VitaModule load_guest_file(const std::filesystem::path& path,uint32_t relocationBase=0x81000000u,bool library=false,bool inspectionOnly=false);
ModuleRecord describe_module(const VitaModule&);
std::string export_issue(const VitaModule& module,const Nid& symbol,size_t ordinal,size_t symbolIndex);
struct ImportBinding {uint32_t owner,library,nid,address,target;bool variable;};
struct LinkAudit {uint32_t functionBindings{},variableBindings{},rejectedImports{},unavailableExports{},plannedInitializers{},missingFunctionProviders{},providerChoices{},mainFunctionBindings{},mainVariableBindings{},mainRejectedImports{};std::string libcParamStatus="not_checked";std::vector<std::string> issues,choices;std::vector<ImportBinding> bindings;};
VitaModule link_modules(std::vector<VitaModule> modules,LinkAudit* audit=nullptr);
// Detached plan only. No live guest state or existing data relocations are
// modified; activation must separately synchronize workers and TLS.
struct PendingFunctionBinding {size_t symbolIndex;uint32_t target;};
struct IncrementalLinkPlan {
 VitaModule candidate;
 uint32_t owner{},tlsOffset{},tlsSize{};
 std::vector<PendingFunctionBinding> pending;
};
IncrementalLinkPlan plan_module_link(const VitaModule& live,VitaModule candidate,uint32_t arenaBase,uint32_t arenaSize);

struct ModuleCandidate {std::filesystem::path path;std::string basename,source,digest;uint64_t size{};unsigned ordinal{},duplicateOf{};};
std::string sha256(std::span<const uint8_t> data);
std::vector<ModuleCandidate> discover_modules(const std::filesystem::path& directory);
VitaModule load_module_group(const std::filesystem::path& input,const std::filesystem::path& directory,LinkAudit* audit=nullptr);
}
