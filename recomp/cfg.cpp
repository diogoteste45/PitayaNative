#include "cfg.hpp"
#include <capstone/capstone.h>
#include <capstone/arm.h>
#include <fmt/format.h>
#include <map>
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
struct Ins {cs_insn* p{};~Ins(){if(p)cs_free(p,1);}};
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
#include <cstddef>
struct State {
  uint32_t r[16]{};
  bool n=false,z=false,c=false,v=false;
  uint8_t* mem=nullptr;
  uint32_t base=0;
  size_t size=0;
  bool fault=false;
  void nz(uint32_t x){n=x>>31;z=x==0;}
  uint32_t add(uint32_t a,uint32_t b,bool flags){
    uint32_t x=a+b;if(flags){nz(x);c=uint64_t(a)+b>UINT32_MAX;v=((~(a^b)&(a^x))>>31)!=0;}return x;
  }
  uint32_t sub(uint32_t a,uint32_t b,bool flags){
    uint32_t x=a-b;if(flags){nz(x);c=a>=b;v=(((a^b)&(a^x))>>31)!=0;}return x;
  }
  bool valid(uint32_t a){return mem&&a>=base&&uint64_t(a)-base<=size&&size-(a-base)>=4;}
  uint32_t load(uint32_t a){if(!valid(a)){fault=true;return 0;}auto p=mem+(a-base);return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
  void store(uint32_t a,uint32_t x){if(!valid(a)){fault=true;return;}auto p=mem+(a-base);for(unsigned i=0;i<4;++i)p[i]=uint8_t(x>>(8*i));}
};
extern "C" int pitaya_guest_entry(uint32_t* regs,uint32_t* nzcv,uint8_t* mem,uint32_t base,size_t size,uint32_t budget){
  if(!regs||!nzcv)return -3;
  State s;for(unsigned i=0;i<16;++i)s.r[i]=regs[i];s.mem=mem;s.base=base;s.size=size;
  s.n=(*nzcv>>31)&1;s.z=(*nzcv>>30)&1;s.c=(*nzcv>>29)&1;s.v=(*nzcv>>28)&1;
  auto finish=[&](int result){for(unsigned i=0;i<16;++i)regs[i]=s.r[i];*nzcv=(uint32_t(s.n)<<31)|(uint32_t(s.z)<<30)|(uint32_t(s.c)<<29)|(uint32_t(s.v)<<28);return result;};
)CPP";
}
std::string lift_cfg(MappedElf& image){
  const bool thumb=image.entry&1;const uint32_t entry=image.entry&~1u;
  Decoder d(thumb);std::set<uint32_t> pending{entry};std::map<uint32_t,std::string> cases;std::set<uint32_t> interiors;
  auto enqueue=[&](uint32_t a){if(!cases.contains(a))pending.insert(a);};
  while(!pending.empty()){
    uint32_t pc=*pending.begin();pending.erase(pending.begin());
    if(cases.contains(pc))continue;
    if(cases.size()>=4096||interiors.contains(pc)||(!thumb&&pc%4)||(thumb&&pc%2))throw std::runtime_error("CFG limit or invalid target");
    auto r=std::find_if(image.regions.begin(),image.regions.end(),[&](const Region& a){return (a.flags&1)&&pc>=a.base&&uint64_t(pc)-a.base<a.data.size();});
    if(r==image.regions.end())throw std::runtime_error("CFG target outside executable segment");
    const uint8_t* data=r->data.data()+(pc-r->base);size_t left=r->data.size()-(pc-r->base);uint64_t addr=pc;
    Ins ins{cs_malloc(d.h)};if(!ins.p||!cs_disasm_iter(d.h,&data,&left,&addr,ins.p)||addr>UINT32_MAX)throw std::runtime_error("CFG decode failed");
    for(uint32_t a=pc+2;a<addr;a+=2){if(cases.contains(a)||pending.contains(a))throw std::runtime_error("overlapping instructions");interiors.insert(a);}
    auto next=uint32_t(addr);auto& a=ins.p->detail->arm;auto id=ins.p->id;
    auto fail=[&](){throw std::runtime_error(fmt::format("unsupported at {:08x}: {}",pc,ins.p->mnemonic));};
    if(id==ARM_INS_IT||a.writeback)fail();
    auto cond=condition(a.cc);std::string op;bool falls=true;
    auto dst=[&](){if(!a.op_count||a.operands[0].type!=ARM_OP_REG)fail();return reg(a.operands[0].reg);};
    auto val=[&](unsigned n){if(n>=a.op_count)fail();return operand(a.operands[n]);};
    auto go=[](uint32_t target){return fmt::format("pc={}u;break;",target);};
    if(id==ARM_INS_BX&&a.op_count==1&&a.operands[0].type==ARM_OP_REG&&a.operands[0].reg==ARM_REG_LR){op="return finish(0);";falls=cond!="true";}
    else if(id==ARM_INS_B&&a.op_count==1&&a.operands[0].type==ARM_OP_IMM){auto target=uint32_t(a.operands[0].imm);enqueue(target);op=go(target);falls=cond!="true";}
    else if(id==ARM_INS_NOP){}
    else if(id==ARM_INS_MOV&&a.op_count==2){auto dest=dst();op=dest+"="+val(1)+";";if(a.update_flags)op+="s.nz("+dest+");";}
    else if((id==ARM_INS_ADD||id==ARM_INS_SUB)&&(a.op_count==2||a.op_count==3)){
      auto dest=dst();auto lhs=a.op_count==2?dest:val(1);auto rhs=val(a.op_count-1);
      op=dest+"=s."+(id==ARM_INS_ADD?"add":"sub")+"("+lhs+","+rhs+","+(a.update_flags?"true":"false")+");";
    }else if(id==ARM_INS_CMP&&a.op_count==2){op="s.sub("+val(0)+","+val(1)+",true);";}
    else if((id==ARM_INS_LDR||id==ARM_INS_STR)&&a.op_count==2&&a.operands[1].type==ARM_OP_MEM){
      const auto& m=a.operands[1];if(m.mem.index!=ARM_REG_INVALID||m.shift.type!=ARM_SFT_INVALID)fail();
      auto address=reg(m.mem.base)+"+"+std::to_string(uint32_t(m.mem.disp))+"u";
      if(id==ARM_INS_LDR)op="{auto value=s.load("+address+");if(s.fault)return finish(-2);"+dst()+"=value;}";
      else op="s.store("+address+","+dst()+");if(s.fault)return finish(-2);";
    }else fail();
    if(falls){enqueue(next);op="if("+cond+"){"+op+"}"+go(next);}
    cases.emplace(pc,std::move(op));
  }
  std::string out=prefix;out+=fmt::format("uint32_t pc={}u;while(budget--){{s.r[15]=pc;switch(pc){{\n",entry);
  for(auto& [pc,code]:cases)out+=fmt::format("case {}u:{{{}}}\n",pc,code);
  return out+"default:return finish(-3);}}return finish(-1);}\n";
}
void generate_cfg(MappedElf& image,const std::filesystem::path& dir){
  auto code=lift_cfg(image);
  std::filesystem::create_directories(dir);
  std::ofstream cpp(dir/"guest.cpp"),cm(dir/"CMakeLists.txt");
  if(!(cpp<<code)||!(cm<<"cmake_minimum_required(VERSION 3.22)\nproject(guest LANGUAGES CXX)\nadd_library(guest SHARED guest.cpp)\n"))throw std::runtime_error("cannot emit");
}
}
