#include "vita.hpp"
#include <iostream>
#include <stdexcept>
using namespace pitaya;
static bool rejects(const VitaModule& live,VitaModule candidate,uint32_t base=0x4000,uint32_t size=0x1000){
 try{plan_module_link(live,std::move(candidate),base,size);return false;}catch(const std::runtime_error&){return true;}
}
int main(){
 VitaModule root;root.image.entry=0x1000;
 root.image.regions.push_back({0x1000,5,std::vector<uint8_t>(32)});
 root.image.regions.push_back({0x2000,6,std::vector<uint8_t>(16)});
 root.symbols={{1,1,0x1004,true,false},{2,2,0x1008,true,false},{3,3,0x100c,false,false},{4,4,0x2000,false,true}};
 VitaModule provider;provider.image.regions.push_back({0x3000,5,std::vector<uint8_t>(16)});
 provider.symbols={{2,2,0x3000,false,false}};
 auto live=link_modules({root,provider});
 if(live.symbolOwners!=std::vector<uint32_t>{0,0,0,0,1}||live.symbols[0].target||live.symbols[1].target!=0x3000)return 1;
 VitaModule candidate;candidate.image.entry=0x4000;
 candidate.image.regions={{0x4000,5,std::vector<uint8_t>(32)},{0x4100,6,std::vector<uint8_t>(16)}};
 candidate.symbols={{1,1,0x4004,false,false},{2,2,0x4008,false,false},{3,3,0x400c,true,false}};
 Nid data{4,4,0x4100,true,true};data.dataRefsValid=true;data.dataRefs={{0x4100,2,4}};candidate.symbols.push_back(data);
 candidate.tls.memorySize=16;candidate.tls.initial={7};candidate.tlsExportCount=1;candidate.tlsExports={{5,5,4}};
 auto plan=plan_module_link(live,candidate,0x4000,0x1000);
 if(plan.owner!=2||plan.pending.size()!=1||plan.pending[0].symbolIndex!=0||plan.pending[0].target!=0x4004)return 2;
 if(plan.candidate.symbols[2].target!=0x100c||plan.candidate.symbols[3].target!=0x2000||plan.candidate.image.read32(0x4100)!=0x2004)return 3;
 if(live.symbols[0].target||live.symbols[1].target!=0x3000||candidate.image.read32(0x4100)||live.image.regions.size()!=3)return 4;
 if(plan.tlsOffset||plan.tlsSize!=16||plan.candidate.tls.initial!=std::vector<uint8_t>{7})return 5;
 auto existingTls=live;existingTls.tls.memorySize=5;
 auto tls=plan_module_link(existingTls,candidate,0x4000,0x1000);
 if(tls.tlsOffset!=16||tls.tlsSize!=32)return 6;
 if(!rejects(live,candidate,0x4000,0x100)||!rejects(live,candidate,0x5000))return 7;
 auto bad=candidate;bad.image.regions.push_back({0x4008,5,std::vector<uint8_t>(8)});if(!rejects(live,bad))return 8;
 bad=candidate;bad.image.entry=0x4100;if(!rejects(live,bad))return 9;
 bad=candidate;bad.symbols.back().dataRefs[0].address=0x2000;if(!rejects(live,bad))return 10;
 bad=candidate;bad.symbols.back().nid=999;if(!rejects(live,bad))return 11;
 bad=candidate;bad.tlsImportCount=1;if(!rejects(live,bad))return 12;
 bad=candidate;bad.tlsExports[0].offset=16;if(!rejects(live,bad))return 13;
 bad=candidate;bad.symbols.push_back({1,1,0x4010,false,false});if(!rejects(live,bad))return 14;
 bad=candidate;bad.symbols[0].address=0x400c;bad.symbols[2].library=1;bad.symbols[2].nid=1;if(!rejects(live,bad))return 15;
 bad=candidate;bad.inspectionOnly=true;if(!rejects(live,bad))return 16;
 // A new consumer requests the exact version even though a compatible
 // previously discovered provider already exists.
 auto versioned=live;versioned.symbols[4].version=1;
 bad=candidate;bad.symbols[1].version=2;bad.symbols.push_back({2,2,0x4010,true,false,0,2});
 auto exact=plan_module_link(versioned,bad,0x4000,0x1000);
 if(exact.candidate.symbols.back().target!=0x4008||versioned.symbols[1].target!=0x3000)return 17;
 std::cout<<"Incremental module plan: pending function, preserved live binding, data relocation, TLS bounds and rejection cases verified\n";
}
