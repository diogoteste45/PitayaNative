#include <cstdint>
#include <cstddef>
#include <iostream>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){uint32_t r[16]{},f=0;uint8_t mem[64]{};r[3]=0x2000;
 auto status=pitaya_guest_entry(r,&f,mem,0x2000,sizeof mem,100);
 if(status||r[0]!=48||r[3]!=0x200c||r[4]!=3||r[5]!=4||r[6]!=48||mem[8]!=48)return 1;
 std::cout<<"MUL, LSL, STMIA and LDMIA executed from emitted C++\n";
}
