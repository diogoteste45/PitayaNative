#include "cfg.hpp"
#include <iostream>
#include <fstream>
#include <string_view>
#include <stdexcept>
using namespace pitaya;
static std::vector<uint8_t> fixture(bool library){
 std::vector<uint8_t> b(512);auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b.at(p+i)=uint8_t(v>>(8*i));};
 w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,0xfe04,2);w(18,40,2);w(20,1);w(28,52);w(40,52,2);w(42,32,2);w(44,2,2);
 w(52,1);w(56,128);w(68,256);w(72,256);w(76,5);w(84,0x60000000);w(88,384);w(100,36);w(104,36);
 size_t p=128;b[p+4]=library?'L':'M';w(p+52,library?2:1);w(p+68,library?0:224);
 if(library){
  w(p+36,96);w(p+40,128);w(p+44,128);w(p+48,128);
  b[p+96]=32;w(p+100,1u<<16);w(p+112,0x1357);w(p+140,0x2468);
  w(p+224,0xe3a0002a);w(p+228,0xe12fff1e);
 }else{
  w(p+36,92);w(p+40,92);w(p+44,96);w(p+48,132);
  b[p+96]=36;w(p+100,1u<<16);w(p+108,0x1357);w(p+140,0x2468);
  w(p+224,0xe92d4000);w(p+228,0xeb000001);w(p+232,0xe8bd8000);
 }
 // Relocate NID/entry table pointers and the function/stub pointer in the table.
 unsigned offsets[]={library?120u:116u,library?124u:120u,144u};
 unsigned addends[]={140u,144u,library?224u:240u};
 for(unsigned i=0;i<3;++i){w(384+12*i,2u<<8);w(388+12*i,addends[i]);w(392+12*i,offsets[i]);}
 return b;
}
// Original PRX2 format fixture with code and data in separate PT_LOADs.
// Nonzero hash metadata is deliberately independent of function/data counts.
static std::vector<uint8_t> split_exports(){
 std::vector<uint8_t> b(640);auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b.at(p+i)=uint8_t(v>>(8*i));};
 w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,0xfe04,2);w(18,40,2);w(20,1);w(28,52);w(40,52,2);w(42,32,2);w(44,3,2);
 auto segment=[&](size_t at,uint32_t type,uint32_t offset,uint32_t size,uint32_t flags){w(at,type);w(at+4,offset);w(at+16,size);w(at+20,size);w(at+24,flags);};
 segment(52,1,160,256,5);segment(84,1,416,64,6);segment(116,0x60000000,480,48,0);
 const size_t p=160;w(p+36,96);w(p+40,128);w(p+44,128);w(p+48,128);
 w(p+96,0x00010020);w(p+100,0x00010001);w(p+104,1);w(p+108,0x11);w(p+112,0x1357);
 w(p+140,0x2468);w(p+144,0x4567);w(p+224,0x4770202a);w(416+4,0x11223344);
 const unsigned offs[]={120,124,148,152},addends[]={140,148,225,4};
 for(unsigned i=0;i<4;++i){w(480+12*i,(2u<<8)|(i==3?1u<<4:0));w(484+12*i,addends[i]);w(488+12*i,offs[i]);}
 return b;
}
int main(int argc,char** argv){
 if(argc==3&&std::string_view(argv[1])=="--inputs"){
   std::filesystem::path root=argv[2];std::filesystem::create_directories(root/"sce_module");
   auto write=[&](const std::filesystem::path& p,bool library){auto bytes=fixture(library);std::ofstream out(p,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());return bool(out);};
   return write(root/"eboot.bin",false)&&write(root/"sce_module"/"original.suprx",true)?0:5;
 }
 if(argc!=2)return 1;
 auto a=load_vita(fixture(false)),b=load_vita(fixture(true),0x81001000u,true);
 if(sha256({})!="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"||sha256(std::vector<uint8_t>{'a','b','c'})!="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")return 47;
 auto temp=std::filesystem::path(argv[1])/"discovery-fixture";std::filesystem::create_directories(temp/"sce_module");
 auto writeBytes=[&](const std::filesystem::path& path,const std::vector<uint8_t>& bytes){std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());};
 writeBytes(temp/"eboot.bin",fixture(false));auto libBytes=fixture(true);
 writeBytes(temp/"sce_module"/"module-00-saf-one.suprx",libBytes);writeBytes(temp/"sce_module"/"module-01-saf-repeat-alias.suprx",libBytes);
 auto distinct=libBytes;distinct[128+224]=43;writeBytes(temp/"sce_module"/"module-02-folder-two.suprx",distinct);
 auto candidates=discover_modules(temp/"sce_module");if(candidates.size()!=3||candidates[1].duplicateOf!=1||candidates[2].duplicateOf||candidates[1].source!="saf-repeat"||candidates[1].basename!="alias.suprx")return 48;
 LinkAudit groupAudit;auto group=load_module_group(temp/"eboot.bin",temp/"sce_module",&groupAudit);if(group.image.regions.size()!=3||group.symbols[0].target!=0x810010e0u||groupAudit.providerChoices!=1)return 49;
 std::filesystem::remove_all(temp);
 auto result=link_modules({a,b});
 if(result.image.regions.size()!=2||result.symbols.size()!=2||result.symbols[0].target!=0x810010e0u)return 2;
 try{link_modules({a,load_vita(fixture(true),0x81000000u,true)});return 3;}catch(const std::runtime_error&){}
 LinkAudit choices;auto first=link_modules({a,b,load_vita(fixture(true),0x81002000u,true)},&choices);if(first.symbols[0].target!=0x810010e0u||choices.providerChoices!=1)return 4;
 auto b2=load_vita(fixture(true),0x81002000u,true);
 a.symbols[0].version=2;b.symbols[0].version=1;b2.symbols[0].version=2;
 auto versioned=link_modules({a,b,b2});if(versioned.symbols[0].target!=0x810020e0u)return 15;
 a.symbols[0].version=0;auto noConsumer=a;noConsumer.symbols.clear();
 if(link_modules({noConsumer,b,b2}).symbols.size()!=2)return 16;
 // Genuine relocated export table: changing only the symbol address tests
 // zero, outside, Thumb alignment, ARM alignment, and truncated code.
 auto bad=fixture(true);auto setBad=[&](size_t pos,uint32_t v){for(unsigned i=0;i<4;++i)bad.at(pos+i)=uint8_t(v>>(8*i));};
 setBad(388+24,226);auto armBad=load_vita(bad,0x81001000u,true);
 auto issue=export_issue(armBad,armBad.symbols[0],1,0);if(issue.find("rule=arm_misaligned")==std::string::npos)return 23;
 try{link_modules({a,armBad});return 24;}catch(const std::runtime_error& ex){if(std::string(ex.what()).find("rule=arm_misaligned")==std::string::npos)return 25;}
 auto unused=a;unused.symbols.clear();auto deferred=link_modules({unused,armBad});
 if(deferred.exportIssues.size()!=1||!deferred.symbols[0].exportUnavailable)return 26;
 setBad(388+24,225);auto thumb=load_vita(bad,0x81001000u,true);if(!export_issue(thumb,thumb.symbols[0],1,0).empty()||link_modules({a,thumb}).symbols[0].target!=0x810010e1u)return 27;
 auto validOther=load_vita(fixture(true),0x81002000u,true);if(link_modules({a,armBad,validOther}).symbols[0].target!=0x810020e0u)return 36;
 auto zero=armBad;zero.symbols[0].address=0;if(export_issue(zero,zero.symbols[0],1,0).find("rule=zero_address")==std::string::npos)return 28;
 auto outside=armBad;outside.symbols[0].address=0x90000000;if(export_issue(outside,outside.symbols[0],1,0).find("rule=outside_mapped_segment")==std::string::npos)return 29;
 auto truncated=armBad;truncated.image.regions[0].data.resize(255);truncated.symbols[0].address=0x810010ffu;if(export_issue(truncated,truncated.symbols[0],1,0).find("rule=truncated_entry")==std::string::npos)return 30;
 auto data=armBad;data.image.regions[0].flags=6;data.symbols[0].address=0x810010e0;
 if(export_issue(data,data.symbols[0],1,0).find("rule=non_executable_segment")==std::string::npos)return 31;
 data.symbols[0].variable=true;if(!export_issue(data,data.symbols[0],1,0).empty())return 32;
 // Inspection must expose normal function candidates without claiming executable TLS/init support.
 auto withInit=fixture(true);
 auto put=[&](size_t p,uint32_t v){for(unsigned i=0;i<4;++i)withInit.at(p+i)=uint8_t(v>>(8*i));};
 put(128+68,224);
 auto loadedInit=load_vita(withInit,0x81001000u,true);if(loadedInit.image.entry!=0x810010e0u)return 6;
 auto inspected=load_vita(withInit,0x81001000u,true,true);
 if(!inspected.inspectionOnly||inspected.image.entry!=0x810010e0u||inspected.symbols.size()!=1||inspected.symbols[0].nid!=0x2468)return 7;
 try{link_modules({a,inspected});return 8;}catch(const std::runtime_error&){}
 // Unknown TLS export encoding may be retained as opaque metadata, never bound.
 put(128+68,0);put(128+104,1u<<16);put(128+108,0x00000001u);
 auto opaque=load_vita(withInit,0x81001000u,true);if(opaque.opaqueTlsExports!=1||!opaque.tlsExports.empty())return 9;
 auto opaqueLinked=link_modules({a,opaque});if(opaqueLinked.opaqueTlsExports!=1||opaqueLinked.tlsExportCount!=1)return 13;
 auto consumer=a;consumer.tlsImportCount=1;try{link_modules({consumer,opaque});return 14;}catch(const std::runtime_error&){}
 auto inspectedTls=load_vita(withInit,0x81001000u,true,true);
 if(inspectedTls.tlsExportCount!=1||inspectedTls.symbols.size()!=1)return 10;
 try{link_modules({a,inspectedTls});return 11;}catch(const std::runtime_error&){}
 // Actual PRX2 variable import record with both signed short and long addends.
 auto raw=fixture(false);
 auto putRaw=[&](size_t pos,uint32_t v){for(unsigned i=0;i<4;++i)raw.at(pos+i)=uint8_t(v>>(8*i));};
 // Variable NID/address tables at +148/+152; reference table at +156.
 putRaw(128+104,1);putRaw(128+148,0x93b8aa67u);putRaw(128+108,0xcae9ace6u);
 putRaw(128+156,24u<<4);putRaw(128+160,(2u<<8)|1u|(uint32_t(uint16_t(-4))<<16));putRaw(128+164,192);
 putRaw(128+168,(2u<<8)|2u);putRaw(128+172,8);putRaw(128+176,196);
 // Add ordinary relocation entries for variable table pointers and reftable pointer.
 putRaw(100,72);putRaw(104,72);
 for(unsigned i=0;i<3;++i){unsigned offsets[]={124,128,152},values[]={148,152,156};putRaw(420+12*i,2u<<8);putRaw(424+12*i,values[i]);putRaw(428+12*i,offsets[i]);}
 auto parsed=load_vita(raw);if(parsed.symbols.size()!=2||!parsed.symbols[1].dataRefsValid||parsed.symbols[1].dataRefs.size()!=2)return 19;
 auto linkedRaw=link_modules({parsed});if(linkedRaw.image.read32(0x810000c0u)!=linkedRaw.stackGuardAddress-4||linkedRaw.image.read32(0x810000c4u)!=linkedRaw.stackGuardAddress+8)return 20;
 putRaw(128+168,3);try{load_vita(raw);return 21;}catch(const std::runtime_error&){}
 auto inspection=load_vita(raw,0x81000000u,false,true);if(inspection.symbols[1].dataRefsValid)return 22;
 // Checked data imports use guest exports, with separate function/data namespaces.
 VitaModule dataConsumer;dataConsumer.image.entry=0x1000;dataConsumer.image.regions.push_back({0x1000,5,{0x1e,0xff,0x2f,0xe1}});dataConsumer.image.regions.push_back({0x2000,6,std::vector<uint8_t>(8)});
 Nid dataImport{0x1234,0x4567,0x2000,true,true};dataImport.dataRefsValid=true;dataImport.dataRefs={{0x2000,2,4}};dataConsumer.symbols.push_back(dataImport);
 Nid guard{0xcae9ace6,0x93b8aa67,0x2004,true,true};guard.dataRefsValid=true;guard.dataRefs={{0x2004,2,0}};dataConsumer.symbols.push_back(guard);
 VitaModule dataProvider;dataProvider.image.regions.push_back({0x3000,6,std::vector<uint8_t>(8)});dataProvider.symbols.push_back({0x1234,0x4567,0x3000,false,true});
 auto dataLinked=link_modules({dataConsumer,dataProvider});if(dataLinked.image.read32(0x2000)!=0x3004||!dataLinked.stackGuardAddress||dataLinked.image.read32(0x2004)!=dataLinked.stackGuardAddress)return 17;
 LinkAudit audit;try{link_modules({dataConsumer},&audit);return 18;}catch(const std::runtime_error&){}
 if(audit.variableBindings!=1||audit.rejectedImports!=1||audit.issues.size()!=1||audit.bindings.size()!=2||audit.bindings[0].target||!audit.bindings[1].target)return 33;
 auto cyclic=a;cyclic.symbols.push_back({0x1357,0x2468,cyclic.symbols[0].address,false,false});try{link_modules({cyclic});return 34;}catch(const std::runtime_error& ex){if(std::string(ex.what()).find("cyclic function re-export")==std::string::npos)return 35;}
 // Mutual function dependencies with only one initializer do not impose
 // an impossible initialization order. Multiple starts in a cycle still reject.
 VitaModule root;root.image.entry=0x1000;root.image.regions.push_back({0x1000,5,{0x1e,0xff,0x2f,0xe1}});
 VitaModule x,y;x.image.regions.push_back({0x3000,5,std::vector<uint8_t>(16)});y.image.regions.push_back({0x4000,5,std::vector<uint8_t>(16)});
 x.symbols={{1,1,0x3000,false,false},{2,2,0x3004,true,false}};
 y.symbols={{2,2,0x4000,false,false},{1,1,0x4004,true,false}};
 x.image.entry=0x3008;
 LinkAudit initAudit;auto order=link_modules({root,x,y},&initAudit);
 if(order.initializers!=std::vector<uint32_t>{0x3008}||order.initializerModules!=std::vector<uint32_t>{1}||initAudit.plannedInitializers!=1||initAudit.functionBindings!=2)return 37;
 y.image.entry=0x4008;try{link_modules({root,x,y});return 38;}catch(const std::runtime_error& ex){if(std::string(ex.what()).find("cyclic module initialization dependencies")==std::string::npos)return 39;}
 x.symbols.pop_back();auto acyclic=link_modules({root,y,x});if((acyclic.initializers!=std::vector<uint32_t>{0x3008,0x4008}||acyclic.initializerModules!=std::vector<uint32_t>{2,1}))return 40;
 // MAINEXPORT is metadata/lifecycle, not a normal library provider.
 auto mainExport=split_exports();mainExport[160+100]=0;mainExport[160+101]=0x80;
 auto mainMeta=load_vita(mainExport,0x81001000u,true);
 if(!mainMeta.symbols[0].main_export()||!mainMeta.symbols[1].main_export())return 45;
 mainMeta.symbols[0].address=0x81002004u; // lifecycle/metadata table may name data
 auto metadataGroup=link_modules({a,mainMeta});
 if(metadataGroup.symbols[0].target||!metadataGroup.exportIssues.empty())return 46;
 auto split=load_vita(split_exports(),0x81001000u,true);
 if(split.symbols.size()!=2||split.symbols[0].variable||!split.symbols[1].variable||split.symbols[0].address!=0x810010e1u||split.symbols[1].address!=0x81002004u||split.exportHashRecords!=1)return 41;
 if(split.symbols[0].entrySlot!=0x81001094u||split.symbols[1].exportIndex!=1||split.image.regions[1].segmentIndex!=1)return 42;
 if(!export_issue(split,split.symbols[0],1,0).empty()||!export_issue(split,split.symbols[1],1,1).empty())return 43;
 auto mixed=a;mixed.image.regions.push_back({0x81004000,6,std::vector<uint8_t>(4)});Nid dataRef{0x1357,0x4567,0x81004000,true,true};dataRef.dataRefsValid=true;dataRef.dataRefs={{0x81004000,2,0}};mixed.symbols.push_back(dataRef);
 auto both=link_modules({mixed,split});if(both.symbols[0].target!=0x810010e1u||both.image.read32(0x81004000)!=0x81002004u||both.image.read32(0x81002004u)!=0x11223344u)return 44;
 // Real process parameter pointer is used for libc data relocation.
 VitaModule proc;proc.image.entry=0x1000;proc.image.regions.push_back({0x1000,5,{0x1e,0xff,0x2f,0xe1}});proc.image.regions.push_back({0x2000,6,std::vector<uint8_t>(256)});
 proc.image.write32(0x2000,0x34);proc.image.write32(0x2004,0x32505350);proc.image.write32(0x2008,6);proc.image.write32(0x202c,0x2040);proc.image.write32(0x2040,0x38);
 proc.symbols.push_back({0,0x70fba1e7,0x2000,false,true});
 Nid param{0x5ad9c136,0xdf084dfa,0x20c0,true,true};param.dataRefsValid=true;param.dataRefs={{0x20c0,2,0}};proc.symbols.push_back(param);
 auto processLinked=link_modules({proc});if(processLinked.image.read32(0x20c0)!=0x2040)return 50;
 proc.image.write32(0x2004,0);try{link_modules({proc});return 51;}catch(const std::runtime_error&){}
 // Known C++ tag object declared in function portion of the table.
 auto tag=split_exports();auto putTag=[&](size_t pos,uint32_t value){for(unsigned i=0;i<4;++i)tag.at(pos+i)=uint8_t(value>>(8*i));};
 putTag(160+112,0xf7629240);putTag(160+140,0xeffb20f0);putTag(480+24,(2u<<8)|(1u<<4));putTag(484+24,5);
 auto tagModule=load_vita(tag,0x81001000u,true);
 if(!tagModule.symbols[0].variable||!tagModule.symbols[0].abiDataExport||tagModule.symbols[0].address!=0x81002005u)return 52;
 // Two independent consumers must share the same real guest pointer and flag.
 VitaModule perfMain;perfMain.image.entry=0x1000;perfMain.image.regions.push_back({0x1000,5,{0x1e,0xff,0x2f,0xe1}});perfMain.image.regions.push_back({0x2000,6,std::vector<uint8_t>(4)});
 VitaModule perfLib;perfLib.image.regions.push_back({0x3000,6,std::vector<uint8_t>(4)});
 Nid capture{0x447f047d,0x936a5f31,0x2000,true,true};capture.dataRefsValid=true;capture.dataRefs={{0x2000,2,0}};perfMain.symbols.push_back(capture);
 capture.address=0x3000;capture.dataRefs={{0x3000,2,0}};perfLib.symbols.push_back(capture);
 LinkAudit perfAudit;auto perf=link_modules({perfMain,perfLib},&perfAudit);auto pointer=perf.perfCapturePointer;
 if(!pointer||(pointer&3)||perfAudit.variableBindings!=2||perfAudit.rejectedImports||perf.image.read32(0x2000)!=pointer||perf.image.read32(0x3000)!=pointer||perf.image.read32(pointer)!=pointer+4||perf.image.read32(pointer+4)!=0)return 53;
 perf.image.write32(pointer+4,1);if(perf.image.read32(perf.image.read32(perf.image.read32(0x3000)))!=1)return 54;
 // MAINEXPORT module_start supplies Thumb mode for the same header RVA.
 auto startMode=fixture(true);auto setMode=[&](size_t pos,uint32_t value){for(unsigned i=0;i<4;++i)startMode.at(pos+i)=uint8_t(value>>(8*i));};
 setMode(128+68,224);setMode(128+100,0x00018000);setMode(128+112,0);setMode(128+140,0x935cd196);setMode(388+24,225);setMode(128+224,0x47702000);
 auto modeModule=load_vita(startMode,0x81001000u,true);
 if(modeModule.headerStart!=0x810010e0u||modeModule.exportStart!=0x810010e1u||modeModule.image.entry!=0x810010e1u)return 55;
 setMode(128+68,232);auto different=load_vita(startMode,0x81001000u,true);
 if(different.headerStart!=0x810010e8u||different.image.entry!=0x810010e1u)return 58;
 setMode(128+68,0);auto exportedOnly=load_vita(startMode,0x81001000u,true);
 if(exportedOnly.headerStart||exportedOnly.image.entry!=0x810010e1u)return 59;
 setMode(388+24,257);try{load_vita(startMode,0x81001000u,true);return 60;}catch(const std::runtime_error&){};
 // Older v2/v3 structures place start before TLS; do not read exidx as entry.
 auto old=fixture(true);auto putOld=[&](size_t pos,uint32_t value){for(unsigned i=0;i<4;++i)old.at(pos+i)=uint8_t(value>>(8*i));};
 old[128+31]=2;putOld(128+56,224);putOld(128+68,240);
 auto old2=load_vita(old,0x81001000u,true);if(old2.infoVersion!=2||old2.image.entry!=0x810010e0u||old2.tls.memorySize)return 56;
 old[128+31]=3;putOld(128+72,160);putOld(128+76,4);putOld(128+80,16);putOld(128+160,0x1234);
 auto old3=load_vita(old,0x81001000u,true);if(old3.infoVersion!=3||old3.image.entry!=0x810010e0u||old3.tls.memorySize!=16||old3.tls.initial[0]!=0x34)return 57;
 // Original runtime fixture: library start changes its own local TLS from 7 to 42.
 withInit=fixture(true);
 put(128+68,204);put(128+56,160);put(128+60,4);put(128+64,16);put(128+160,7);
 put(128+204,0xee1d1f70u);put(128+208,0xe3a0202au);put(128+212,0xe5812000u);put(128+216,0xe3a00000u);put(128+220,0xe12fff1eu);
 put(128+224,0xee1d0f70u);put(128+228,0xe5900000u);put(128+232,0xe12fff1eu);
 result=link_modules({a,load_vita(withInit,0x81001000u,true)});
 if(result.initializers!=std::vector<uint32_t>{0x810010ccu}||result.tls.memorySize!=16||result.tls.initial[0]!=7)return 12;
 generate_module(result,argv[1]);std::cout<<"Original SCE pair linked by library/NID with initializer and local TLS\n";
}
