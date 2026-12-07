#include <cstdint>
#include <cstddef>
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
using Import=int(*)(void*,uint32_t,uint32_t,uint32_t*,uint8_t*,uint32_t,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,Import,void*);
int main(){
 uint32_t regs[16]{},flags=0;uint8_t mem[16]{};
 auto status=pitaya_guest_entry(regs,&flags,mem,0x1000,sizeof mem,16);
 if(status!=-7||regs[0]!=42||regs[15]!=0x1004)return 1;
 regs[14]=0xffffffffu;
 status=pitaya_guest_run(regs,&flags,mem,0x1000,sizeof mem,16,0x1008,nullptr,nullptr);
 return status||regs[0]!=7;
}
