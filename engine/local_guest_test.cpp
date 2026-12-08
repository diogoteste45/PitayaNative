#include "local_guest.hpp"
#include <iostream>
#include <array>
#include <string_view>
using namespace pitaya;
using namespace pitaya::engine;
int main(){
 VitaModule m;m.image.entry=0x1000;
 // ARM mov r0,#42; push {r0,lr}; mov r0,#0; pop {r0,pc}.
 m.image.regions.push_back({0x1000,5,{0x2a,0x00,0xa0,0xe3,0x01,0x40,0x2d,0xe9,0x00,0x00,0xa0,0xe3,0x01,0x80,0xbd,0xe8}});
 // Thumb movs r0,#7; adds r0,#5; bx lr.
 m.image.regions.push_back({0x2000,5,{0x07,0x20,0x05,0x30,0x70,0x47}});
 // ARM MRC p15,0,r0,c13,c0,3; ldr r0,[r0]; bx lr.
 m.image.regions.push_back({0x3000,5,{0x70,0x0f,0x1d,0xee,0x00,0x00,0x90,0xe5,0x1e,0xff,0x2f,0xe1}});
 // Thumb CMP; ITE EQ; MOV r0,#1; MOV r0,#2; BX LR.
 m.image.regions.push_back({0x7000,5,{0x00,0x28,0x0c,0xbf,0x01,0x20,0x02,0x20,0x70,0x47}});
 m.tls.memorySize=16;m.tls.initial={0x34,0x12,0,0};
 VitaModule provider;provider.tls.memorySize=16;provider.tls.initial={0x78,0x56,0,0};
 provider.tlsExportCount=1;provider.tlsExports.push_back({0x1111,0x2222,0});
 // Worker: MRC r1, read its module template, store argument, return previous value.
 provider.image.regions.push_back({0x8000,5,{0x70,0x1f,0x1d,0xee,0x00,0x20,0x91,0xe5,0x00,0x00,0x81,0xe5,0x02,0x00,0xa0,0xe1,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0x4000,5,{0xf0,0x00,0xf0,0xe7}});
 // Thumb NOP; NOP.W; DMB SY; MOVS r0,#9; BX LR.
 m.image.regions.push_back({0x9000,5,{0x00,0xbf,0xaf,0xf3,0x00,0x80,0xbf,0xf3,0x5f,0x8f,0x09,0x20,0x70,0x47}});
 // Thumb TBH [PC,r0,LSL #1], two entries, two independent targets.
 m.image.regions.push_back({0xa000,5,{0xdf,0xe8,0x10,0xf0,0x02,0x00,0x04,0x00,0x0b,0x20,0x70,0x47,0x16,0x20,0x70,0x47}});
 m.image.regions.push_back({0xb000,5,{0x00,0xbe}});
 // CMP r0,#0; SUBSNE r0,r0,#1; BX LR.
 m.image.regions.push_back({0xe000,5,{0x00,0x00,0x50,0xe3,0x01,0x00,0x50,0x12,0x1e,0xff,0x2f,0xe1}});
 // SUBS r0,r0,r0,LSL #1; BX LR.
 m.image.regions.push_back({0xe100,5,{0x80,0x00,0x50,0xe0,0x1e,0xff,0x2f,0xe1}});
 // SUB pc,lr,#0 versus privileged SUBS pc,lr,#0.
 m.image.regions.push_back({0xe200,5,{0x00,0xf0,0x4e,0xe2}});
 m.image.regions.push_back({0xe300,5,{0x00,0xf0,0x5e,0xe2}});
 // Independent A32 and T32 exclusive sequences and T16 high ADD.
 m.image.regions.push_back({0xe400,5,{0x9f,0x1f,0x90,0xe1,0x01,0x10,0x81,0xe2,0x91,0x2f,0x80,0xe1,0x02,0x00,0xa0,0xe1,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0xe500,5,{0x9f,0x1f,0x90,0xe1,0x1f,0xf0,0x7f,0xf5,0x91,0x2f,0x80,0xe1,0x02,0x00,0xa0,0xe1,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0xe600,5,{0x50,0xe8,0x00,0x1f,0x01,0x31,0x40,0xe8,0x00,0x12,0x10,0x46,0x70,0x47}});
 m.image.regions.push_back({0xe702,5,{0x79,0x44,0x08,0x46,0x70,0x47}});
 // T32 STRD r1,r3,[r0,#4]!; LDRD r2,r4,[r0],#8; BX LR.
 m.image.regions.push_back({0xe800,5,{0xe0,0xe9,0x01,0x13,0xf0,0xe8,0x02,0x24,0x70,0x47}});
 // A32 STRD r2,r3,[r0,#4]; LDRD r4,r5,[r0,#4]; BX LR.
 m.image.regions.push_back({0xe900,5,{0xf4,0x20,0xc0,0xe1,0xd4,0x40,0xc0,0xe1,0x1e,0xff,0x2f,0xe1}});
 // A32 STRD r2,r3,[r0,r1]; LDRD r4,r5,[r0,r1]; BX LR.
 m.image.regions.push_back({0xea00,5,{0xf1,0x20,0x80,0xe1,0xd1,0x40,0x80,0xe1,0x1e,0xff,0x2f,0xe1}});
 // T32 STRD r1,r3,[r0,#4]; LDRD r2,r4,[r0,#4]; BX LR.
 m.image.regions.push_back({0xeb00,5,{0xc0,0xe9,0x01,0x13,0xd0,0xe9,0x01,0x24,0x70,0x47}});
 // T16 extend and reverse instructions; independent entry for each.
 m.image.regions.push_back({0xec00,5,{0xc0,0xb2,0x70,0x47,0x80,0xb2,0x70,0x47,0x40,0xb2,0x70,0x47,0x00,0xb2,0x70,0x47,0x00,0xba,0x70,0x47,0x40,0xba,0x70,0x47,0xc0,0xba,0x70,0x47}});
 // A32 UXTB r0,r0,ROR #8; BX LR.
 m.image.regions.push_back({0xed00,5,{0x70,0x04,0xef,0xe6,0x1e,0xff,0x2f,0xe1}});
 // T16 LSLS #1, LSRS #32, ASRS #32, RORS r0,r1, ADCS r0,r1.
 m.image.regions.push_back({0xee00,5,{0x40,0x00,0x70,0x47,0x00,0x08,0x70,0x47,0x00,0x10,0x70,0x47,0xc8,0x41,0x70,0x47,0x48,0x41,0x70,0x47}});
 // Original synthetic main process parameter v5 with a distinct libc block.
 {std::vector<uint8_t> data(128);auto put=[&](unsigned off,uint32_t v){for(unsigned i=0;i<4;++i)data[off+i]=uint8_t(v>>(8*i));};
 put(0,0x30);put(4,0x32505350);put(8,5);put(44,0xf040);put(64,0x34);
 m.image.regions.push_back({0xf000,6,std::move(data)});
 m.symbols.push_back({0,0x70fba1e7,0xf000,false,true});}
 // T32 STR r1,[r0,#-4]!; LDR r2,[r0],#4; BX LR.
 m.image.regions.push_back({0x11000,5,{0x40,0xf8,0x04,0x1d,0x50,0xf8,0x04,0x2b,0x70,0x47}});
 // A32 STMIA r0!,{r1,r2}; LDMDB r0!,{r3,r4}; BX LR.
 m.image.regions.push_back({0x11100,5,{0x06,0x00,0xa0,0xe8,0x18,0x00,0x30,0xe9,0x1e,0xff,0x2f,0xe1}});
 // Reuse the project's original AOT VFP fixture to check local parity.
 {Region region{0x11300,5,{}};for(uint16_t h:{0xeeb7,0x0a00,0xeef8,0x0a00,0xef87,0x2f58,0xed2d,0x0b08,0xeeb0,0x0a08,0xef80,0x2f50,0xecbd,0x0b08,0xee10,0x0a10,0xee10,0x1a90,0xee12,0x2a10,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 // Thumb VMOV s0,r0; VMOV r1,s0; VMOV s1,r2; VMOV r3,s1; BX LR.
 {Region region{0x11400,5,{}};for(uint16_t h:{0xee00,0x0a10,0xee10,0x1a10,0xee00,0x2a90,0xee10,0x3a90,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 // Original assembled Thumb fixture: broadcast core and vector-lane values,
 // full-list NEON load/store with post-index, and overlapping logical ops.
 {Region region{0x11500,5,{}};for(uint16_t h:{0xeee0,0x1b10,0xee82,0x2b30,0xeea4,0x3b10,0xf900,0x0a0d,0xf900,0x274d,0xf900,0x4a8d,0xf924,0x6a0d,0xffb7,0x8c06,0xff08,0x9118,0xffb0,0xa589,0xef28,0xb119,0xef08,0xc11a,0xef1a,0xd118,0xf900,0x820d,0xf900,0xca0d,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 // Independently assembled synthetic pairs: D0, D19, S4/S5, S7/S8.
 {Region region{0x11600,5,{}};for(uint16_t h:{0xec42,0x1b10,0xec54,0x3b10,0xec46,0x5b33,0xec58,0x7b33,0xec42,0x1a12,0xec54,0x3a12,0xec46,0x5a33,0xec58,0x7a33,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 // ARM and Thumb prefetch hints against an unmapped address; no architectural fault.
 m.image.regions.push_back({0x11700,5,{0x00,0xf0,0xd0,0xf5,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0x11800,5,{0x90,0xf8,0x00,0xf0,0x70,0x47}});
 // Independently assembled Thumb VFP IA/DB lists and A32 upper D registers.
 {Region region{0x11900,5,{}};for(uint16_t h:{0xecb0,0x0b04,0xeca1,0x0b04,0xf101,0x0110,0xed30,0x2a04,0xed21,0x2a04,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 m.image.regions.push_back({0x11a00,5,{0x04,0x0b,0xd0,0xec,0x04,0x0b,0xc1,0xec,0x1e,0xff,0x2f,0xe1}});
 // VFP signed/unsigned conversions, NaN/saturation and overlapping NEON lanes.
 {Region region{0x11b00,5,{}};for(uint16_t h:{0xee00,0x0a10,0xeeb8,0x0a40,0xee10,0x1a10,0xee00,0x2a90,0xeef8,0x0ae0,0xee10,0x3a90,0xee01,0x4a10,0xeebc,0x1ac1,0xee11,0x5a10,0xee01,0x6a90,0xeefd,0x1ae1,0xee11,0x7a90,0xee02,0x0a10,0xeeb8,0x3b42,0xeebc,0x2bc3,0xee12,0x8a10,0xee02,0x6a10,0xeeb7,0x3ac2,0xeeb7,0x2bc3,0xee12,0x9a10,0xeea8,0x2b10,0xffbb,0x86c8,0xffbb,0x87c8,0xf90a,0x8a8f,0x4770}){region.data.push_back(uint8_t(h));region.data.push_back(uint8_t(h>>8));}m.image.regions.push_back(std::move(region));}
 // Independent ARM allocation/free callbacks: return userData and record size/pointer.
 m.image.regions.push_back({0x11c00,5,{0x00,0x10,0x80,0xe5,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0x11d00,5,{0x04,0x10,0x80,0xe5,0x1e,0xff,0x2f,0xe1}});
 m.image.regions.push_back({0x5000,5,{0,0,0,0}});
 m.symbols.push_back({0x1234,0xdeadbeef,0x5000,true,false});
 m.image.regions.push_back({0x11200,5,{0,0,0,0}});
 m.symbols.push_back({0x5e8d0e22,0x0c8a38e1,0x11200,true,false});
 m.image.regions.push_back({0xc000,6,std::vector<uint8_t>(4)});
 Nid guard{0xcae9ace6,0x93b8aa67,0xc000,true,true};guard.dataRefsValid=true;guard.dataRefs={{0xc000,2,0}};m.symbols.push_back(guard);
 m.image.regions.push_back({0xd000,6,std::vector<uint8_t>(4)});
 Nid capture{0x447f047d,0x936a5f31,0xd000,true,true};capture.dataRefsValid=true;capture.dataRefs={{0xd000,2,0}};m.symbols.push_back(capture);
 LocalGuest guest(link_modules({std::move(m),std::move(provider)}));
 if(guest.module.tlsExports.size()!=1||guest.module.tlsExports[0].offset!=16)return 15;
 Bridge b([](const std::string& s){std::cout<<s<<"\n";});guest.attach(b);
 auto guardAddr=guest.module.stackGuardAddress;if(!guardAddr||guest.module.image.read32(0xc000)!=guardAddr)return 18;
 auto value=b.kernel.memory.view(guardAddr,4);if(!(value[0]|value[1]|value[2]|value[3]))return 19;
 auto readWord=[&](uint32_t p){auto bytes=b.kernel.memory.view(p,4);uint32_t word=0;for(unsigned i=0;i<4;++i)word|=uint32_t(bytes[i])<<(8*i);return word;};
 // Real 128 MiB game-sized kernel memblock, including alignment, writable
 // first/last bytes, release, and zeroed reallocation.
 {constexpr uint32_t size=128u*1024*1024;
 auto output=b.kernel.memory.allocate(4,4);uint32_t regs[16]{};
 auto invoke=[&](uint32_t nid){return Bridge::call(&b,0x37fe725a,nid,regs,guest.memory.data(),guest.base,guest.memory.size());};
 auto alloc=[&](){regs[0]=0;regs[1]=0x0c20d060;regs[2]=size;regs[3]=0;if(invoke(0xb9d5ebde)||int32_t(regs[0])<=0)return uint32_t(0);return regs[0];};
 auto address=[&](uint32_t uid){regs[0]=uid;regs[1]=output;if(invoke(0xb8ef5818)||regs[0])return uint32_t(0);return readWord(output);};
 auto uid=alloc(),addr=address(uid);if(!uid||!addr||addr%4096)return 70;
 auto mem=b.kernel.memory.view(addr,size);if(mem.front()||mem.back())return 71;mem.front()=0xa5;mem.back()=0x5a;
 regs[0]=uid;if(invoke(0xa91e15ee)||regs[0])return 72;
 uid=alloc();auto next=address(uid);if(!uid||next!=addr)return 73;
 auto zero=b.kernel.memory.view(next,size);if(zero.front()||zero.back())return 74;
 regs[0]=uid;if(invoke(0xa91e15ee)||regs[0])return 75;
 }
 if(readWord(0xd000)!=guest.module.perfCapturePointer||readWord(readWord(0xd000))!=guest.module.perfCapturePointer+4||readWord(readWord(readWord(0xd000)))!=0)return 20;
 auto run=[&](uint32_t start,int expected,uint32_t value,uint32_t fault=0,uint32_t arg=0){
   uint32_t r[16]{},f=0;r[0]=arg;r[13]=guest.base+uint32_t(guest.memory.size())-16;r[14]=0xffffffffu;
   int status=b.execute(r,&f,64,start);
   if(status!=expected||r[0]!=value||(fault&&r[15]!=fault)){std::cerr<<"start="<<std::hex<<start<<" status="<<std::dec<<status<<" r0="<<r[0]<<" pc="<<std::hex<<r[15]<<"\n";return false;}return true;
 };
 if(!run(0,0,42)||guest.covered_main_bytes()!=16)return 1;
 if(!run(0,0,42)||guest.covered_main_bytes()!=16)return 21;
 if(!run(0x2001,0,12)||guest.covered_main_bytes()!=22)return 2;
 if(!run(0x3000,0,0x1234))return 3;
 if(!run(0x4000,-7,0,0x4000))return 4;
 if(!run(0x5000,-6,0,0x5000))return 5;
 if(!run(0x6000,-3,0,0x6000))return 6;
 if(!run(0x7001,0,1)||!run(0x7001,0,2,0,9))return 7;
 if(!run(0x9001,0,9)||!run(0xa001,0,11)||!run(0xa001,0,22,0,1)||!run(0xb001,-9,0,0xb001))return 17;
 if(!run(0xe000,0,0,0,0)||!run(0xe000,0,4,0,5)||!run(0xe200,0,7,0,7)||!run(0xe300,-7,0,0xe300))return 22;
 {uint32_t regs[16]{},flags=0;regs[0]=1;regs[14]=0xffffffffu;if(b.execute(regs,&flags,64,0xe100)||regs[0]!=0xffffffffu||(flags&0xf0000000u)!=0x80000000u)return 23;}
 auto exclusiveData=b.kernel.memory.allocate(4,4);
 auto cell=b.kernel.memory.view(exclusiveData,4);cell[0]=10;
 if(!run(0xe400,0,0,0,exclusiveData)||readWord(exclusiveData)!=11)return 28;
 if(!run(0xe500,0,1,0,exclusiveData)||readWord(exclusiveData)!=11)return 29;
 if(!run(0xe601,0,0,0,exclusiveData)||readWord(exclusiveData)!=12)return 30;
 if(!run(0xe400,-2,exclusiveData+1,0xe400,exclusiveData+1))return 31;
 if(!run(0xe703,0,0xe706))return 32;
 if(!run(0xec01,0,0x80,0,0x1234ff80)||!run(0xec05,0,0xff80,0,0x1234ff80)||!run(0xec09,0,0xffffff80,0,0x1234ff80)||!run(0xec0d,0,0xffffff80,0,0x1234ff80))return 38;
 if(!run(0xec11,0,0x78563412,0,0x12345678)||!run(0xec15,0,0x34127856,0,0x12345678)||!run(0xec19,0,0xffff8034,0,0x12343480)||!run(0xed00,0,0x56,0,0x12345678))return 39;
 {auto checkShift=[&](uint32_t start,uint32_t x,uint32_t y,uint32_t initial,uint32_t expected,uint32_t flagsExpected){uint32_t regs[16]{},flags=initial;regs[0]=x;regs[1]=y;regs[14]=0xffffffffu;return !b.execute(regs,&flags,64,start)&&regs[0]==expected&&(flags&0xf0000000u)==flagsExpected;};
 if(!checkShift(0xee01,0x80000000,0,0,0,0x60000000)||!checkShift(0xee05,0x80000000,0,0,0,0x60000000)||!checkShift(0xee09,0x80000000,0,0,0xffffffffu,0xa0000000))return 40;
 if(!checkShift(0xee0d,0x80000001,32,0,0x80000001,0xa0000000)||!checkShift(0xee11,0xffffffffu,0,0x20000000,0,0x60000000))return 41;}
 {auto ptr=b.kernel.memory.allocate(16,4);uint32_t regs[16]{},flags=0x20000000;regs[0]=ptr+4;regs[1]=0x12345678;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,64,0x11001)||regs[0]!=ptr+4||regs[2]!=regs[1]||readWord(ptr)!=regs[1]||flags!=0x20000000)return 54;
 regs[0]=ptr;regs[1]=0x12345678;regs[2]=0xaabbccdd;
 if(b.execute(regs,&flags,64,0x11100)||regs[0]!=ptr||regs[3]!=regs[1]||regs[4]!=regs[2]||readWord(ptr+4)!=regs[2])return 55;}
 {uint32_t regs[16]{},flags=0;regs[14]=0xffffffffu;
 auto status=b.execute(regs,&flags,64,0x11200);
 if(status!=2||!Bridge::initializer_completed(status,regs[0]))return 56;
 regs[0]=3;status=b.execute(regs,&flags,64,0x11200);
 if(status!=2||Bridge::initializer_completed(status,regs[0])||Bridge::initializer_completed(1,0))return 57;
 if(b.execute(regs,&flags,64,0x5000)!=-6||Bridge::initializer_completed(2,0))return 58;}
 // Scalar and vector immediates alias S/D/Q views, VFP stack preserves
 // the complete register list, core moves return exact bit patterns.
 {auto sp=b.kernel.memory.allocate(64,8)+64;uint32_t regs[16]{},flags=0x60000000;regs[13]=sp;regs[14]=0xffffffffu;
 auto status=b.execute(regs,&flags,128,0x11301);
 if(status||regs[0]!=0x3f800000u||regs[1]!=0xc0000000u||regs[2]!=0x3fc00000u||regs[13]!=sp||flags!=0x60000000)return 59;}
 {uint32_t regs[16]{},flags=0x80000000;regs[0]=0x3f333333;regs[2]=0x7fc12345;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,64,0x11401)||regs[1]!=regs[0]||regs[3]!=regs[2]||flags!=0x80000000)return 60;}
 {auto out=b.kernel.memory.allocate(88,16),in=b.kernel.memory.allocate(16,16);
 auto source=b.kernel.memory.view(in,16);for(unsigned i=0;i<16;++i)source[i]=uint8_t(0x30+i);
 uint32_t regs[16]{},flags=0x60000000;regs[0]=out;regs[1]=0x123456a5;regs[2]=0x8765abcd;regs[3]=0x76543210;regs[4]=in;regs[14]=0xffffffffu;
 auto status=b.execute(regs,&flags,128,0x11501);
 if(status||regs[0]!=out+88||regs[4]!=in+16||flags!=0x60000000)return 61;
 auto data=b.kernel.memory.view(out,88);
 for(unsigned i=0;i<88;++i){
   uint8_t expected=i<16?0xa5:i<24?(i%2?0xab:0xcd):i<40?uint8_t(regs[3]>>(8*(i%4))):i<48?0x33:i<56?0:i<64?0xff:i<80?0x33:0xcc;
   if(data[i]!=expected)return 62;
 }}
 {uint32_t regs[16]{},flags=0x90000000;regs[1]=0x89abcdefu;regs[2]=0x76543210u;regs[5]=0x7fc12345u;regs[6]=0x80000000u;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,128,0x11601)||regs[3]!=regs[1]||regs[4]!=regs[2]||regs[7]!=regs[5]||regs[8]!=regs[6]||flags!=0x90000000)return 63;}
 for(auto pc:{0x11700u,0x11801u}){
   uint32_t regs[16]{},flags=0x90000000;regs[0]=0xfffffff0;regs[14]=0xffffffffu;
   if(b.execute(regs,&flags,16,pc)||regs[0]!=0xfffffff0||flags!=0x90000000)return 64;
 }
 {auto in=b.kernel.memory.allocate(16,8),out=b.kernel.memory.allocate(48,8);
 auto src=b.kernel.memory.view(in,16);for(unsigned i=0;i<16;++i)src[i]=uint8_t(0x80+i);
 uint32_t regs[16]{},flags=0x90000000;regs[0]=in;regs[1]=out;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,64,0x11901)||regs[0]!=in||regs[1]!=out+16||flags!=0x90000000)return 65;
 regs[0]=in;regs[1]=out+32;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,64,0x11a00)||regs[0]!=in||regs[1]!=out+32||flags!=0x90000000)return 66;
 auto dest=b.kernel.memory.view(out,48);for(unsigned i=0;i<48;++i)if(dest[i]!=src[i%16])return 67;
 }
 {auto out=b.kernel.memory.allocate(16,16);
 uint32_t regs[16]{},flags=0x90000000;regs[0]=42;regs[2]=UINT32_MAX;regs[4]=0x7fc12345u;regs[6]=0xc0600000u;regs[10]=out;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,128,0x11b01)||regs[1]!=0x42280000u||regs[3]!=0xbf800000u||regs[5]||regs[7]!=0xfffffffdu||regs[8]!=42||regs[9]!=regs[6]||flags!=0x90000000)return 68;
 auto result=b.kernel.memory.view(out,16);for(auto x:result)if(x!=0xff)return 69;
 }
 // AppUtil cold-boot lifecycle, invalid inputs, preferences and shutdown.
 {namespace fs=std::filesystem;auto root=fs::temp_directory_path()/("pitaya-apputil-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 struct Cleanup {fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{root};
 fs::create_directories(root/"app");fs::create_directories(root/"save");
 b.kernel.mount(root/"app",root/"save","TEST00001");
 auto init=b.kernel.memory.allocate(64,4),boot=b.kernel.memory.allocate(40,4),out=b.kernel.memory.allocate(32,4);
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(b.kernel.imports.invoke(nid,args));};
 if(invoke(0x5dfb9ca0,{1,out,0,0})!=0x80100601u)return 76;
 if(invoke(0xdaffe671,{0,boot,0,0})!=0x80100600u)return 77;
 if(invoke(0xdaffe671,{init,boot,0,0})||invoke(0xdaffe671,{init,boot,0,0})!=0x80100603u)return 78;
 if(invoke(0x5dfb9ca0,{1,out,0,0})||readWord(out)!=1)return 79;
 if(invoke(0x5dfb9ca0,{3,out,0,0})!=0x80100600u||readWord(out)!=1)return 80;
 if(invoke(0x6e6aa267,{3,out,6,0})!=0x80100600u||invoke(0x6e6aa267,{3,out,32,0}))return 81;
 auto str=b.kernel.memory.view(out,7);const char expected[]="Player";if(!std::equal(str.begin(),str.end(),expected))return 82;
 if(invoke(0xb220b00b,{})||invoke(0xb220b00b,{})!=0x80100601u||invoke(0xdaffe671,{init,boot,0,0}))return 83;
 if(invoke(0xb220b00b,{}))return 84;
 }
 // Module reference counts and offline NP state; never manufacture an account.
 {auto out=b.kernel.memory.allocate(36,4),region=b.kernel.memory.allocate(4,4),config=b.kernel.memory.allocate(12,4);
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(b.kernel.imports.invoke(nid,args));};
 if(invoke(0x79a0160a,{0,0,0,0})!=0x805a1000u||invoke(0x79a0160a,{0x55,0,0,0})!=0x805a10ffu)return 85;
 if(invoke(0x53099b7a,{0x15,0,0,0})!=0x805a1001u||invoke(0x04d9f484,{config,0,0,0})!=0x80550002u)return 86;
 if(invoke(0x79a0160a,{0x15,0,0,0})||invoke(0x79a0160a,{0x15,0,0,0})||invoke(0x53099b7a,{0x15,0,0,0}))return 87;
 if(invoke(0x04d9f484,{config,0,0,0})||invoke(0x04d9f484,{config,0,0,0})!=0x80550001u)return 88;
 if(invoke(0x54060df6,{out,0,0,0})||readWord(out)!=1)return 89;
 if(invoke(0x3c94b4b4,{out,0,0,0})!=0x80550509u||readWord(out)!=1||invoke(0xfe835967,{region,out,0,0})!=0x80550509u)return 90;
 if(invoke(0x31d87805,{0x15,0,0,0})||invoke(0x31d87805,{0x15,0,0,0})!=0x805a10ffu)return 91;
 if(invoke(0x19e40ae1,{})||invoke(0x31d87805,{0x15,0,0,0})||invoke(0x53099b7a,{0x15,0,0,0})!=0x805a1001u)return 92;
 if(invoke(0x54060df6,{out,0,0,0})!=0x80550502u)return 93;
 }
 // GXM real configuration shape: two pending swaps, guest callback and
 // four-byte data, default parameter buffer; no callback execution claimed.
 {auto& kernel=b.kernel;auto params=kernel.memory.allocate(20,4),out=kernel.memory.allocate(4,4);
 auto data=kernel.memory.allocate(3*4096,4096);
 auto put=[&](uint32_t p,uint32_t v){auto dst=kernel.memory.view(p,4);for(unsigned i=0;i<4;++i)dst[i]=uint8_t(v>>(8*i));};
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(kernel.imports.invoke(nid,args));};
 put(params+4,2);put(params+8,0x2001);put(params+12,4);put(params+16,0x1000000);
 if(invoke(0xb0f1e4ec,{params,0,0,0})||invoke(0xb0f1e4ec,{params,0,0,0})!=0x805b0001u)return 94;
 if(invoke(0xc61e34fc,{data,4096,3,0})||invoke(0xc61e34fc,{data,4096,3,0})!=0x805b0003u)return 95;
 if(invoke(0xc61e34fc,{data+1,4096,1,0})!=0x805b0005u||invoke(0xc61e34fc,{data+8192,8192,1,0})!=0x805b0004u)return 96;
 if(invoke(0xfa437510,{data+4096,4096,out,0}))return 97;auto first=readWord(out);
 if(invoke(0xfa437510,{data+8192,4096,out,0})||readWord(out)!=first+4096)return 98;
 if(invoke(0x008402c6,{data+4096,4096,out,0})||!readWord(out))return 99;
 if(invoke(0xb627de66,{})!=0x805b0009u)return 100;
 if(invoke(0x828c68e8,{data,0,0,0})||invoke(0x828c68e8,{data,0,0,0})!=0x805b0004u||
    invoke(0x099134f5,{data+4096,0,0,0})||invoke(0x099134f5,{data+8192,0,0,0})||invoke(0x80ccedbb,{data+4096,0,0,0}))return 101;
 if(invoke(0xb627de66,{}))return 102;kernel.memory.release(data);
 put(params+4,16);put(params+12,64);if(invoke(0xb0f1e4ec,{params,0,0,0})!=0x805b0003u)return 103;
 }
 // Two padded 960x544 color surfaces with distinct GPU memory, no fake frame.
 {auto& k=b.kernel;auto params=k.memory.allocate(20,4),s0=k.memory.allocate(48,4),s1=k.memory.allocate(48,4);
 constexpr unsigned stride=1024,height=544,bytes=stride*height*4;
 auto p0=k.memory.allocate(bytes,4096),p1=k.memory.allocate(bytes,4096);
 auto put=[&](uint32_t p,uint32_t v){auto dst=k.memory.view(p,4);for(unsigned i=0;i<4;++i)dst[i]=uint8_t(v>>(8*i));};
 auto invoke=[&](uint32_t nid,std::array<uint32_t,9> args){return uint32_t(k.imports.invoke(nid,args));};
 put(params+4,2);put(params+16,0x1000000);
 if(invoke(0xb0f1e4ec,{params}))return 104;
 if(invoke(0xc61e34fc,{p0,bytes,3})||invoke(0xc61e34fc,{p1,bytes,3}))return 105;
 auto create=[&](uint32_t s,uint32_t p,uint32_t pitch){return invoke(0xed0f6e25,{s,0,0,0,0,960,544,pitch,p});};
 if(create(s0,p0,stride)||create(s1,p1,stride))return 106;
 if(create(s0,p0,952)!=0x805b0003u||create(s0,p0,1023)!=0x805b0005u||
    create(s0,p0+4096,stride)!=0x805b0004u)return 107;
 if(k.display.frames.load()!=0)return 108;
 if(invoke(0x828c68e8,{p0})||invoke(0x828c68e8,{p1})||invoke(0xb627de66,{}))return 109;
 k.memory.release(p0);k.memory.release(p1);
 }
 // Packed/tiled depth surface setup and validation, not a rendered frame.
 {auto& k=b.kernel;auto params=k.memory.allocate(20,4),desc=k.memory.allocate(20,4);
 constexpr unsigned stride=960,height=544,bytes=stride*height*4;auto data=k.memory.allocate(bytes,4096);
 auto put=[&](uint32_t p,uint32_t v){auto dst=k.memory.view(p,4);for(unsigned i=0;i<4;++i)dst[i]=uint8_t(v>>(8*i));};
 auto invoke=[&](uint32_t nid,std::array<uint32_t,6> args){return uint32_t(k.imports.invoke(nid,args));};
 put(params+4,2);put(params+16,0x1000000);
 if(invoke(0xb0f1e4ec,{params})||invoke(0xc61e34fc,{data,bytes,3}))return 110;
 if(invoke(0xca9d41d1,{desc,0x1266000,0x11000,stride,data,0})||readWord(desc+4)!=data||readWord(desc+12)!=0x3f800000u)return 111;
 if(invoke(0xca9d41d1,{desc,0x1266000,0x11000,959,data,0})!=0x805b0003u||invoke(0xca9d41d1,{desc,0x1266000,0x11000,stride,data+bytes,0})!=0x805b0004u)return 112;
 if(invoke(0x32f280f0,{desc,0x3f000000})||readWord(desc+12)!=0x3f000000u)return 113;
 if(invoke(0x828c68e8,{data})||invoke(0xb627de66,{}))return 114;
 k.memory.release(data);
 }
 // Actual nested guest allocator/free callbacks, not an HLE fake success.
 {auto& k=b.kernel;auto params=k.memory.allocate(20,4),pp=k.memory.allocate(68,4),out=k.memory.allocate(4,4),obj=k.memory.allocate(64,8);
 auto data=k.memory.allocate(12288,4096);
 auto put=[&](uint32_t p,uint32_t v){auto dst=k.memory.view(p,4);for(unsigned i=0;i<4;++i)dst[i]=uint8_t(v>>(8*i));};
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(k.imports.invoke(nid,args));};
 put(params+4,1);put(params+16,0x40000);
 if(invoke(0xb0f1e4ec,{params}))return 115;
 put(pp,obj);put(pp+4,0x11c00);put(pp+8,0x11d00);
 for(unsigned i=0;i<3;++i){unsigned off=i==0?20:i==1?36:56;put(pp+off,data+i*4096);put(pp+off+4,4096);}
 if(invoke(0x5032658,{pp,out})||readWord(out)!=obj||readWord(obj)!=64)return 116;
 if(invoke(0x96a7e6dd,{obj})!=obj||invoke(0xeaa5b100,{obj})||readWord(obj+4)!=obj)return 117;
 if(invoke(0xeaa5b100,{obj})!=0x805b0004u||invoke(0xb627de66,{}))return 118;
 k.memory.release(data);k.memory.release(obj);
 }
 // GXP metadata accepts a bounded original container, rejects malformed
 // headers, and reports the actual default uniform count, not shader support.
 {auto& k=b.kernel;auto p=k.memory.allocate(156,4);
 auto put=[&](uint32_t at,uint32_t v){auto dst=k.memory.view(at,4);for(unsigned i=0;i<4;++i)dst[i]=uint8_t(v>>(8*i));};
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(k.imports.invoke(nid,args));};
 put(p,0x00505847);put(p+4,0x0501);put(p+8,156);put(p+100,16);
 if(invoke(0xed8b6c69,{p})||invoke(0x8fa3f9c3,{p})!=64)return 119;
 put(p+8,32);if(invoke(0xed8b6c69,{p})!=0x805b0008u||invoke(0x8fa3f9c3,{p}))return 120;
 if(invoke(0xed8b6c69,{0})!=0x805b0004u)return 121;
 }
 // RTC parse, touch geometry, byte order, IPv4 and independent errno.
 {auto& k=b.kernel;auto out=k.memory.allocate(64,8),str=k.memory.allocate(64,4);
 auto invoke=[&](uint32_t nid,std::array<uint32_t,4> args){return uint32_t(k.imports.invoke(nid,args));};
 auto set=[&](std::string_view value){auto p=k.memory.view(str,64);std::fill(p.begin(),p.end(),0);std::copy(value.begin(),value.end(),p.begin());};
 set("1970-01-01T01:00:00.123456+01:00");
 if(invoke(0x2d18aeec,{out,str}))return 122;
 uint64_t tick=readWord(out)|(uint64_t(readWord(out+4))<<32);if(tick!=62135596800123456ULL)return 123;
 set("2023-02-29T00:00:00Z");if(invoke(0x2d18aeec,{out,str})!=0x80251080u)return 124;
 if(invoke(0x0572eddc,{out}))return 125;
 if(invoke(0x10a2ca25,{1,out})||readWord(out)!=(108u<<16)||invoke(0x10a2ca25,{2,out})!=0x80350001u)return 126;
 if(invoke(0x9fa3207b,{0x1234})!=0x3412)return 127;
 set("192.0.2.1");if(invoke(0xd5eeb048,{2,str,out})!=1||readWord(out)!=0x010200c0u)return 128;
 auto err=invoke(0xe37f34aa,{});if(!err||err==invoke(0x9e248b76,{}))return 129;
 set("256.0.0.1");if(invoke(0xd5eeb048,{2,str,out})!=0x80410116u||readWord(err)!=22)return 130;
 const auto capturedBefore=k.display.frames.load();
 auto countBefore=invoke(0xb6fde0ba,{});
 for(int pulse=0;pulse<2;++pulse){
   if(invoke(0x5795e898,{}))return 131;
   auto countAfter=invoke(0xb6fde0ba,{});
   if(uint32_t(countAfter-countBefore)==0||k.display.frames.load()!=capturedBefore)return 132;
   countBefore=countAfter;
 }
 }
 // Doubleword accesses preserve register ordering, flags and writeback.
 {auto ptr=b.kernel.memory.allocate(24,8);uint32_t regs[16]{},flags=0x60000000;
 regs[0]=ptr;regs[1]=0x12345678;regs[3]=0x89abcdef;regs[14]=0xffffffffu;
 if(b.execute(regs,&flags,64,0xe801)||regs[0]!=ptr+12||regs[2]!=0x12345678||regs[4]!=0x89abcdef||readWord(ptr+4)!=regs[2]||readWord(ptr+8)!=regs[4]||flags!=0x60000000)return 33;
 regs[0]=ptr;regs[2]=0x76543210;regs[3]=0xfedcba98;
 if(b.execute(regs,&flags,64,0xe900)||regs[0]!=ptr||regs[4]!=regs[2]||regs[5]!=regs[3])return 34;
 regs[0]=ptr;regs[1]=8;
 if(b.execute(regs,&flags,64,0xea00)||regs[0]!=ptr||regs[4]!=regs[2]||regs[5]!=regs[3]||readWord(ptr+8)!=regs[2])return 36;
 regs[0]=ptr;regs[1]=0x11223344;regs[3]=0xaabbccdd;
 if(b.execute(regs,&flags,64,0xeb01)||regs[0]!=ptr||regs[2]!=regs[1]||regs[4]!=regs[3])return 37;
 regs[0]=ptr+1;auto before=readWord(ptr+4);
 if(b.execute(regs,&flags,64,0xe801)!=-2||regs[0]!=ptr+1||readWord(ptr+4)!=before)return 35;}
 // The fifth public LwMutex argument lives at guest SP, not in R0-R3.
 {auto work=b.kernel.memory.allocate(32,8),name=b.kernel.memory.allocate(8,4),opt=b.kernel.memory.allocate(4,4),stack=b.kernel.memory.allocate(8,8);
 auto nameBytes=b.kernel.memory.view(name,2);nameBytes[0]='m';nameBytes[1]=0;
 auto put=[&](uint32_t at,uint32_t value){auto bytes=b.kernel.memory.view(at,4);for(unsigned i=0;i<4;++i)bytes[i]=uint8_t(value>>(8*i));};
 put(stack,opt);put(opt,3);uint32_t regs[16]{};regs[0]=work;regs[1]=name;regs[2]=0x2000;regs[13]=stack;
 if(Bridge::call(&b,0xcae9ace6,0xda6ec8ef,regs,guest.memory.data(),guest.base,guest.memory.size())||regs[0]==0)return 24;
 put(opt,4);regs[0]=work;if(Bridge::call(&b,0xcae9ace6,0xda6ec8ef,regs,guest.memory.data(),guest.base,guest.memory.size())||regs[0]||!readWord(work+16))return 25;}
 // Process identity is independent of thread identity, including public aliases.
 {uint32_t regs[16]{};auto invoke=[&](uint32_t lib,uint32_t nid){return Bridge::call(&b,lib,nid,regs,guest.memory.data(),guest.base,guest.memory.size());};
 if(invoke(0x859a24b1,0x9dcb4b7a)||regs[0]!=Bridge::guestProcessId||!Bridge::direct_import_status(0x9dcb4b7a))return 26;
 Bridge::currentThread=9;bool ok=!invoke(0x859a24b1,0x9dcb4b7a)&&regs[0]==Bridge::guestProcessId&&!invoke(0,0xcd248267)&&regs[0]==Bridge::guestProcessId;Bridge::currentThread=1;if(!ok)return 27;}
 // Process parameter must be the main block, not its nested libc pointer.
 {uint32_t regs[16]{};if(guest.module.processParamAddress!=0xf000||b.processParamAddress!=0xf000)return 47;
 if(Bridge::call(&b,0x2dd91812,0x2be3e066,regs,guest.memory.data(),guest.base,guest.memory.size())||regs[0]!=0xf000||readWord(regs[0]+4)!=0x32505350||readWord(regs[0]+44)!=0xf040)return 48;
 auto saved=b.processParamAddress;b.processParamAddress=0;
 if(Bridge::call(&b,0x2dd91812,0x2be3e066,regs,guest.memory.data(),guest.base,guest.memory.size())||regs[0])return 49;
 b.processParamAddress=saved;}
 {uint32_t regs[16]{};if(Bridge::call(&b,0x2dd91812,0x9e45da09,regs,guest.memory.data(),guest.base,guest.memory.size()))return 50;}
 // Fios list query with six AAPCS words; identity resolve with seven.
 {auto stack=b.kernel.memory.allocate(16,4),count=b.kernel.memory.allocate(4,4),ids=b.kernel.memory.allocate(8,4),in=b.kernel.memory.allocate(32,4),out=b.kernel.memory.allocate(32,4);
 auto put=[&](uint32_t at,uint32_t v){auto bytes=b.kernel.memory.view(at,4);for(unsigned i=0;i<4;++i)bytes[i]=uint8_t(v>>(8*i));};
 auto callFios=[&](uint32_t nid,uint32_t* regs){return Bridge::call(&b,0xc2ed82d7,nid,regs,guest.memory.data(),guest.base,guest.memory.size());};
 uint32_t regs[16]{};regs[0]=Bridge::guestProcessId;regs[2]=127;regs[3]=ids;regs[13]=stack;put(stack,2);put(stack+4,count);put(count,77);put(ids,0x12345678);
 if(callFios(0x1dd808d1,regs)||regs[0]||readWord(count)||readWord(ids)!=0x12345678)return 42;
 regs[0]=Bridge::guestProcessId+1;put(count,77);
 if(callFios(0x1dd808d1,regs)||!regs[0]||readWord(count)!=77)return 43;
 regs[0]=Bridge::guestProcessId;regs[3]=0;put(stack,0);put(stack+4,count);
 if(callFios(0x1dd808d1,regs)||regs[0]||readWord(count))return 44;
 const char path[]="app0:/test.bin";auto input=b.kernel.memory.view(in,sizeof(path));std::copy_n(path,sizeof(path),input.begin());
 regs[0]=Bridge::guestProcessId;regs[1]=0;regs[2]=in;regs[3]=out;put(stack,32);put(stack+4,0);put(stack+8,127);
 if(callFios(0x61c4aac4,regs)||regs[0]||!std::equal(input.begin(),input.end(),b.kernel.memory.view(out,sizeof(path)).begin()))return 45;
 regs[0]=Bridge::guestProcessId;put(stack,2);put(out,0xabcdef01);
 if(callFios(0x61c4aac4,regs)||!regs[0]||readWord(out)!=0xabcdef01)return 46;
 }
 // A pending signal is consumed once, timeout is written back, and
 // current priority is reported without pretending to schedule host threads.
 {std::array<uint32_t,12> args{};args[0]=1;if(b.thread_call(0xD4C367B2,args)||!b.thread_call(0xD4C367B2,args))return 51;
 auto us=b.kernel.memory.allocate(4,4);auto p=b.kernel.memory.view(us,4);std::fill(p.begin(),p.end(),0);
 args={};args[2]=us;if(b.thread_call(0xADCA94E5,args)||b.thread_call(0xADCA94E5,args)!=int32_t(0x80028005u)||readWord(us))return 52;
 if(b.thread_call(0xC53A9848,args)!=96)return 53;}
 // Two bridge-managed threads get independent initialized ABI TLS and kernel TLS slots.
 std::array<uint32_t,12> args{};args[1]=0x8000;args[2]=64;args[3]=4096;
 auto t1=b.thread_call(0xC5C11EE7,args),t2=b.thread_call(0xC5C11EE7,args);if(t1<2||t2<2||t1==t2)return 8;
 auto data=b.kernel.memory.allocate(8,4);
 args={};args[0]=uint32_t(t1);args[1]=4;args[2]=data;if(b.thread_call(0xF08DE149,args))return 9;
 args[0]=uint32_t(t2);args[1]=8;if(b.thread_call(0xF08DE149,args))return 10;
 b.finish_threads();
 auto a=b.threads.at(t1),c=b.threads.at(t2);if(a->result!=0x5678||c->result!=0x5678||a->moduleTls==c->moduleTls||a->moduleTls==b.mainModuleTls)return 11;
 for(auto [t,expected]:{std::pair{a,4},std::pair{c,8}}){auto bytes=b.kernel.memory.view(t->moduleTls+guest.module.tlsExports[0].offset,4);if(bytes[0]!=expected||bytes[1]||bytes[2]||bytes[3])return 12;}
 if(b.kernel.memory.view(b.mainModuleTls+16,2)[0]!=0x78)return 16;
 if(!run(0x3000,0,0x1234))return 13;
 args={};args[0]=uint32_t(t1);args[1]=3;auto k1=b.thread_call(0xBACA6891,args);args[0]=uint32_t(t2);auto k2=b.thread_call(0xBACA6891,args);if(!k1||!k2||k1==k2)return 14;
 return 0;
}
