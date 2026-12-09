#include "usse.hpp"
#include "sample_ir.hpp"
#include "draw.hpp"
#include "shader_cache.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace pitaya::gxm;
static uint64_t mov(unsigned dtype,unsigned repeat,unsigned mask,unsigned dest,unsigned src,bool end=false){
 return (7ull<<59)|(1ull<<55)|(uint64_t(end)<<50)|(uint64_t(repeat)<<44)|(uint64_t(dtype)<<40)|(4ull<<35)|(uint64_t(dest)<<32)|(uint64_t(src)<<30)|(uint64_t(mask)<<24);
}
int main(int argc,char** argv){
 Program v{1,4,0x165,0};v.parameters.push_back({"position",0,0,4,0,1,0});v.primary={0xfa44070000000000ull,mov(5,1,3,1,2),0xfb275000a0200000ull};
 Program f{1,4,0x165,1};f.primary={0xfa44070000000000ull,mov(4,0,5,2,3,true)};f.literals={{0,0x00003c00u},{1,0x3c000000u}};
 auto vs=translate_spirv(v),fs=translate_spirv(f);
 Program tv=v;tv.flags=0x00090000;tv.parameters.push_back({"uv",0,0,4,0,1,4});tv.interface[0]=0x3f;tv.interface[17]=0x10;tv.interface[19]=6;tv.interface[20]=1;tv.primary[1]=mov(5,2,3,1,2);
 Program tf{1,5,0x0300,0x00180801};tf.parameters.push_back({"tex",2,0,4,0,1,0});tf.texunits=1;tf.primary={0xfa44070000000000ull};
 tf.interface[10]=1;tf.interface[11]=4;tf.interface[12]=1;tf.interface[14]=1;tf.interface[16]=4;tf.interface[21]=0xf9;tf.interface[28]=0x40;tf.samplerQuery[0]=2;tf.samplerQuery[1]=3;
 auto tvs=translate_spirv(tv),tfs=translate_spirv(tf);if(tvs==vs||tfs==fs)return 6;
 tf.interface[21]=0;try{translate_spirv(tf);return 7;}catch(const std::exception&){}

 // Independently assembled homogeneous position shader: two VMUL
 // pairs read PA and unity ROM; UV is forwarded separately.
 Program xyz=tv;xyz.flags=0x00190004;xyz.interface[0]=0x37;
 auto mulPair=[](unsigned pair){
   unsigned sw=pair?0x928:0x688;
   return (1ull<<59)|(1ull<<55)|(uint64_t((sw>>10)&3)<<53)|(uint64_t((sw>>9)&1)<<50)|(1ull<<48)|(1ull<<44)|(3ull<<39)|(uint64_t((sw>>7)&3)<<34)|(1ull<<32)|(2ull<<30)|(1ull<<28)|(uint64_t(pair)<<22)|(uint64_t(sw&127)<<15)|(uint64_t(pair)<<6)|1;
 };
 xyz.primary={0xfa44070000000000ull,mov(5,0,3,1,2)|(2ull<<18)|(2ull<<6),mulPair(0),mulPair(1),0xfb275000a0200000ull};
 if(!position3_vertex(xyz)||!texture_vertex(xyz))return 40;
 auto xyzVs=translate_spirv(xyz);bool insertW=false;
 for(size_t i=5;i<xyzVs.size();i+=xyzVs[i]>>16)if((xyzVs[i]&65535)==82&&(xyzVs[i]>>16)==6&&xyzVs[i+5]==3)insertW=true;
 if(!insertW||xyzVs==tvs)return 41;
 for(auto [index,bit]:{std::pair{2u,48u},std::pair{3u,12u},std::pair{3u,22u},std::pair{3u,0u}}){
   xyz.primary[index]^=1ull<<bit;
   if(position3_vertex(xyz))return 42;
   try{translate_spirv(xyz);return 43;}catch(const std::exception&){}
   xyz.primary[index]^=1ull<<bit;
 }
 // Independently assembled ISA fields for position3/UV/matrix dataflow.
 Program mv=tv;mv.flags=0x00190000;mv.interface[0]=0x37;mv.parameters.push_back({"transform",1,0,4,14,4,0});
 auto makeMatrix=[&](unsigned gpi){
   uint64_t uvCopy=mov(5,0,3,1,2)|(2ull<<18)|(2ull<<6);
   uint64_t pack=(8ull<<59)|(1ull<<55)|(6ull<<41)|(6ull<<38)|(7ull<<34)|(2ull<<30)|(2ull<<28)|(uint64_t(124+gpi)<<21)|(1ull<<16)|(2ull<<14)|(1ull<<1);
   uint64_t dot=(3ull<<59)|(1ull<<55)|(1ull<<52)|(3ull<<44)|(1ull<<39)|(1ull<<32)|(3ull<<30)|(uint64_t(gpi)<<28)|(15ull<<18)|(3ull<<15)|(2ull<<12)|(1ull<<9);
   return std::vector<uint64_t>{0xfa44070000000000ull,uvCopy,pack,dot,0xfb275000a0200000ull};
 };
 mv.primary=makeMatrix(1);if(!matrix_vertex(mv))return 14;
 auto mvs=translate_spirv(mv);if(mvs==tvs||mvs==vs)return 15;
 mv.primary=makeMatrix(3);if(translate_spirv(mv)!=mvs)return 16;
 for(auto [index,bit]:{std::pair{1u,18u},std::pair{2u,7u},std::pair{3u,47u},std::pair{3u,44u},std::pair{3u,18u}}){
   mv.primary=makeMatrix(1);mv.primary[index]^=1ull<<bit;if(matrix_vertex(mv))return 17;
   try{translate_spirv(mv);return 18;}catch(const std::exception&){}
 }
 // Synthetic alpha-test shader, with a variable comparison and constant-ROM source.
 Program af{1,5,0x300,0x00180809};af.parameters.push_back({"sampler",2,0,4,0,1,0});af.texunits=1;
 af.interface[10]=1;af.interface[11]=4;af.interface[12]=1;af.interface[14]=1;af.interface[16]=4;af.interface[21]=0xf9;af.interface[28]=0xc0;af.samplerQuery[0]=1;af.samplerQuery[1]=3;
 auto makeAlpha=[](unsigned predicate,unsigned constant,unsigned zero){
   uint64_t test=(9ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<48)|(1ull<<47)|(1ull<<46)|(2ull<<42)|(uint64_t(zero)<<40)|(1ull<<39)|(1ull<<36)|(uint64_t(predicate)<<34)|(1ull<<32)|(2ull<<30)|(1ull<<28)|(14ull<<14)|(1ull<<7)|constant;
   uint64_t kill=0xf9300006f0000000ull|(uint64_t(predicate+1)<<41);
   uint64_t pack=(8ull<<59)|(1ull<<55)|(6ull<<41)|(5ull<<38)|(15ull<<34)|(2ull<<32)|(2ull<<30)|(2ull<<28)|(3ull<<19)|(1ull<<16)|(2ull<<14)|(1ull<<1);
   return std::vector<uint64_t>{0xfa44010000000000ull,test,kill,0xf804014000000000ull,0xfa44070000000000ull,pack};
 };
 af.primary=makeAlpha(0,12,2);if(!texture_fragment(af))return 19;
 auto afs=translate_spirv(af);
 bool discard=false,compare=false,quantize=false;
 for(size_t i=5;i<afs.size();i+=afs[i]>>16){unsigned op=afs[i]&65535;discard|=op==252;compare|=op==186;quantize|=op==116;}
 if(!discard||!compare||!quantize||afs==tfs)return 20;
 af.primary=makeAlpha(1,12,2);if(translate_spirv(af)!=afs)return 21;
 af.primary=makeAlpha(0,0,1);if(translate_spirv(af)==afs)return 22;
 for(auto [index,bit]:{std::pair{1u,14u},std::pair{1u,36u},std::pair{2u,41u},std::pair{5u,18u}}){
   af.primary=makeAlpha(0,12,2);af.primary[index]^=1ull<<bit;
   if(texture_fragment(af))return 23;
   try{translate_spirv(af);return 24;}catch(const std::exception&){}
 }
 // Original texture/uniform dataflow fixtures: register allocation varies
 // independently of game code. Only exact semantic operands are accepted.
 Program tint=af;tint.flags=0x00180805;tint.defaultUniformWords=tint.defaultContainerWords=4;tint.defaultUniformBase=0;
 tint.parameters.push_back({"tint",1,0,4,14,1,0});
 auto pack=[](unsigned bank,unsigned pair,unsigned gpi){return (8ull<<59)|(1ull<<55)|(6ull<<41)|(6ull<<38)|(15ull<<34)|(uint64_t(bank)<<30)|(uint64_t(bank)<<28)|(uint64_t(gpi+124)<<21)|(3ull<<19)|(1ull<<16)|(2ull<<14)|(uint64_t(pair)<<8)|(uint64_t(pair+1)<<1);};
 auto nm=[](unsigned group,unsigned mask,unsigned db,unsigned dn,unsigned b1,unsigned s1,unsigned b2,unsigned s2,unsigned op){
   unsigned sw=0x688;
   return (uint64_t(group)<<59)|(1ull<<55)|(uint64_t((sw>>10)&3)<<53)|(uint64_t((sw>>9)&1)<<50)|(4ull<<44)|(uint64_t(mask)<<39)|(uint64_t((sw>>7)&3)<<34)|(uint64_t(db)<<32)|(uint64_t(b1)<<30)|(uint64_t(b2)<<28)|(uint64_t(dn)<<22)|(uint64_t(sw&127)<<15)|(uint64_t(op)<<12)|(uint64_t(s1)<<6)|s2;
 };
 tint.primary={0xfa44070000000000ull,0xf800094000000000ull,pack(3,0,2),pack(2,0,0),nm(2,15,2,0,0,60,0,62,0)};
 auto tintFs=translate_spirv(tint);if(!texture_fragment(tint)||tintFs==afs)return 28;
 tint.primary[4]^=1ull<<12;auto addFs=translate_spirv(tint);if(addFs==tintFs)return 29;
 tint.primary[4]^=1ull<<6;try{translate_spirv(tint);return 30;}catch(const std::exception&){}
 tint.flags=0x00180809;tint.primary=makeAlpha(0,12,2);
 tint.primary.insert(tint.primary.begin()+1,{nm(1,3,2,0,3,0,2,0,0),nm(1,3,2,1,3,1,2,1,0)});
 auto tintAlphaFs=translate_spirv(tint);if(tintAlphaFs==tintFs||tintAlphaFs==afs)return 31;
 // A non-textured float4 uniform output fixture. No arbitrary solid color.
 Program clear{1,5,0x300,0x00180001};clear.defaultUniformWords=clear.defaultContainerWords=4;clear.defaultUniformBase=0;
 clear.parameters.push_back({"background",1,0,4,14,1,0});clear.interface[10]=1;clear.interface[11]=4;clear.interface[16]=4;
 uint64_t uniformPack=(8ull<<59)|(1ull<<55)|(6ull<<41)|(5ull<<38)|(15ull<<34)|(2ull<<32)|(3ull<<30)|(3ull<<28)|(3ull<<19)|(1ull<<16)|(2ull<<14)|(1ull<<1);
 clear.primary={0xfa44070000000000ull,uniformPack};
 auto clearFs=translate_spirv(clear);if(texture_fragment(clear)||clearFs==fs)return 32;
 clear.primary[1]^=1ull<<30;try{translate_spirv(clear);return 33;}catch(const std::exception&){}
 // Reorder RGBA to BGRA with the split VPCK component fields.
 auto bgra=[](uint64_t w){return (w&~((1ull<<7)|(1ull<<0)|(3ull<<16)|(3ull<<14)|(3ull<<19)))|(1ull<<7)|(1ull<<16)|(3ull<<19);};
 auto hasBgra=[](const std::vector<uint32_t>& words){
   for(size_t i=5;i<words.size();i+=words[i]>>16)
     if((words[i]&65535)==79&&(words[i]>>16)==9&&words[i+5]==2&&words[i+6]==1&&words[i+7]==0&&words[i+8]==3)return true;
   return false;
 };
 clear.primary[1]=bgra(uniformPack);auto swizzleFs=translate_spirv(clear);
 if(swizzleFs==clearFs||!hasBgra(swizzleFs)||texture_fragment(clear))return 34;
 Program packed=af;packed.flags=0x00180805;packed.primary={0xfa44070000000000ull,0xf800094000000000ull,bgra(makeAlpha(0,12,2).back())};
 auto packedFs=translate_spirv(packed);if(!texture_fragment(packed)||!hasBgra(packedFs)||packedFs==tfs)return 35;
 packed.primary.erase(packed.primary.begin()+1);if(translate_spirv(packed)!=packedFs)return 36;
 packed.primary.back()^=1ull<<18;if(texture_fragment(packed))return 37;
 try{translate_spirv(packed);return 38;}catch(const std::exception&){}
 af.primary=makeAlpha(0,12,2);af.primary.back()=bgra(af.primary.back());
 auto alphaSwizzleFs=translate_spirv(af);if(!hasBgra(alphaSwizzleFs)||alphaSwizzleFs==afs)return 39;
 // Independently constructed RGBA varying pipeline: matrix vertex
 // forwards all four color components and fragment tests interpolated alpha.
 Program cv=mv;cv.interface={};cv.interface[0]=0xf7;cv.interface[17]=0x10;cv.interface[19]=8;cv.interface[20]=7;
 cv.defaultUniformBase=0;cv.defaultUniformWords=cv.defaultContainerWords=16;
 cv.primary=makeMatrix(2);cv.primary[1]|=1ull<<44;
 if(!color_matrix_vertex(cv)||matrix_vertex(cv)||texture_vertex(cv))return 44;
 auto cvSpv=translate_spirv(cv);if(cvSpv==mvs)return 45;
 cv.primary[1]^=1ull<<44;if(color_matrix_vertex(cv))return 46;
 try{translate_spirv(cv);return 47;}catch(const std::exception&){}
 Program cf=af;cf.flags=0x00181009;cf.parameters.clear();cf.texunits=0;cf.samplerQuery={};
 cf.interface={};cf.interface[10]=1;cf.interface[11]=4;cf.interface[12]=1;cf.interface[16]=4;
 cf.interface[20]=0x0f;cf.interface[22]=0xc0;cf.interface[23]=0x0e;cf.interface[28]=0x30;
 cf.primary=makeAlpha(1,0,2);
 if(!color_fragment(cf)||texture_fragment(cf))return 48;
 auto cfSpv=translate_spirv(cf);bool cfKill=false,cfSample=false;
 for(size_t i=5;i<cfSpv.size();i+=cfSpv[i]>>16){cfKill|=(cfSpv[i]&65535)==252;cfSample|=(cfSpv[i]&65535)==87;}
 if(!cfKill||cfSample)return 49;
 cf.primary[2]^=1ull<<41;if(color_fragment(cf))return 50;
 try{translate_spirv(cf);return 51;}catch(const std::exception&){}
 // Original dependent texture pair; sample0.xy supplies unit1 coordinates.
 Program dual=af;dual.flags=0x00180805;dual.texunits=33;dual.samplerQuery[2]=1;dual.samplerQuery[3]=3;
 dual.parameters.push_back({"dependent",2,0,4,0,1,1});for(unsigned i=0;i<4;++i)dual.dependentSamplers.emplace(8+i,4+i);
 uint64_t smp=(28ull<<59)|(1ull<<55)|(3ull<<46)|(1ull<<42)|(1ull<<39)|(1ull<<34)|(3ull<<30)|(4ull<<7);
 dual.primary={0xfa44070000000000ull,smp,makeAlpha(0,0,2).back()};
 auto decoded=decode_dependent_sample(dual,smp);if(!decoded||decoded->unit!=1||decoded->coordinate.bank!=SampleBank::Primary||decoded->coordinate.word||decoded->lodMode)return 52;
 if(!dual_texture_fragment(dual)||!texture_fragment(dual))return 53;
 auto dualSpv=translate_spirv(dual);unsigned samples=0;bool binding1=false;
 for(size_t i=5;i<dualSpv.size();i+=dualSpv[i]>>16){unsigned op=dualSpv[i]&65535;samples+=op==87;binding1|=op==71&&(dualSpv[i]>>16)==4&&dualSpv[i+2]==33&&dualSpv[i+3]==1;}
 if(samples!=2||!binding1)return 54;
 auto grad=decode_dependent_sample(dual,smp|(3ull<<40)|(1ull<<28)|(2ull<<0));if(!grad||grad->lodMode!=3||grad->gradient.word!=4||grad->gradient.bank!=SampleBank::Output)return 55;
 dual.primary[1]=smp|(3ull<<40)|(2ull<<28);auto gradSpv=translate_spirv(dual);bool explicitGrad=false;
 for(size_t i=5;i<gradSpv.size();i+=gradSpv[i]>>16)explicitGrad|=(gradSpv[i]&65535)==88&&(gradSpv[i]>>16)==8&&gradSpv[i+5]==4;
 if(!explicitGrad||gradSpv==dualSpv)return 58;
 dual.primary[1]=smp;dual.dependentSamplers.erase(9);if(dual_texture_fragment(dual)||decode_dependent_sample(dual,smp))return 56;
 try{translate_spirv(dual);return 57;}catch(const std::exception&){}
 // Independently constructed instruction-level fragment: PA.xy times
 // a prepared uniform pair, dependent sample, GPI pack and F16 add.
 Program gen=dual;gen.dependentSamplers[9]=5;gen.defaultUniformBase=0;gen.defaultUniformWords=gen.defaultContainerWords=4;
 gen.parameters.push_back({"scale",1,0,4,14,1,0});
 gen.secondary={(6ull<<59)|(1ull<<55)|(1ull<<50)|(2ull<<32)|(2ull<<30)|(1ull<<21)|1};
 auto vop=[](bool half,unsigned db,unsigned dst,unsigned sb1,unsigned a,unsigned sb2,unsigned b,unsigned mask,unsigned op,unsigned sw1=0x688,unsigned sw2=4){
   return ((half?2ull:1ull)<<59)|(1ull<<55)|(uint64_t((sw1>>10)&3)<<53)|(uint64_t((sw1>>9)&1)<<50)|
    (uint64_t(sw2)<<44)|(uint64_t(mask)<<39)|(uint64_t((sw1>>7)&3)<<34)|(uint64_t(db)<<32)|(uint64_t(sb1)<<30)|(uint64_t(sb2)<<28)|
    (uint64_t(dst)<<22)|(uint64_t(sw1&127)<<15)|(uint64_t(op)<<12)|(uint64_t(a)<<6)|b;
 };
 gen.primary={0xfa44070000000000ull,vop(false,2,0,2,0,3,0,3,0),smp,0xf920000000000000ull,pack(2,0,0),pack(3,0,1),vop(true,2,0,0,60,0,61,15,1)};
 if(!dual_texture_fragment(gen)||!texture_fragment(gen))return 59;
 auto genSpv=translate_spirv(gen);unsigned gsample=0,gadd=0,gmul=0;
 for(size_t i=5;i<genSpv.size();i+=genSpv[i]>>16){auto op=genSpv[i]&65535;gsample+=op==87;gadd+=op==129;gmul+=op==133;}
 if(gsample!=2||gadd!=4||gmul!=2)return 60;
 for(auto [pc,bit]:{std::pair{1u,56u},std::pair{1u,8u},std::pair{6u,7u}}){
   auto bad=gen;bad.primary[pc]^=1ull<<bit;
   if(dual_texture_fragment(bad))return 61;
   try{translate_spirv(bad);return 62;}catch(const std::exception&){}
 }
 auto genMissingFence=gen;genMissingFence.primary.erase(genMissingFence.primary.begin()+3);
 if(dual_texture_fragment(genMissingFence))return 63;
 // Predicated test preserves a false earlier predicate. The second
 // sample's alpha is tested before the final pack in the next phase.
 Program genAlpha=gen;genAlpha.flags=0x00180809;
 uint64_t vtst=(9ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<48)|(1ull<<47)|(1ull<<46)|(2ull<<42)|(2ull<<40)|(1ull<<39)|(1ull<<34)|(1ull<<32)|(2ull<<30)|(1ull<<28)|(14ull<<14);
 uint64_t vtstAlpha=vtst|(2ull<<56)|(1ull<<36)|(1ull<<7);
 genAlpha.primary={0xfa44010000000000ull,vtst,vop(false,2,0,2,0,3,0,3,0),smp,0xf920000000000000ull,vtstAlpha,0xf9300006f0000000ull|(2ull<<41),0xf804014000000000ull,0xfa44070000000000ull,makeAlpha(0,0,2).back()};
 if(!dual_texture_fragment(genAlpha))return 67;
 auto genAlphaSpv=translate_spirv(genAlpha);bool conjunction=false,gkill=false;
 for(size_t i=5;i<genAlphaSpv.size();i+=genAlphaSpv[i]>>16){conjunction|=(genAlphaSpv[i]&65535)==167;gkill|=(genAlphaSpv[i]&65535)==252;}
 if(!conjunction||!gkill)return 68;
 // Bit 54 is unspecified by the VTST encoding; it must not change
 // either comparison, the chained predicate, or final discard.
 genAlpha.primary[1]|=1ull<<54;
 if(translate_spirv(genAlpha)!=genAlphaSpv)return 70;
 genAlpha.primary[5]|=1ull<<54;
 if(translate_spirv(genAlpha)!=genAlphaSpv)return 71;
 genAlpha.primary[1]^=1ull<<54;genAlpha.primary[5]^=1ull<<54;
 genAlpha.primary[1]|=1ull<<56;if(dual_texture_fragment(genAlpha))return 69;
 // Secondary result outside default SA window feeds the primary UV
 // calculation. An unused hole in the same range is still rejected.
 Program extSa=gen;extSa.secondary[0]=(extSa.secondary[0]&~(127ull<<21))|(5ull<<21);
 extSa.primary[1]=vop(false,2,0,2,0,3,5,1,0);
 auto extSaSpv=translate_spirv(extSa);
 if(!dual_texture_fragment(extSa)||extSaSpv==genSpv)return 72;
 auto hole=extSa;hole.primary[1]=vop(false,2,0,2,0,3,4,1,0);
 if(dual_texture_fragment(hole))return 73;
 try{translate_spirv(hole);return 74;}catch(const std::exception&){}
 // Original vertex fixture: declared PA0.xy, PA4.xyzw and SA0.x.
 Program offset=v;offset.flags=0x00190004;offset.minor=5;offset.interface[0]=0xf3;offset.interface[17]=0x10;offset.interface[19]=4;
 offset.parameters.push_back({"offset",0,0,4,0,1,4});offset.parameters.push_back({"depth",1,0,4,14,1,0});
 offset.defaultUniformWords=offset.defaultContainerWords=4;offset.defaultUniformBase=0;
 offset.primary={0xfa44070000000000ull,mov(5,0,1,2,3)&~(15ull<<35),vop(false,1,0,2,0,2,2,3,1),vop(false,1,1,2,1,2,3,3,1,0x928),0xfb275000a0200000ull};
 offset.primary[1]|=1ull<<18;
 if(!offset_vertex(offset)||texture_vertex(offset)||color_matrix_vertex(offset))return 75;
 auto offsetSpv=translate_spirv(offset);
 for(auto [pc,bit]:{std::pair{1u,18u},std::pair{2u,12u},std::pair{3u,18u}}){
   auto invalid=offset;invalid.primary[pc]^=1ull<<bit;
   if(offset_vertex(invalid))return 76;
   try{translate_spirv(invalid);return 77;}catch(const std::exception&){}
 }
 // A pixel-test fragment: sample 0 supplies XY, SA10=1/SA0.x scales X,
 // then sample 1 and pack its result. No color substitution.
 Program pixelSa=extSa;pixelSa.primary={0xfa44070000000000ull,vop(false,2,0,2,0,3,5,1,0),smp,0xf920000000000000ull,makeAlpha(0,0,2).back()};
 auto pixelSaSpv=translate_spirv(pixelSa);if(!dual_texture_fragment(pixelSa))return 78;
 // Scalar color fixture: independently allocated temporary and GPI lanes.
 Program gamma=af;gamma.flags=0x00180801;gamma.defaultUniformBase=0;gamma.defaultUniformWords=gamma.defaultContainerWords=4;
 gamma.parameters.push_back({"exponent",1,0,4,14,1,0});
 auto comp=[](unsigned op,unsigned db,unsigned dst,unsigned sb,unsigned src,unsigned chan,unsigned mask){
   return (6ull<<59)|(1ull<<55)|(uint64_t(op)<<41)|(uint64_t(chan)<<35)|(uint64_t(db)<<32)|(uint64_t(sb)<<30)|(uint64_t(dst)<<21)|(uint64_t(src)<<7)|mask;
 };
 uint64_t dualScalar=(4ull<<59)|(1ull<<55)|(1ull<<54)|(4ull<<44)|(1ull<<43)|(1ull<<38)|(2ull<<32)|(3ull<<30)|(2ull<<18)|(1ull<<16)|(3ull<<12)|(1ull<<10)|(1ull<<7);
 uint64_t rgbPack=(8ull<<59)|(1ull<<55)|(1ull<<48)|(6ull<<41)|(5ull<<38)|(15ull<<34)|(2ull<<32)|(2ull<<28)|(1ull<<16)|(2ull<<14)|(60ull<<8);
 uint64_t alphaPack=(8ull<<59)|(1ull<<55)|(1ull<<48)|(6ull<<41)|(5ull<<38)|(8ull<<34)|(2ull<<32)|(2ull<<30)|(2ull<<28)|(1ull<<19)|(1ull<<8);
 gamma.primary={0xfa44070000000000ull,comp(2,0,1,2,0,1,1),comp(2,0,1,2,0,0,2),comp(2,0,127,2,1,0,1),vop(false,0,61,3,0,0,1,3,0,0,4),dualScalar,comp(3,0,124,0,125,0,2),comp(3,0,124,2,0,0,4),rgbPack,alphaPack};
 if(!texture_fragment(gamma)||dual_texture_fragment(gamma))return 79;
 auto gammaSpv=translate_spirv(gamma);unsigned logs=0,exps=0;
 for(size_t i=5;i<gammaSpv.size();i+=gammaSpv[i]>>16)if((gammaSpv[i]&65535)==12){logs+=gammaSpv[i+4]==30;exps+=gammaSpv[i+4]==29;}
 if(logs!=3||exps!=3)return 80;
 for(auto [pc,bit]:{std::pair{1u,56u},std::pair{5u,16u},std::pair{9u,8u}}){
   auto invalid=gamma;invalid.primary[pc]^=1ull<<bit;
   if(texture_fragment(invalid))return 81;
   try{translate_spirv(invalid);return 82;}catch(const std::exception&){}
 }
 // Independently constructed conditional gradient sample. Both paths
 // calculate derivatives in uniform flow but only the chosen result survives.
 Program gradient=gen;gradient.flags=0x00180803;
 auto br=[](unsigned pred,unsigned delta){return (31ull<<59)|(uint64_t(pred)<<56)|(1ull<<38)|delta;};
 uint64_t branch_compare=(9ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<47)|(1ull<<42)|(2ull<<40)|(1ull<<39)|(1ull<<32)|(2ull<<30)|(3ull<<28)|(14ull<<14);
 auto dx=vop(false,0,0,2,0,2,0,3,3),dy=vop(false,0,1,2,0,2,0,3,4);
 auto gradSample=(smp&~(1ull<<39))|(3ull<<40);
 auto tempPack=makeAlpha(0,0,2).back()&~((3ull<<30)|(3ull<<28));
 gradient.primary={0xfa44070000000000ull,branch_compare,br(1,6),dx,dy,gradSample,0xf920000000000000ull,br(0,6),
   (vop(false,2,0,2,0,3,0,1,1)|(1ull<<52)),dx,dy,gradSample,0xf920000000000000ull,tempPack};
 if(!dual_texture_fragment(gradient)||!texture_fragment(gradient))return 83;
 auto branchSpv=translate_spirv(gradient);unsigned selects=0,ddx=0,ddy=0,explicitSamples=0;
 for(size_t i=5;i<branchSpv.size();i+=branchSpv[i]>>16){auto op=branchSpv[i]&65535;selects+=op==169;ddx+=op==207;ddy+=op==208;explicitSamples+=op==88;}
 if(selects!=4||ddx!=4||ddy!=4||explicitSamples!=2)return 84;
 for(auto [pc,word]:{std::pair<size_t,uint64_t>{2,br(1,0xfffff)}, {2,br(1,100)}, {2,br(2,6)}, {5,gradSample|2}, {6,br(0,1)}}){
   auto bad=gradient;bad.primary[pc]=word;if(dual_texture_fragment(bad))return 85;
   try{translate_spirv(bad);return 86;}catch(const std::exception&){}
 }
 // Constant predicates allow correlated forward branches without reading
 // a temporary that was only initialized on a different path.
 uint64_t ctest=(9ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<49)|(1ull<<48)|(1ull<<39)|(1ull<<32)|(2ull<<30)|(2ull<<28)|(3ull<<18);
 auto correlated=gradient;correlated.primary={
   0xfa44070000000000ull,branch_compare,br(1,7),dx,dy,gradSample,ctest|(2ull<<40),0xf920000000000000ull,br(0,2),
   ctest|(1ull<<40),br(5,6),vop(false,2,0,2,0,3,0,1,1),dx,dy,gradSample,0xf920000000000000ull,tempPack};
 auto correlatedSpv=translate_spirv(correlated);
 if(!dual_texture_fragment(correlated)||correlatedSpv.empty())return 87;
 // Alpha test must be selected along the same path as color. The
 // predicate is first initialized from a uniform, then ANDed with sampled A.
 Program branchAlpha=gradient;branchAlpha.flags=0x0018080b;
 branchAlpha.primary.front()=0xfa44210000000000ull;
 auto passUniform=(9ull<<59)|(1ull<<55)|(1ull<<51)|(1ull<<48)|(1ull<<47)|(1ull<<46)|(2ull<<42)|(2ull<<40)|(1ull<<39)|(1ull<<34)|(1ull<<32)|(3ull<<30)|(1ull<<28)|(14ull<<14);
 auto passSample=(passUniform&~(3ull<<30))|(2ull<<56)|(1ull<<36)|(1ull<<7);
 branchAlpha.primary.insert(branchAlpha.primary.begin()+1,passUniform);
 branchAlpha.primary.pop_back();
 branchAlpha.primary.insert(branchAlpha.primary.end(),{passSample,0xf9300006f0000000ull|(2ull<<41),0xf804014000000000ull,0xfa44070000000000ull,tempPack});
 auto branchAlphaSpv=translate_spirv(branchAlpha);unsigned branchKills=0,branchAnds=0;
 for(size_t i=5;i<branchAlphaSpv.size();i+=branchAlphaSpv[i]>>16){branchKills+=(branchAlphaSpv[i]&65535)==252;branchAnds+=(branchAlphaSpv[i]&65535)==167;}
 if(!dual_texture_fragment(branchAlpha)||branchKills!=1||branchAnds!=2)return 88;
 // Independent blend descriptor with separate RGB and alpha equations.
 auto blend=decode_blend(0x29453207u);
 if(!blend||blend->mask!=7||blend->colorFunc!=2||blend->alphaFunc!=3||blend->colorSrc!=5||blend->colorDst!=4||blend->alphaSrc!=9||blend->alphaDst!=2)return 25;
 if(decode_blend(0x00000010u)||decode_blend(0x0000600fu)||decode_blend(0x00b0000fu))return 26;
 auto opaque=decode_blend(15);if(!opaque||opaque->colorFunc||opaque->alphaFunc)return 27;
 if(vs[0]!=0x07230203||fs[0]!=0x07230203)return 1;
 f.literals[0]=0x3c000000u;if(fs==translate_spirv(f))return 2;
 f.primary[1]|=1ull<<56;try{translate_spirv(f);return 3;}catch(const UsseUnsupported& e){if(e.opcode!=7||e.index!=1||std::string(e.what()).find("0x")!=std::string::npos)return 13;std::cout<<e.what()<<"\n";}
 if(argc==2){
  auto cache=std::filesystem::path(argv[1])/"test-shader-cache";
  std::filesystem::remove_all(cache);bool hit=false;
  if(cached_spirv(v,cache,hit)!=vs||hit)return 8;
  if(cached_spirv(v,cache,hit)!=vs||!hit)return 9;
  for(auto& item:std::filesystem::directory_iterator(cache)){std::ofstream corrupt(item.path(),std::ios::binary|std::ios::trunc);corrupt<<"bad";}
  if(cached_spirv(v,cache,hit)!=vs||hit)return 10;
  if(cached_spirv(tv,cache,hit)!=tvs||hit)return 11;
  if(cached_spirv(tv,cache,hit)!=tvs||!hit)return 12;
  std::filesystem::remove_all(cache);
  // Encode an original vertex fixture into a plaintext GXP container.
  std::vector<uint8_t> blob(208);auto put=[&](size_t p,uint64_t n,unsigned count=4){for(unsigned j=0;j<count;++j)blob.at(p+j)=uint8_t(n>>(8*j));};
  put(0,0x00505847);blob[4]=1;blob[5]=4;put(8,blob.size());put(36,1);put(40,140);put(60,v.primary.size());put(64,92);
  for(unsigned j=0;j<v.primary.size();++j)put(156+8*j,v.primary[j],8);
  put(180,16);blob[184]=0;blob[185]=4;put(188,1);put(192,0);const char pname[]="position";for(unsigned j=0;j<sizeof(pname);++j)blob[196+j]=pname[j];
  auto warm=warm_shader_cache(blob,cache);if(warm.candidates!=1||warm.translated!=1||warm.hits||warm.rejected||warm.limited)return 64;
  auto hot=warm_shader_cache(blob,cache);if(hot.candidates!=1||hot.translated!=1||hot.hits!=1)return 65;
  if(warm_shader_cache({},cache).candidates)return 66;
  std::filesystem::remove_all(cache);
  std::string path=argv[1];for(auto [name,data]:{std::pair{"guest.vert.spv",&vs},std::pair{"guest.frag.spv",&fs},std::pair{"texture.vert.spv",&tvs},std::pair{"texture.frag.spv",&tfs},std::pair{"matrix-repeat.vert.spv",&mvs},std::pair{"position3.vert.spv",&xyzVs},std::pair{"vertex-color.vert.spv",&cvSpv},std::pair{"vertex-color.frag.spv",&cfSpv},std::pair{"dual-sample.frag.spv",&dualSpv},std::pair{"dual-gradient.frag.spv",&gradSpv},std::pair{"generic-primary.frag.spv",&genSpv},std::pair{"external-sa.frag.spv",&extSaSpv},std::pair{"external-sa-pixel.frag.spv",&pixelSaSpv},std::pair{"offset.vert.spv",&offsetSpv},std::pair{"gamma.frag.spv",&gammaSpv},std::pair{"branch-gradient.frag.spv",&branchSpv},std::pair{"branch-alpha.frag.spv",&branchAlphaSpv},std::pair{"correlated-gradient.frag.spv",&correlatedSpv},std::pair{"generic-alpha.frag.spv",&genAlphaSpv},std::pair{"alpha-test.frag.spv",&afs},std::pair{"tint.frag.spv",&tintFs},std::pair{"add.frag.spv",&addFs},std::pair{"tint-alpha.frag.spv",&tintAlphaFs},std::pair{"uniform-color.frag.spv",&clearFs},std::pair{"uniform-swizzle.frag.spv",&swizzleFs},std::pair{"sample-pack.frag.spv",&packedFs},std::pair{"alpha-swizzle.frag.spv",&alphaSwizzleFs}}){std::ofstream out(path+"/"+name,std::ios::binary);out.write(reinterpret_cast<const char*>(data->data()),data->size()*4);if(!out)return 4;}}
 std::cout<<"USSE VMOV fields -> SPIR-V (vertex input / literal fragment), mutation and rejection tests passed\n";
}
