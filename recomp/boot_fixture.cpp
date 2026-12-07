#include "cfg.hpp"
#include <stdexcept>
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::VitaModule m;m.image.entry=0x1000;
 // mov r0,#42; udf; independent exported mov r0,#7; bx lr
 m.image.regions.push_back({0x1000,5,{0x2a,0x00,0xa0,0xe3,0xf0,0x00,0xf0,0xe7,0x07,0x00,0xa0,0xe3,0x1e,0xff,0x2f,0xe1}});
 m.symbols.push_back({1,2,0x1008,false,false});
 bool rejected=false;
 try{pitaya::generate_module(m,argv[1]);}catch(const std::runtime_error&){rejected=true;}
 if(!rejected)return 2;
 pitaya::generate_module(m,argv[1],true);
 return 0;
}
