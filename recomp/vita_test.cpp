#include "vita.hpp"
#include <iostream>
#include <algorithm>
#include <stdexcept>
using namespace pitaya;
int main(){
 std::vector<uint8_t> elf(512);
 auto write=[](auto& b,size_t p,uint64_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b[p+i]=uint8_t(v>>(i*8));};
 auto w=[&](size_t p,uint64_t v,unsigned n=4){write(elf,p,v,n);};
 w(0,0x464c457f);elf[4]=elf[5]=elf[6]=1;w(16,0xfe04,2);w(18,40,2);w(20,1);w(24,0);w(28,52);w(40,52,2);w(42,32,2);w(44,2,2);
 w(52,1);w(56,128);w(68,256);w(72,256);w(76,5);
 w(84,0x60000000);w(88,384);w(100,24);w(104,24);
 // module info: export empty, short import [96,132), start +224
 elf[132]='T';w(128+36,92);w(128+40,92);w(128+44,96);w(128+48,132);w(128+52,0x1234);w(128+68,224);
 elf[224]=36;w(224+4,1u<<16);w(224+12,0x1122);w(128+140,0xaabbccdd);w(128+224,0xe12fff1e);
 // two format-0 ABS32 relocations for NID and entry-table pointers
 w(384,2u<<8);w(388,140);w(392,116);w(396,2u<<8);w(400,144);w(404,120);w(128+144,0x12345678);
 auto m=load_vita(elf);if(m.name!="T"||m.image.entry!=0x810000e0||m.symbols.size()!=1||m.symbols[0].nid!=0xaabbccdd||m.symbols[0].address!=0x12345678)return 1;
 // plaintext, uncompressed SELF wrapper holding the same segments.
 std::vector<uint8_t> self(768);
 write(self,0,0x00454353);write(self,4,3);write(self,10,1,2);write(self,64,128,8);write(self,72,192,8);write(self,88,256,8);
 std::copy_n(elf.begin(),52,self.begin()+128);std::copy_n(elf.begin()+52,64,self.begin()+192);
 write(self,256,384,8);write(self,264,256,8);write(self,272,1,8);write(self,280,2,8);
 write(self,288,640,8);write(self,296,24,8);write(self,304,1,8);write(self,312,2,8);
 std::copy_n(elf.begin()+128,256,self.begin()+384);std::copy_n(elf.begin()+384,24,self.begin()+640);
 if(load_vita(self).symbols.size()!=1)return 2;
 write(self,280,1,8);try{load_vita(self);return 3;}catch(const std::exception&){}
 // TLS template with 4 initialized bytes and 12 zero-fill bytes.
 auto saved=elf;w(128+56,160);w(128+60,4);w(128+64,16);w(128+160,0x44332211);
 auto tls=load_vita(elf).tls;if(tls.address!=0x810000a0||tls.memorySize!=16||tls.initial!=std::vector<uint8_t>{0x11,0x22,0x33,0x44})return 4;
 w(128+60,17);try{load_vita(elf);return 5;}catch(const std::exception&){}
 elf=saved;w(80,3);try{load_vita(elf);return 6;}catch(const std::exception&){}
 elf=saved;w(68,257);try{load_vita(elf);return 7;}catch(const std::exception&){}
 // Independently specified Thumb-2 BL halfwords: positive/negative displacement.
 // SCE explicit addend includes the Thumb PC bias (-4) and may carry bit 0.
 elf=saved;w(100,48);w(104,48);
 w(128+192,0xf800f000);w(128+196,0xf800f000);
 w(408,10u<<8);w(412,0xdd);w(416,192);
 w(420,10u<<8);w(424,0x9d);w(428,196);
 auto thumb=load_vita(elf);
 if(thumb.image.read32(0x810000c0)!=0xf80ef000u||thumb.image.read32(0x810000c4)!=0xffecf7ffu)return 8;
 // Reject out-of-range and unsupported opcode rather than emit corrupted code.
 auto thumbSaved=elf;w(408,(10u<<8)|(15u<<4));w(412,0x83000000);
 try{load_vita(elf);return 9;}catch(const std::exception&){}
 elf=thumbSaved;w(128+192,0xe800f000);
 try{load_vita(elf);return 10;}catch(const std::exception&){}
 elf=thumbSaved;w(416,193);
 try{load_vita(elf);return 11;}catch(const std::exception&){}
 std::cout<<"Thumb BL SCE relocation positive, negative and invalid cases verified\n";
 std::cout<<"Vita module, SCE RELA, import NID and plaintext SELF verified\n";
}
