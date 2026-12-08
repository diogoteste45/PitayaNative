#pragma once
#include <cstdint>
namespace pitaya {
// ARMv7 doubleword transfer: decode architectural fields rather than
// relying on Capstone's differing pre/post-index operand layouts.
struct PairTransfer {unsigned rn=0,rt=0,rt2=0;uint32_t offset=0;bool pre=false,up=false,wb=false;};
inline bool decode_pair_transfer(uint32_t raw,bool thumb,bool load,PairTransfer& p){
 if(thumb){
   if((raw&0xfe400000u)!=0xe8400000u||bool(raw&(1u<<20))!=load)return false;
   p.rn=(raw>>16)&15;p.rt=(raw>>12)&15;p.rt2=(raw>>8)&15;p.offset=(raw&255)*4;
   p.pre=raw&(1u<<24);p.up=raw&(1u<<23);p.wb=raw&(1u<<21);
   if(!p.pre&&!p.wb)return false;
   if(p.rt==15||p.rt2==15||p.rt==13||p.rt2==13)return false;
 }else{
   // A32 immediate LDRD/STRD only; register-offset forms remain explicit traps.
   if((raw&0x0e5000f0u)!=(load?0x004000d0u:0x004000f0u))return false;
   p.rn=(raw>>16)&15;p.rt=(raw>>12)&15;p.rt2=p.rt+1;
   if((p.rt&1)||p.rt>=14)return false;
   p.offset=((raw>>4)&0xf0)|(raw&15);p.pre=raw&(1u<<24);p.up=raw&(1u<<23);
   if(!p.pre&&(raw&(1u<<21)))return false;
   p.wb=!p.pre||bool(raw&(1u<<21));
 }
 if(load&&p.rt==p.rt2)return false;
 if(p.rn==15&&(!load||p.wb||!p.pre))return false;
 if(p.wb&&(p.rn==p.rt||p.rn==p.rt2))return false;
 return true;
}
}
