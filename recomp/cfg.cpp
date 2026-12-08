#include "cfg.hpp"
#include "pair_transfer.hpp"
#include "thumb_indexed.hpp"
#include "vita.hpp"
#include <capstone/capstone.h>
#include <capstone/arm.h>
#include <fmt/format.h>
#include <map>
#include <bit>
#include <atomic>
#include <algorithm>
#include <set>
#include <vector>
#include <fstream>
#include <stdexcept>
namespace pitaya {
namespace {
struct Decoder{
  csh h{};
  explicit Decoder(bool thumb){if(cs_open(CS_ARCH_ARM,thumb?CS_MODE_THUMB:CS_MODE_ARM,&h)!=CS_ERR_OK)throw std::runtime_error("decoder init");if(cs_option(h,CS_OPT_DETAIL,CS_OPT_ON)!=CS_ERR_OK){cs_close(&h);throw std::runtime_error("decoder detail");}}
  ~Decoder(){cs_close(&h);}
};
struct Ins {cs_insn* p{};size_t count=0;~Ins(){if(p)cs_free(p,count);}};
std::string reg(unsigned r){
  if(r>=ARM_REG_R0&&r<=ARM_REG_R12)return fmt::format("s.r[{}]",r-ARM_REG_R0);
  if(r==ARM_REG_SP)return "s.r[13]";
  if(r==ARM_REG_LR)return "s.r[14]";
  throw std::runtime_error("PC operand unsupported");
}
std::string operand(const cs_arm_op& o){
  if(o.shift.type!=ARM_SFT_INVALID)throw std::runtime_error("shift unsupported");
  if(o.type==ARM_OP_REG)return reg(o.reg);
  if(o.type==ARM_OP_IMM)return fmt::format("{}u",uint32_t(o.imm));
  throw std::runtime_error("unsupported operand");
}
struct FReg{unsigned offset,size;};
FReg fregister(unsigned r){
 if(r>=ARM_REG_S0&&r<=ARM_REG_S31)return {4*(r-ARM_REG_S0),4};
 if(r>=ARM_REG_D0&&r<=ARM_REG_D31)return {8*(r-ARM_REG_D0),8};
 if(r>=ARM_REG_Q0&&r<=ARM_REG_Q15)return {16*(r-ARM_REG_Q0),16};
 return {0,0};
}
std::string condition(arm_cc c){
  switch(c){
    case ARM_CC_AL:return "true";case ARM_CC_EQ:return "s.z";case ARM_CC_NE:return "!s.z";
    case ARM_CC_HS:return "s.c";case ARM_CC_LO:return "!s.c";case ARM_CC_MI:return "s.n";case ARM_CC_PL:return "!s.n";
    case ARM_CC_VS:return "s.v";case ARM_CC_VC:return "!s.v";case ARM_CC_HI:return "s.c&&!s.z";case ARM_CC_LS:return "!s.c||s.z";
    case ARM_CC_GE:return "s.n==s.v";case ARM_CC_LT:return "s.n!=s.v";case ARM_CC_GT:return "!s.z&&s.n==s.v";case ARM_CC_LE:return "s.z||s.n!=s.v";
    default:throw std::runtime_error("invalid condition");
  }
}
constexpr auto prefix=R"CPP(#include <cstdint>
#include <atomic>
#include <cstddef>
#include <bit>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <mutex>
// Shared by all generated guest runs in this translation unit. Hash collisions
// may conservatively clear reservations, as permitted by ARM.
static std::mutex guest_memory_guard;
static uint64_t guest_store_epoch[256]{};
struct State {
  uint32_t r[16]{};
  uint8_t fp[256]{};uint32_t fpscr=0;
  bool n=false,z=false,c=false,v=false,q=false;
  uint8_t* mem=nullptr;
  uint32_t base=0;
  size_t size=0;
  bool fault=false;uint32_t itNext=0;
  bool reserved=false;uint32_t reservationAddress=0,reservationValue=0;uint64_t reservationEpoch=0;
  static unsigned bucket(uint32_t a){return (a>>2)&255u;}
  void invalidate(){reserved=false;std::lock_guard lk(guest_memory_guard);for(auto& e:guest_store_epoch)++e;}
  void nz(uint32_t x){n=x>>31;z=x==0;}
  uint32_t add(uint32_t a,uint32_t b,bool flags){
    uint32_t x=a+b;if(flags){nz(x);c=uint64_t(a)+b>UINT32_MAX;v=((~(a^b)&(a^x))>>31)!=0;}return x;
  }
  uint32_t sub(uint32_t a,uint32_t b,bool flags){
    uint32_t x=a-b;if(flags){nz(x);c=a>=b;v=(((a^b)&(a^x))>>31)!=0;}return x;
  }
  uint32_t adc(uint32_t a,uint32_t b,bool flags){
    auto wide=uint64_t(a)+b+uint32_t(c);auto signedWide=int64_t(int32_t(a))+int64_t(int32_t(b))+uint32_t(c);uint32_t x=uint32_t(wide);
    if(flags){nz(x);c=wide>UINT32_MAX;v=signedWide>INT32_MAX||signedWide<INT32_MIN;}return x;
  }
  uint32_t sat(uint32_t value,unsigned width,bool sign){
    auto x=int64_t(int32_t(value));auto hi=sign?(int64_t(1)<<(width-1))-1:(int64_t(1)<<width)-1;auto lo=sign?-(int64_t(1)<<(width-1)):0;
    if(x<lo){x=lo;q=true;}if(x>hi){x=hi;q=true;}return uint32_t(x);
  }
  void vext(unsigned d,unsigned a,unsigned b,unsigned len,unsigned off){
    uint8_t tmp[16];for(unsigned i=0;i<len;++i){unsigned j=i+off;tmp[i]=j<len?fp[a+j]:fp[b+j-len];}for(unsigned i=0;i<len;++i)fp[d+i]=tmp[i];
  }
  void vzip(unsigned a,unsigned b,unsigned len,unsigned lane){
    uint8_t tmp[32];for(unsigned i=0;i<len;i+=lane)for(unsigned j=0;j<lane;++j){tmp[2*i+j]=fp[a+i+j];tmp[2*i+lane+j]=fp[b+i+j];}
    for(unsigned i=0;i<len;++i){fp[a+i]=tmp[i];fp[b+i]=tmp[i+len];}
  }
  uint32_t shift(uint32_t x,uint32_t count,unsigned kind,bool set,bool byReg){
    if(byReg)count&=255u;
    bool carry=c;uint32_t result=x;
    if(kind==4){result=(uint32_t(c)<<31)|(x>>1);carry=x&1;}
    else if(count){
      switch(kind){
        case 0:carry=count<=32?((x>>(32-count))&1):false;result=count<32?x<<count:0;break;
        case 1:carry=count<=32?((x>>(count-1))&1):false;result=count<32?x>>count:0;break;
        case 2:{bool sign=x>>31;carry=count>=32?sign:((x>>(count-1))&1);result=count>=32?(sign?UINT32_MAX:0):((x>>count)|(sign?(UINT32_MAX<<(32-count)):0));break;}
        case 3:{unsigned n=count&31;result=n?((x>>n)|(x<<(32-n))):x;carry=result>>31;break;}
      }
    }
    if(set){c=carry;nz(result);}return result;
  }
  uint64_t fget(unsigned off,unsigned n){uint64_t x=0;for(unsigned i=0;i<n;++i)x|=uint64_t(fp[off+i])<<(8*i);return x;}
  void fput(unsigned off,unsigned n,uint64_t x){for(unsigned i=0;i<n;++i)fp[off+i]=uint8_t(x>>(8*i));}
  float f32(unsigned off){return std::bit_cast<float>(uint32_t(fget(off,4)));}
  double f64(unsigned off){return std::bit_cast<double>(fget(off,8));}
  void p32(unsigned off,float x){fput(off,4,std::bit_cast<uint32_t>(x));}
  void p64(unsigned off,double x){fput(off,8,std::bit_cast<uint64_t>(x));}
  void fcmp(double a,double b){fpscr=(fpscr&0x0fffffffu)|(std::isnan(a)||std::isnan(b)?0x30000000u:a==b?0x60000000u:a<b?0x80000000u:0x20000000u);}
  uint32_t fcvt(double x,bool sign){if(std::isnan(x))return 0;if(sign){if(x>=2147483648.0)return 0x7fffffffu;if(x<=-2147483648.0)return 0x80000000u;return uint32_t(int32_t(x));}if(x<=0)return 0;if(x>=4294967296.0)return UINT32_MAX;return uint32_t(x);}
  void vcopy(unsigned d,unsigned a,unsigned n){uint8_t tmp[16];for(unsigned i=0;i<n;++i)tmp[i]=fp[a+i];for(unsigned i=0;i<n;++i)fp[d+i]=tmp[i];}
  void vector_bin(unsigned d,unsigned a,unsigned b,unsigned total,unsigned lane,unsigned op,bool fl){
    uint8_t tmp[16];for(unsigned i=0;i<total;i+=lane){
      uint64_t v;if(fl){float x=f32(a+i),y=f32(b+i);v=std::bit_cast<uint32_t>(op==0?x+y:op==1?x-y:x*y);}
      else{auto x=fget(a+i,lane),y=fget(b+i,lane);v=op==0?x+y:op==1?x-y:x*y;}
      for(unsigned j=0;j<lane;++j)tmp[i+j]=uint8_t(v>>(8*j));
    }for(unsigned i=0;i<total;++i)fp[d+i]=tmp[i];
  }
  bool valid(uint32_t a,unsigned n=4){return mem&&a>=base&&uint64_t(a)-base<=size&&size-(a-base)>=n;}
  uint64_t rawRead(uint32_t a,unsigned n){if(!valid(a,n)){fault=true;return 0;}uint64_t x=0;for(unsigned i=0;i<n;++i)x|=uint64_t(mem[a-base+i])<<(8*i);return x;}
  void rawWrite(uint32_t a,uint64_t x,unsigned n){if(!valid(a,n)){fault=true;return;}for(unsigned i=0;i<n;++i){mem[a-base+i]=uint8_t(x>>(8*i));++guest_store_epoch[bucket(a+i)];}}
  uint64_t read(uint32_t a,unsigned n){std::lock_guard lk(guest_memory_guard);return rawRead(a,n);}
  void write(uint32_t a,uint64_t x,unsigned n){std::lock_guard lk(guest_memory_guard);rawWrite(a,x,n);}
  uint32_t ldrex(uint32_t a){
    if((a&3)||!valid(a)){fault=true;return 0;}
    std::lock_guard lk(guest_memory_guard);
    reserved=true;reservationAddress=a;reservationEpoch=guest_store_epoch[bucket(a)];return reservationValue=uint32_t(rawRead(a,4));
  }
  uint32_t strex(uint32_t a,uint32_t value){
    if((a&3)||!valid(a)){fault=true;reserved=false;return 1;}
    std::lock_guard lk(guest_memory_guard);
    bool ok=reserved&&reservationAddress==a&&reservationEpoch==guest_store_epoch[bucket(a)]&&rawRead(a,4)==reservationValue;
    reserved=false;if(ok)rawWrite(a,value,4);return ok?0:1;
  }
  uint32_t load(uint32_t a){return uint32_t(read(a,4));}
  void store(uint32_t a,uint32_t x){write(a,x,4);}
  static uint32_t sx(uint32_t x,unsigned bits){if(bits==32)return x;uint32_t mask=(1u<<bits)-1;uint32_t sign=1u<<(bits-1);return ((x&mask)^sign)-sign;}
  static uint32_t reverse(uint32_t x){x=((x&0x55555555u)<<1)|((x>>1)&0x55555555u);x=((x&0x33333333u)<<2)|((x>>2)&0x33333333u);x=((x&0x0f0f0f0fu)<<4)|((x>>4)&0x0f0f0f0fu);return swap(x);}
  static uint32_t swap(uint32_t x){return (x<<24)|((x&0xff00u)<<8)|((x>>8)&0xff00u)|(x>>24);}
  static uint32_t divide(uint32_t a,uint32_t b,bool sign){if(!b)return 0;if(!sign)return a/b;return uint32_t(int64_t(int32_t(a))/int64_t(int32_t(b)));}
};
static thread_local uint32_t guest_tls_pointer=0;
static thread_local uint32_t guest_watchdog_ms=10000;
extern "C" void pitaya_guest_set_watchdog_ms(uint32_t ms){guest_watchdog_ms=ms&&ms<=10000?ms:10000;}
extern "C" void pitaya_guest_set_tls(uint32_t address){guest_tls_pointer=address;}
using Import = int(*)(void*,uint32_t,uint32_t,uint32_t*,uint8_t*,uint32_t,size_t);
extern "C" int pitaya_guest_run(uint32_t* regs,uint32_t* nzcv,uint8_t* mem,uint32_t base,size_t size,uint32_t budget,uint32_t start,Import call,void* ctx){
  if(!regs||!nzcv)return -3;
  State s;for(unsigned i=0;i<16;++i)s.r[i]=regs[i];s.mem=mem;s.base=base;s.size=size;
  s.n=(*nzcv>>31)&1;s.z=(*nzcv>>30)&1;s.c=(*nzcv>>29)&1;s.v=(*nzcv>>28)&1;s.q=(*nzcv>>27)&1;
  auto finish=[&](int result){for(unsigned i=0;i<16;++i)regs[i]=s.r[i];*nzcv=(uint32_t(s.n)<<31)|(uint32_t(s.z)<<30)|(uint32_t(s.c)<<29)|(uint32_t(s.v)<<28)|(uint32_t(s.q)<<27);return result;};
)CPP";
}
static std::string lift(MappedElf& image,const std::vector<Nid>& symbols,std::string* report=nullptr,std::string* decodedReport=nullptr,CfgAnalysis* analysis=nullptr,const VitaModule* module=nullptr,bool firstBoot=false,bool expanded=true){
  const uint32_t entry=image.entry;
  Decoder arm(false),thumbDecoder(true);
  std::set<uint32_t> pending{entry};if(module)for(auto init:module->initializers)pending.insert(init);std::map<uint32_t,std::string> cases;std::set<uint32_t> interiors;
  std::map<uint32_t,Nid> imports;
  std::map<uint32_t,std::pair<uint32_t,unsigned>> itMembers;
  std::set<uint32_t> coveredBytes;
  std::map<uint32_t,unsigned> decodedWidths;
  size_t decoded=0,linked=0,pointerSeeds=0;
  for(const auto& n:symbols){
    if(n.exportUnavailable||n.main_export())continue;
    if(n.variable){if(n.imported&&!n.target&&!analysis)throw std::runtime_error("variable imports unsupported");continue;}
    if(n.imported){auto [it,ok]=imports.emplace(n.address&~1u,n);if(!ok&&(it->second.nid!=n.nid||it->second.library!=n.library))throw std::runtime_error("ambiguous import address");}
    else if(n.nid!=0x935CD196u && n.nid!=0x79F8E492u && n.nid!=0x913482A9u) {
      // Export records can also contain metadata; only executable function addresses are seeds.
      for(const auto& r:image.regions)if((r.flags&1)&&(n.address&~1u)>=r.base&&uint64_t(n.address&~1u)-r.base<r.data.size())pending.insert(n.address);
    }
  }
  for(const auto& [address,n]:imports)pending.insert(n.address);
  auto enqueue=[&](uint32_t a){if(!cases.contains(a))pending.insert(a);};
  auto pointerSeed=[&](uint32_t target){
    if(target==0||cases.contains(target)||pending.contains(target)||imports.contains(target&~1u))return;
    bool th=target&1;uint32_t p=target&~1u;
    if(!th&&(p&3))return;
    for(auto& r:image.regions){
      if(!(r.flags&1)||p<r.base||uint64_t(p)-r.base+2>r.data.size())continue;
      Ins probe;probe.count=cs_disasm(th?thumbDecoder.h:arm.h,r.data.data()+p-r.base,r.data.size()-(p-r.base),p,1,&probe.p);
      if(probe.count&&probe.p->id==ARM_INS_PUSH){
        pending.insert(target);++pointerSeeds;
      }return;
    }
  };
  // Only aligned pointers to a recognizable executable PUSH prologue. No raw
  // executable sweep: literal pools and arbitrary data must not become code.
  for(const auto& r:image.regions)if(!(r.flags&1))for(size_t i=0;i+4<=r.data.size();i+=4){
    uint32_t p=0;for(unsigned j=0;j<4;++j)p|=uint32_t(r.data[i+j])<<(8*j);pointerSeed(p);
  }
  // Additional bounded seeds only from contiguous executable-pointer tables in
  // non-executable data. A leaf candidate must decode to an explicit BX LR
  // within 12 instructions with no intervening control flow.
  if(expanded&&(analysis||firstBoot)){
    auto leaf=[&](uint32_t target){
      uint32_t p=target&~1u;bool th=target&1;
      if(!th&&(p&3))return false;
      for(auto& r:image.regions){
        if(!(r.flags&1)||p<r.base||uint64_t(p)-r.base+2>r.data.size())continue;
        Ins seq;seq.count=cs_disasm(th?thumbDecoder.h:arm.h,r.data.data()+p-r.base,std::min<size_t>(48,r.data.size()-(p-r.base)),p,12,&seq.p);
        for(size_t i=0;i<seq.count;++i){
          auto& ins=seq.p[i];auto& a=ins.detail->arm;
          if(ins.id==ARM_INS_BX&&a.op_count==1&&a.operands[0].type==ARM_OP_REG&&a.operands[0].reg==ARM_REG_LR)return i>0;
          switch(ins.id){case ARM_INS_NOP:case ARM_INS_MOV:case ARM_INS_MOVW:case ARM_INS_MOVT:case ARM_INS_ADD:case ARM_INS_SUB:case ARM_INS_AND:case ARM_INS_ORR:case ARM_INS_EOR:case ARM_INS_LDR:case ARM_INS_LDRB:case ARM_INS_CMP:break;default:return false;}
          for(unsigned j=0;j<a.op_count;++j)if(a.operands[j].type==ARM_OP_REG&&a.operands[j].reg==ARM_REG_PC)return false;
        }
        return false;
      }
      return false;
    };
    unsigned newSeeds=0;
    for(const auto& r:image.regions)if(!(r.flags&1)){
      for(size_t i=0;i+8<=r.data.size()&&newSeeds<4096;i+=4){
        auto word=[&](size_t j){uint32_t x=0;for(unsigned k=0;k<4;++k)x|=uint32_t(r.data[j+k])<<(8*k);return x;};
        uint32_t a=word(i),b=word(i+4);
        if(a==b||!a||!b||!leaf(a)||!leaf(b))continue;
        for(auto x:{a,b})if(!imports.contains(x&~1u)&&pending.insert(x).second){++pointerSeeds;++newSeeds;}
      }
    }
  }
  while(!pending.empty()){
    uint32_t key=*pending.begin();pending.erase(pending.begin());
    if(cases.contains(key))continue;
    bool thumb=key&1;uint32_t pc=key&~1u;auto& d=thumb?thumbDecoder:arm;
    if(cases.size()>=(firstBoot?262144u:65536u)){if(analysis){analysis->truncated=true;break;}if(firstBoot)break;throw std::runtime_error("CFG instruction limit");}
    if(interiors.contains(key)||(!thumb&&pc%4)){if(analysis){++analysis->blockedTargets;continue;}if(firstBoot){cases.emplace(key,"return finish(-3);");continue;}throw std::runtime_error(fmt::format("CFG invalid target at {:08x}",key));}
    if(auto it=imports.find(pc);it!=imports.end()){
      ++linked;
      if(it->second.target){enqueue(it->second.target);cases.emplace(key,fmt::format("pc={}u;break;",it->second.target));continue;}
      cases.emplace(key,fmt::format("if(!call)return finish(-4);s.invalidate();int status=call(ctx,{}u,{}u,s.r,s.mem,s.base,s.size);s.invalidate();if(status)return finish(status);pc=s.r[14];break;",it->second.library,it->second.nid));
      continue;
    }
    auto r=std::find_if(image.regions.begin(),image.regions.end(),[&](const Region& a){return (a.flags&1)&&pc>=a.base&&uint64_t(pc)-a.base<a.data.size();});
    if(r==image.regions.end()){if(analysis){++analysis->blockedTargets;continue;}if(firstBoot){cases.emplace(key,"return finish(-3);");continue;}throw std::runtime_error(fmt::format("CFG target outside executable segment at {:08x}",key));}
    auto member=itMembers.find(key);uint32_t decodeStart=member==itMembers.end()?pc:member->second.first;
    unsigned count=member==itMembers.end()?1:member->second.second+1;
    if(decodeStart<r->base){if(analysis){++analysis->blockedTargets;continue;}if(firstBoot){cases.emplace(key,"return finish(-3);");continue;}throw std::runtime_error("IT block crosses segment");}
    const uint8_t* data=r->data.data()+(decodeStart-r->base);size_t left=r->data.size()-(decodeStart-r->base);
    Ins ins;ins.count=cs_disasm(d.h,data,left,decodeStart,count,&ins.p);
    if(ins.count!=count||ins.p[count-1].address!=pc||uint64_t(pc)+ins.p[count-1].size>UINT32_MAX){if(analysis){++analysis->blockedTargets;continue;}if(firstBoot){cases.emplace(key,"return finish(-3);");continue;}throw std::runtime_error(fmt::format("CFG decode failed at {:08x}",key));}
    auto* instruction=&ins.p[count-1];uint32_t addr=pc+instruction->size;
    ++decoded;decodedWidths.emplace(key,instruction->size);for(uint32_t x=pc;x<addr;++x)coveredBytes.insert(x);
    try{
    for(uint32_t a=pc+2;a<addr;a+=2){uint32_t k=a|uint32_t(thumb);if(cases.contains(k)||pending.contains(k))throw std::runtime_error("overlapping instructions");interiors.insert(k);}
    auto next=uint32_t(addr)|uint32_t(thumb);auto& a=instruction->detail->arm;auto id=instruction->id;
    if(thumb&&((instruction->size==2&&instruction->bytes[0]==0x00&&instruction->bytes[1]==0xbf)||(instruction->size==4&&instruction->bytes[0]==0xaf&&instruction->bytes[1]==0xf3&&instruction->bytes[2]==0x00&&instruction->bytes[3]==0x80)))id=ARM_INS_NOP;
    auto fail=[&](){throw std::runtime_error(fmt::format("unsupported at {:08x}: {} {} (id {}, operands {}, writeback {}, bytes {:02x} {:02x} {:02x} {:02x})",pc,instruction->mnemonic,instruction->op_str,id,a.op_count,a.writeback,instruction->bytes[0],instruction->bytes[1],instruction->bytes[2],instruction->bytes[3]));};
    if((a.writeback&&id!=ARM_INS_PUSH&&id!=ARM_INS_POP&&id!=ARM_INS_VPUSH&&id!=ARM_INS_VPOP&&id!=ARM_INS_VLDMIA&&id!=ARM_INS_VLDMDB&&id!=ARM_INS_VSTMIA&&id!=ARM_INS_VSTMDB&&id!=ARM_INS_LDM&&id!=ARM_INS_STM&&id!=ARM_INS_LDMIB&&id!=ARM_INS_LDMDA&&id!=ARM_INS_LDMDB&&id!=ARM_INS_STMIB&&id!=ARM_INS_STMDA&&id!=ARM_INS_STMDB&&id!=ARM_INS_VMRS&&id!=ARM_INS_LDR&&id!=ARM_INS_STR&&id!=ARM_INS_LDRB&&id!=ARM_INS_STRB&&id!=ARM_INS_LDRD&&id!=ARM_INS_STRD&&id!=ARM_INS_LDRH&&id!=ARM_INS_STRH&&id!=ARM_INS_LDRSB&&id!=ARM_INS_LDRSH))fail();
    auto cond=(id==ARM_INS_IT||id==ARM_INS_CLREX||((!thumb||member==itMembers.end())&&(id==ARM_INS_PLD||id==ARM_INS_PLI))||(thumb&&member==itMembers.end()&&(id==ARM_INS_NOP||id==ARM_INS_DMB||id==ARM_INS_BKPT||id==ARM_INS_TBB||id==ARM_INS_TBH)))?std::string("true"):condition(a.cc);std::string op;bool falls=true;
    auto dst=[&](){if(!a.op_count||a.operands[0].type!=ARM_OP_REG)fail();return reg(a.operands[0].reg);};
    auto val=[&](unsigned n){if(n>=a.op_count)fail();return operand(a.operands[n]);};
    auto go=[](uint32_t target){return fmt::format("pc={}u;break;",target);};
    // Operand2 shifts: logical S variants take carry from the shifter;
    // arithmetic instructions compute carry themselves.
    auto shifted=[&](unsigned i,bool carry){
      if(i>=a.op_count)fail();
      const auto& o=a.operands[i];
      if(o.shift.type==ARM_SFT_INVALID)return operand(o);
      if(o.type!=ARM_OP_REG)fail();
      unsigned kind=0;bool byReg=false;
      switch(o.shift.type){
        case ARM_SFT_LSL:kind=0;break;case ARM_SFT_LSR:kind=1;break;
        case ARM_SFT_ASR:kind=2;break;case ARM_SFT_ROR:kind=3;break;
        case ARM_SFT_RRX:kind=4;break;
        case ARM_SFT_LSL_REG:kind=0;byReg=true;break;case ARM_SFT_LSR_REG:kind=1;byReg=true;break;
        case ARM_SFT_ASR_REG:kind=2;byReg=true;break;case ARM_SFT_ROR_REG:kind=3;byReg=true;break;
        default:fail();
      }
      if(!byReg&&kind!=4&&o.shift.value>32)fail();
      auto count=byReg?reg(o.shift.value):std::to_string(kind==4?1u:o.shift.value)+"u";
      return fmt::format("s.shift({},{},{}u,{},{})",reg(o.reg),count,kind,carry?"true":"false",byReg?"true":"false");
    };
    if(id==ARM_INS_IT){
      if(!thumb||member!=itMembers.end()||instruction->size!=2)fail();
      unsigned mask=instruction->bytes[0]&15;if(!mask)fail();unsigned length=4-std::countr_zero(mask);
      Ins block;block.count=cs_disasm(d.h,data,left,pc,length+1,&block.p);if(block.count!=length+1)fail();
      for(unsigned i=1;i<=length;++i){uint32_t target=uint32_t(block.p[i].address)|1u;if(cases.contains(target)||itMembers.contains(target))fail();itMembers.emplace(target,std::pair{pc,i});}
      op=fmt::format("s.itNext={}u;",next);
    }else if(id==ARM_INS_BX&&a.op_count==1&&a.operands[0].type==ARM_OP_REG){op="pc="+val(0)+";break;";falls=cond!="true";}
    else if((id==ARM_INS_BL||id==ARM_INS_BLX)&&a.op_count==1){
      enqueue(next);
      if(a.operands[0].type==ARM_OP_IMM){auto target=(uint32_t(a.operands[0].imm)&~1u)|uint32_t(id==ARM_INS_BL?thumb:!thumb);enqueue(target);op=fmt::format("s.r[14]={}u;{}",next,go(target));}
      else if(id==ARM_INS_BLX&&a.operands[0].type==ARM_OP_REG){op=fmt::format("{{auto target={};s.r[14]={}u;pc=target;break;}}",val(0),next);}
      else fail();
    }
    else if((id==ARM_INS_CBZ||id==ARM_INS_CBNZ)&&thumb&&member==itMembers.end()&&a.op_count==2&&a.operands[0].type==ARM_OP_REG&&a.operands[1].type==ARM_OP_IMM){
      auto target=uint32_t(a.operands[1].imm)|1u;enqueue(target);
      op="if("+val(0)+(id==ARM_INS_CBZ?"==0":"!=0")+"){"+go(target)+"}";
    }
    else if(id==ARM_INS_B&&a.op_count==1&&a.operands[0].type==ARM_OP_IMM){auto target=(uint32_t(a.operands[0].imm)&~1u)|uint32_t(thumb);enqueue(target);op=go(target);falls=cond!="true";}
    else if((id==ARM_INS_TBB||id==ARM_INS_TBH)&&thumb&&instruction->size==4){
      // Only a proven local switch pattern: CMP Rm,#N; BHI default;
      // TBB/TBH [PC,Rm]. Do not infer arbitrary tables or sweep executable data.
      if(member!=itMembers.end()||cond!="true"||pc-r->base<4)fail();
      auto half=[&](uint32_t p){auto v=image.at(p,2);return unsigned(v[0])|(unsigned(v[1])<<8);};
      unsigned first=half(pc),second=half(pc+2),rm=second&15;
      bool word=id==ARM_INS_TBH;
      if(first!=0xe8dfu||(second&0xfff0u)!=(word?0xf010u:0xf000u)||rm>7)fail();
      unsigned cmp=half(pc-4),bhi=half(pc-2);
      if((cmp&0xff00u)!=(0x2800u|(rm<<8))||(bhi&0xff00u)!=0xd800u)fail();
      unsigned count=(cmp&255)+1,width=word?2:1;
      uint32_t table=pc+4;
      auto tableBytes=image.at(table,count*width);
      std::vector<uint32_t> targets;
      for(unsigned i=0;i<count;++i){
        unsigned off=tableBytes[i*width];if(word)off|=unsigned(tableBytes[i*width+1])<<8;
        uint64_t dest=uint64_t(table)+2u*off;
        if(dest<uint64_t(table)+count*width||dest>UINT32_MAX)fail();
        bool executable=std::any_of(image.regions.begin(),image.regions.end(),[&](const Region& v){return (v.flags&1)&&dest>=v.base&&dest-v.base+2<=v.data.size();});
        if(!executable)fail();
        targets.push_back(uint32_t(dest)|1u);
      }
      for(auto dest:targets)enqueue(dest);
      // Use runtime table contents and index bounds; modified tables still
      // need a discovered target, otherwise dispatch traps.
      op=fmt::format("{{uint32_t index=s.r[{}];if(index>={}u)return finish(-3);auto offset=s.read({}u+index*{}u,{});if(s.fault)return finish(-2);pc=({}u+2u*uint32_t(offset))|1u;break;}}",rm,count,table,width,width,table);
      falls=false;
    }
    else if(id==ARM_INS_MRC&&instruction->size==4){
      uint32_t raw=uint32_t(instruction->bytes[0])|(uint32_t(instruction->bytes[1])<<8)|(uint32_t(instruction->bytes[2])<<16)|(uint32_t(instruction->bytes[3])<<24);
      if(thumb)raw=(raw<<16)|(raw>>16); // T32 is stored as two little-endian halfwords.
      // MRC p15,0,Rt,c13,c0,3 reads the user read-only thread pointer.
      if((raw&0x0fff0fffu)!=0x0e1d0f70u||((raw>>12)&15)==15)fail();
      uint32_t offset=0;
      if(module&&!module->tlsRanges.empty()){
        auto range=std::find_if(module->tlsRanges.begin(),module->tlsRanges.end(),[&](const auto& r){return pc>=r.base&&uint64_t(pc)-r.base<r.size;});
        if(range==module->tlsRanges.end()||!range->hasTemplate)fail();
        offset=range->offset;
      }
      op=fmt::format("if(!guest_tls_pointer)return finish(-2);s.r[{}]=guest_tls_pointer+{}u;",(raw>>12)&15,offset);
    }
    else if(id==ARM_INS_CLREX){op="s.reserved=false;";}
    else if(id==ARM_INS_LDREX||id==ARM_INS_STREX){
      bool store=id==ARM_INS_STREX;unsigned mi=store?2:1;
      if(a.op_count!=mi+1||a.operands[mi].type!=ARM_OP_MEM||a.writeback)fail();
      const auto& m=a.operands[mi];
      if(m.mem.base==ARM_REG_PC||m.mem.index!=ARM_REG_INVALID||m.shift.type!=ARM_SFT_INVALID||m.mem.disp<0||(!thumb&&m.mem.disp)||(thumb&&(m.mem.disp>1020||(m.mem.disp&3))))fail();
      auto d=dst(),b=reg(m.mem.base),address=b+"+"+std::to_string(uint32_t(m.mem.disp))+"u";
      if(store){auto t=val(1);if(a.operands[1].type!=ARM_OP_REG||d==b||d==t)fail();op=d+"=s.strex("+address+","+t+");if(s.fault)return finish(-2);";}
      else op=d+"=s.ldrex("+address+");if(s.fault)return finish(-2);";
    }
    else if(id==ARM_INS_NOP||id==ARM_INS_PLD||id==ARM_INS_PLI){}
    else if(id==ARM_INS_DMB){op="std::atomic_thread_fence(std::memory_order_seq_cst);";}
    else if(id==ARM_INS_BKPT){op="return finish(-9);";falls=cond!="true";}
    else if((id==ARM_INS_MOVW||id==ARM_INS_MOVT)&&a.op_count==2&&a.operands[1].type==ARM_OP_IMM){
      auto dest=dst();op=dest+"="+(id==ARM_INS_MOVT?"("+dest+"&65535u)|("+val(1)+"<<16)":val(1))+";";
    }
    else if((id==ARM_INS_VLDMIA||id==ARM_INS_VLDMDB||id==ARM_INS_VSTMIA||id==ARM_INS_VSTMDB)&&instruction->size==4){
      uint32_t w=0;for(unsigned i=0;i<4;++i)w|=uint32_t(instruction->bytes[i])<<(8*i);
      if(thumb)w=(w<<16)|(w>>16);
      bool load=id==ARM_INS_VLDMIA||id==ARM_INS_VLDMDB,db=id==ARM_INS_VLDMDB||id==ARM_INS_VSTMDB;
      bool wb=w&(1u<<21),p=w&(1u<<24),u=w&(1u<<23),d=w&(1u<<8);
      unsigned rn=(w>>16)&15,vd=(w>>12)&15,hi=(w>>22)&1,words=w&255;
      unsigned first=d?(vd+16*hi)*8:(2*vd+hi)*4,total=words*4;
      if((w&0x0e000e00u)!=0x0c000a00u||rn==15||bool(w&(1u<<20))!=load||p!=db||u==db||
        (db&&!wb)||!words||(d&&((words&1)||words>32))||(!d&&words>32)||first+total>(d?256u:128u))fail();
      op=fmt::format("{{uint32_t original=s.r[{}];uint32_t addr=original{};if((addr&3u)||!s.valid(addr,{}))return finish(-2);",rn,db?"-"+std::to_string(total)+"u":"",total);
      for(unsigned i=0;i<total;i+=4){
        if(load)op+=fmt::format("s.fput({},4,s.read(addr+{}u,4));",first+i,i);
        else op+=fmt::format("s.write(addr+{}u,s.fget({},4),4);",i,first+i);
      }
      if(wb)op+=fmt::format("s.r[{}]={};",rn,db?"addr":"original+"+std::to_string(total)+"u");
      op+="}";
    }
    else if((id==ARM_INS_VPUSH||id==ARM_INS_VPOP)&&a.op_count){
      const bool pop=id==ARM_INS_VPOP;
      std::vector<FReg> regs;
      for(unsigned i=0;i<a.op_count;++i){
        if(a.operands[i].type!=ARM_OP_REG)fail();
        auto f=fregister(a.operands[i].reg);
        if((f.size!=4&&f.size!=8)||(!regs.empty()&&(f.size!=regs[0].size||f.offset!=regs.back().offset+f.size)))fail();
        regs.push_back(f);
      }
      unsigned bytes=regs.size()*regs[0].size;
      if(bytes>256)fail();
      op=fmt::format("{{uint32_t addr=s.r[13]{};if((addr&3u)||!s.valid(addr,{}))return finish(-2);",pop?"":"-"+std::to_string(bytes)+"u",bytes);
      for(auto f:regs){
        if(pop)op+=fmt::format("s.fput({}, {}, s.read(addr, {}));",f.offset,f.size,f.size);
        else op+=fmt::format("s.write(addr,s.fget({},{}),{});",f.offset,f.size,f.size);
        op+=fmt::format("addr+={}u;",f.size);
      }
      op+=fmt::format("s.r[13]{}={}u;}}",pop?"+":"-",bytes);
    }
    else if((id==ARM_INS_PUSH||id==ARM_INS_POP)&&a.op_count){
      bool pop=id==ARM_INS_POP;op="{uint32_t addr=s.r[13]"+std::string(pop?"":"-"+std::to_string(4*a.op_count)+"u")+";";
      std::string target;
      for(unsigned i=0;i<a.op_count;++i){
        auto& item=a.operands[i];if(item.type!=ARM_OP_REG)fail();
        if(item.reg==ARM_REG_PC){if(!pop||i+1!=a.op_count)fail();target="pc=target;break;";op+="auto target=s.load(addr);if(s.fault)return finish(-2);";}
        else if(pop)op+="{auto v=s.load(addr);if(s.fault)return finish(-2);"+reg(item.reg)+"=v;}";
        else op+="s.store(addr,"+reg(item.reg)+");if(s.fault)return finish(-2);";
        op+="addr+=4;";
      }
      op+="s.r[13]"+std::string(pop?"+=":"-=")+std::to_string(4*a.op_count)+"u;"+target+"}";
      if(!target.empty())falls=cond!="true";
    }
    else if((id==ARM_INS_LDM||id==ARM_INS_STM||id==ARM_INS_LDMIB||id==ARM_INS_LDMDA||id==ARM_INS_LDMDB||id==ARM_INS_STMIB||id==ARM_INS_STMDA||id==ARM_INS_STMDB)&&a.op_count>=2){
      if(a.operands[0].type!=ARM_OP_REG||a.operands[0].reg==ARM_REG_PC)fail();
      auto base=reg(a.operands[0].reg);bool load=id==ARM_INS_LDM||id==ARM_INS_LDMIB||id==ARM_INS_LDMDA||id==ARM_INS_LDMDB;
      bool dec=id==ARM_INS_LDMDA||id==ARM_INS_LDMDB||id==ARM_INS_STMDA||id==ARM_INS_STMDB;
      bool before=id==ARM_INS_LDMIB||id==ARM_INS_LDMDB||id==ARM_INS_STMIB||id==ARM_INS_STMDB;
      auto words=a.op_count-1;int off=dec?(-4*int(words)+(before?0:4)):(before?4:0);
      op="{auto original="+base+";auto addr=original+"+std::to_string(uint32_t(off))+"u;";
      for(unsigned i=1;i<a.op_count;++i){
        const auto& item=a.operands[i];
        if(item.type!=ARM_OP_REG||(a.writeback&&item.reg==a.operands[0].reg))fail();
        if(item.reg==ARM_REG_PC){if(!load||i+1!=a.op_count)fail();op+="auto target=s.load(addr);if(s.fault)return finish(-2);";}
        else if(load)op+="{auto v=s.load(addr);if(s.fault)return finish(-2);"+reg(item.reg)+"=v;}";
        else op+="s.store(addr,"+reg(item.reg)+");if(s.fault)return finish(-2);";
        op+="addr+=4;";
      }
      if(a.writeback)op+=base+"=original+"+std::to_string(uint32_t(dec?-4*int(words):4*int(words)))+"u;";
      if(a.operands[a.op_count-1].reg==ARM_REG_PC){op+="pc=target;break;";falls=cond!="true";}op+="}";
    }
    else if(id==ARM_INS_LSL||id==ARM_INS_LSR||id==ARM_INS_ASR||id==ARM_INS_ROR||id==ARM_INS_RRX){
      auto dest=dst();unsigned kind=id==ARM_INS_LSL?0:id==ARM_INS_LSR?1:id==ARM_INS_ASR?2:id==ARM_INS_ROR?3:4;
      std::string src,count;bool byReg=false;
      if(kind==4&&a.op_count==2){src=val(1);count="1u";}
      else if(a.op_count==3){src=val(1);count=val(2);byReg=a.operands[2].type==ARM_OP_REG;}
      else if(a.op_count==2 && a.operands[1].type==ARM_OP_REG && a.operands[1].shift.type!=ARM_SFT_INVALID){
        const auto& shift=a.operands[1].shift;
        src=reg(a.operands[1].reg);
        byReg=shift.type==ARM_SFT_LSL_REG||shift.type==ARM_SFT_LSR_REG||shift.type==ARM_SFT_ASR_REG||shift.type==ARM_SFT_ROR_REG;
        count=byReg?reg(shift.value):std::to_string(shift.value)+"u";
      }else if(a.op_count==2&&kind!=4){src=dest;count=val(1);byReg=a.operands[1].type==ARM_OP_REG;}
      else fail();
      op=fmt::format("{}=s.shift({},{},{}u,{},{});",dest,src,count,kind,a.update_flags?"true":"false",byReg?"true":"false");
    }
    else if((id==ARM_INS_UXTB||id==ARM_INS_UXTH||id==ARM_INS_SXTB||id==ARM_INS_SXTH||id==ARM_INS_CLZ||id==ARM_INS_REV||id==ARM_INS_REV16||id==ARM_INS_REVSH||id==ARM_INS_RBIT)&&a.op_count==2){
      auto x=shifted(1,false),d=dst();std::string expr;
      if(id==ARM_INS_UXTB)expr="("+x+"&255u)";else if(id==ARM_INS_UXTH)expr="("+x+"&65535u)";
      else if(id==ARM_INS_SXTB||id==ARM_INS_SXTH)expr="s.sx("+x+","+(id==ARM_INS_SXTB?"8":"16")+")";
      else if(id==ARM_INS_CLZ)expr="uint32_t(std::countl_zero("+x+"))";
      else if(id==ARM_INS_REV)expr="s.swap("+x+")";
      else if(id==ARM_INS_RBIT)expr="s.reverse("+x+")";
      else if(id==ARM_INS_REV16)expr="(("+x+"&0x00ff00ffu)<<8)|(("+x+">>8)&0x00ff00ffu)";
      else expr="s.sx((("+x+"&255u)<<8)|(("+x+">>8)&255u),16)";
      op=d+"="+expr+";";
    }
    else if((id==ARM_INS_BFI||id==ARM_INS_BFC||id==ARM_INS_UBFX||id==ARM_INS_SBFX)&&a.op_count==(id==ARM_INS_BFC?3:4)){
      unsigned p=a.op_count-2;if(a.operands[p].type!=ARM_OP_IMM||a.operands[p+1].type!=ARM_OP_IMM)fail();
      unsigned l=a.operands[p].imm,w=a.operands[p+1].imm;if(l>=32||!w||w>32-l)fail();
      uint32_t mask=w==32?UINT32_MAX:((1u<<w)-1);auto d=dst(),m=std::to_string(mask)+"u",shift=std::to_string(l);
      if(id==ARM_INS_BFI||id==ARM_INS_BFC)op=d+"=("+d+"&~("+m+"<<"+shift+"))"+(id==ARM_INS_BFI?"|(("+val(1)+"&"+m+")<<"+shift+")":"")+";";
      else {auto expr="("+val(1)+">>"+shift+")";op=d+"="+(id==ARM_INS_SBFX?"s.sx("+expr+","+std::to_string(w)+")":"("+expr+"&"+m+")")+";";}
    }
    else if((id==ARM_INS_UMULL||id==ARM_INS_SMULL)&&a.op_count==4){
      auto lo=dst(),hi=val(1);if(a.operands[1].type!=ARM_OP_REG||hi==lo)fail();
      auto x=val(2),y=val(3);
      auto expr=id==ARM_INS_SMULL?"uint64_t(int64_t(int32_t("+x+"))*int64_t(int32_t("+y+")))":"uint64_t("+x+")*uint64_t("+y+")";
      op="{uint64_t product="+expr+";"+lo+"=uint32_t(product);"+hi+"=uint32_t(product>>32);";
      if(a.update_flags)op+="s.n=product>>63;s.z=product==0;";
      op+="}";
    }
    else if(id==ARM_INS_MLS&&a.op_count==4){
      // ARMv7 multiply-subtract is modulo 2^32 and leaves NZCV unchanged.
      for(unsigned i=0;i<4;i++)if(a.operands[i].type!=ARM_OP_REG||a.operands[i].reg==ARM_REG_PC||a.operands[i].reg==ARM_REG_SP||a.operands[i].shift.type!=ARM_SFT_INVALID)fail();
      op=dst()+"=uint32_t("+val(3)+")-uint32_t("+val(1)+")*uint32_t("+val(2)+");";
    }
    else if(id==ARM_INS_MLA&&a.op_count==4){auto d=dst();op=d+"="+val(1)+"*"+val(2)+"+"+val(3)+";";if(a.update_flags)op+="s.nz("+d+");";}
    else if((id==ARM_INS_UDIV||id==ARM_INS_SDIV)&&a.op_count==3){op=dst()+"=s.divide("+val(1)+","+val(2)+","+(id==ARM_INS_SDIV?"true":"false")+");";}
    else if((id==ARM_INS_VADD||id==ARM_INS_VSUB||id==ARM_INS_VMUL||id==ARM_INS_VDIV||id==ARM_INS_VSQRT)&&a.op_count==(id==ARM_INS_VSQRT?2:3)){
      auto f=[&](unsigned i){if(a.operands[i].type!=ARM_OP_REG||a.operands[i].neon_lane>=0)fail();auto r=fregister(a.operands[i].reg);if(!r.size)fail();return r;};
      auto d=f(0),x=f(1),y=id==ARM_INS_VSQRT?x:f(2);if(d.size!=x.size||d.size!=y.size)fail();
      auto off=[](FReg r){return std::to_string(r.offset);};
      bool scalar=(a.operands[0].reg>=ARM_REG_S0&&a.operands[0].reg<=ARM_REG_S31)||(d.size==8&&a.vector_data==ARM_VECTORDATA_F64);
      if(scalar){
        if(d.size!=4&&d.size!=8)fail();auto get=d.size==4?"s.f32(":"s.f64(";auto put=d.size==4?"s.p32(":"s.p64(";
        std::string lhs=get+off(x)+")",rhs=get+off(y)+")";
        std::string expr=id==ARM_INS_VSQRT?"std::sqrt("+lhs+")":lhs+(id==ARM_INS_VADD?"+":id==ARM_INS_VSUB?"-":id==ARM_INS_VMUL?"*":"/")+rhs;
        op=put+off(d)+","+expr+");";
      }else{
        if(id==ARM_INS_VDIV||id==ARM_INS_VSQRT)fail();
        unsigned lane=0;bool fl=a.vector_data==ARM_VECTORDATA_F32;
        switch(a.vector_data){case ARM_VECTORDATA_I8:case ARM_VECTORDATA_S8:case ARM_VECTORDATA_U8:lane=1;break;case ARM_VECTORDATA_I16:case ARM_VECTORDATA_S16:case ARM_VECTORDATA_U16:lane=2;break;case ARM_VECTORDATA_I32:case ARM_VECTORDATA_S32:case ARM_VECTORDATA_U32:case ARM_VECTORDATA_F32:lane=4;break;case ARM_VECTORDATA_I64:lane=8;break;default:fail();}
        op=fmt::format("s.vector_bin({},{},{},{},{},{},{});",d.offset,x.offset,y.offset,d.size,lane,id==ARM_INS_VADD?0:id==ARM_INS_VSUB?1:2,fl?"true":"false");
      }
    }
    else if(id==ARM_INS_VMOV&&instruction->size==4&&a.op_count>=3){
      uint32_t w=0;for(unsigned i=0;i<4;++i)w|=uint32_t(instruction->bytes[i])<<(8*i);
      if(thumb)w=(w<<16)|(w>>16);
      if((w&0x0fe00ed0u)!=0x0c400a10u)fail();
      unsigned lo=(w>>12)&15,hi=(w>>16)&15,m=(w>>5)&1,vm=w&15;
      bool toCore=w&(1u<<20),doubleReg=w&(1u<<8);
      unsigned offset=doubleReg?(vm+16*m)*8:(2*vm+m)*4;
      if(lo==15||hi==15||(toCore&&lo==hi)||(!doubleReg&&offset>120))fail();
      if(toCore)op=fmt::format("{{auto bits=s.fget({},8);s.r[{}]=uint32_t(bits);s.r[{}]=uint32_t(bits>>32);}}",offset,lo,hi);
      else op=fmt::format("s.fput({},8,uint64_t(s.r[{}])|(uint64_t(s.r[{}])<<32));",offset,lo,hi);
    }
    else if((id==ARM_INS_VMOV||id==ARM_INS_FCONSTS||id==ARM_INS_FCONSTD)&&a.op_count==2){
      // Decode immediate encodings directly: Capstone operand lane/FP metadata
      // differs across scalar and SIMD variants. Register moves keep strict checks.
      uint32_t raw=0;
      if(instruction->size==4){
        for(unsigned i=0;i<4;++i)raw|=uint32_t(instruction->bytes[i])<<(8*i);
        if(thumb)raw=(raw<<16)|(raw>>16);
      }
      bool scalar=(raw&0x0fb00ef0u)==0x0eb00a00u;
      bool vector=thumb&&(raw&0xefb80fb0u)==0xef800f10u;
      if(scalar||vector){
        unsigned imm=scalar?(((raw>>16)&15)*16+(raw&15)):(((raw>>28)&1)*128+((raw>>16)&7)*16+(raw&15));
        unsigned vd=(raw>>12)&15,D=(raw>>22)&1;
        FReg d=scalar?((raw&(1u<<8))?FReg{8*(16*D+vd),8}:FReg{4*(2*vd+D),4}):FReg{8*(16*D+vd),(raw&(1u<<6))?16u:8u};
        if(d.offset+d.size>256||(vector&&d.size==16&&(vd&1)))fail();
        unsigned b=(imm>>6)&1,sign=imm>>7;
        if(vector||d.size==4){
          uint32_t bits=(sign<<31)|((1-b)<<30)|((b?31u:0u)<<25)|((imm&63)<<19);
          if(vector)op=fmt::format("for(unsigned i=0;i<{};i+=4)s.fput({}+i,4,{}u);",d.size,d.offset,bits);
          else op=fmt::format("s.fput({},4,{}u);",d.offset,bits);
        }else{
          uint64_t bits=(uint64_t(sign)<<63)|(uint64_t(1-b)<<62)|(uint64_t(b?255u:0u)<<54)|(uint64_t(imm&63)<<48);
          op=fmt::format("s.fput({},8,{}ull);",d.offset,bits);
        }
      }else{
        if(a.operands[0].type!=ARM_OP_REG||a.operands[1].type!=ARM_OP_REG)fail();
        auto d=fregister(a.operands[0].reg),x=fregister(a.operands[1].reg);
        // Only ordinary full-register transfers; lane transfers have other encodings.
        if((a.operands[0].neon_lane>=0||a.operands[1].neon_lane>=0)&&!((raw&0x0fe00f7fu)==0x0e000a10u))fail();
        if(d.size&&x.size==d.size)op=fmt::format("s.vcopy({},{},{});",d.offset,x.offset,d.size);
        else if(d.size==4&&!x.size)op=fmt::format("s.fput({},4,{});",d.offset,val(1));
        else if(!d.size&&x.size==4)op=fmt::format("{}=uint32_t(s.fget({},4));",dst(),x.offset);
        else fail();
      }
    }
    else if((id==ARM_INS_VLDR||id==ARM_INS_VSTR)&&a.op_count==2&&a.operands[0].type==ARM_OP_REG&&a.operands[1].type==ARM_OP_MEM){
      auto d=fregister(a.operands[0].reg);const auto& m=a.operands[1];if((d.size!=4&&d.size!=8)||m.mem.index!=ARM_REG_INVALID||m.shift.type!=ARM_SFT_INVALID)fail();
      auto base=m.mem.base==ARM_REG_PC?std::to_string(thumb?((pc+4)&~3u):(pc+8))+"u":reg(m.mem.base);
      auto addr=base+"+"+std::to_string(uint32_t(m.mem.disp))+"u";
      op=id==ARM_INS_VLDR?fmt::format("{{auto x=s.read({},{});if(s.fault)return finish(-2);s.fput({},{},x);}}",addr,d.size,d.offset,d.size):fmt::format("s.write({},s.fget({},{}),{});if(s.fault)return finish(-2);",addr,d.offset,d.size,d.size);
    }
    else if((id==ARM_INS_VCMP||id==ARM_INS_VCMPE)&&a.op_count==2){
      auto d=fregister(a.operands[0].reg);if(a.operands[0].type!=ARM_OP_REG||(d.size!=4&&d.size!=8))fail();auto get=d.size==4?"s.f32(":"s.f64(";
      std::string rhs="0.0";if(a.operands[1].type==ARM_OP_REG){auto x=fregister(a.operands[1].reg);if(x.size!=d.size)fail();rhs=get+std::to_string(x.offset)+")";}
      else if(a.operands[1].type!=ARM_OP_FP||a.operands[1].fp!=0)fail();
      op=fmt::format("s.fcmp({}{}),{});",get,d.offset,rhs);
    }
    else if(id==ARM_INS_VMRS||id==ARM_INS_FMSTAT){
      // Capstone versions differ in the pseudo-register for APSR_nzcv.
      // VMRS FPSCR encoding is fixed; do not accept other VFP system registers.
      uint32_t w=0;
      if(instruction->size!=4)fail();
      if(thumb)w=uint32_t(instruction->bytes[0])<<16|uint32_t(instruction->bytes[1])<<24|uint32_t(instruction->bytes[2])|uint32_t(instruction->bytes[3])<<8;
      else for(unsigned i=0;i<4;++i)w|=uint32_t(instruction->bytes[i])<<(8*i);
      if((w&0x0fff0fffu)!=0x0ef10a10u)fail();
      auto rt=(w>>12)&15;
      if(rt==15)op="s.n=s.fpscr>>31;s.z=(s.fpscr>>30)&1;s.c=(s.fpscr>>29)&1;s.v=(s.fpscr>>28)&1;";
      else op=fmt::format("s.r[{}]=s.fpscr;",rt);
    }
    else if(id==ARM_INS_VCVT&&a.op_count==2&&a.operands[0].type==ARM_OP_REG&&a.operands[1].type==ARM_OP_REG){
      auto d=fregister(a.operands[0].reg),x=fregister(a.operands[1].reg);
      auto from=std::to_string(x.offset),to=std::to_string(d.offset);
      switch(a.vector_data){
        case ARM_VECTORDATA_F32S32:case ARM_VECTORDATA_F32U32:case ARM_VECTORDATA_F64S32:case ARM_VECTORDATA_F64U32:{
          bool dbl=a.vector_data==ARM_VECTORDATA_F64S32||a.vector_data==ARM_VECTORDATA_F64U32;
          bool sign=a.vector_data==ARM_VECTORDATA_F32S32||a.vector_data==ARM_VECTORDATA_F64S32;
          if(!d.size||!x.size||(dbl?(x.size!=4||d.size!=8):(x.size!=d.size)))fail();
          if(dbl)op=fmt::format("s.p64({},{}(s.fget({},4)));",to,sign?"int32_t":"uint32_t",from);
          else op=fmt::format("for(unsigned i=0;i<{};i+=4)s.p32({}+i,{}(s.fget({}+i,4)));",d.size,d.offset,sign?"int32_t":"uint32_t",x.offset);
          break;}
        case ARM_VECTORDATA_S32F32:case ARM_VECTORDATA_U32F32:case ARM_VECTORDATA_S32F64:case ARM_VECTORDATA_U32F64:{
          bool dbl=a.vector_data==ARM_VECTORDATA_S32F64||a.vector_data==ARM_VECTORDATA_U32F64;
          bool sign=a.vector_data==ARM_VECTORDATA_S32F32||a.vector_data==ARM_VECTORDATA_S32F64;
          if(!d.size||!x.size||(dbl?(d.size!=4||x.size!=8):(d.size!=x.size)))fail();
          if(dbl)op=fmt::format("s.fput({},4,s.fcvt(s.f64({}),{}));",to,from,sign?"true":"false");
          else op=fmt::format("for(unsigned i=0;i<{};i+=4)s.fput({}+i,4,s.fcvt(s.f32({}+i),{}));",d.size,d.offset,x.offset,sign?"true":"false");
          break;}
        case ARM_VECTORDATA_F32F64:if(d.size!=4||x.size!=8)fail();op=fmt::format("s.p32({},float(s.f64({})));",to,from);break;
        case ARM_VECTORDATA_F64F32:if(d.size!=8||x.size!=4)fail();op=fmt::format("s.p64({},s.f32({}));",to,from);break;
        default:fail();
      }
    }
    else if(id==ARM_INS_VDUP&&a.op_count==2&&a.operands[0].type==ARM_OP_REG&&a.operands[1].type==ARM_OP_REG){
      auto d=fregister(a.operands[0].reg);if(d.size!=8&&d.size!=16)fail();
      unsigned lane=a.vector_size/8;if(!lane){std::string m=instruction->mnemonic;lane=m.ends_with(".8")?1:m.ends_with(".16")?2:m.ends_with(".32")?4:0;}if(lane!=1&&lane!=2&&lane!=4)fail();
      if(fregister(a.operands[1].reg).size)fail();
      op=fmt::format("for(unsigned i=0;i<{};i+={})s.fput({}+i,{},{});",d.size,lane,d.offset,lane,val(1));
    }
    else if((id==ARM_INS_VLD1||id==ARM_INS_VST1)&&a.op_count>=2&&a.operands[a.op_count-1].type==ARM_OP_MEM){
      const auto& m=a.operands[a.op_count-1];if(m.mem.index!=ARM_REG_INVALID||m.mem.disp||a.writeback)fail();
      op="{uint32_t addr="+reg(m.mem.base)+";";
      for(unsigned i=0;i+1<a.op_count;++i){auto f=fregister(a.operands[i].reg);if(a.operands[i].type!=ARM_OP_REG||f.size!=8||a.operands[i].neon_lane>=0)fail();
        if(id==ARM_INS_VLD1)op+=fmt::format("{{auto x=s.read(addr,8);if(s.fault)return finish(-2);s.fput({},8,x);}}",f.offset);
        else op+=fmt::format("s.write(addr,s.fget({},8),8);if(s.fault)return finish(-2);",f.offset);
        op+="addr+=8;";
      }op+="}";
    }
    else if(id==ARM_INS_MUL&&(a.op_count==2||a.op_count==3)){
      auto dest=dst();op=dest+"="+(a.op_count==2?dest:val(1))+"*"+val(a.op_count-1)+";";
      if(a.update_flags)op+="s.nz("+dest+");";
    }
    else if((id==ARM_INS_ADC||id==ARM_INS_SBC)&&(a.op_count==2||a.op_count==3)){
      auto d=dst(),lhs=a.op_count==2?d:val(1),rhs=val(a.op_count-1);
      if(id==ARM_INS_SBC)rhs="~("+rhs+")";
      // Capstone can mark A32 ADC/SBC as flag-writing because they read C.
      // The architectural S bit, not carry usage, controls NZCV writes.
      bool setFlags=thumb?(instruction->size==4?((instruction->bytes[0]&0x10u)!=0):a.update_flags):((instruction->bytes[2]&0x10u)!=0);
      op=fmt::format("{}=s.adc({},{},{});",d,lhs,rhs,setFlags?"true":"false");
    }
    else if((id==ARM_INS_AND||id==ARM_INS_ORR||id==ARM_INS_EOR||id==ARM_INS_BIC||id==ARM_INS_MVN||id==ARM_INS_TST||id==ARM_INS_TEQ)){
      bool test=id==ARM_INS_TST||id==ARM_INS_TEQ,unary=id==ARM_INS_MVN,flags=test||a.update_flags;
      if((test||unary)?a.op_count!=2:(a.op_count!=2&&a.op_count!=3))fail();
      // ARM A32 immediate shifter carry: rotation zero preserves C; otherwise
      // C becomes bit 31 of the expanded immediate. T32 replicated immediates preserve C.
      std::string carry;
      if(flags&&a.operands[a.op_count-1].type!=ARM_OP_REG){
        if(a.operands[a.op_count-1].type!=ARM_OP_IMM||instruction->size!=4)fail();
        bool changes=false;
        if(thumb){
          uint32_t w=uint32_t(instruction->bytes[1])<<24|uint32_t(instruction->bytes[0])<<16|uint32_t(instruction->bytes[3])<<8|instruction->bytes[2];
          if((w&0xfa008000u)!=0xf0000000u)fail();
          unsigned imm12=((w>>26)&1)*2048+((w>>12)&7)*256+(w&255);
          changes=(imm12&0xc00)!=0;
        }else{
          if(!(instruction->bytes[3]&2))fail();
          changes=(instruction->bytes[1]&15)!=0;
        }
        if(changes)carry=uint32_t(a.operands[a.op_count-1].imm)>>31?"s.c=true;":"s.c=false;";
      }
      auto rhs=shifted(a.op_count-1,flags);
      std::string expr;if(unary)expr="~("+rhs+")";
      else{auto lhs=test?val(0):a.op_count==2?dst():val(1);auto oper=id==ARM_INS_ORR?"|":(id==ARM_INS_EOR||id==ARM_INS_TEQ)?"^":"&";expr="("+lhs+")"+oper+(id==ARM_INS_BIC?"~(":"(")+rhs+")";}
      if(test)op="s.nz("+expr+");"+carry;
      else{auto d=dst();op=d+"="+expr+";";if(flags)op+="s.nz("+d+");"+carry;}
    }
    else if((id==ARM_INS_SSAT||id==ARM_INS_USAT)&&a.op_count==3&&a.operands[1].type==ARM_OP_IMM){
      unsigned bits=a.operands[1].imm;bool sign=id==ARM_INS_SSAT;if(bits>(sign?32u:31u)||(sign&&!bits))fail();
      op=fmt::format("{}=s.sat({},{},{});",dst(),val(2),bits,sign?"true":"false");
    }
    else if(id==ARM_INS_VEXT&&a.op_count==4&&a.operands[3].type==ARM_OP_IMM){
      auto d=fregister(a.operands[0].reg),x=fregister(a.operands[1].reg),y=fregister(a.operands[2].reg);unsigned off=a.operands[3].imm;auto m=std::string(instruction->mnemonic);
      unsigned lane=m.ends_with(".8")?1:m.ends_with(".16")?2:m.ends_with(".32")?4:m.ends_with(".64")?8:0;
      if(!lane||(d.size!=8&&d.size!=16)||x.size!=d.size||y.size!=d.size||off>=d.size/lane)fail();off*=lane;
      op=fmt::format("s.vext({},{},{},{},{});",d.offset,x.offset,y.offset,d.size,off);
    }
    else if(id==ARM_INS_VZIP&&a.op_count==2){
      auto x=fregister(a.operands[0].reg),y=fregister(a.operands[1].reg);auto m=std::string(instruction->mnemonic);unsigned lane=m.ends_with(".8")?1:m.ends_with(".16")?2:m.ends_with(".32")?4:0;
      if(!lane||(x.size!=8&&x.size!=16)||x.size!=y.size||x.offset==y.offset)fail();
      op=fmt::format("s.vzip({},{},{},{});",x.offset,y.offset,x.size,lane);
    }
    else if(id==ARM_INS_MOV&&a.op_count==2){auto dest=dst();op=dest+"="+val(1)+";";if(a.update_flags)op+="s.nz("+dest+");";}
    else if((id==ARM_INS_ADD||id==ARM_INS_SUB)&&(a.op_count==2||a.op_count==3)){
      auto dest=dst();
      // Read architectural PC, never the dispatch PC with its ISA tag.
      auto pcOperand=[&](unsigned i){
        const auto& o=a.operands[i];
        if(o.type==ARM_OP_REG&&o.reg==ARM_REG_PC){
          if(id!=ARM_INS_ADD||o.shift.type!=ARM_SFT_INVALID)fail();
          // T16 high-register ADD uses PC+4 (not Align(PC,4)).
          // T32 PC-relative ADR encodings are distinct and stay unsupported here.
          if(thumb&&(instruction->size!=2||(instruction->bytes[1]&0xffu)!=0x44u))fail();
          return std::to_string(pc+(thumb?4u:8u))+"u";
        }
        return shifted(i,false);
      };
      auto lhs=a.op_count==2?dest:pcOperand(1);auto rhs=pcOperand(a.op_count-1);
      op=dest+"=s."+(id==ARM_INS_ADD?"add":"sub")+"("+lhs+","+rhs+","+(a.update_flags?"true":"false")+");";
    }else if(id==ARM_INS_RSB&&(a.op_count==2||a.op_count==3)){
      auto dest=dst(),lhs=a.op_count==2?dest:val(1),rhs=val(a.op_count-1);
      op=dest+"=s.sub("+rhs+","+lhs+","+(a.update_flags?"true":"false")+");";
    }else if((id==ARM_INS_CMP||id==ARM_INS_CMN)&&a.op_count==2){op=std::string(id==ARM_INS_CMP?"s.sub(":"s.add(")+val(0)+","+val(1)+",true);";}
    else if(id==ARM_INS_LDRD||id==ARM_INS_STRD){
      bool load=id==ARM_INS_LDRD;if(instruction->size!=4)fail();
      uint32_t raw=uint32_t(instruction->bytes[0])|(uint32_t(instruction->bytes[1])<<8)|(uint32_t(instruction->bytes[2])<<16)|(uint32_t(instruction->bytes[3])<<24);
      if(thumb)raw=(raw<<16)|(raw>>16);
      PairTransfer p;if(!decode_pair_transfer(raw,thumb,load,p))fail();
      auto b=p.rn==15?std::to_string(thumb?((pc+4)&~3u):pc+8)+"u":fmt::format("s.r[{}]",p.rn);
      auto d=fmt::format("s.r[{}]",p.rt),e=fmt::format("s.r[{}]",p.rt2);
      auto offset=p.regOffset?fmt::format("s.r[{}]",p.rm):std::to_string(p.offset)+"u";
      op="{uint32_t orig="+b+";uint32_t updated=orig"+(p.up?"+":"-")+offset+";uint32_t at="+(p.pre?"updated":"orig")+";if((at&3u)||!s.valid(at,8))return finish(-2);";
      if(load)op+="auto x=s.read(at,8);if(s.fault)return finish(-2);"+d+"=uint32_t(x);"+e+"=uint32_t(x>>32);";
      else op+="s.write(at,(uint64_t("+e+")<<32)|"+d+",8);if(s.fault)return finish(-2);";
      if(p.wb)op+=b+"=updated;";
      op+="}";
    }
    else if(thumb&&a.writeback&&(id==ARM_INS_LDR||id==ARM_INS_STR||id==ARM_INS_LDRB||id==ARM_INS_STRB||id==ARM_INS_LDRH||id==ARM_INS_STRH||id==ARM_INS_LDRSB||id==ARM_INS_LDRSH)){
      if(instruction->size!=4)fail();
      const auto* b=instruction->bytes;uint32_t raw=(uint32_t(b[1])<<24)|(uint32_t(b[0])<<16)|(uint32_t(b[3])<<8)|b[2];
      ThumbIndexed x;if(!decode_thumb_indexed(raw,x))fail();
      auto base=fmt::format("s.r[{}]",x.rn),dest=fmt::format("s.r[{}]",x.rt),width=std::to_string(x.width);
      op="{uint32_t old="+base+";uint32_t updated=old"+(x.up?"+":"-")+std::to_string(x.offset)+"u;uint32_t at="+(x.pre?"updated":"old")+";";
      if(x.load){op+="auto v=s.read(at,"+width+");if(s.fault)return finish(-2);"+dest+"="+(x.sign?"s.sx(uint32_t(v),"+std::to_string(8*x.width)+")":"uint32_t(v)")+";";}
      else op+="s.write(at,"+dest+","+width+");if(s.fault)return finish(-2);";
      op+=base+"=updated;}";
    }
    else if(a.writeback&&(id==ARM_INS_LDR||id==ARM_INS_STR||id==ARM_INS_LDRB||id==ARM_INS_STRB)){
      // A32 single data transfer, immediate offset; P selects pre/post index.
      // Do not silently emulate unpredictable PC/base aliasing or unprivileged forms.
      if(thumb||instruction->size!=4||a.op_count<2||a.operands[0].type!=ARM_OP_REG||a.operands[1].type!=ARM_OP_MEM)fail();
      const auto& m=a.operands[1];const auto rd=a.operands[0].reg;
      if(m.mem.base==ARM_REG_PC||rd==ARM_REG_PC||rd==m.mem.base||m.mem.index!=ARM_REG_INVALID)fail();
      const uint32_t raw=uint32_t(instruction->bytes[0])|(uint32_t(instruction->bytes[1])<<8)|(uint32_t(instruction->bytes[2])<<16)|(uint32_t(instruction->bytes[3])<<24);
      bool pre=raw&(1u<<24),up=raw&(1u<<23),wb=raw&(1u<<21);
      if((raw&0x0e000000u)!=0x04000000u||(pre?!wb:wb))fail();
      if(pre?a.op_count!=2:(a.op_count!=3||a.operands[2].type!=ARM_OP_IMM))fail();
      auto base=reg(m.mem.base),dest=reg(rd);std::string width=(id==ARM_INS_LDRB||id==ARM_INS_STRB)?"1":"4";
      bool store=id==ARM_INS_STR||id==ARM_INS_STRB;
      op="{uint32_t old="+base+";uint32_t updated=old"+(up?"+":"-")+std::to_string(raw&0xfffu)+"u;uint32_t address="+(pre?"updated":"old")+";";
      if(store)op+="s.write(address,"+dest+","+width+");if(s.fault)return finish(-2);";
      else op+="auto value=s.read(address,"+std::string(width)+");if(s.fault)return finish(-2);"+dest+"=uint32_t(value);";
      op+=base+"=updated;}";
    }
    else if((id==ARM_INS_LDR||id==ARM_INS_STR||id==ARM_INS_LDRB||id==ARM_INS_STRB||id==ARM_INS_LDRH||id==ARM_INS_STRH||id==ARM_INS_LDRSB||id==ARM_INS_LDRSH||id==ARM_INS_LDRD||id==ARM_INS_STRD)&&a.op_count==((id==ARM_INS_LDRD||id==ARM_INS_STRD)?3:2)&&a.operands[a.op_count-1].type==ARM_OP_MEM){
      const auto& m=a.operands[a.op_count-1];
      if(m.mem.index==ARM_REG_INVALID&&m.shift.type!=ARM_SFT_INVALID)fail();
      if(a.writeback)fail();
      auto base=m.mem.base==ARM_REG_PC?std::to_string(thumb?((pc+4)&~3u):(pc+8))+"u":reg(m.mem.base);
      auto address=base+"+"+std::to_string(uint32_t(m.mem.disp))+"u";
      if(m.mem.index!=ARM_REG_INVALID){
        if(m.mem.base==ARM_REG_PC||m.mem.disp||m.mem.scale!=1&&m.mem.scale!=-1)fail();
        std::string idx=reg(m.mem.index);
        if(m.shift.type==ARM_SFT_LSL&&m.shift.value<32)idx="("+idx+"<<"+std::to_string(m.shift.value)+")";
        else if(m.shift.type!=ARM_SFT_INVALID)fail();
        address="("+base+(m.subtracted||m.mem.scale<0?"-":"+")+idx+")";
      }
      if(id==ARM_INS_LDR&&m.mem.base==ARM_REG_PC&&m.mem.index==ARM_REG_INVALID){try{auto loc=(thumb?((pc+4)&~3u):(pc+8))+uint32_t(m.mem.disp);pointerSeed(image.read32(loc));}catch(const std::exception&){} }
      bool pair=id==ARM_INS_LDRD||id==ARM_INS_STRD;
      unsigned n=pair?8:((id==ARM_INS_LDRB||id==ARM_INS_STRB||id==ARM_INS_LDRSB)?1:((id==ARM_INS_LDRH||id==ARM_INS_STRH||id==ARM_INS_LDRSH)?2:4));
      auto width=std::to_string(n);
      bool store=id==ARM_INS_STR||id==ARM_INS_STRB||id==ARM_INS_STRH||id==ARM_INS_STRD;
      if(pair&&(a.operands[1].type!=ARM_OP_REG||dst()==val(1)))fail();
      if(store){auto v=pair?"(uint64_t("+val(1)+")<<32)|"+dst():dst();op="s.write("+address+","+v+","+width+");if(s.fault)return finish(-2);";}
      else {op="{auto value=s.read("+address+","+width+");if(s.fault)return finish(-2);"+dst()+"="+((id==ARM_INS_LDRSB||id==ARM_INS_LDRSH)?"s.sx(uint32_t(value),"+std::to_string(n*8)+")":"uint32_t(value)")+";";if(pair)op+=val(1)+"=uint32_t(value>>32);";op+="}";}
    }else fail();
    if(falls){enqueue(next);op="if("+cond+"){"+op+"}"+go(next);}
    if(member!=itMembers.end()){
      bool more=itMembers.contains(next)&&itMembers.at(next).first==member->second.first;
      if(more&&(id==ARM_INS_B||id==ARM_INS_BX||id==ARM_INS_BL||id==ARM_INS_BLX||id==ARM_INS_POP))fail();
      op=fmt::format("if(s.itNext!={}u)return finish(-3);s.itNext={}u;",key,more?next:0)+op;
    }else if(id!=ARM_INS_IT)op="if(s.itNext)return finish(-3);"+op;
    cases.emplace(key,analysis?std::string{}:std::move(op));
    if(analysis)++analysis->lifted;
    }catch(const std::runtime_error&){
      if(!analysis&&!firstBoot)throw;
      if(firstBoot){cases.emplace(key,"return finish(-7);");continue;}
      // Stop at unknown control-flow/semantics; do not guess fallthrough.
      // Continue only independent CFG work already queued.
      std::string mnemonic=instruction->mnemonic;
      if(mnemonic.empty()||mnemonic.size()>40||mnemonic.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")!=std::string::npos)mnemonic="unknown";
      ++analysis->unsupported[mnemonic];auto& sample=analysis->unsupportedAddresses[mnemonic];if(sample.size()<16)sample.push_back(key);
      cases.emplace(key,std::string{});
    }
  }
  if(analysis){analysis->decoded=decoded;analysis->coveredBytes=coveredBytes.size();for(auto& region:image.regions)if(region.flags&1)analysis->executableBytes+=region.data.size();return {};}
  if(decodedReport){*decodedReport="address\twidth\tmode\n";for(auto [pc,width]:decodedWidths)*decodedReport+=fmt::format("{:08x}\t{}\t{}\n",pc&~1u,width,pc&1?"Thumb":"ARM");}
  if(report){uint64_t total=0;for(const auto& r:image.regions)if(r.flags&1)total+=r.data.size();*report=fmt::format("Decoded guest instructions: {}\nLinked import addresses: {}\nConservative pointer/prologue seeds: {}\nUnique decoded executable bytes: {} / {} ({:.2f}%)\nByte coverage is not instruction coverage: executable regions may include data, stubs and padding.\n",decoded,linked,pointerSeeds,coveredBytes.size(),total,total?100.0*coveredBytes.size()/total:0.0);}
  std::string out=prefix;out+=fmt::format("uint32_t pc=start?start:{}u;auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(guest_watchdog_ms);uint32_t ticks=0;while(budget--){{if(pc==0xffffffffu)return finish(0);s.r[15]=pc;if((ticks++&1023u)==0&&std::chrono::steady_clock::now()>=deadline)return finish(-5);switch(pc){{\n",entry);
  for(auto& [pc,code]:cases)out+=fmt::format("case {}u:{{{}}}\n",pc,code);
  return out+"default:std::fprintf(stderr,\"[AOT] undiscovered guest PC 0x%08x\\n\",unsigned(pc));return finish(-3);}}s.r[15]=pc;return finish(pc==0xffffffffu?0:-1);}\nextern \"C\" int pitaya_guest_entry(uint32_t* r,uint32_t* f,uint8_t* m,uint32_t b,size_t n,uint32_t budget){if(!r)return -3;r[14]=0xffffffffu;return pitaya_guest_run(r,f,m,b,n,budget,0,nullptr,nullptr);}\n";
}
CfgAnalysis analyze_cfg(VitaModule& module,bool expanded){CfgAnalysis result;lift(module.image,module.symbols,nullptr,nullptr,&result,&module,false,expanded);return result;}
std::string lift_cfg(MappedElf& image){return lift(image,{});}
static void emit(const std::string& code,const std::filesystem::path& dir){
  std::filesystem::create_directories(dir);
  std::ofstream cpp(dir/"guest.cpp"),cm(dir/"CMakeLists.txt");
  if(!(cpp<<code)||!(cm<<"cmake_minimum_required(VERSION 3.22)\nproject(guest LANGUAGES CXX)\nset(CMAKE_CXX_STANDARD 20)\nadd_library(guest SHARED guest.cpp)\n"))throw std::runtime_error("cannot emit");
}
void generate_cfg(MappedElf& image,const std::filesystem::path& dir){emit(lift(image,{}),dir);}
void generate_module(VitaModule& module,const std::filesystem::path& dir,bool firstBoot){
  if(module.stackGuardAddress)throw std::runtime_error("AOT stack guard initialization not supported; use local runtime");
  if(module.tls.memorySize>1024*1024||module.tls.initial.size()>module.tls.memorySize)throw std::runtime_error("TLS template runtime size limit");
  std::string report,decodedReport;std::string code;
  std::filesystem::create_directories(dir);
  try{code=lift(module.image,module.symbols,&report,&decodedReport,nullptr,&module,firstBoot);}catch(const std::exception& e){std::ofstream(dir/"coverage.txt")<<"Generation failed: "<<e.what()<<"\n";throw;}
  std::ofstream(dir/"coverage.txt")<<report;
  std::ofstream(dir/"decoded.tsv")<<decodedReport;
  uint64_t low=UINT32_MAX,high=0;
  for(const auto& r:module.image.regions){low=std::min(low,uint64_t(r.base));high=std::max(high,uint64_t(r.base)+r.data.size());}
  high=(high+4095)&~4095ULL;
  const uint64_t extra=firstBoot?64ull*1024*1024:2ull*1024*1024;
  if(high<=low||high-low>(firstBoot?64ull:32ull)*1024*1024||high+extra>UINT32_MAX)throw std::runtime_error("guest layout exceeds prototype limit");
  code+="#include <cstring>\n";
  code+=fmt::format("extern \"C\" uint32_t pitaya_guest_base(){{return {}u;}}\nextern \"C\" size_t pitaya_guest_size(){{return {}u;}}\nextern \"C\" size_t pitaya_guest_heap(){{return {}u;}}\n",low,high-low+extra,high-low);
  code+="extern \"C\" bool pitaya_guest_init(uint8_t* mem,size_t size){if(!mem||size!=pitaya_guest_size())return false;std::memset(mem,0,size);\n";
  for(const auto& r:module.image.regions){
    for(size_t i=0;i<r.data.size();){
      if(!r.data[i]){++i;continue;}
      size_t end=i+1;while(end<r.data.size()&&end-i<256&&r.data[end])++end;
      code+="{static const uint8_t data[]={";
      for(size_t k=i;k<end;++k)code+=std::to_string(r.data[k])+",";
      code+=fmt::format("}};std::memcpy(mem+{}u,data,sizeof data);}}\n",uint64_t(r.base)-low+i);
      i=end;
      if(code.size()>64*1024*1024)throw std::runtime_error("generated image source limit");
    }
  }
  code+="return true;}\n";
  code+=fmt::format("extern \"C\" uint32_t pitaya_guest_process_param(){{return {}u;}}\n",module.processParamAddress);
  code+=fmt::format("extern \"C\" size_t pitaya_guest_tls_size(){{return {}u;}}\n",module.tls.memorySize);
  code+="extern \"C\" bool pitaya_guest_tls_init(uint8_t* mem,size_t size){if(size!=pitaya_guest_tls_size()||(size&&!mem))return false;if(size)std::memset(mem,0,size);";
  if(!module.tls.initial.empty()){
    code+="{static const uint8_t initial[]={";
    for(auto value:module.tls.initial)code+=std::to_string(value)+",";
    code+="};std::memcpy(mem,initial,sizeof initial);}";
  }
  code+="return true;}\n";
  code+=fmt::format("extern \"C\" size_t pitaya_guest_module_init_count(){{return {}u;}}\n",module.initializers.size());
  code+="extern \"C\" uint32_t pitaya_guest_module_init_address(size_t index){switch(index){";
  for(size_t i=0;i<module.initializers.size();++i)code+=fmt::format("case {}u:return {}u;",i,module.initializers[i]);
  code+="default:return 0;}}\n";emit(code,dir);
}
}
