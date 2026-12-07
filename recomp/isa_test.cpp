#include <cstdint>
#include <cstddef>
#include <iostream>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){uint32_t r[16]{},f=0;uint8_t mem[64]{};r[3]=0x2000;
 auto status=pitaya_guest_entry(r,&f,mem,0x2000,sizeof mem,100);
 if(status||r[0]!=48||r[3]!=0x200c||r[4]!=3||r[5]!=4||r[6]!=48||mem[8]!=48||r[7]!=48||r[8]!=49||r[9]!=49||r[10]!=0x2014||r[11]!=48||r[12]!=36||r[2]!=uint32_t(-189)||mem[16]!=48||(f&0x60000000u)!=0x60000000u){std::cerr<<"status="<<status<<" flags="<<std::hex<<f<<" registers:";for(auto v:r)std::cerr<<" "<<v;std::cerr<<" mem8="<<unsigned(mem[8])<<"\n";return 1;}
 std::cout<<"MUL, LSL, STMIA, LDMIA ARM immediate shifter carry and pre/post indexed writeback and MLS executed from emitted C++\n";
}
