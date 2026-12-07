#include <cstdint>
#include <cstddef>
#include <iostream>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){
 uint32_t r[16]{},flags=0;uint8_t memory[16]{};r[1]=0x2000;
 if(pitaya_guest_entry(r,&flags,memory,0x2000,sizeof memory,32)||r[0]!=42||memory[0]!=42||!(flags&(1u<<30)))return 1;
 r[0]=7;if(pitaya_guest_entry(r,&flags,memory,0x2000,sizeof memory,32)||r[0]!=8||memory[0]!=8||(flags&(1u<<30)))return 2;
 r[1]=0x3000;if(pitaya_guest_entry(r,&flags,memory,0x2000,sizeof memory,32)!=-2)return 3;
 if(pitaya_guest_entry(r,&flags,memory,0x2000,sizeof memory,1)!=-1)return 4;
 std::cout<<"generated C++ executed: conditional arithmetic, NZCV, guest memory and budget verified\n";
}
