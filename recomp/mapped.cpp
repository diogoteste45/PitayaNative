#include "mapped.hpp"
#include <algorithm>
#include <stdexcept>
#include <limits>
namespace pitaya {
static uint32_t read(std::span<const uint8_t> b,uint64_t p,unsigned n){
  if(p>b.size()||n>b.size()-p)throw std::runtime_error("ELF truncated");
  uint32_t v=0;for(unsigned i=0;i<n;++i)v|=uint32_t(b[p+i])<<(8*i);return v;
}
static uint32_t address(uint32_t a,uint32_t b){if(uint64_t(a)+b>UINT32_MAX)throw std::runtime_error("guest address overflow");return a+b;}
std::span<uint8_t> MappedElf::at(uint32_t a,size_t n){
  for(auto& r:regions)if(a>=r.base&&uint64_t(a)-r.base<=r.data.size()&&n<=r.data.size()-(a-r.base))return {r.data.data()+(a-r.base),n};
  throw std::runtime_error("unmapped guest address");
}
uint32_t MappedElf::read32(uint32_t a){return read(at(a,4),0,4);}
void MappedElf::write32(uint32_t a,uint32_t v){auto b=at(a,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(v>>(8*i));}
MappedElf map_plain_elf(std::span<const uint8_t> b,uint32_t bias){
  auto u=[&](uint64_t p,unsigned n=4){return read(b,p,n);};
  if(b.size()<52||u(0)!=0x464c457f||b[4]!=1||b[5]!=1||b[6]!=1||u(18,2)!=40||u(20)!=1)throw std::runtime_error("expected plaintext ARM ELF32");
  const auto type=u(16,2);
  if(type!=2&&type!=3)throw std::runtime_error("Vita-specific ELF/SELF relocations not implemented");
  if(type==2&&bias)throw std::runtime_error("ET_EXEC cannot be rebased");
  MappedElf m;m.entry=address(u(24),bias);
  auto po=u(28),ps=u(42,2),pn=u(44,2);
  if(ps<32||!pn||pn>1024||uint64_t(po)+uint64_t(ps)*pn>b.size())throw std::runtime_error("bad program table");
  uint64_t allocated=0;
  for(unsigned i=0;i<pn;++i){
    uint64_t p=uint64_t(po)+uint64_t(i)*ps;auto kind=u(p);
    if(kind==2)throw std::runtime_error("PT_DYNAMIC relocations not implemented");
    if(kind!=1)continue;
    auto off=u(p+4),va=address(u(p+8),bias),fs=u(p+16),ms=u(p+20),flags=u(p+24);
    if(fs>ms||uint64_t(off)+fs>b.size()||uint64_t(va)+ms>0x100000000ULL||(allocated+=ms)>128*1024*1024)throw std::runtime_error("invalid PT_LOAD");
    if(!ms)continue;
    for(const auto& r:m.regions)if(uint64_t(va)<uint64_t(r.base)+r.data.size()&&uint64_t(r.base)<uint64_t(va)+ms)throw std::runtime_error("overlapping PT_LOAD");
    Region r{va,flags,std::vector<uint8_t>(ms),i,fs};std::copy_n(b.begin()+off,fs,r.data.begin());m.regions.push_back(std::move(r));
  }
  if(m.regions.empty())throw std::runtime_error("no segments");
  bool exec=false;for(auto& r:m.regions)if((r.flags&1)&& (m.entry&~1u)>=r.base && uint64_t(m.entry&~1u)-r.base<r.data.size())exec=true;
  if(!exec)throw std::runtime_error("entry not executable");
  auto so=u(32),ss=u(46,2),sn=u(48,2);
  if(!sn){if(so)throw std::runtime_error("extended section count unsupported");return m;}
  if(ss<40||sn>4096||uint64_t(so)+uint64_t(ss)*sn>b.size())throw std::runtime_error("bad section table");
  for(unsigned i=0;i<sn;++i){
    uint64_t s=uint64_t(so)+uint64_t(i)*ss;auto kind=u(s+4);
    if(kind!=9&&kind!=4)continue;
    auto target=u(s+28);
    if(target>=sn)throw std::runtime_error("bad relocation target section");
    if(target && !(u(uint64_t(so)+uint64_t(target)*ss+8)&2))continue;
    if(kind!=9)throw std::runtime_error("RELA not implemented");
    auto off=u(s+16),sz=u(s+20),ents=u(s+36),link=u(s+24);
    if(ents!=8||sz%8||uint64_t(off)+sz>b.size())throw std::runtime_error("bad REL section");
    for(uint64_t p=off;p<uint64_t(off)+sz;p+=8){
      auto loc=address(u(p),bias),info=u(p+4),r=info&255,sym=info>>8;
      if(!r)continue;
      auto addend=m.read32(loc);
      if(r==23 && sym==0)m.write32(loc,addend+bias);
      else if(r==2){
        if(link>=sn)throw std::runtime_error("bad symbol table");
        auto tab=uint64_t(so)+uint64_t(link)*ss;
        if(u(tab+4)!=2 && u(tab+4)!=11)throw std::runtime_error("not symbol table");
        auto start=u(tab+16),size=u(tab+20),stride=u(tab+36);
        if(stride!=16||uint64_t(start)+size>b.size()||uint64_t(sym)*stride+16>size)throw std::runtime_error("bad symbol index");
        auto sp=uint64_t(start)+uint64_t(sym)*stride;
        auto ndx=u(sp+14,2);if(!ndx||ndx>=0xff00)throw std::runtime_error("undefined/special symbol unsupported");
        m.write32(loc,address(u(sp+4),bias)+addend);
      }else throw std::runtime_error("unsupported ARM relocation "+std::to_string(r));
    }
  }
  return m;
}
}
