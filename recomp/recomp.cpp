#include "recomp.hpp"
#include <capstone/capstone.h>
#include <capstone/arm.h>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <algorithm>
#include <limits>
namespace pitaya {
using Bytes=std::vector<uint8_t>;
static uint32_t u(const Bytes& b, size_t o, size_t n) {
  if(o>b.size() || n>b.size()-o) throw std::runtime_error("truncated ELF");
  uint32_t v=0; for(size_t i=0;i<n;++i) v|=uint32_t(b[o+i])<<(8*i); return v;
}
Image load_elf(Bytes b) {
  if(b.size()>=4 && b[0]=='S' && b[1]=='C' && b[2]=='E')
    throw std::runtime_error("SELF container unsupported: provide a plaintext ELF dump");
  if(b.size()<52 || u(b,0,4)!=0x464c457f || b[4]!=1 || b[5]!=1 || b[6]!=1 || u(b,18,2)!=40 || u(b,20,4)!=1)
    throw std::runtime_error("expected little-endian ELF32 ARM");
  if(u(b,16,2)!=2 && u(b,16,2)!=3 && u(b,16,2)!=0xfe04) throw std::runtime_error("unsupported ELF type");
  auto entry=u(b,24,4), phoff=u(b,28,4), ents=u(b,42,2), count=u(b,44,2);
  if(ents<32 || !count || count>1024 || uint64_t(phoff)+uint64_t(ents)*count>b.size())
    throw std::runtime_error("invalid program headers");
  std::vector<Segment> seg;
  for(uint32_t i=0;i<count;++i) {
    size_t p=phoff+size_t(i)*ents;
    if(u(b,p,4)!=1 || !(u(b,p+24,4)&1)) continue;
    uint32_t off=u(b,p+4,4),va=u(b,p+8,4),sz=u(b,p+16,4),mem=u(b,p+20,4);
    if(sz>mem || uint64_t(off)+sz>b.size() || uint64_t(va)+sz>0x100000000ULL) throw std::runtime_error("invalid executable segment");
    if(sz) seg.push_back({va,off,sz});
  }
  if(seg.empty()) throw std::runtime_error("no executable segments");
  return {std::move(b),std::move(seg),entry};
}
Image load_file(const std::filesystem::path& file) {
  std::ifstream f(file,std::ios::binary|std::ios::ate);
  if(!f) throw std::runtime_error("cannot open ELF");
  auto n=f.tellg(); if(n<0 || n>256*1024*1024) throw std::runtime_error("ELF exceeds 256 MiB limit");
  Bytes b(static_cast<size_t>(n)); f.seekg(0);
  if(!f.read(reinterpret_cast<char*>(b.data()),n)) throw std::runtime_error("cannot read ELF");
  return load_elf(std::move(b));
}
struct Decoder {
  csh h{};
  explicit Decoder(bool thumb) {
    if(cs_open(CS_ARCH_ARM,thumb?CS_MODE_THUMB:CS_MODE_ARM,&h)!=CS_ERR_OK) throw std::runtime_error("Capstone open failed");
    if(cs_option(h,CS_OPT_DETAIL,CS_OPT_ON)!=CS_ERR_OK) {cs_close(&h); throw std::runtime_error("Capstone detail failed");}
  }
  ~Decoder(){cs_close(&h);}
};
struct Instruction { cs_insn* p; ~Instruction(){if(p) cs_free(p,1);} };
static std::string reg(unsigned r) {
  if(r>=ARM_REG_R0 && r<=ARM_REG_R12) return fmt::format("r[{}]",r-ARM_REG_R0);
  throw std::runtime_error("unsupported register");
}
static std::string operand(const cs_arm_op& o) {
  if(o.shift.type!=ARM_SFT_INVALID) throw std::runtime_error("shift unsupported");
  if(o.type==ARM_OP_REG) return reg(o.reg);
  if(o.type==ARM_OP_IMM) return fmt::format("{}u",uint32_t(o.imm));
  throw std::runtime_error("unsupported operand");
}
std::string lift_leaf(const Image& im, uint32_t address) {
  const bool thumb=address&1; uint32_t va=address&~1u;
  if(!thumb && va%4) throw std::runtime_error("unaligned ARM address");
  auto it=std::find_if(im.executable.begin(),im.executable.end(),[&](auto s){return va>=s.va && uint64_t(va)-s.va<s.size;});
  if(it==im.executable.end()) throw std::runtime_error("entry outside executable segment");
  Decoder d(thumb); const uint8_t* data=im.bytes.data()+it->offset+(va-it->va);
  size_t left=it->size-(va-it->va); uint64_t pc=va;
  std::string out=fmt::format("#include <cstdint>\nextern \"C\" void fn_{:08x}(uint32_t* r) {{\n",address);
  for(unsigned i=0;i<4096 && left;++i) {
    Instruction ins{cs_malloc(d.h)};
    if(!ins.p || !cs_disasm_iter(d.h,&data,&left,&pc,ins.p)) throw std::runtime_error("undecodable instruction");
    const auto& a=ins.p->detail->arm;
    if(a.cc!=ARM_CC_AL) throw std::runtime_error("conditional instruction unsupported");
    if(ins.p->id==ARM_INS_BX && a.op_count==1 && a.operands[0].type==ARM_OP_REG && a.operands[0].reg==ARM_REG_LR) return out+"  return;\n}\n";
    if(a.update_flags || a.writeback) throw std::runtime_error("flags/writeback unsupported");
    if(ins.p->id==ARM_INS_NOP) continue;
    if(a.op_count<2 || a.operands[0].type!=ARM_OP_REG) throw std::runtime_error("unsupported instruction");
    auto dst=reg(a.operands[0].reg);
    if(ins.p->id==ARM_INS_MOV && a.op_count==2) out+=fmt::format("  {} = {};\n",dst,operand(a.operands[1]));
    else if((ins.p->id==ARM_INS_ADD || ins.p->id==ARM_INS_SUB) && a.op_count==3)
      out+=fmt::format("  {} = {} {} {};\n",dst,operand(a.operands[1]),ins.p->id==ARM_INS_ADD?"+":"-",operand(a.operands[2]));
    else throw std::runtime_error(fmt::format("unsupported instruction at {:08x}: {}",ins.p->address,ins.p->mnemonic));
  }
  throw std::runtime_error("no supported leaf return");
}
void generate(const Image& im,const std::filesystem::path& dir) {
  auto code=lift_leaf(im,im.entry);
  std::filesystem::create_directories(dir);
  std::ofstream cpp(dir/"guest.cpp"), cm(dir/"CMakeLists.txt");
  if(!(cpp<<code) || !(cm<<"cmake_minimum_required(VERSION 3.22)\nproject(guest LANGUAGES CXX)\nadd_library(guest SHARED guest.cpp)\n")) throw std::runtime_error("write failure");
}
}
