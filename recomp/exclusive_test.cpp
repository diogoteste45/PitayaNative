#include <cstdint>
#include <cstddef>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){
 uint32_t r[16]{},f=0;uint8_t mem[16]{10};r[0]=0x2000;r[1]=7;
 if(pitaya_guest_entry(r,&f,mem,0x2000,sizeof mem,64)||r[1]!=0x100b||r[2]!=11||r[3]||r[4]!=1||r[5]!=0x0b||r[6]!=0||r[7]!=0x0b||r[0]!=0x200c||mem[0]!=11||mem[4]!=0x0b||mem[5]!=0x10)return 1;
 r[0]=0x2001;if(pitaya_guest_entry(r,&f,mem,0x2000,sizeof mem,64)!=-2)return 2;
 return 0;
}
