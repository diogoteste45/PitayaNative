#include <cstdint>
#include <cstddef>
#include <initializer_list>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){for(uint32_t i:{0u,1u}){uint32_t r[16]{},flags=0;r[0]=i;r[3]=6;r[4]=7;r[5]=13;if(pitaya_guest_entry(r,&flags,nullptr,0,0,32)||r[0]!=(i?9u:7u)||r[2]!=uint32_t(-29)||(flags&0x60000000u)!=(i?0x20000000u:0x60000000u))return 1;}return 0;}
