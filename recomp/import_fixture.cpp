#include "cfg.hpp"
#include <iostream>
using namespace pitaya;
int main(int argc,char** argv){
 if(argc!=2)return 1;
 std::vector<uint8_t> elf(1024);
 auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)elf[p+i]=uint8_t(v>>(8*i));};
 w(0,0x464c457f);elf[4]=elf[5]=elf[6]=1;w(16,0xfe04,2);w(18,40,2);w(20,1);w(28,52);w(40,52,2);w(42,32,2);w(44,2,2);
 w(52,1);w(56,128);w(68,512);w(72,512);w(76,7);
 w(84,0x60000000);w(88,640);w(100,60);w(104,60);
 auto d=[&](size_t p,uint32_t v){w(128+p,v);};
 elf[132]='I';d(36,92);d(40,92);d(44,96);d(48,132);d(52,123);d(68,224);
 elf[224]=36;d(100,3u<<16);d(108,0x859a24b1);d(140,0x0d76458e);d(144,0x45389b6b);d(148,0xdeadbeef);
 unsigned at=640;for(auto [patch,value]:std::initializer_list<std::pair<uint32_t,uint32_t>>{{116,140},{120,152},{152,400},{156,408},{160,416}}){w(at,2u<<8);w(at+4,value);w(at+8,patch);at+=12;}
 unsigned p=224;auto ins=[&](uint32_t v){d(p,v);p+=4;};
 auto bl=[&](uint32_t target){auto disp=(int32_t(target)-int32_t(p+8))/4;ins(0xeb000000u|(uint32_t(disp)&0xffffffu));};
 ins(0xe92d4010);ins(0xe24dd008);ins(0xe3a00000);ins(0xe3a01000);ins(0xe3a02001);ins(0xe3a03001);ins(0xe58d0000);bl(400);
 ins(0xe1a04000);ins(0xe3a01001);ins(0xe1a0200d);bl(408);ins(0xe3500000);
 ins(0x13a04063);bl(416);ins(0xe3540063);ins(0x03a00063);
 ins(0xe28dd008);ins(0xe8bd8010);
 auto module=load_vita(elf);generate_module(module,argv[1]);std::cout<<"SCE import fixture generated\n";
}
