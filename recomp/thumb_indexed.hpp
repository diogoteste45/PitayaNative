#pragma once
#include <cstdint>
namespace pitaya {
struct ThumbIndexed {unsigned rn=0,rt=0,width=0;uint32_t offset=0;bool load=false,sign=false,pre=false,up=false;};
// T32 single transfers with imm8 and W=1; reject other addressing modes.
inline bool decode_thumb_indexed(uint32_t raw,ThumbIndexed& x){
 if((raw&0x900u)!=0x900u)return false;
 switch(raw&0xfff00000u){
 case 0xf8400000u:x.width=4;break;
 case 0xf8500000u:x.width=4;x.load=true;break;
 case 0xf8000000u:x.width=1;break;
 case 0xf8100000u:x.width=1;x.load=true;break;
 case 0xf8200000u:x.width=2;break;
 case 0xf8300000u:x.width=2;x.load=true;break;
 case 0xf9100000u:x.width=1;x.load=x.sign=true;break;
 case 0xf9300000u:x.width=2;x.load=x.sign=true;break;
 default:return false;
 }
 x.rn=(raw>>16)&15;x.rt=(raw>>12)&15;x.offset=raw&255u;
 x.pre=raw&0x400u;x.up=raw&0x200u;
 return x.rn!=15&&x.rt!=15&&x.rt!=x.rn&&(x.width==4||x.rt!=13);
}
}
