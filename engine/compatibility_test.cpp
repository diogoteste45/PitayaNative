#include "compatibility.hpp"
#include <iostream>
int main(){
 pitaya::VitaModule m;m.image.entry=0x1000;
 // UDF in first path, separate exported unsupported instruction and supported return.
 m.image.regions.push_back({0x1000,5,{0xf0,0x00,0xf0,0xe7,0x1e,0xff,0x2f,0xe1,0xf0,0x00,0xf0,0xe7}});
 m.symbols.push_back({1,2,0x1004,false,false});m.symbols.push_back({1,3,0x1008,false,false});
 m.symbols.push_back({1,0xdeadbeef,0x2000,true,false});m.symbols.push_back({1,0xdeadbeef,0x2004,true,false});
 m.symbols.push_back({1,0x7205bfdb,0x2008,true,false});
 m.symbols.push_back({1,0x9a004680,0x200c,true,false});
 m.name="PRIVATE_SENTINEL";
 auto report=pitaya::engine::compatibility_report(m);std::cout<<report;
 for(auto s:{"loader=ok","decoded_instructions=3","lifted_instructions=1","2\tudf","2\t0x00000001\t0xdeadbeef\tmissing","0x7205bfdb\thle\tmemcpy","0x9a004680\tstub\tprintf"})
   if(report.find(s)==std::string::npos)return 1;
 if(report.find("PRIVATE_SENTINEL")!=std::string::npos||report.find("e7f000f0")!=std::string::npos)return 2;
 return 0;
}
