#include "vita.hpp"
#include <algorithm>
#include <bit>
#include <map>
#include <tuple>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <stdexcept>
#include <zlib.h>
namespace pitaya {
namespace {
using Span=std::span<const uint8_t>;
uint64_t number(Span b,uint64_t p,unsigned n){
 if(p>b.size()||n>b.size()-p)throw std::runtime_error("truncated Vita binary");
 uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(b[p+i])<<(i*8);return v;
}
Span slice(Span b,uint64_t p,uint64_t n){if(p>b.size()||n>b.size()-p)throw std::runtime_error("Vita binary range");return b.subspan(p,n);}
uint32_t add(uint32_t a,uint32_t b){if(uint64_t(a)+b>UINT32_MAX)throw std::runtime_error("Vita address overflow");return a+b;}
uint32_t u(Span b,size_t p){return uint32_t(number(b,p,4));}
struct Segment {uint32_t type,va,fileSize,memSize,flags;std::vector<uint8_t> bytes;uint32_t base{};bool mapped=false;};
std::string str(MappedElf& m,uint32_t p,size_t max){
 std::string s;for(size_t i=0;i<max;++i){char c=char(m.at(add(p,uint32_t(i)),1)[0]);if(!c)return s;s+=c;}return s;
}
void patch(MappedElf& m,const Segment& seg,uint32_t off,uint32_t code,uint32_t symbol,uint32_t a){
 if(code==0)return;
 auto size=code==8?1u:code==5?2u:4u;
 if(off>seg.memSize||size>seg.memSize-off)throw std::runtime_error("relocation outside target segment");
 auto p=add(seg.base,off),v=symbol+a;
 switch(code){
  case 2:case 38:m.write32(p,v);break;
  case 3:case 41:m.write32(p,v-p);break;
  case 10:case 30:{ // Preserve selected Thumb BL or unconditional B.W form.
    // AAELF32 branch displacement, with the SCE explicit addend (including PC bias).
    // BLX/interworking is not silently converted; it needs a separate ABI test.
    auto old=m.read32(p);auto hi=uint16_t(old),lo=uint16_t(old>>16);
    auto opcode=code==10?0xd000u:0x9000u;
    if((p&1u)||(hi&0xf800u)!=0xf000u||(lo&0xd000u)!=opcode)
      throw std::runtime_error("unsupported Thumb branch instruction");
    auto delta=int32_t((v&~1u)-p);
    if(delta<-(1<<24)||delta>=(1<<24)||(delta&1))
      throw std::runtime_error("Thumb BL relocation range");
    auto bits=uint32_t(delta);unsigned s=(bits>>24)&1u,i1=(bits>>23)&1u,i2=(bits>>22)&1u;
    unsigned j1=1u^(i1^s),j2=1u^(i2^s);
    hi=uint16_t(0xf000u|(s<<10)|((bits>>12)&0x3ffu));
    lo=uint16_t(opcode|(j1<<13)|(j2<<11)|((bits>>1)&0x7ffu));
    m.write32(p,uint32_t(hi)|(uint32_t(lo)<<16));break;
  }
  case 28:case 29:{
    auto old=m.read32(p);if((p&3)||(old&0x0e000000u)!=0x0a000000u||(old>>28)==15)throw std::runtime_error("unsupported ARM branch instruction");int32_t delta=int32_t(v-p);
    if((delta&3)||delta<-(1<<25)||delta>=(1<<25))throw std::runtime_error("ARM branch relocation range");
    m.write32(p,(old&0xff000000u)|((uint32_t(delta)>>2)&0xffffffu));break;
  }
  case 40:break;
  case 5:case 8:{
    // AAELF32 permits either signed or unsigned values in a narrow data field.
    auto signedValue=int64_t(int32_t(v));auto min=code==5?-32768:-128;auto max=code==5?65535:255;
    if(signedValue<min||signedValue>max)throw std::runtime_error("narrow ABS relocation overflow");
    auto bytes=m.at(p,size);for(unsigned i=0;i<size;i++)bytes[i]=uint8_t(v>>(8*i));break;
  }
  case 42:{
    int32_t delta=int32_t(v-p);
    if(delta<-(1<<30)||delta>=(1<<30))throw std::runtime_error("PREL31 relocation overflow");
    m.write32(p,(m.read32(p)&0x80000000u)|(uint32_t(delta)&0x7fffffffu));break;
  }
  case 43:case 44:case 45:case 46:{
    bool high=code==44||code==46;auto old=m.read32(p);
    if((p&3)||(old&0x0ff00000u)!=(high?0x03400000u:0x03000000u)||((old>>12)&15u)==15u)throw std::runtime_error("invalid ARM MOVW/MOVT relocation instruction");
    if(code>=45)v-=p;if(high)v>>=16;
    m.write32(p,(old&~0x000f0fffu)|(v&0xfffu)|((v&0xf000u)<<4));break;
  }
  case 47:case 48:case 49:case 50:{
    bool high=code==48||code==50;auto old=m.read32(p);auto first=uint16_t(old),second=uint16_t(old>>16);
    if((p&1)||(first&0xfbf0u)!=(high?0xf2c0u:0xf240u)||(second&0x8000u)||((second>>8)&15u)==15u)throw std::runtime_error("invalid Thumb MOVW/MOVT relocation instruction");
    if(code>=49)v-=p;if(high)v>>=16;
    uint32_t imm=(v&0xf000u)>>12;imm|=(v&0x800u)>>1;imm|=(v&0xffu)<<16;imm|=(v&0x700u)<<20;
    m.write32(p,(old&~0x70ff040fu)|imm);break;
  }
  default:throw std::runtime_error("unsupported SCE relocation code "+std::to_string(code));
 }
}
void relocate(MappedElf& m,const std::vector<Segment>& segs,Span b){
 auto segment=[&](uint32_t i)->const Segment&{
   if(i>=segs.size()||!segs[i].mapped)throw std::runtime_error("invalid SCE mapped segment index "+std::to_string(i));
   return segs[i];
 };
 auto symbolBase=[&](unsigned i){return i==15?0u:segment(i).base;};
 struct Cursor {unsigned target=0,low=0,high=0;uint32_t position=0,symbol=0,addend=0;bool valid=false;};
 Cursor c;
 auto apply=[&](unsigned code,uint32_t at){patch(m,segment(c.target),at,code,c.symbol,c.addend);};
 auto step=[&](uint32_t delta){c.position=add(c.position,delta);};
 auto pair=[&](unsigned gap){
   if(!((c.low==43&&c.high==44)||(c.low==47&&c.high==48))||gap<4)
     throw std::runtime_error("compact MOVW/MOVT requires previous pair and nonoverlapping instructions");
   apply(c.low,c.position);apply(c.high,add(c.position,gap));
 };
 auto rebaseWord=[&](){
   const auto& target=segment(c.target);
   if((c.position&3)||c.position>target.memSize||target.memSize-c.position<4)
     throw std::runtime_error("compact ABS32 target outside segment or unaligned");
   auto at=add(target.base,c.position),old=m.read32(at);const Segment* owner=nullptr;
   for(const auto& s:segs)if(s.mapped&&old>=s.va&&uint64_t(old)-s.va<s.memSize){
     if(owner)throw std::runtime_error("compact ABS32 original address is ambiguous");
     owner=&s;
   }
   if(!owner)throw std::runtime_error("compact ABS32 original address outside mapped segments");
   m.write32(at,add(owner->base,old-owner->va));c.low=2;c.high=0;
 };
 for(size_t pos=0;pos<b.size();){
   unsigned fmt=255;
   try{
     uint32_t word=u(b,pos);fmt=word&15;
     if(fmt>9)throw std::runtime_error("unsupported SCE compact record");
     size_t bytes=fmt==0?12:fmt<=3?8:4;
     slice(b,pos,bytes); // Validate complete record before touching guest memory.
     if(fmt>=2&&!c.valid)throw std::runtime_error("delta record has no target segment base");
     if(fmt<=1){
       c.target=(word>>16)&15;segment(c.target);c.symbol=symbolBase((word>>4)&15);c.low=(word>>8)&255;c.high=0;
       if(fmt==0){
         c.addend=u(b,pos+4);c.position=u(b,pos+8);c.high=(word>>20)&127;
       }else{
         uint32_t extra=u(b,pos+4);c.addend=extra>>10;c.position=(word>>20)|((extra&1023)<<12);
       }
       c.valid=true;apply(c.low,c.position);
       if(c.high)apply(c.high,add(c.position,word>>27));
     }else if(fmt==2){
       step(word>>16);c.symbol=symbolBase((word>>4)&15);c.low=(word>>8)&255;c.high=0;c.addend=u(b,pos+4);apply(c.low,c.position);
     }else if(fmt==3){
       step((word>>9)&0x3ffff);c.symbol=symbolBase((word>>4)&15);c.addend=u(b,pos+4);
       bool thumb=word&(1u<<8);c.low=thumb?47:43;c.high=thumb?48:44;pair(word>>27);
     }else if(fmt==4){
       step((word>>4)&0x7fffff);pair(word>>27);
     }else if(fmt==5){
       for(unsigned shift:{4u,18u}){step((word>>shift)&511u);pair((word>>(shift+9))&31u);}
     }else if(fmt==6){
       auto delta=word>>4;if(!delta)throw std::runtime_error("zero compact ABS32 delta");
       step(delta);rebaseWord();
     }else{
       // Formats 7,8,9 carry packed word-distance fields of 7,4,2 bits.
       unsigned width=fmt==7?7:fmt==8?4:2;
       uint32_t packed=word>>4;
       do{
         unsigned words=packed&((1u<<width)-1);
         if(!words)throw std::runtime_error("zero compact packed ABS32 delta");
         step(words*4);rebaseWord();packed>>=width;
       }while(packed);
     }
     pos+=bytes;
   }catch(const std::exception& e){
     throw std::runtime_error("SCE relocation record type "+std::to_string(fmt)+" at byte "+std::to_string(pos)+": "+e.what());
   }
 }
}

}
VitaModule load_vita(Span b,uint32_t relocationBase,bool library,bool inspectionOnly){
 if(relocationBase&4095u)throw std::runtime_error("module base alignment");
 if(b.size()<52)throw std::runtime_error("truncated guest");
 bool self=u(b,0)==0x00454353;
 if(!self&&u(b,0)!=0x464c457f)throw std::runtime_error("unrecognized executable header");
 Span elf=b;uint64_t ph=0,info=0;
 if(self){
   if(b.size()<128||u(b,4)!=3||number(b,10,2)!=1)throw std::runtime_error("unsupported SELF header");
   elf=slice(b,number(b,64,8),52);ph=number(b,72,8);info=number(b,88,8);
 }
 if(u(elf,0)!=0x464c457f||elf[4]!=1||elf[5]!=1||elf[6]!=1||number(elf,18,2)!=40||u(elf,20)!=1)throw std::runtime_error("expected little-endian ARM ELF32");
 auto type=number(elf,16,2);bool sce=type==0xfe00||type==0xfe04;
 if(!sce){if(library)throw std::runtime_error("additional module must be SCE ELF");if(self)throw std::runtime_error("non-SCE SELF unsupported");VitaModule plain;plain.inspectionOnly=inspectionOnly;plain.image=map_plain_elf(b);plain.name="ARM ELF";return plain;}
 auto count=number(elf,44,2),stride=number(elf,42,2);
 if(!count||count>16||stride!=32)throw std::runtime_error("bad SCE program table");
 if(!self)ph=u(elf,28);
 slice(b,ph,count*stride);if(self)slice(b,info,count*32);
 std::vector<Segment> segs;VitaModule result;result.inspectionOnly=inspectionOnly;uint64_t total=0,next=relocationBase;
 for(unsigned i=0;i<count;++i){
   try{
   auto p=slice(b,ph+i*stride,stride);
   Segment s{u(p,0),u(p,8),u(p,16),u(p,20),u(p,24),{}};
   if(s.type==1||s.type==0x60000000){
     auto alignment=u(p,28);
     if(s.type==1){
       if(s.fileSize>s.memSize)throw std::runtime_error("SCE segment file exceeds memory");
       if(alignment>1&&(!std::has_single_bit(alignment)||alignment>16*1024*1024))throw std::runtime_error("invalid SCE segment alignment");
     }
     if(s.fileSize>128*1024*1024||(total+=std::max(s.fileSize,s.memSize))>128*1024*1024)throw std::runtime_error("Vita segment size limit");
     if(s.fileSize){
       Span payload;
       if(self){
         auto q=slice(b,info+i*32,32);
         if(number(q,24,8)!=2)throw std::runtime_error("encrypted SELF rejected; supply plaintext input");
         payload=slice(b,number(q,0,8),number(q,8,8));
         auto compression=number(q,16,8);
         if(compression==1){if(payload.size()!=s.fileSize)throw std::runtime_error("SELF size mismatch");s.bytes.assign(payload.begin(),payload.end());}
         else if(compression==2){
           s.bytes.resize(s.fileSize);
           z_stream stream{};stream.next_in=const_cast<Bytef*>(payload.data());stream.avail_in=uInt(payload.size());stream.next_out=s.bytes.data();stream.avail_out=uInt(s.bytes.size());
           if(inflateInit(&stream)!=Z_OK)throw std::runtime_error("compressed segment init failed");
           auto result=inflate(&stream,Z_FINISH);auto consumed=stream.total_in,produced=stream.total_out;inflateEnd(&stream);
           if(result!=Z_STREAM_END||produced!=s.fileSize||consumed!=payload.size())throw std::runtime_error("invalid compressed plaintext segment");
         }
         else throw std::runtime_error("unknown SELF compression");
       }else{payload=slice(b,u(p,4),s.fileSize);s.bytes.assign(payload.begin(),payload.end());}
     }
     if(s.type==1){
       if(s.fileSize>s.memSize)throw std::runtime_error("bad SCE PT_LOAD: file="+std::to_string(s.fileSize)+" memory="+std::to_string(s.memSize));
       if(!s.memSize){segs.push_back(std::move(s));continue;}
       uint64_t align=std::max<uint64_t>(4096,alignment);
       uint64_t addr=type==0xfe00?s.va:(next+align-1)&~(align-1);
       if(type==0xfe00&&alignment>1&&(addr%alignment)!=(u(p,4)%alignment))throw std::runtime_error("SCE fixed segment alignment mismatch");
       if(addr+s.memSize>0x100000000ULL)throw std::runtime_error("SCE address range");
       s.base=uint32_t(addr);s.mapped=true;
       for(auto& r:result.image.regions)if(addr<r.base+uint64_t(r.data.size())&&r.base<addr+s.memSize)throw std::runtime_error("SCE overlapping load regions");
       s.bytes.resize(s.memSize);result.image.regions.push_back({s.base,s.flags,std::move(s.bytes),i,s.fileSize});
       next=(addr+s.memSize+4095)&~4095ULL;
     }
   }
   segs.push_back(std::move(s));
   }catch(const std::exception& e){throw std::runtime_error("segment #"+std::to_string(i)+": "+e.what());}
 }
 for(size_t i=0;i<segs.size();++i)if(segs[i].type==0x60000000){try{relocate(result.image,segs,segs[i].bytes);}catch(const std::exception& e){throw std::runtime_error("segment #"+std::to_string(i)+": "+e.what());}}
 auto encoded=u(elf,24),index=encoded>>30,offset=encoded&0x3fffffffu;
 if(index>=segs.size()||!segs[index].mapped||offset>segs[index].memSize||56>segs[index].memSize-offset)throw std::runtime_error("bad module info");
 auto base=segs[index].base,mi=add(base,offset);auto& m=result.image;
 auto field=[&](uint32_t pos){return m.read32(add(mi,pos));};
 result.name=str(m,add(mi,4),27);result.moduleNid=field(52);
 result.infoVersion=m.at(add(mi,31),1)[0];
 result.metadata.attributes=field(0)&0xffffu;result.metadata.version=field(0)>>16;result.metadata.infoComplete=true;
 // The older ARM module-info layouts put start/stop before TLS.
 // v0 retains the VitaSDK executable layout; v6 is PRX2 ARM.
 unsigned infoSize=0,startOffset=0,tlsField=0;
 switch(result.infoVersion){
  case 0:case 6:infoSize=92;startOffset=68;tlsField=56;break;
  case 2:infoSize=72;startOffset=56;break;
  case 3:infoSize=84;startOffset=56;tlsField=72;break;
  default:throw std::runtime_error("unsupported module info version "+std::to_string(result.infoVersion));
 }
 if(infoSize>segs[index].memSize-offset)throw std::runtime_error("bad module info");
 auto tlsOffset=tlsField?field(tlsField):0u,tlsFile=tlsField?field(tlsField+4):0u,tlsMem=tlsField?field(tlsField+8):0u;
 if(tlsFile>tlsMem||tlsMem>16*1024*1024||(!tlsOffset&&tlsFile))throw std::runtime_error("invalid SCE TLS template sizes");
 if(tlsMem){
   result.tls.memorySize=tlsMem;
   if(tlsOffset){
     result.tls.address=add(base,tlsOffset);
     m.at(result.tls.address,tlsMem); // entire initialized + zero-filled TLS range must be mapped
     if(tlsFile){auto data=m.at(result.tls.address,tlsFile);result.tls.initial.assign(data.begin(),data.end());}
   }
 }else if(tlsOffset||tlsFile)throw std::runtime_error("inconsistent SCE TLS template");

 auto start=field(startOffset);
 if(start&&start!=UINT32_MAX)m.entry=add(base,start);
 result.headerStart=m.entry;
 auto symbols=[&](uint32_t lib,uint32_t nids,uint32_t entries,uint32_t n,bool imported,bool variable){
   if(n>65536||result.symbols.size()+n>65536)throw std::runtime_error("NID table limit");
   for(uint32_t i=0;i<n;++i){
     Nid symbol{lib,m.read32(add(nids,4*i)),m.read32(add(entries,4*i)),imported,variable};symbol.entrySlot=add(entries,4*i);
     if(imported&&variable){
       try{
         auto header=m.read32(symbol.address);uint32_t length=header>>4;
         if((header&0xf000000fu)||length<4||length>1024*1024)throw std::runtime_error("invalid variable reference table header");
         m.at(symbol.address,length);
         for(uint32_t pos=4;pos<length;){
           auto word=m.read32(add(symbol.address,pos));unsigned form=word&15,segment=(word>>4)&15,code=(word>>8)&255;
           unsigned width=form==1?8:form==2?12:0;
           if(!width||width>length-pos||segment>=segs.size()||!segs[segment].mapped)throw std::runtime_error("unsupported variable reference record");
           if(form==2&&(word>>16))throw std::runtime_error("invalid variable reference form 2");
           uint32_t a=form==1?uint32_t(int32_t(int16_t(word>>16))):m.read32(add(symbol.address,pos+4));
           uint32_t offset=m.read32(add(symbol.address,pos+width-4));
           if(offset>segs[segment].memSize||segs[segment].memSize-offset<4)throw std::runtime_error("variable reference outside segment");
           switch(code){case 2:case 3:case 38:case 41:case 42:case 43:case 44:case 45:case 46:case 47:case 48:case 49:case 50:break;default:throw std::runtime_error("unsupported variable relocation code "+std::to_string(code));}
           symbol.dataRefs.push_back({add(segs[segment].base,offset),code,a});pos+=width;
         }
         symbol.dataRefsValid=true;
       }catch(const std::exception&){symbol.dataRefs.clear();if(!inspectionOnly)throw;}
     }
     result.symbols.push_back(std::move(symbol));
   }
 };
 auto tables=[&](uint32_t top,uint32_t end,bool imports){
   if(top>end||end>segs[index].memSize)throw std::runtime_error("module table range");
   for(auto off=top;off<end;){
     auto at=add(base,off);uint32_t size=m.at(at,1)[0];
     if(size>end-off||(imports?(size!=36&&size!=52):size!=32))throw std::runtime_error("unsupported module table record");
     auto r=[&](uint32_t p){return m.read32(add(at,p));};
     auto functions=r(4)>>16;auto first=result.symbols.size();
     if(imports){
       auto vars=r(8)&0xffffu;auto tls=r(8)>>16;
       if(tls&&!inspectionOnly)throw std::runtime_error("TLS imports unsupported");
       if(tls>65536-result.tlsImportCount)throw std::runtime_error("TLS import count limit");
       result.tlsImportCount+=tls; // Only normal functions/variables inventoried; TLS links remain unsupported.
       auto lib=r(size==36?12:16),f=size==36?20u:28u;
       symbols(lib,r(f),r(f+4),functions,true,false);symbols(lib,r(f+8),r(f+12),vars,true,true);
     }else{
       // PRX2 entry table common: nvar/ntlsvar are u16 at +8/+10.
       // +12..15 are hashinfo/hashinfotls/reserved/nidaltsets, NOT a TLS count.
       auto vars=r(8)&0xffffu;auto tls=r(8)>>16;auto hash=r(12);
       if(hash&0xffffu)++result.exportHashRecords;
       if(hash>>24)++result.exportAlternateSetRecords;
       if(vars>65536||tls>65536-result.tlsExportCount||uint64_t(functions)+vars+tls>65536)throw std::runtime_error("NID table limit");
       result.tlsExportCount+=tls;
       auto lib=r(16),nids=r(24),entries=r(28);
       symbols(lib,nids,entries,functions,false,false);symbols(lib,add(nids,4*functions),add(entries,4*functions),vars,false,true);
       for(uint32_t i=0;i<tls;++i){
         auto j=functions+vars+i;
         uint32_t nid=m.read32(add(nids,4*j)),entry=m.read32(add(entries,4*j));
         // Accept only an unambiguous TLS-template address or bounded template offset.
         uint32_t offset=entry;
         if(result.tls.address&&entry>=result.tls.address&&uint64_t(entry)-result.tls.address<result.tls.memorySize)offset=entry-result.tls.address;
         if(offset>=result.tls.memorySize){
           // Unknown export encoding is metadata only: never manufacture a TLS address.
           // Library exports without consumers may be retained because all TLS imports
           // remain a hard rejection. The main executable remains strict.
           if(inspectionOnly||library){++result.opaqueTlsExports;continue;}
           throw std::runtime_error("TLS export outside template");
         }
         result.tlsExports.push_back({lib,nid,offset});
       }
     }
     for(size_t j=first;j<result.symbols.size();++j){auto& symbol=result.symbols[j];symbol.version=uint16_t(r(0)>>16);symbol.tableOffset=off;symbol.exportIndex=uint32_t(j-first);symbol.exportAttributes=r(4)&0xffffu;if(!imports)symbol.exportHashInfo=r(12);}
     off+=size;
   }
 };
 tables(field(36),field(40),false);tables(field(44),field(48),true);
 // MAINEXPORT module_start carries the relocated function pointer and ISA bit.
 for(const auto& n:result.symbols)if(n.main_export()&&!n.variable&&n.nid==0x935cd196u&&n.address){
   auto address=n.address&~1u;unsigned width=n.address&1u?2u:4u;
   bool valid=(n.address&1u)||!(address&3u);
   valid=valid&&std::any_of(m.regions.begin(),m.regions.end(),[&](const Region& region){return (region.flags&1)&&address>=region.base&&uint64_t(address)-region.base+width<=region.data.size();});
   if(!valid)throw std::runtime_error("invalid module_start export");
   if(result.exportStart&&result.exportStart!=n.address)throw std::runtime_error("ambiguous module_start export");
   result.exportStart=n.address;
 }
 // The explicit lifecycle export is the entrypoint when supplied. The
 // module-info RVA is the fallback, not an alternative to try speculatively.
 if(result.exportStart)m.entry=result.exportStart;
 auto& meta=result.metadata;
 auto exec_pointer=[&](uint32_t p){auto at=p&~1u;auto width=p&1u?2u:4u;return ((p&1u)||!(at&3u))&&std::any_of(m.regions.begin(),m.regions.end(),[&](const Region& r){return (r.flags&1)&&at>=r.base&&uint64_t(at)-r.base+width<=r.data.size();});};
 auto stopOffset=field(startOffset+4);
 if(stopOffset&&stopOffset!=UINT32_MAX){try{auto p=add(base,stopOffset);if(exec_pointer(p))meta.stop=p;else meta.infoComplete=false;}catch(const std::exception&){meta.infoComplete=false;}}
 for(auto id:{0x79f8e492u,0x913482a9u}){
   uint32_t p=0;for(const auto& n:result.symbols)if(n.main_export()&&!n.variable&&n.nid==id){if(!exec_pointer(n.address)||(p&&p!=n.address))meta.infoComplete=false;else p=n.address;}
   if(p){if(id==0x79f8e492u)meta.stop=p;else meta.exit=p;}
 }
 auto range=[&](unsigned off,uint32_t& lo,uint32_t& hi){
   auto a=field(off),b=field(off+4);if((!a&&!b)||(a==UINT32_MAX&&b==UINT32_MAX))return;
   if(!a||b<a||b==UINT32_MAX){meta.infoComplete=false;return;}
   try{auto p=add(base,a),q=add(base,b);m.at(p,q-p);lo=p;hi=q;}catch(const std::exception&){meta.infoComplete=false;}
 };
 range(startOffset+8,meta.exidxTop,meta.exidxEnd);
 if(result.infoVersion==0||result.infoVersion==6)range(startOffset+16,meta.extabTop,meta.extabEnd);
 if(!m.entry&&!library)throw std::runtime_error("no module start");
 if(m.entry){
   auto address=m.entry&~1u;unsigned width=m.entry&1u?2u:4u;
   if((!(m.entry&1u)&&(address&3u))||!std::any_of(m.regions.begin(),m.regions.end(),[&](const Region& region){return (region.flags&1)&&address>=region.base&&uint64_t(address)-region.base+width<=region.data.size();}))throw std::runtime_error("module start outside executable memory");
 }
 // Public ABI names identify these three std:: tag objects as data.
 // Their raw byte address (including bit zero) must not be normalized as Thumb.
 for(auto& n:result.symbols)if(!n.imported&&!n.variable&&!n.main_export()&&n.library==0xf7629240u&&
    (n.nid==0x8ef0f4a8u||n.nid==0xeffb20f0u||n.nid==0xf3f04352u)){
   auto it=std::find_if(m.regions.begin(),m.regions.end(),[&](const Region& region){return !(region.flags&1)&&n.address>=region.base&&uint64_t(n.address)-region.base<region.data.size();});
   if(it!=m.regions.end()){n.variable=true;n.abiDataExport=true;}
 }
 return result;
}
VitaModule load_guest_file(const std::filesystem::path& p,uint32_t relocationBase,bool library,bool inspectionOnly){
 std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("cannot open guest");
 auto n=f.tellg();if(n<=0||n>256*1024*1024)throw std::runtime_error("guest file size limit");
 std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);if(!f.read(reinterpret_cast<char*>(b.data()),n))throw std::runtime_error("guest read failed");return load_vita(b,relocationBase,library,inspectionOnly);
}
VitaModule load_module_group(const std::filesystem::path& input,const std::filesystem::path& directory,LinkAudit* audit){
 std::vector<VitaModule> modules;
 try{modules.push_back(load_guest_file(input));}catch(const std::exception& e){throw std::runtime_error("module #0: "+std::string(e.what()));}
 auto files=discover_modules(directory);uint64_t mapped=0;
 for(const auto& region:modules.front().image.regions)mapped+=region.data.size();
 for(const auto& candidate:files){
   if(candidate.duplicateOf)continue;
   const auto& file=candidate.path;
   try{
     uint64_t next=0x81000000u;for(auto& m:modules)for(auto& region:m.image.regions)next=std::max(next,uint64_t(region.base)+region.data.size());
     next=(next+4095)&~4095ULL;if(next>UINT32_MAX)throw std::runtime_error("module address range");
     auto module=load_guest_file(file,uint32_t(next),true);
     module.metadata.logicalPath="app0:/sce_module/"+candidate.basename;
     for(const auto& region:module.image.regions)mapped+=region.data.size();
     if(mapped>128u*1024*1024)throw std::runtime_error("Vita segment size limit");
     modules.push_back(std::move(module));
   }catch(const std::exception& e){throw std::runtime_error("module #"+std::to_string(modules.size())+": "+e.what());}
 }
 return link_modules(std::move(modules),audit);
}
ModuleRecord describe_module(const VitaModule& m){
 auto rec=m.metadata;rec.name=m.name;rec.nid=m.moduleNid;rec.entry=m.image.entry;
 rec.tlsAddress=m.tls.address;rec.tlsFileSize=uint32_t(m.tls.initial.size());rec.tlsMemorySize=m.tls.memorySize;
 rec.segments.clear();for(const auto& r:m.image.regions){rec.segments.push_back({r.base,uint32_t(r.data.size()),r.fileSize,r.flags});if(r.fileSize==UINT32_MAX)rec.infoComplete=false;}
 if(rec.segments.size()>4||rec.name.size()>27)rec.infoComplete=false;
 return rec;
}
std::string export_issue(const VitaModule& module,const Nid& symbol,size_t ordinal,size_t symbolIndex){
 if(symbol.imported||symbol.main_export())return {};
 uint32_t address=symbol.variable?symbol.address:symbol.address&~1u;
 const Region* region=nullptr;size_t ri=0;
 for(size_t i=0;i<module.image.regions.size();++i){const auto& x=module.image.regions[i];if(address>=x.base&&uint64_t(address)-x.base<x.data.size()){region=&x;ri=i;break;}}
 const char* rule=nullptr;unsigned width=symbol.variable?1u:(symbol.address&1u)?2u:4u;
 if(!symbol.address)rule="zero_address";
 else if(!region)rule="outside_mapped_segment";
 else if(!symbol.variable&&!(region->flags&1))rule="non_executable_segment";
 else if(!symbol.variable&&!(symbol.address&1u)&&(address&3u))rule="arm_misaligned";
 else if(uint64_t(address)-region->base+width>region->data.size())rule="truncated_entry";
 if(!rule)return {};
 std::ostringstream out;
 out<<(symbol.variable?"invalid data export":"invalid function export")<<" module #"<<ordinal<<" module_type="<<(ordinal?"suprx":"main")
 <<" symbol_index="<<symbolIndex<<" export_index="<<symbol.exportIndex<<" table_offset="<<symbol.tableOffset<<" entry_slot="<<symbol.entrySlot<<" export_attributes="<<symbol.exportAttributes<<" export_hash_info="<<symbol.exportHashInfo<<" export_version="<<symbol.version
 <<" library="<<symbol.library<<" nid="<<symbol.nid<<" raw_address="<<symbol.address<<" normalized_address="<<address
 <<" segment_index="<<(region?(region->segmentIndex!=UINT32_MAX?region->segmentIndex:uint32_t(ri)):UINT32_MAX)
 <<" segment_flags="<<(region?region->flags:0)<<" segment_base="<<(region?region->base:0)
 <<" segment_size="<<(region?region->data.size():0)<<" mode="<<(symbol.variable?"data":symbol.address&1u?"thumb":"arm")<<" rule="<<rule;
 return out.str();
}
VitaModule link_modules(std::vector<VitaModule> modules,LinkAudit* audit){
 if(audit)*audit={};
 if(modules.empty()||modules.size()>8||!modules.front().image.entry)throw std::runtime_error("invalid module group");
 for(const auto& m:modules)if(m.inspectionOnly)throw std::runtime_error("inspection-only module cannot be linked");
 if(modules.size()==1&&modules[0].symbols.empty()){modules[0].linkedModuleNids.push_back(modules[0].moduleNid);modules[0].moduleRecords.push_back(describe_module(modules[0]));for(const auto& region:modules[0].image.regions)if(region.flags&1)modules[0].mainExecutableRanges.push_back({region.base,uint32_t(region.data.size())});return std::move(modules.front());}
 VitaModule result;result.name=modules.front().name;result.moduleNid=modules.front().moduleNid;result.image.entry=modules.front().image.entry;
 using Key=std::tuple<uint32_t,uint32_t,bool>;
 struct Export {uint32_t address;size_t owner;uint16_t version;std::string issue;};
 std::map<Key,std::vector<Export>> exports;
 std::vector<std::vector<size_t>> dependencies(modules.size());
 std::vector<size_t> owners;
 for(size_t i=0;i<modules.size();++i){
   auto& m=modules[i];result.linkedModuleNids.push_back(m.moduleNid);result.moduleRecords.push_back(describe_module(m));
   if(m.tlsImportCount)throw std::runtime_error("module #"+std::to_string(i)+": cross-module TLS imports unsupported");
   if(m.tlsExports.size()+m.opaqueTlsExports!=m.tlsExportCount)throw std::runtime_error("TLS export metadata incomplete");
   result.exportHashRecords+=m.exportHashRecords;result.exportAlternateSetRecords+=m.exportAlternateSetRecords;
   result.opaqueTlsExports+=m.opaqueTlsExports;result.tlsExportCount+=m.opaqueTlsExports;
   uint32_t tlsOffset=(result.tls.memorySize+15u)&~15u;
   if(m.tls.initial.size()>m.tls.memorySize||uint64_t(tlsOffset)+m.tls.memorySize>1024*1024)throw std::runtime_error("multi-module TLS allocation limit");
   if(m.tls.memorySize){
     result.tls.memorySize=tlsOffset+m.tls.memorySize;
     result.tls.initial.resize(result.tls.memorySize);
     std::copy(m.tls.initial.begin(),m.tls.initial.end(),result.tls.initial.begin()+tlsOffset);
   }
   for(auto x:m.tlsExports){
     if(x.offset>=m.tls.memorySize)throw std::runtime_error("TLS export outside template");
     x.offset+=tlsOffset;
     if(std::any_of(result.tlsExports.begin(),result.tlsExports.end(),[&](auto old){return old.library==x.library&&old.nid==x.nid;}))throw std::runtime_error("duplicate TLS export");
     result.tlsExports.push_back(x);++result.tlsExportCount;
   }
   auto executable=[&](uint32_t address){auto p=address&~1u;return std::any_of(m.image.regions.begin(),m.image.regions.end(),[&](const Region& a){return (a.flags&1)&&p>=a.base&&uint64_t(p)-a.base<a.data.size();});};
   for(size_t si=0;si<m.symbols.size();++si){
     auto& n=m.symbols[si];
     if(!n.imported&&!n.main_export()){
       auto issue=export_issue(m,n,i,si);
       if(!issue.empty()){if(audit)++audit->unavailableExports;n.exportUnavailable=true;if(result.exportIssues.size()<128)result.exportIssues.push_back(issue);}
       auto& choices=exports[{n.library,n.nid,n.variable}];
       if(std::none_of(choices.begin(),choices.end(),[&](const auto& e){return e.address==n.address&&e.owner==i&&e.version==n.version;}))choices.push_back({n.address,i,n.version,std::move(issue)});
     }
     if(n.imported&&!n.variable&&!executable(n.address))throw std::runtime_error("import stub outside module code");
     result.symbols.push_back(n);owners.push_back(i);result.symbolOwners.push_back(uint32_t(i));
   }
   if(result.symbols.size()>65536)throw std::runtime_error("linked NID limit");
   for(auto& region:m.image.regions){
     uint64_t end=uint64_t(region.base)+region.data.size();
     for(auto& old:result.image.regions)if(uint64_t(region.base)<uint64_t(old.base)+old.data.size()&&uint64_t(old.base)<end)throw std::runtime_error("module regions overlap");
     if(i==0&&(region.flags&1))result.mainExecutableRanges.push_back({region.base,uint32_t(region.data.size())});
     if(region.flags&1)result.tlsRanges.push_back({region.base,uint32_t(region.data.size()),tlsOffset,m.tls.memorySize!=0});
     result.image.regions.push_back(std::move(region));
   }
 }
 // __sce_libcparam refers to a genuine SceProcessParam v5/v6 field.
 uint32_t libcParam=0,processParam=0;bool paramSeen=false,paramAmbiguous=false;
 auto mainRegionCount=modules.front().image.regions.size();
 auto insideMain=[&](uint32_t p,uint32_t size){
   for(size_t i=0;i<mainRegionCount;++i){const auto& region=result.image.regions[i];if(p>=region.base&&uint64_t(p)-region.base+size<=region.data.size())return true;}
   return false;
 };
 for(const auto& n:modules.front().symbols)if(n.main_export()&&n.nid==0x70fba1e7u){
   paramSeen=true;
   try{
     auto& image=result.image;if(!insideMain(n.address,48))continue;
     auto size=image.read32(n.address),magic=image.read32(add(n.address,4)),version=image.read32(add(n.address,8));
     if(magic!=0x32505350u||!((version==5&&size==0x30)||(version==6&&size==0x34))||!insideMain(n.address,size))continue;
     if(n.address&3u)continue;
     if(processParam&&processParam!=n.address)paramAmbiguous=true;else processParam=n.address;
     auto address=image.read32(add(n.address,44));
     if(!address||(address&3u)||!insideMain(address,4))continue;
     auto libsize=image.read32(address);if(libsize<0x34||libsize>4096||!insideMain(address,libsize))continue;
     if(libcParam&&libcParam!=address)paramAmbiguous=true;else libcParam=address;
   }catch(const std::exception&){}
 }
 if(paramAmbiguous){libcParam=0;processParam=0;}
 result.processParamAddress=processParam;
 if(audit)audit->libcParamStatus=paramAmbiguous?"ambiguous":libcParam?"validated_main_process_param":paramSeen?"unsupported_or_invalid_layout":"main_export_absent";
 std::string firstError;
 for(size_t i=0;i<result.symbols.size();++i){auto& n=result.symbols[i];if(n.imported){try{
   auto it=exports.find({n.library,n.nid,n.variable});
   if(it!=exports.end()){
     // Do not pick an arbitrary provider for duplicate NIDs. Exact known
     // version is preferred; a sole provider remains compatible with old records.
     auto choices=it->second;
     if(n.version){std::vector<Export> exact;for(auto e:choices)if(e.version==n.version)exact.push_back(e);if(!exact.empty())choices=std::move(exact);}
     if(choices.size()>1){
       // Only choose a uniquely validated provider among candidates with
       // the same version; no arbitrary tie-break between valid exports.
       bool sameVersion=std::all_of(choices.begin(),choices.end(),[&](const auto& e){return e.version==choices.front().version;});
       if(sameVersion){std::vector<Export> valid;for(const auto& e:choices)if(e.issue.empty())valid.push_back(e);if(valid.size()==1)choices=std::move(valid);}
     }
     if(choices.size()>1){
       const auto version=choices.front().version;
       bool same=std::all_of(choices.begin(),choices.end(),[&](const Export& e){return e.version==version;});
       std::vector<Export> valid;for(const auto& e:choices)if(e.issue.empty())valid.push_back(e);
       // Only known compatible versions may use discovery-order precedence.
       // Reject conflicting entries within a single provider; never guess code.
       bool conflict=false;for(size_t i=0;i<valid.size();++i)for(size_t j=i+1;j<valid.size();++j)if(valid[i].owner==valid[j].owner)conflict=true;
       if(same&&!conflict&&!valid.empty()){
         auto selected=*std::min_element(valid.begin(),valid.end(),[](const auto& x,const auto& y){return x.owner<y.owner;});
         if(audit){++audit->providerChoices;if(audit->choices.size()<256)audit->choices.push_back("provider_choice consumer="+std::to_string(owners[i])+" library="+std::to_string(n.library)+" nid="+std::to_string(n.nid)+" version="+std::to_string(selected.version)+" chosen="+std::to_string(selected.owner)+" candidates="+std::to_string(choices.size())+" rule=first_discovered_valid");}
         choices={selected};
       }
     }
     if(choices.size()!=1){
       std::string error="module #"+std::to_string(owners[i])+": ambiguous library/NID export library="+std::to_string(n.library)+" nid="+std::to_string(n.nid)+" import_version="+std::to_string(n.version)+" providers="+std::to_string(choices.size());
       for(size_t j=0;j<std::min<size_t>(choices.size(),8);++j){const auto& provider=choices[j];error+=" candidate"+std::to_string(j)+"="+std::to_string(provider.owner)+","+std::to_string(provider.version)+","+std::to_string(provider.address)+","+std::to_string(provider.issue.empty());}
       throw std::runtime_error(error);
     }
     auto selected=choices.front();if(!selected.issue.empty())throw std::runtime_error(selected.issue);
     n.target=selected.address;
     if(owners[i]!=selected.owner&&selected.owner!=0)dependencies[owners[i]].push_back(selected.owner);
   }else if(n.variable&&n.library==0x5ad9c136u&&n.nid==0xdf084dfau&&libcParam){
     n.target=libcParam;
   }else if(n.variable&&n.library==0x447f047du&&n.nid==0x936a5f31u){
     // Process-global guest pointer to a disabled capture flag. Both words
     // live in writable guest memory, not in host memory or a fake handle.
     if(!result.perfCapturePointer){
       uint64_t end=0;for(const auto& region:result.image.regions)end=std::max(end,uint64_t(region.base)+region.data.size());
       end=(end+15)&~15ULL;if(end+8>UINT32_MAX)throw std::runtime_error("variable storage overflow");
       result.perfCapturePointer=uint32_t(end);
       result.image.regions.push_back({uint32_t(end),6,std::vector<uint8_t>(8)});
       result.image.write32(result.perfCapturePointer,result.perfCapturePointer+4);
     }
     n.target=result.perfCapturePointer;
   }else if(n.variable&&n.library==0xcae9ace6u&&n.nid==0x93b8aa67u){
     if(!result.stackGuardAddress){
       uint64_t end=0;for(auto& region:result.image.regions)end=std::max(end,uint64_t(region.base)+region.data.size());
       end=(end+15)&~15ULL;if(end+4>UINT32_MAX)throw std::runtime_error("variable storage overflow");
       result.stackGuardAddress=uint32_t(end);result.image.regions.push_back({uint32_t(end),6,std::vector<uint8_t>(4)});
     }
     n.target=result.stackGuardAddress;
   }
   if(n.variable){
     if(!n.target||!n.dataRefsValid)throw std::runtime_error("module #"+std::to_string(owners[i])+": variable import unresolved library="+std::to_string(n.library)+" nid="+std::to_string(n.nid));
     for(auto ref:n.dataRefs){
       auto region=std::find_if(result.image.regions.begin(),result.image.regions.end(),[&](const Region& r){return ref.address>=r.base&&uint64_t(ref.address)-r.base+4<=r.data.size();});
       if(region==result.image.regions.end())throw std::runtime_error("variable reference outside mapped image");
       Segment target{};target.base=region->base;target.memSize=uint32_t(region->data.size());patch(result.image,target,ref.address-region->base,ref.code,n.target,ref.addend);
     }
   }
   if(audit&&n.target){if(n.variable){++audit->variableBindings;if(owners[i]==0)++audit->mainVariableBindings;}else{++audit->functionBindings;if(owners[i]==0)++audit->mainFunctionBindings;}}
   else if(audit&&!n.variable&&!n.target)++audit->missingFunctionProviders;
   }catch(const std::exception& e){
     n.target=0;if(firstError.empty())firstError=e.what();
     if(audit){++audit->rejectedImports;if(owners[i]==0)++audit->mainRejectedImports;if(audit->issues.size()<128)audit->issues.push_back(e.what());}
   }
   if(audit)audit->bindings.push_back({uint32_t(owners[i]),n.library,n.nid,n.address,n.target,n.variable});
 }}
 if(!firstError.empty())throw std::runtime_error(firstError);
 // A re-export may point to a mapped import stub; follow only resolved edges,
 // rejecting self/long cycles instead of looping until the watchdog.
 std::map<uint32_t,const Nid*> stubs;
 for(const auto& n:result.symbols)if(n.imported&&!n.variable){
   auto [it,ok]=stubs.emplace(n.address&~1u,&n);
   if(!ok&&(it->second->library!=n.library||it->second->nid!=n.nid))throw std::runtime_error("ambiguous import address");
 }
 for(auto& n:result.symbols)if(n.imported&&!n.variable&&n.target){
   std::vector<uint32_t> seen{n.address&~1u};auto current=n.target;
   while(current){
     auto at=current&~1u;auto it=stubs.find(at);if(it==stubs.end())break;
     if(std::find(seen.begin(),seen.end(),at)!=seen.end()||seen.size()>=128)throw std::runtime_error("cyclic function re-export");
     seen.push_back(at);current=it->second->target;
   }
 }
 // Every module is mapped before start. A dependency SCC is safe to
 // schedule only if at most one member has a start function. No arbitrary
 // order for multiple mutually dependent initializers.
 const size_t count=modules.size();
 std::vector<std::vector<bool>> reach(count,std::vector<bool>(count));
 for(size_t i=1;i<count;++i){reach[i][i]=true;for(auto dep:dependencies[i])if(dep)reach[i][dep]=true;}
 for(size_t k=1;k<count;++k)for(size_t i=1;i<count;++i)for(size_t j=1;j<count;++j)
   reach[i][j]=reach[i][j]||(reach[i][k]&&reach[k][j]);
 std::vector<size_t> component(count,count);std::vector<std::vector<size_t>> members;
 for(size_t i=1;i<count;++i)if(component[i]==count){
   size_t id=members.size();members.push_back({});
   for(size_t j=i;j<count;++j)if(component[j]==count&&reach[i][j]&&reach[j][i]){component[j]=id;members.back().push_back(j);}
 }
 std::vector<unsigned> visit(members.size());
 auto order=[&](auto&& self,size_t group)->void{
   if(visit[group]==2)return;
   if(visit[group]==1)throw std::runtime_error("cyclic module initialization dependencies");
   visit[group]=1;
   uint32_t entry=0,owner=0;unsigned starts=0;
   for(auto i:members[group]){
     if(modules[i].image.entry){entry=modules[i].image.entry;owner=uint32_t(i);++starts;}
     for(auto dep:dependencies[i])if(dep&&component[dep]!=group)self(self,component[dep]);
   }
   if(starts>1)throw std::runtime_error("cyclic module initialization dependencies");
   if(entry){result.initializers.push_back(entry);result.initializerModules.push_back(owner);}
   visit[group]=2;
 };
 for(size_t i=0;i<members.size();++i)order(order,i);
 if(audit)audit->plannedInitializers=uint32_t(result.initializers.size());
 return result;
}
IncrementalLinkPlan plan_module_link(const VitaModule& live,VitaModule candidate,uint32_t arenaBase,uint32_t arenaSize){
 if(live.inspectionOnly||candidate.inspectionOnly||!arenaSize||uint64_t(arenaBase)+arenaSize>0x100000000ull||
    live.symbolOwners.size()!=live.symbols.size()||candidate.image.regions.empty()||!candidate.symbolOwners.empty())
   throw std::runtime_error("invalid incremental module input");
 if(candidate.tlsImportCount||candidate.tlsExports.size()!=candidate.tlsExportCount||candidate.opaqueTlsExports||
    candidate.tls.initial.size()>candidate.tls.memorySize)
   throw std::runtime_error("incremental TLS metadata unsupported");
 if(live.symbols.size()+candidate.symbols.size()>65536)throw std::runtime_error("incremental symbol limit");
 IncrementalLinkPlan plan;
 for(auto owner:live.symbolOwners){if(owner>=65535)throw std::runtime_error("module owner limit");plan.owner=std::max(plan.owner,owner+1);}
 plan.owner=std::max(plan.owner,uint32_t(live.linkedModuleNids.size()));
 if(!plan.owner)plan.owner=1;
 auto overlap=[](const Region& a,const Region& b){return uint64_t(a.base)<uint64_t(b.base)+b.data.size()&&uint64_t(b.base)<uint64_t(a.base)+a.data.size();};
 for(size_t i=0;i<candidate.image.regions.size();++i){
   const auto& r=candidate.image.regions[i];
   if(r.data.empty()||r.base<arenaBase||uint64_t(r.base)+r.data.size()>uint64_t(arenaBase)+arenaSize)
     throw std::runtime_error("module outside reserved arena");
   for(const auto& old:live.image.regions)if(overlap(r,old))throw std::runtime_error("module overlaps live image");
   for(size_t j=0;j<i;++j)if(overlap(r,candidate.image.regions[j]))throw std::runtime_error("candidate segments overlap");
 }
 auto executable=[&](uint32_t address){
   auto p=address&~1u;auto width=address&1u?2u:4u;if(!(address&1u)&&(p&3u))return false;
   return std::any_of(candidate.image.regions.begin(),candidate.image.regions.end(),[&](const Region& r){return (r.flags&1)&&p>=r.base&&uint64_t(p)-r.base+width<=r.data.size();});
 };
 if(candidate.image.entry&&!executable(candidate.image.entry))throw std::runtime_error("invalid module start");
 uint64_t tls=(uint64_t(live.tls.memorySize)+15)&~15ull;
 if(tls+candidate.tls.memorySize>1024*1024)throw std::runtime_error("incremental TLS size limit");
 plan.tlsOffset=uint32_t(tls);plan.tlsSize=candidate.tls.memorySize?uint32_t(tls+candidate.tls.memorySize):live.tls.memorySize;
 for(size_t i=0;i<candidate.tlsExports.size();++i){
   auto x=candidate.tlsExports[i];if(x.offset>=candidate.tls.memorySize)throw std::runtime_error("incremental TLS export range");
   auto matches=[&](auto y){return x.library==y.library&&x.nid==y.nid;};
   if(std::any_of(live.tlsExports.begin(),live.tlsExports.end(),matches)||
      std::any_of(candidate.tlsExports.begin(),candidate.tlsExports.begin()+i,matches))
     throw std::runtime_error("duplicate incremental TLS export");
 }
 using Key=std::tuple<uint32_t,uint32_t,bool>;
 struct Provider{uint32_t address,owner;uint16_t version;bool valid;};
 std::map<Key,std::vector<Provider>> providers;
 auto collect=[&](const VitaModule& m,bool fresh){
   for(size_t i=0;i<m.symbols.size();++i){
     const auto& n=m.symbols[i];if(n.imported||n.main_export())continue;
     Provider p{n.address,fresh?plan.owner:m.symbolOwners[i],n.version,!n.exportUnavailable&&export_issue(m,n,fresh?plan.owner:m.symbolOwners[i],i).empty()};
     auto& v=providers[{n.library,n.nid,n.variable}];
     if(std::none_of(v.begin(),v.end(),[&](auto q){return q.address==p.address&&q.owner==p.owner&&q.version==p.version;}))v.push_back(p);
   }
 };
 collect(live,false);collect(candidate,true);
 auto resolve=[&](const Nid& n)->uint32_t{
   auto it=providers.find({n.library,n.nid,n.variable});if(it==providers.end())return 0;
   auto choices=it->second;
   if(n.version){std::vector<Provider> exact;for(auto p:choices)if(p.version==n.version)exact.push_back(p);if(!exact.empty())choices=std::move(exact);}
   if(choices.size()>1){
     auto version=choices.front().version;
     if(!std::all_of(choices.begin(),choices.end(),[&](auto p){return p.version==version;}))throw std::runtime_error("ambiguous incremental provider version");
     std::vector<Provider> valid;for(auto p:choices)if(p.valid)valid.push_back(p);
     if(valid.empty())throw std::runtime_error("no valid incremental provider");
     for(size_t i=0;i<valid.size();++i)for(size_t j=i+1;j<valid.size();++j)
       if(valid[i].owner==valid[j].owner)throw std::runtime_error("ambiguous incremental provider owner");
     return std::min_element(valid.begin(),valid.end(),[](auto a,auto b){return a.owner<b.owner;})->address;
   }
   if(!choices.front().valid)throw std::runtime_error("invalid incremental provider");
   return choices.front().address;
 };
 for(size_t i=0;i<candidate.symbols.size();++i){
   auto& n=candidate.symbols[i];
   if(!n.imported){if(!n.main_export()&&!export_issue(candidate,n,plan.owner,i).empty())n.exportUnavailable=true;continue;}
   if(!n.variable&&!executable(n.address))throw std::runtime_error("incremental import stub outside code");
   n.target=resolve(n);
   if(n.variable){
     if(!n.target||!n.dataRefsValid)throw std::runtime_error("incremental data import unresolved");
     for(auto ref:n.dataRefs){
       auto r=std::find_if(candidate.image.regions.begin(),candidate.image.regions.end(),[&](const Region& r){return ref.address>=r.base&&uint64_t(ref.address)-r.base+4<=r.data.size();});
       if(r==candidate.image.regions.end())throw std::runtime_error("incremental data reference outside candidate");
       Segment seg{};seg.base=r->base;seg.memSize=uint32_t(r->data.size());patch(candidate.image,seg,ref.address-r->base,ref.code,n.target,ref.addend);
     }
   }
 }
 std::map<uint32_t,uint32_t> stubs;
 auto insert=[&](uint32_t address,uint32_t target){auto [it,ok]=stubs.emplace(address&~1u,target);if(!ok)throw std::runtime_error("duplicate incremental stub");};
 for(size_t i=0;i<live.symbols.size();++i){
   const auto& n=live.symbols[i];if(!n.imported||n.variable)continue;
   // Already-resolved providers are immutable. New candidates may satisfy
   // unresolved calls, but never redirect a live binding or data pointer.
   uint32_t target=n.target;
   if(!target){
     auto it=providers.find({n.library,n.nid,false});
     if(it!=providers.end()&&std::any_of(it->second.begin(),it->second.end(),[&](auto p){return p.owner==plan.owner&&p.valid;})){
       target=resolve(n);if(target)plan.pending.push_back({i,target});
     }
   }
   insert(n.address,target);
 }
 for(const auto& n:candidate.symbols)if(n.imported&&!n.variable)insert(n.address,n.target);
 for(const auto& [address,target]:stubs){
   std::vector<uint32_t> seen{address};auto cur=target;
   while(cur){
     auto at=cur&~1u;auto it=stubs.find(at);if(it==stubs.end())break;
     if(seen.size()>=128||std::find(seen.begin(),seen.end(),at)!=seen.end())throw std::runtime_error("incremental cyclic re-export");
     seen.push_back(at);cur=it->second;
   }
 }
 plan.candidate=std::move(candidate);return plan;
}

}
