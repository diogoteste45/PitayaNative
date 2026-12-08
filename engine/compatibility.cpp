#include "compatibility.hpp"
#include "cfg.hpp"
#include "nid_names.hpp"
#include "bridge.hpp"
#include "../gxm_vk/usse.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <iomanip>
#include <string_view>
#include <tuple>
#include <charconv>
#include <fstream>
namespace pitaya::engine {
namespace {
template<class K> auto ordered(const std::map<K,uint64_t>& map){
 std::vector<std::pair<K,uint64_t>> result(map.begin(),map.end());
 std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.second!=b.second?a.second>b.second:a.first<b.first;});return result;
}
std::string hex(uint32_t v){std::ostringstream s;s<<"0x"<<std::hex<<std::setw(8)<<std::setfill('0')<<v;return s.str();}
std::string safe_relocation_fields(std::string_view e){
 std::string result;
 for(auto [marker,key]:{std::pair{"SCE relocation record type ","relocation_record_type"},std::pair{" at byte ","relocation_record_offset"},std::pair{"unsupported SCE relocation code ","relocation_code"}}){
   auto pos=e.find(marker);if(pos==std::string_view::npos)continue;pos+=std::string_view(marker).size();
   uint32_t n=0;auto parsed=std::from_chars(e.data()+pos,e.data()+e.size(),n);
   if(parsed.ec==std::errc{}&&parsed.ptr!=e.data()+pos)result+=std::string(key)+"="+std::to_string(n)+"\n";
 }
 return result;
}
std::string loader_error(std::string_view e){
 // Allowlisted categories only: no exception contents, paths, raw data or names.
 for(auto label:{"unrecognized executable header","encrypted SELF","unsupported SELF header","unknown SELF compression","invalid compressed plaintext segment","SELF size mismatch","bad SCE program table","invalid SCE segment alignment","SCE overlapping load regions","SCE relocation record","invalid SCE TLS","TLS imports unsupported","TLS exports unsupported","TLS export outside template","TLS export metadata incomplete","cross-module TLS imports unsupported","duplicate TLS export","multi-module TLS allocation limit","local runtime TLS allocation failed","local guest memory layout","module regions overlap","cyclic module initialization dependencies","import stub outside module code","invalid module_start export","ambiguous module_start export","invalid function export","invalid data export","duplicate library/NID export","ambiguous library/NID export","cyclic function re-export","ambiguous import address","SCE segment file exceeds memory","SCE address range","Vita segment size limit","no module start","module start outside executable memory","bad module info","unsupported module info version","unsupported module table record","guest file size limit","module count limit","module candidate limit","module count or unique bytes limit","module address range","expected little-endian ARM ELF32","additional module initializer unsupported","variable imports unsupported","variable import unresolved","invalid variable reference table header","unsupported variable reference record","invalid variable reference form 2","variable reference outside segment","unsupported variable relocation code","variable storage overflow"})
   if(e.find(label)!=std::string_view::npos)return label;
 return "invalid or unsupported ELF/SELF layout";
}
}
std::string loader_rejection(std::string_view e){
 std::string label=loader_error(e);
 // Preserve only numeric module and segment ordinals, not file or module names.
 for(auto [marker,key]:{std::pair{"module #","module"},std::pair{"segment #","segment"}}){
   auto pos=e.find(marker);if(pos==std::string_view::npos)continue;pos+=std::string_view(marker).size();
   uint32_t n=0;auto parsed=std::from_chars(e.data()+pos,e.data()+e.size(),n);
   if(parsed.ec==std::errc{}&&parsed.ptr!=e.data()+pos)label=std::string(key)+" #"+std::to_string(n)+": "+label;
 }
 if(e.find("variable import unresolved")!=std::string_view::npos||e.find("ambiguous library/NID export")!=std::string_view::npos){
   auto parse=[&](std::string_view marker,uint32_t& value){auto pos=e.find(marker);if(pos==std::string_view::npos)return false;pos+=marker.size();auto result=std::from_chars(e.data()+pos,e.data()+e.size(),value);return result.ec==std::errc{}&&result.ptr!=e.data()+pos;};
   uint32_t lib=0,nid=0;
   if(parse(" library=",lib)&&parse(" nid=",nid)){label+="; library="+hex(lib)+" nid="+hex(nid);if(auto name=public_nid(lib,nid))label+=" "+std::string(name->functionName);else if(lib==0x5ad9c136u&&nid==0xdf084dfau)label+=" __sce_libcparam";}
   uint32_t x=0;if(parse(" import_version=",x))label+="; import_version="+std::to_string(x);if(parse(" providers=",x))label+="; providers="+std::to_string(x);
   for(unsigned i=0;i<8;++i){
     auto marker=" candidate"+std::to_string(i)+"=";auto pos=e.find(marker);if(pos==std::string_view::npos)continue;pos+=marker.size();
     uint32_t fields[4]{};bool valid=true;for(unsigned j=0;j<4;++j){auto result=std::from_chars(e.data()+pos,e.data()+e.size(),fields[j]);if(result.ec!=std::errc{}||result.ptr==e.data()+pos){valid=false;break;}pos=size_t(result.ptr-e.data());if(j<3){if(pos>=e.size()||e[pos]!=','){valid=false;break;}++pos;}}
     if(valid&&fields[0]<8&&fields[1]<=65535&&fields[3]<=1)label+="; provider"+std::to_string(i)+"=module#"+std::to_string(fields[0])+",version="+std::to_string(fields[1])+",address="+hex(fields[2])+",valid="+std::to_string(fields[3]);
   }
 }
 if(e.find("invalid function export")!=std::string_view::npos||e.find("invalid data export")!=std::string_view::npos){
   auto parse=[&](std::string_view marker,uint32_t& value){auto pos=e.find(marker);if(pos==std::string_view::npos)return false;pos+=marker.size();auto result=std::from_chars(e.data()+pos,e.data()+e.size(),value);return result.ec==std::errc{}&&result.ptr!=e.data()+pos;};
   for(auto key:{"symbol_index","export_index","table_offset","entry_slot","export_attributes","export_hash_info","export_version","library","nid","raw_address","normalized_address","segment_index","segment_flags","segment_base","segment_size"}){
     uint32_t value=0;if(parse(std::string(" ")+key+"=",value))label+="; "+std::string(key)+"="+((std::string_view(key)=="library"||std::string_view(key)=="nid"||std::string_view(key).ends_with("address")||std::string_view(key)=="segment_base")?hex(value):std::to_string(value));
   }
   for(auto value:{"main","suprx"})if(e.find(std::string(" module_type=")+value)!=std::string_view::npos)label+="; module_type="+std::string(value);
   for(auto value:{"arm","thumb","data"})if(e.find(std::string(" mode=")+value)!=std::string_view::npos)label+="; mode="+std::string(value);
   for(auto value:{"zero_address","outside_mapped_segment","non_executable_segment","arm_misaligned","truncated_entry"})if(e.find(std::string(" rule=")+value)!=std::string_view::npos)label+="; rule="+std::string(value);
 }
 auto fields=safe_relocation_fields(e);
 for(char& c:fields)if(c=='\n')c=' ';
 if(!fields.empty())label+="; "+fields;
 return label;
}
std::string compatibility_report(VitaModule& module,const LinkAudit* audit){
 std::ostringstream out;out<<"pitaya-compat-v1\nloader=ok\n";
 out<<"tls_memory_bytes="<<module.tls.memorySize<<"\ntls_export_count="<<module.tlsExportCount<<"\nexport_hash_records="<<module.exportHashRecords<<"\nexport_alternate_set_records="<<module.exportAlternateSetRecords<<"\ntls_export_opaque="<<module.opaqueTlsExports<<"\ntls_export_validated="<<module.tlsExports.size()<<"\ntls_import_count="<<module.tlsImportCount<<"\n";
 try{
   auto baseline=analyze_cfg(module,false);auto a=analyze_cfg(module);
   out<<"baseline_covered_executable_bytes="<<baseline.coveredBytes<<"\nbaseline_executable_bytes="<<baseline.executableBytes<<"\n";
   out<<"decoded_instructions="<<a.decoded<<"\nlifted_instructions="<<a.lifted<<"\ncovered_executable_bytes="<<a.coveredBytes<<"\nexecutable_bytes="<<a.executableBytes<<"\nblocked_targets="<<a.blockedTargets<<"\ncfg_truncated="<<a.truncated<<"\n";
   out<<"lifted_share_basis_points="<<(a.decoded?10000*a.lifted/a.decoded:0)<<"\ncovered_byte_share_basis_points="<<(a.executableBytes?10000*a.coveredBytes/a.executableBytes:0)<<"\n";
   out<<"unsupported_instruction_count\tmnemonic\n";
   for(auto& [name,n]:ordered(a.unsupported))out<<n<<'\t'<<name<<'\n';
   out<<"unsupported_mnemonic\tguest_address\tmode\n";
   for(auto& [name,n]:ordered(a.unsupported))for(auto key:a.unsupportedAddresses[name])out<<name<<'\t'<<hex(key&~1u)<<'\t'<<(key&1?"Thumb":"ARM")<<'\n';
   out<<"unsupported_address_sample_limit_per_mnemonic=16\n";
 }catch(const std::exception&){out<<"cfg_status=structural_failure\n";}
 out<<"instruction_scope=reachable CFG lower bound; not a whole executable census\n";
 out<<"main_export_entries="<<std::count_if(module.symbols.begin(),module.symbols.end(),[](const Nid& n){return n.main_export();})<<"\n";
 out<<"unavailable_export_samples="<<module.exportIssues.size()<<"\n";for(const auto& issue:module.exportIssues)out<<"export_issue="<<loader_rejection(issue)<<"\n";
 Bridge bridge([](const std::string&){});
 using Key=std::tuple<uint32_t,uint32_t,std::string,std::string>;
 std::map<Key,uint64_t> imports;
 auto classify=[&](uint32_t library,uint32_t nid,bool variable,uint32_t target){
   std::string name=bridge.kernel.imports.label(nid),status="missing";
   if(variable)status=target?"variable_supported":"variable_unsupported";
   else if(target)status="linked";
   else if(auto direct=Bridge::direct_import_status(nid))status=direct;
   else if(bridge.kernel.imports.bound(nid))status="hle";
   else if(!name.empty())status="stub";
   if(name.empty()){if(auto info=public_nid(library,nid))name=info->functionName;else if(library==0x5ad9c136u&&nid==0xdf084dfau)name="__sce_libcparam";else name="-";}
   return Key{library,nid,status,name};
 };
 auto category=[](const std::string& status){return status=="hle"?"hle_real":status=="stub"?"stub_generico":status=="stub_offline"?"stub_offline":status=="missing"?"ausente":status=="variable_supported"?"variavel_suportada":status=="variable_unsupported"?"variavel_ausente":"modulo_vinculado";};
 std::map<std::tuple<uint32_t,uint32_t,uint32_t,bool>,uint32_t> targets;
 if(audit)for(const auto& entry:audit->bindings)if(entry.owner==0)targets[{entry.library,entry.nid,entry.address,entry.variable}]=entry.target;
 for(const auto& n:module.symbols)if(n.imported){
   auto it=targets.find({n.library,n.nid,n.address,n.variable});
   ++imports[classify(n.library,n.nid,n.variable,it==targets.end()?n.target:it->second)];
 }
 out<<"import_count\tlibrary_nid\tfunction_nid\tstatus\tname\n";
 for(auto& [key,count]:ordered(imports)){auto& [lib,nid,status,name]=key;out<<count<<'\t'<<hex(lib)<<'\t'<<hex(nid)<<'\t'<<status<<'\t'<<name<<'\n';}
 std::map<std::string,uint64_t> totals;
 for(auto& [key,count]:imports){auto& [lib,nid,status,name]=key;totals[category(status)]+=count;}
 for(auto category:{"hle_real","stub_offline","stub_generico","ausente","variavel_suportada","variavel_ausente","modulo_vinculado"})out<<"imports_"<<category<<"="<<totals[category]<<"\n";
 out<<"import_counts_scope=main image; audited targets when available; bindings not execution\n";
 if(audit&&!audit->bindings.empty()){
   std::map<std::pair<uint32_t,std::string>,uint64_t> groupTotals;
   std::map<std::tuple<uint32_t,uint32_t,uint32_t,std::string>,uint64_t> moduleImports;
   for(const auto& entry:audit->bindings){
     auto key=classify(entry.library,entry.nid,entry.variable,entry.target);
     std::string kind=category(std::get<2>(key));
     ++groupTotals[{entry.owner,kind}];++moduleImports[{entry.owner,entry.library,entry.nid,kind}];
   }
   out<<"module_ordinal\\timport_category\\tcount\n";for(const auto& [key,count]:groupTotals)out<<key.first<<'\t'<<key.second<<'\t'<<count<<'\n';
   out<<"module_ordinal\\tlibrary_nid\\tsymbol_nid\\timport_category\\tcount\n";
   for(const auto& [key,count]:moduleImports){auto [owner,lib,nid,kind]=key;out<<owner<<'\t'<<hex(lib)<<'\t'<<hex(nid)<<'\t'<<kind<<'\t'<<count<<'\n';}
   out<<"group_import_scope=audited entries; link success required before execution\n";
 }
 out<<"public_nid_library\tlibrary_nid\tfunction_nid\tfunction_name\n";
 for(auto& [key,count]:ordered(imports)){auto& [lib,nid,status,name]=key;if(auto info=public_nid(lib,nid))out<<info->libraryName<<'\t'<<hex(lib)<<'\t'<<hex(nid)<<'\t'<<info->functionName<<'\n';}
 out<<"nid_name_source=VitaSDK vita-headers 3.60 c00157c2; names do not imply implementation\n";
 out<<"import_scope=static import entries; HLE may support only a subset; library namespaces not fully checked\n";
 // Inspect only valid embedded GXP headers, bounded to 256 candidates and 64 MiB.
 uint64_t candidates=0,valid=0,rejected=0,translated=0,failed=0,scanned=0;
 std::map<unsigned,uint64_t> candidateOpcodes,firstRejected;uint64_t contextualFailures=0;
 std::map<std::string,uint64_t> contextReasons;std::ostringstream shaderRows;
 for(auto& region:module.image.regions){
   for(size_t i=0;i+4<=region.data.size()&&scanned<64*1024*1024&&candidates<256;i+=4,scanned+=4){
     auto* p=region.data.data()+i;if(p[0]!='G'||p[1]!='X'||p[2]!='P'||p[3])continue;
     ++candidates;
     try{
       auto shader=gxm::parse_gxp(std::span<const uint8_t>(p,region.data.size()-i));++valid;
       try{gxm::translate_spirv(shader);++translated;shaderRows<<valid<<"\t"<<((shader.flags&1)?"fragment":"vertex")<<"\ttranslated\t-\n";}
       catch(const gxm::UsseUnsupported& e){++failed;++firstRejected[e.opcode];shaderRows<<valid<<"\t"<<((shader.flags&1)?"fragment":"vertex")<<"\topcode\t"<<e.opcode<<":"<<e.index<<"\n";for(auto w:shader.primary)++candidateOpcodes[unsigned(w>>59)];for(auto w:shader.secondary)++candidateOpcodes[unsigned(w>>59)];}
       catch(const gxm::UsseContextUnsupported& e){++failed;++contextualFailures;auto reason=gxm::context_name(e.category);++contextReasons[reason];shaderRows<<valid<<"\t"<<((shader.flags&1)?"fragment":"vertex")<<"\tcontext\t"<<reason<<"\n";for(auto w:shader.primary)++candidateOpcodes[unsigned(w>>59)];for(auto w:shader.secondary)++candidateOpcodes[unsigned(w>>59)];}
       catch(const std::exception&){++failed;++contextualFailures;++contextReasons["other"];shaderRows<<valid<<"\tunknown\tcontext\tother\n";for(auto w:shader.primary)++candidateOpcodes[unsigned(w>>59)];for(auto w:shader.secondary)++candidateOpcodes[unsigned(w>>59)];}
     }catch(const std::exception&){++rejected;}
   }
 }
 out<<"embedded_gxp_valid="<<valid<<"\nembedded_gxp_translated="<<translated<<"\nembedded_gxp_failed="<<failed<<"\nembedded_gxp_rejected_headers="<<rejected<<"\ngxp_scan_limited="<<(scanned>=64*1024*1024||candidates>=256)<<"\n";
 out<<"gxp_contextual_failures="<<contextualFailures<<"\nfirst_rejected_instruction_count\topcode_class\n";
 for(auto& [opcode,count]:ordered(firstRejected))out<<count<<'\t'<<opcode<<'\n';
 out<<"failed_shader_opcode_count\topcode_class\n";
 for(auto& [opcode,count]:ordered(candidateOpcodes))out<<count<<'\t'<<opcode<<'\n';
 out<<"gxp_context_count\treason\n";for(auto& [reason,count]:ordered(contextReasons))out<<count<<'\t'<<reason<<'\n';
 out<<"gxp_ordinal\tstage\tstatus\tcategory\n"<<shaderRows.str();
 out<<"gxp_scope=first rejected instruction per shader; contextual failures separate; all classes in failed programs are not individually proven unsupported; external assets not scanned\n";
 return out.str();
}
std::string module_inventory(const VitaModule& main,const std::vector<VitaModule>& libraries){
 Bridge bridge([](const std::string&){});
 using Key=std::tuple<uint32_t,uint32_t,bool>;std::map<Key,std::vector<std::tuple<size_t,uint32_t,uint16_t>>> exports;
 for(size_t i=0;i<libraries.size();++i){auto& m=libraries[i];for(auto& n:m.symbols)if(!n.imported&&!n.main_export()){
   bool executable=std::any_of(m.image.regions.begin(),m.image.regions.end(),[&](auto& r){auto address=n.variable?n.address:n.address&~1u;return (n.variable||(r.flags&1))&&address>=r.base&&uint64_t(address)-r.base<r.data.size();});
   if(executable&&export_issue(m,n,i+1,0).empty()){auto& providers=exports[{n.library,n.nid,n.variable}];auto entry=std::tuple{i,n.address,n.version};if(std::find(providers.begin(),providers.end(),entry)==providers.end())providers.push_back(entry);}
 }}
 std::map<std::tuple<uint32_t,uint32_t,std::string>,uint64_t> counts;
 for(auto& n:main.symbols)if(n.imported){
   std::string status="missing";
   auto& providers=exports[{n.library,n.nid,n.variable}];auto candidates=providers.size();
   if(n.version){auto exact=std::count_if(providers.begin(),providers.end(),[&](auto p){return std::get<2>(p)==n.version;});if(exact)candidates=exact;}
   if(n.variable){
     if(!n.dataRefsValid)status="variable_reference_unsupported";
     else if(candidates==1)status="variable_export_candidate";
     else if(candidates>1)status="multiple_variable_export_candidates";
     else if(n.library==0xcae9ace6u&&n.nid==0x93b8aa67u)status="variable_guard_candidate";
     else status="variable_provider_missing";
   }
   else if(candidates==1)status="external_export_candidate";
   else if(candidates>1)status="multiple_export_candidates";
   else if(auto direct=Bridge::direct_import_status(n.nid);direct&&std::string_view(direct)=="hle")status="internal_hle";
   else if(bridge.kernel.imports.bound(n.nid))status="internal_hle";
   else if(Bridge::direct_import_status(n.nid)||!bridge.kernel.imports.label(n.nid).empty())status="internal_stub";
   ++counts[{n.library,n.nid,status}];
 }
 std::ostringstream out;out<<"module_import_count\tlibrary_nid\tfunction_nid\tprovider_status\n";
 for(auto& [key,count]:ordered(counts)){auto& [lib,nid,status]=key;out<<count<<'\t'<<hex(lib)<<'\t'<<hex(nid)<<'\t'<<status<<'\n';}
 out<<"module_provider_scope=exact library/function export candidates; no initialization, TLS or execution guarantee; HLE namespace limitations remain\n";
 return out.str();
}
std::string compatibility_file(const std::filesystem::path& input,const std::filesystem::path& moduleDirectory){
 try{
   auto module=load_guest_file(input,0x81000000u,false,true);std::vector<VitaModule> libraries;std::vector<unsigned> libraryOrdinals;
   unsigned candidates=0,rejected=0,duplicates=0,nameCollisions=0;std::map<std::string,unsigned> reasons;
   auto files=discover_modules(moduleDirectory);std::ostringstream discovery;std::map<std::string,unsigned> names;
   std::map<unsigned,std::string> exportedLibraries;
   uint64_t mappedTotal=0,nextBase=0x81000000u;for(const auto& region:module.image.regions)nextBase=std::max(nextBase,uint64_t(region.base)+region.data.size());
   bool mappingMatchesStrict=true;
   for(const auto& item:files){
     ++candidates;discovery<<"module_candidate="<<item.ordinal<<" basename="<<item.basename<<" source="<<item.source<<" size="<<item.size<<" sha256="<<item.digest;
     if(item.duplicateOf){++duplicates;discovery<<" duplicate_of="<<item.duplicateOf<<" libraries="<<exportedLibraries[item.duplicateOf]<<"\n";continue;}
     try{
       nextBase=(nextBase+4095)&~4095ULL;if(nextBase>UINT32_MAX)throw std::runtime_error("module address range");
       auto m=load_guest_file(item.path,uint32_t(nextBase),true,true);uint64_t mapped=0;for(auto& region:m.image.regions){mapped+=region.data.size();nextBase=std::max(nextBase,uint64_t(region.base)+region.data.size());}
       if(mapped>64*1024*1024||mappedTotal+mapped>64*1024*1024)throw std::runtime_error("guest file size limit");mappedTotal+=mapped;
       if(!m.name.empty()){auto [it,fresh]=names.emplace(m.name,item.ordinal);if(!fresh){++nameCollisions;discovery<<" same_module_name_as="<<it->second;}}
       std::set<uint32_t> ids;for(const auto& n:m.symbols)if(!n.imported&&!n.main_export())ids.insert(n.library);
       std::string libs;for(auto id:ids){if(!libs.empty())libs+=",";libs+=hex(id);}exportedLibraries[item.ordinal]=libs;
       discovery<<" runtime_index="<<libraries.size()+1<<" info_version="<<unsigned(m.infoVersion)<<" header_start="<<hex(m.headerStart)<<" export_start="<<hex(m.exportStart)<<" selected_start="<<hex(m.image.entry)<<" libraries="<<libs<<"\n";
       libraries.push_back(std::move(m));libraryOrdinals.push_back(item.ordinal);
     }catch(const std::exception& e){mappingMatchesStrict=false;++rejected;++reasons[loader_error(e.what())];discovery<<" rejected="<<loader_error(e.what())<<"\n";}
   }
   // Compare the same main image even when the group eventually links.
   std::string mainCoverage;
   try{auto mainBefore=analyze_cfg(module,false),mainAfter=analyze_cfg(module);
     mainCoverage="main_baseline_covered_executable_bytes="+std::to_string(mainBefore.coveredBytes)+"\nmain_covered_executable_bytes="+std::to_string(mainAfter.coveredBytes)+"\nmain_executable_bytes="+std::to_string(mainAfter.executableBytes)+"\n";
   }catch(const std::exception&){mainCoverage="main_cfg_status=structural_failure\n";}
   auto inventory=module_inventory(module,libraries);
   unsigned badExports=0;
   inventory+=mappingMatchesStrict?"export_inspection_address_space=group_order_mapping; strict loader validates own image\n":"export_inspection_address_space=partial_group_mapping; strict loader may reject earlier\n";
   auto inspectExports=[&](const VitaModule& m,size_t ordinal){for(size_t i=0;i<m.symbols.size();++i){auto issue=export_issue(m,m.symbols[i],ordinal,i);if(!issue.empty()){if(badExports<128)inventory+="export_inspection_issue="+loader_rejection(issue)+"\n";++badExports;}}};
   inspectExports(module,0);for(size_t i=0;i<libraries.size();++i)inspectExports(libraries[i],libraryOrdinals[i]);
   unsigned abiData=0;for(const auto& m:libraries)for(const auto& n:m.symbols)if(n.abiDataExport)++abiData;
   inventory+="export_inspection_invalid_count="+std::to_string(badExports)+"\nabi_data_exports_reclassified="+std::to_string(abiData)+"\n";
   std::string report;LinkAudit audit;
   try{
     auto linked=load_module_group(input,moduleDirectory,&audit);
     report=compatibility_report(module,&audit)+inventory+"runtime_link_status=linked\nimport_report_image=main_with_group_audit\n";
     for(size_t i=0;i<linked.initializers.size();++i)report+="planned_initializer index="+std::to_string(i)+" module="+std::to_string(linked.initializerModules.at(i))+" address="+hex(linked.initializers[i])+"\n";
   }catch(const std::exception& e){
     report=compatibility_report(module,&audit)+inventory+"import_report_image=main_with_partial_audit\nruntime_link_status=rejected\nruntime_link_reason="+loader_rejection(e.what())+"\n";
   }
   report+="link_audit_scope=checked partial bindings; not a successful group or executed imports\nlink_audit_function_bindings="+std::to_string(audit.functionBindings)+"\nlink_audit_variable_bindings="+std::to_string(audit.variableBindings)+"\nlink_audit_rejected_imports="+std::to_string(audit.rejectedImports)+"\nlink_audit_unavailable_exports="+std::to_string(audit.unavailableExports)+"\nlink_audit_planned_initializers="+std::to_string(audit.plannedInitializers)+"\n";
   report+="link_audit_main_function_bindings="+std::to_string(audit.mainFunctionBindings)+"\nlink_audit_main_variable_bindings="+std::to_string(audit.mainVariableBindings)+"\nlink_audit_main_rejected_imports="+std::to_string(audit.mainRejectedImports)+"\nlibc_param_status="+audit.libcParamStatus+"\n";
   report+="link_audit_missing_guest_function_providers="+std::to_string(audit.missingFunctionProviders)+"\nlink_audit_provider_choices="+std::to_string(audit.providerChoices)+"\n";
   for(const auto& choice:audit.choices)report+=choice+"\n";
   for(const auto& issue:audit.issues)report+="link_audit_issue="+loader_rejection(issue)+"\n";
   report+=mainCoverage;
   report+=discovery.str()+"module_duplicates="+std::to_string(duplicates)+"\nmodule_name_collisions="+std::to_string(nameCollisions)+"\n";
   report+="module_candidates="+std::to_string(candidates)+"\nmodule_parsed="+std::to_string(libraries.size())+"\nmodule_rejected="+std::to_string(rejected)+"\n";
   unsigned initCount=0,tlsCount=0;for(const auto& m:libraries){if(m.image.entry)++initCount;if(m.tls.memorySize||m.tlsImportCount||m.tlsExportCount)++tlsCount;}
   for(size_t i=0;i<libraries.size();++i){const auto& m=libraries[i];report+="module_tls ordinal="+std::to_string(i+1)+" bytes="+std::to_string(m.tls.memorySize)+" exports="+std::to_string(m.tlsExportCount)+" opaque="+std::to_string(m.opaqueTlsExports)+" hash_records="+std::to_string(m.exportHashRecords)+" alternate_set_records="+std::to_string(m.exportAlternateSetRecords)+" imports="+std::to_string(m.tlsImportCount)+"\n";}
   report+="module_requires_initializer="+std::to_string(initCount)+"\nmodule_requires_tls="+std::to_string(tlsCount)+"\nmodule_inspection_only=1\n";
   for(auto& [reason,count]:reasons)report+="module_rejected_count="+std::to_string(count)+" reason="+reason+"\n";
   report+=std::filesystem::is_regular_file(input.parent_path()/".pfs-present")?"pfs_metadata=present; plaintext asset access required; encryption not determined\n":"pfs_metadata=not supplied or absent; plaintext asset access required\n";
   // Marker is produced by the local launcher, never by an uploaded game.
   // Parse only bounded numeric totals and never return filenames or bytes.
   unsigned recognized=0,unknown=0,errors=0;
   auto marker=input.parent_path()/".asset-probe";std::error_code ec;
   if(std::filesystem::is_regular_file(marker,ec)&&std::filesystem::file_size(marker,ec)<=128&&!ec){
     std::ifstream f(marker);std::string tail;
     if((f>>recognized>>unknown>>errors)&&!(f>>tail)&&uint64_t(recognized)+unknown+errors<=16)
       report+="asset_header_samples="+std::to_string(recognized+unknown+errors)+"\nasset_readable_known_headers="+std::to_string(recognized)+"\nasset_unknown_headers="+std::to_string(unknown)+"\nasset_read_errors="+std::to_string(errors)+"\nasset_protection="+(recognized?std::string("some recognizable plaintext headers; other assets undetermined"):std::string("undetermined"))+"\n";
     else report+="asset_protection=undetermined\n";
   }else report+="asset_protection=undetermined; no asset sample\n";
   return report;
 }
 catch(const std::exception& e){auto reason=loader_error(e.what());return "pitaya-compat-v1\nloader=failed\nreason="+reason+"\ncfg_status=unavailable_loader_rejected\nimport_status=unavailable_loader_rejected\ngxp_status=unavailable_loader_rejected\n"+safe_relocation_fields(e.what())+(reason=="unrecognized executable header"?"executable_format=unknown\nplaintext_elf_or_self_required=1\nencryption_status=undetermined\n":"")+(std::filesystem::is_regular_file(input.parent_path()/".pfs-present")?"pfs_metadata=present; plaintext asset access required; encryption not determined\n":"pfs_metadata=not supplied or absent; plaintext asset access required\n");}
}
}
