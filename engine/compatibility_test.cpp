#include "compatibility.hpp"
#include "cfg.hpp"
#include <iostream>
int main(){
 pitaya::VitaModule m;m.image.entry=0x1000;
 // UDF in first path, separate exported unsupported instruction and supported return.
 m.image.regions.push_back({0x1000,5,{0xf0,0x00,0xf0,0xe7,0x1e,0xff,0x2f,0xe1,0xf0,0x00,0xf0,0xe7}});
 m.symbols.push_back({1,2,0x1004,false,false});m.symbols.push_back({1,3,0x1008,false,false});
 m.symbols.push_back({1,0xdeadbeef,0x2000,true,false});m.symbols.push_back({1,0xdeadbeef,0x2004,true,false});
 m.symbols.push_back({1,0x7205bfdb,0x2008,true,false});
 m.symbols.push_back({1,0x9a004680,0x200c,true,false});
 m.symbols.push_back({1,0x00001234,0x2010,true,false,0x1004});
 // Valid embedded fragment GXP with phase followed by an unsupported instruction.
 std::vector<uint8_t> shader(168);auto write=[&](size_t p,uint64_t v,unsigned n){for(unsigned i=0;i<n;i++)shader[p+i]=uint8_t(v>>(8*i));};
 write(0,0x00505847,4);shader[4]=1;shader[5]=4;write(8,168,4);write(20,1,4);write(60,2,4);write(64,88,4);
 write(152,0xfa44070000000000ull,8);write(160,0x1234567890abcdefull,8);
 m.image.regions.push_back({0x3000,4,std::move(shader)});
 m.name="PRIVATE_SENTINEL";
 auto report=pitaya::engine::compatibility_report(m);std::cout<<report;
 for(auto s:{"loader=ok","imports_hle_real=1","imports_stub_generico=1","imports_stub_offline=0","imports_ausente=2","imports_modulo_vinculado=1","decoded_instructions=3","lifted_instructions=1","2\tudf","2\t0x00000001\t0xdeadbeef\tmissing","0x7205bfdb\thle\tmemcpy","0x9a004680\tstub\tprintf","0x00001234\tlinked","lifted_share_basis_points=3333","udf\t0x00001000\tARM","udf\t0x00001008\tARM"})
   if(report.find(s)==std::string::npos)return 1;
 if(report.find("PRIVATE_SENTINEL")!=std::string::npos||report.find("e7f000f0")!=std::string::npos||report.find("1234567890abcdef")!=std::string::npos)return 2;
 if(report.find("gxp_ordinal\tstage\tstatus\tcategory\n1\tfragment\topcode\t2:1")==std::string::npos)return 9;
 if(report.find("embedded_gxp_failed=1")==std::string::npos||report.find("first_rejected_instruction_count\topcode_class\n1\t2\n")==std::string::npos)return 3;
 pitaya::VitaModule provider;
 provider.image.regions.push_back({0x4000,5,{0x1e,0xff,0x2f,0xe1}});
 provider.symbols.push_back({1,0xdeadbeef,0x4000,false,false});
 pitaya::LinkAudit partial;
 partial.bindings.push_back({0,1,0xdeadbeef,0x2000,0x4000,false});
 partial.bindings.push_back({0,1,0xdeadbeef,0x2004,0x4000,false});
 partial.bindings.push_back({1,1,0xdeadbeef,0x6000,0x4000,false});
 auto audited=pitaya::engine::compatibility_report(m,&partial);
 if(audited.find("imports_modulo_vinculado=3")==std::string::npos||audited.find("imports_ausente=0")==std::string::npos||audited.substr(audited.find("baseline_covered_executable_bytes="),audited.find("import_count\t")-audited.find("baseline_covered_executable_bytes="))!=report.substr(report.find("baseline_covered_executable_bytes="),report.find("import_count\t")-report.find("baseline_covered_executable_bytes=")))return 15;
 auto inventory=pitaya::engine::module_inventory(m,{provider});
 if(inventory.find("2\t0x00000001\t0xdeadbeef\texternal_export_candidate")==std::string::npos||
    inventory.find("0x7205bfdb\tinternal_hle")==std::string::npos||
    inventory.find("0x9a004680\tinternal_stub")==std::string::npos)return 4;
 pitaya::Nid var{1,0xabcd,0x2020,true,true};var.dataRefsValid=true;m.symbols.push_back(var);
 provider.image.regions.push_back({0x5000,6,{1,2,3,4}});provider.symbols.push_back({1,0xabcd,0x5000,false,true});
 auto variableInventory=pitaya::engine::module_inventory(m,{provider});
 if(variableInventory.find("0x0000abcd\tvariable_export_candidate")==std::string::npos)return 10;
 provider.symbols.push_back(provider.symbols[0]);
 if(pitaya::engine::module_inventory(m,{provider}).find("2\t0x00000001\t0xdeadbeef\texternal_export_candidate")==std::string::npos)return 13;
 auto ambiguous=pitaya::engine::module_inventory(m,{provider,provider});
 if(ambiguous.find("0xdeadbeef\tmultiple_export_candidates")==std::string::npos)return 5;
 pitaya::VitaModule bad;bad.image.regions.push_back({0x5000,6,{1,2,3,4},3});
 pitaya::Nid invalid{1,2,0x5001,false,false};
 auto issue=pitaya::engine::loader_rejection(pitaya::export_issue(bad,invalid,2,4));
 for(auto field:{"module #2","module_type=suprx","symbol_index=4","library=0x00000001","nid=0x00000002","raw_address=0x00005001","segment_index=3","segment_flags=6","mode=thumb","rule=non_executable_segment"})if(issue.find(field)==std::string::npos)return 12;
 auto libcReason=pitaya::engine::loader_rejection("module #1: variable import unresolved library="+std::to_string(0x5ad9c136u)+" nid="+std::to_string(0xdf084dfau));
 if(libcReason.find("__sce_libcparam")==std::string::npos)return 14;
 auto reason=pitaya::engine::loader_rejection("module #0: variable import unresolved library=1 nid=43981");
 if(reason.find("library=0x00000001 nid=0x0000abcd")==std::string::npos)return 11;
 std::vector<uint8_t> unknown(128,0x5a);
 try{pitaya::load_vita(unknown);return 6;}catch(const std::exception& e){if(std::string(e.what())!="unrecognized executable header")return 7;}
 // Original data table with two independent Thumb leaf functions.
 pitaya::VitaModule discovery;discovery.image.entry=0x1000;
 discovery.image.regions.push_back({0x1000,5,{0x1e,0xff,0x2f,0xe1}});
 discovery.image.regions.push_back({0x2000,5,{1,0x20,0x70,0x47,2,0x20,0x70,0x47}});
 discovery.image.regions.push_back({0x3000,4,{1,0x20,0,0,5,0x20,0,0}});
 auto before=pitaya::analyze_cfg(discovery,false),after=pitaya::analyze_cfg(discovery,true);
 std::cout<<"discovery bytes "<<before.coveredBytes<<"/"<<before.executableBytes<<" -> "<<after.coveredBytes<<"/"<<after.executableBytes<<"\\n";
 if(before.coveredBytes!=4||after.coveredBytes!=12||after.executableBytes!=12)return 8;
 return 0;
}
