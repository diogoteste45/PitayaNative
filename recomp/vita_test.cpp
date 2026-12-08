#include "vita.hpp"
#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <zlib.h>
#include "cfg.hpp"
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
 // Construct a zlib-compressed plaintext SELF PT_LOAD with the same data.
 auto compressed=self;std::vector<uint8_t> packed(compressBound(256));uLongf packedSize=packed.size();
 if(compress2(packed.data(),&packedSize,elf.data()+128,256,Z_BEST_SPEED)!=Z_OK)return 20;
 if(packedSize>256)return 21;
 std::copy_n(packed.begin(),packedSize,compressed.begin()+384);
 write(compressed,264,packedSize,8);write(compressed,272,2,8);
 auto z=load_vita(compressed);if(z.image.read32(0x810000e0)!=0xe12fff1e||z.symbols.size()!=1)return 22;
 auto malformed=compressed;write(malformed,264,packedSize-1,8);try{load_vita(malformed);return 23;}catch(const std::exception&){}
 malformed=compressed;write(malformed,264,packedSize+1,8);try{load_vita(malformed);return 24;}catch(const std::exception&){}
 write(self,280,1,8);try{load_vita(self);return 3;}catch(const std::exception&){} 
 // TLS template with 4 initialized bytes and 12 zero-fill bytes.
 auto saved=elf;w(128+56,160);w(128+60,4);w(128+64,16);w(128+160,0x44332211);
 auto tls=load_vita(elf).tls;if(tls.address!=0x810000a0||tls.memorySize!=16||tls.initial!=std::vector<uint8_t>{0x11,0x22,0x33,0x44})return 4;
 // Original TLS export record, one symbol at offset 4 within the 16-byte template.
 auto tlsSaved=elf;
 w(128+36,176);w(128+40,208);w(128+176,32);w(128+184,1u<<16);w(128+188,0x00000101u);w(128+192,0x11223344);
 w(128+208,0x55667788);w(128+212,4);
 w(100,48);w(104,48);
 w(408,2u<<8);w(412,208);w(416,200);w(420,2u<<8);w(424,212);w(428,204);
 auto exported=load_vita(elf);
 if(exported.exportHashRecords!=1||exported.tlsExportCount!=1||exported.tlsExports.size()!=1||exported.tlsExports[0].library!=0x11223344||exported.tlsExports[0].nid!=0x55667788||exported.tlsExports[0].offset!=4)return 40;
 // Hash metadata with zero TLS symbols must not create fake TLS exports.
 auto hashFixture=elf;w(128+184,0);auto hashOnly=load_vita(elf);if(hashOnly.tlsExportCount||hashOnly.exportHashRecords!=1)return 43;
 elf=hashFixture;
 w(128+212,16);try{load_vita(elf);return 41;}catch(const std::exception&){}
 auto inspected=load_vita(elf,0x81000000,false,true);if(inspected.tlsExportCount!=1||!inspected.tlsExports.empty())return 42;
 elf=tlsSaved;
 w(128+60,17);try{load_vita(elf);return 5;}catch(const std::exception&){} 
 elf=saved;w(128+56,252);w(128+60,4);w(128+64,16);try{load_vita(elf);return 25;}catch(const std::exception&){}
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
 // Original mixed compact fixture: base, three MOVW/T forms, seven word rebases.
 // Old segment VA is deliberately different from the relocated runtime base.
 elf=saved;w(60,0x10000000);w(100,80);w(104,80);
 w(408,2u<<8);w(412,0x20);w(416,148); // fmt 0 cursor
 w(420,3u|(4u<<9)|(4u<<27));w(424,0x1234); // fmt 3 ARM pair
 w(428,4u|(8u<<4)|(4u<<27)); // fmt 4 repeat pair
 w(432,5u|(8u<<4)|(4u<<13)|(8u<<18)|(4u<<27)); // fmt 5 two pairs
 w(436,6u|(8u<<4)); // fmt 6 byte delta
 w(440,7u|((1u|(1u<<7))<<4));
 w(444,8u|((1u|(1u<<4))<<4));
 w(448,9u|((1u|(1u<<2))<<4));
 w(452,(43u<<8)|(44u<<20)|(4u<<27));w(456,0x1234);w(460,212);
 for(unsigned off:{152u,160u,168u,176u,212u}){w(128+off,0xe3000000);w(128+off+4,0xe3400000);}
 for(unsigned off=184;off<=208;off+=4)w(128+off,0x10000000u+off-160);
 auto compact=load_vita(elf);
 for(unsigned off:{152u,160u,168u,176u,212u})if(compact.image.read32(0x81000000u+off)!=0xe3010234u||compact.image.read32(0x81000000u+off+4)!=0xe3480100u)return 12;
 for(unsigned off=184;off<=208;off+=4)if(compact.image.read32(0x81000000u+off)!=0x81000000u+off-160)return 13;
 auto compactSaved=elf;
 w(420,3u|(0x3ffffu<<9)|(4u<<27));try{load_vita(elf);return 14;}catch(const std::exception&){}
 elf=compactSaved;w(128+184,0xdeadbeef);try{load_vita(elf);return 15;}catch(const std::exception&){}
 elf=compactSaved;w(384,4);try{load_vita(elf);return 16;}catch(const std::exception&){}
 elf=compactSaved;w(448,15);try{load_vita(elf);return 17;}catch(const std::exception& e){if(std::string(e.what()).find("type 15 at byte 64")==std::string::npos)return 18;}
 elf=compactSaved;w(100,39);try{load_vita(elf);return 19;}catch(const std::exception&){}
 std::cout<<"Original SCE compact record formats 3 through 9 and malformed inputs verified\n";
 // Explicit addends for independent narrow data and PC-relative instruction fixtures.
 elf=saved;w(100,120);w(104,120);w(128+148,0x11223344);
 w(128+192,0xb800f000);w(128+196,0xe3000000);w(128+200,0xe3400000);
 w(128+204,0x0000f240);w(128+208,0x0000f2c0);w(128+212,0x80000000);
 unsigned at=408;
 auto record=[&](uint32_t code,uint32_t value,uint32_t offset){w(at,(code<<8)|(15u<<4));w(at+4,value);w(at+8,offset);at+=12;};
 record(5,0xbeef,148);record(8,0x7f,150);record(30,0x810000dc,192);
 record(45,0x810000c4+0x12345678u,196);record(46,0x810000c8+0x12345678u,200);
 record(49,0x810000cc+0x12345678u,204);record(50,0x810000d0+0x12345678u,208);record(42,0x810001d4,212);
 auto rel=load_vita(elf);
 for(auto [off,val]:std::initializer_list<std::pair<unsigned,uint32_t>>{{148,0x117fbeef},{192,0xb80ef000},{196,0xe3050678},{200,0xe3410234},{204,0x6078f245},{208,0x2034f2c1},{212,0x80000100}})
   if(rel.image.read32(0x81000000u+off)!=val)return 26;
 auto relativeSaved=elf;w(412,0x10000);try{load_vita(elf);return 27;}catch(const std::exception&){}
 elf=relativeSaved;w(128+192,0xf800f000);try{load_vita(elf);return 28;}catch(const std::exception&){}
 elf=relativeSaved;w(128+196,0xe1a00000);try{load_vita(elf);return 29;}catch(const std::exception&){}
 elf=relativeSaved;w(496,0x010000d4);try{load_vita(elf);return 30;}catch(const std::exception&){}
 std::cout<<"ABS16/ABS8, Thumb B.W, ARM/Thumb PC-relative MOVW/MOVT and PREL31 range checks verified\n";
 std::cout<<"Vita module, SCE RELA, import NID and plaintext SELF verified\n";
}
