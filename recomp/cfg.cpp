#include "cfg.hpp"
#include "vita.hpp"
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
  bool valid(uint32_t a){return mem&&a>=base&&uint64_t(a)-base<=size&&size-(a-base)>=4;}
  uint32_t load(uint32_t a){if(!valid(a)){fault=true;return 0;}auto p=mem+(a-base);return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
  void store(uint32_t a,uint32_t x){if(!valid(a)){fault=true;return;}auto p=mem+(a-base);for(unsigned i=0;i<4;++i)p[i]=uint8_t(x>>(8*i));}
};
using Import = int(*)(void*,uint32_t,uint32_t,uint32_t*,uint8_t*,uint32_t,size_t);
extern "C" int pitaya_guest_run(uint32_t* regs,uint32_t* nzcv,uint8_t* mem,uint32_t base,size_t size,uint32_t budget,uint32_t start,Import call,void* ctx){
  if(!regs||!nzcv)return -3;
  State s;for(unsigned i=0;i<16;++i)s.r[i]=regs[i];s.mem=mem;s.base=base;s.size=size;
  s.n=(*nzcv>>31)&1;s.z=(*nzcv>>30)&1;s.c=(*nzcv>>29)&1;s.v=(*nzcv>>28)&1;
  auto finish=[&](int result){for(unsigned i=0;i<16;++i)regs[i]=s.r[i];*nzcv=(uint32_t(s.n)<<31)|(uint32_t(s.z)<<30)|(uint32_t(s.c)<<29)|(uint32_t(s.v)<<28);return result;};
)CPP";
}
static std::string lift(MappedElf& image,const std::vector<Nid>& symbols){
  const uint32_t entry=image.entry;
  Decoder arm(false),thumbDecoder(true);
  std::set<uint32_t> pending{entry};std::map<uint32_t,std::string> cases;std::set<uint32_t> interiors;
  std::map<uint32_t,Nid> imports;
  for(const auto& n:symbols){
    if(n.variable){if(n.imported)throw std::runtime_error("variable imports unsupported");continue;}
    if(n.imported){auto [it,ok]=imports.emplace(n.address&~1u,n);if(!ok&&(it->second.nid!=n.nid||it->second.library!=n.library))throw std::runtime_error("ambiguous import address");}
    else if(n.nid!=0x935CD196u && n.nid!=0x79F8E492u && n.nid!=0x913482A9u) {
      // Export records can also contain metadata; only executable function addresses are seeds.
      for(const auto& r:image.regions)if((r.flags&1)&&(n.address&~1u)>=r.base&&uint64_t(n.address&~1u)-r.base<r.data.size())pending.insert(n.address);
    }
  }
  for(const auto& [address,n]:imports)pending.insert(n.address);
  auto enqueue=[&](uint32_t a){if(!cases.contains(a))pending.insert(a);};
  while(!pending.empty()){
    uint32_t key=*pending.begin();pending.erase(pending.begin());
    if(cases.contains(key))continue;
    bool thumb=key&1;uint32_t pc=key&~1u;auto& d=thumb?thumbDecoder:arm;
    if(cases.size()>=65536||interiors.contains(key)||(!thumb&&pc%4))throw std::runtime_error(fmt::format("CFG limit or invalid target at {:08x}",key));
    if(auto it=imports.find(pc);it!=imports.end()){
      cases.emplace(key,fmt::format("if(!call)return finish(-4);if(int status=call(ctx,{}u,{}u,s.r,s.mem,s.base,s.size);status) return finish(status);pc=s.r[14];break;",it->second.library,it->second.nid));
      continue;
    }
    auto r=std::find_if(image.regions.begin(),image.regions.end(),[&](const Region& a){return (a.flags&1)&&pc>=a.base&&uint64_t(pc)-a.base<a.data.size();});
    if(r==image.regions.end())throw std::runtime_error(fmt::format("CFG target outside executable segment at {:08x}",key));
    const uint8_t* data=r->data.data()+(pc-r->base);size_t left=r->data.size()-(pc-r->base);uint64_t addr=pc;
    Ins ins{cs_malloc(d.h)};if(!ins.p||!cs_disasm_iter(d.h,&data,&left,&addr,ins.p)||addr>UINT32_MAX)throw std::runtime_error(fmt::format("CFG decode failed at {:08x}",key));
    for(uint32_t a=pc+2;a<addr;a+=2){uint32_t k=a|uint32_t(thumb);if(cases.contains(k)||pending.contains(k))throw std::runtime_error("overlapping instructions");interiors.insert(k);}
    auto next=uint32_t(addr)|uint32_t(thumb);auto& a=ins.p->detail->arm;auto id=ins.p->id;
    auto fail=[&](){throw std::runtime_error(fmt::format("unsupported at {:08x}: {}",pc,ins.p->mnemonic));};
    if(id==ARM_INS_IT||(a.writeback&&id!=ARM_INS_PUSH&&id!=ARM_INS_POP&&id!=ARM_INS_LDM&&id!=ARM_INS_STM))fail();
    auto cond=condition(a.cc);std::string op;bool falls=true;
    auto dst=[&](){if(!a.op_count||a.operands[0].type!=ARM_OP_REG)fail();return reg(a.operands[0].reg);};
    auto val=[&](unsigned n){if(n>=a.op_count)fail();return operand(a.operands[n]);};
    auto go=[](uint32_t target){return fmt::format("pc={}u;break;",target);};
    if(id==ARM_INS_BX&&a.op_count==1&&a.operands[0].type==ARM_OP_REG){op="pc="+val(0)+";break;";falls=cond!="true";}
    else if((id==ARM_INS_BL||id==ARM_INS_BLX)&&a.op_count==1){
      enqueue(next);
      if(a.operands[0].type==ARM_OP_IMM){auto target=(uint32_t(a.operands[0].imm)&~1u)|uint32_t(id==ARM_INS_BL?thumb:!thumb);enqueue(target);op=fmt::format("s.r[14]={}u;{}",next,go(target));}
      else if(id==ARM_INS_BLX&&a.operands[0].type==ARM_OP_REG){op=fmt::format("{{auto target={};s.r[14]={}u;pc=target;break;}}",val(0),next);}
      else fail();
    }
    else if(id==ARM_INS_B&&a.op_count==1&&a.operands[0].type==ARM_OP_IMM){auto target=(uint32_t(a.operands[0].imm)&~1u)|uint32_t(thumb);enqueue(target);op=go(target);falls=cond!="true";}
    else if(id==ARM_INS_NOP){}
    else if((id==ARM_INS_MOVW||id==ARM_INS_MOVT)&&a.op_count==2&&a.operands[1].type==ARM_OP_IMM){
      auto dest=dst();op=dest+"="+(id==ARM_INS_MOVT?"("+dest+"&65535u)|("+val(1)+"<<16)":val(1))+";";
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
    else if((id==ARM_INS_LDM||id==ARM_INS_STM)&&a.op_count>=2){
      if(a.operands[0].type!=ARM_OP_REG||a.operands[0].reg==ARM_REG_PC)fail();
      auto base=reg(a.operands[0].reg);bool load=id==ARM_INS_LDM;op="{auto addr="+base+";";
      for(unsigned i=1;i<a.op_count;++i){
        const auto& item=a.operands[i];
        if(item.type!=ARM_OP_REG||item.reg==ARM_REG_PC||(a.writeback&&item.reg==a.operands[0].reg))fail();
        if(load)op+="{auto v=s.load(addr);if(s.fault)return finish(-2);"+reg(item.reg)+"=v;}";
        else op+="s.store(addr,"+reg(item.reg)+");if(s.fault)return finish(-2);";
        op+="addr+=4;";
      }
      if(a.writeback)op+=base+"=addr;";op+="}";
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
    else if(id==ARM_INS_MUL&&(a.op_count==2||a.op_count==3)){
      auto dest=dst();op=dest+"="+(a.op_count==2?dest:val(1))+"*"+val(a.op_count-1)+";";
      if(a.update_flags)op+="s.nz("+dest+");";
    }
    else if(id==ARM_INS_MOV&&a.op_count==2){auto dest=dst();op=dest+"="+val(1)+";";if(a.update_flags)op+="s.nz("+dest+");";}
    else if((id==ARM_INS_ADD||id==ARM_INS_SUB)&&(a.op_count==2||a.op_count==3)){
      auto dest=dst();auto lhs=a.op_count==2?dest:val(1);auto rhs=val(a.op_count-1);
      op=dest+"=s."+(id==ARM_INS_ADD?"add":"sub")+"("+lhs+","+rhs+","+(a.update_flags?"true":"false")+");";
    }else if(id==ARM_INS_CMP&&a.op_count==2){op="s.sub("+val(0)+","+val(1)+",true);";}
    else if((id==ARM_INS_LDR||id==ARM_INS_STR)&&a.op_count==2&&a.operands[1].type==ARM_OP_MEM){
      const auto& m=a.operands[1];if(m.mem.index!=ARM_REG_INVALID||m.shift.type!=ARM_SFT_INVALID)fail();
      if(a.writeback)fail();
      auto base=m.mem.base==ARM_REG_PC?std::to_string(thumb?((pc+4)&~3u):(pc+8))+"u":reg(m.mem.base);
      auto address=base+"+"+std::to_string(uint32_t(m.mem.disp))+"u";
      if(id==ARM_INS_LDR)op="{auto value=s.load("+address+");if(s.fault)return finish(-2);"+dst()+"=value;}";
      else op="s.store("+address+","+dst()+");if(s.fault)return finish(-2);";
    }else fail();
    if(falls){enqueue(next);op="if("+cond+"){"+op+"}"+go(next);}
    cases.emplace(key,std::move(op));
  }
  std::string out=prefix;out+=fmt::format("uint32_t pc=start?start:{}u;while(budget--){{if(pc==0xffffffffu)return finish(0);s.r[15]=pc;switch(pc){{\n",entry);
  for(auto& [pc,code]:cases)out+=fmt::format("case {}u:{{{}}}\n",pc,code);
  return out+"default:return finish(-3);}}return finish(-1);}\nextern \"C\" int pitaya_guest_entry(uint32_t* r,uint32_t* f,uint8_t* m,uint32_t b,size_t n,uint32_t budget){if(!r)return -3;r[14]=0xffffffffu;return pitaya_guest_run(r,f,m,b,n,budget,0,nullptr,nullptr);}\n";
}
std::string lift_cfg(MappedElf& image){return lift(image,{});}
static void emit(const std::string& code,const std::filesystem::path& dir){
  std::filesystem::create_directories(dir);
  std::ofstream cpp(dir/"guest.cpp"),cm(dir/"CMakeLists.txt");
  if(!(cpp<<code)||!(cm<<"cmake_minimum_required(VERSION 3.22)\nproject(guest LANGUAGES CXX)\nadd_library(guest SHARED guest.cpp)\n"))throw std::runtime_error("cannot emit");
}
void generate_cfg(MappedElf& image,const std::filesystem::path& dir){emit(lift(image,{}),dir);}
void generate_module(VitaModule& module,const std::filesystem::path& dir){
  auto code=lift(module.image,module.symbols);
  uint64_t low=UINT32_MAX,high=0;
  for(const auto& r:module.image.regions){low=std::min(low,uint64_t(r.base));high=std::max(high,uint64_t(r.base)+r.data.size());}
  high=(high+4095)&~4095ULL;
  constexpr uint64_t extra=2*1024*1024;
  if(high<=low||high-low>32*1024*1024||high+extra>UINT32_MAX)throw std::runtime_error("guest layout exceeds prototype limit");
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
  code+="return true;}\n";emit(code,dir);
}
}
