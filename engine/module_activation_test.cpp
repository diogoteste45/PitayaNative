#include "local_guest.hpp"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <chrono>
using namespace pitaya;
using namespace pitaya::engine;
static VitaModule root(){
 VitaModule m;m.image.entry=0x1000;
 // Main: PUSH LR; BL 0x1010; POP PC. The stub is resolved at runtime.
 m.image.regions={{0x1000,5,{0x00,0x40,0x2d,0xe9,0x01,0x00,0x00,0xeb,0x00,0x80,0xbd,0xe8,0,0,0,0,0xf0,0,0xf0,0xe7}}};
 m.symbols={{0x1357,0x2468,0x1010,true,false}};
 return link_modules({m});
}
static VitaModule library(uint32_t base,bool fail=false){
 VitaModule m;m.image.entry=base;m.moduleNid=0x1234;
 // Start writes 7 into R0 temporarily, then returns zero (or one for failure).
 // Function returns 42; stop returns zero.
 m.image.regions={{base,5,{7,0,0xa0,0xe3,uint8_t(fail),0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1,
  42,0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1,0,0,0xa0,0xe3,0x1e,0xff,0x2f,0xe1}}};
 m.symbols={{0x1357,0x2468,base+12,false,false},{0,0x79f8e492,base+20,false,false}};
 return m;
}
// Original SCE ELF fixture with ordinary function export and explicit
// stop lifecycle export. module_start reads the real argument and returns
// zero only when the supplied value is 7.
static std::vector<uint8_t> library_file(){
 std::vector<uint8_t> b(512);auto w=[&](size_t p,uint32_t v,unsigned n=4){for(unsigned i=0;i<n;++i)b.at(p+i)=uint8_t(v>>(8*i));};
 w(0,0x464c457f);b[4]=b[5]=b[6]=1;w(16,0xfe04,2);w(18,40,2);w(20,1);w(28,52);w(40,52,2);w(42,32,2);w(44,2,2);
 w(52,1);w(56,128);w(68,256);w(72,256);w(76,5);
 w(84,0x60000000);w(88,384);w(100,72);w(104,72);
 const size_t p=128;b[p+4]='L';w(p+52,0x1234);w(p+68,224);w(p+36,96);w(p+40,160);w(p+44,160);w(p+48,160);
 b[p+96]=32;w(p+100,1u<<16);w(p+112,0x1357);
 b[p+128]=32;w(p+132,(1u<<16)|0x8000u);
 w(p+160,0x2468);w(p+168,0x79f8e492);
 w(p+224,0xe5910000);w(p+228,0xe2400007);w(p+232,0xe12fff1e);
 w(p+240,0xe3a0002a);w(p+244,0xe12fff1e);w(p+248,0xe3a00000);w(p+252,0xe12fff1e);
 unsigned offsets[]={120,124,164,152,156,172},addends[]={160,164,240,168,172,248};
 for(unsigned i=0;i<6;++i){w(384+12*i,2u<<8);w(388+12*i,addends[i]);w(392+12*i,offsets[i]);}
 return b;
}
static int guest_load_start_test(){
 namespace fs=std::filesystem;
 auto temp=fs::temp_directory_path()/("pitaya-loadstart-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code ec;fs::remove_all(p,ec);}} cleanup{temp};
 fs::create_directories(temp/"app"/"sce_module");fs::create_directories(temp/"save");
 auto write=[&](const char* name,const std::vector<uint8_t>& bytes){std::ofstream out(temp/"app"/"sce_module"/name,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());};
 write("Ordinary.suprx",library_file());write("Broken.suprx",std::vector<uint8_t>(64));
 // Header-only synthetic protected SELF. The loader must reject the
 // protection indicator before examining any segment payload.
 std::vector<uint8_t> protectedSelf(256);
 auto selfPut=[&](size_t off,uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)protectedSelf.at(off+i)=uint8_t(v>>(8*i));};
 selfPut(0,0x00454353,4);selfPut(4,3,4);selfPut(10,1,2);
 selfPut(64,128,8);selfPut(72,180,8);selfPut(88,212,8);
 selfPut(128,0x464c457f,4);selfPut(132,0x010101,3);selfPut(144,0xfe04,2);selfPut(146,40,2);selfPut(148,1,4);selfPut(170,32,2);selfPut(172,1,2);
 selfPut(180,1,4);selfPut(196,4,4);selfPut(200,4,4);selfPut(204,5,4);
 selfPut(212,244,8);selfPut(220,4,8);selfPut(228,1,8);selfPut(236,1,8);
 write("Protected.suprx",protectedSelf);
 VitaModule m;m.image.entry=0x1000;std::vector<uint8_t> code(172);
 auto w=[&](size_t p,uint32_t value){for(unsigned j=0;j<4;++j)code[p+j]=uint8_t(value>>(8*j));};
 const uint32_t words[]={0xe92d4070,0xe24dd008,0xe58d4000,0xe58d5004,0xeb00000a,0xe28dd008,0xe3500000,0x55860000,0x5b000007,0xe8bd8070};
 for(unsigned i=0;i<sizeof(words)/4;++i)w(4*i,words[i]);
 w(0x40,0xe7f000f0);w(0x44,0xe7f000f0);
 const uint32_t stopWords[]={0xe92d4010,0xe24dd008,0xe58d4000,0xe58d5004,0xeb000002,0xe28dd008,0xe8bd8010};
 for(unsigned i=0;i<sizeof(stopWords)/4;++i)w(0x50+4*i,stopWords[i]);w(0x70,0xe7f000f0);
 const uint32_t separateWords[]={0xe92d4010,0xe24dd008,0xe58d4000,0xe58d5004,0xe12fff37,0xe28dd008,0xe8bd8010};
 for(unsigned i=0;i<4;++i)w(0x80+4*i,0xe7f000f0);
 for(unsigned i=0;i<sizeof(separateWords)/4;++i)w(0x90+4*i,separateWords[i]);
 m.image.regions={{0x1000,5,std::move(code)}};
 m.symbols={{0xcae9ace6,0x2dcc4afa,0x1040,true,false},{0x1357,0x2468,0x1044,true,false},{0xcae9ace6,0x2415f8a4,0x1070,true,false},{0xcae9ace6,0xbbe82155,0x1080,true,false},{0xcae9ace6,0x702425d5,0x1084,true,false},{0xcae9ace6,0x3b2cba09,0x1088,true,false},{0xcae9ace6,0x1987920e,0x108c,true,false}};
 LocalGuest guest(link_modules({m}));Bridge bridge([](const std::string&){});guest.attach(bridge);bridge.kernel.mount(temp/"app",temp/"save","TEST00001");
 auto stack=bridge.kernel.memory.allocate(4096,16),path=bridge.kernel.memory.allocate(128,4),opts=bridge.kernel.memory.allocate(16,4);
 auto put=[&](uint32_t p,uint32_t v){auto b=bridge.kernel.memory.view(p,4);for(unsigned j=0;j<4;++j)b[j]=uint8_t(v>>(8*j));};
 auto get=[&](uint32_t p){auto b=bridge.kernel.memory.view(p,4);uint32_t v=0;for(unsigned j=0;j<4;++j)v|=uint32_t(b[j])<<(8*j);return v;};
 put(opts,4);put(opts+4,7);
 auto run=[&](std::string_view name,uint32_t& result){
   auto b=bridge.kernel.memory.view(path,128);std::fill(b.begin(),b.end(),0);std::copy(name.begin(),name.end(),b.begin());
   put(opts+8,0xabcdef01);put(opts+12,0);
   uint32_t r[16]{},f=0;r[0]=path;r[1]=4;r[2]=opts+4;r[4]=opts;r[5]=opts+8;r[6]=opts+12;r[13]=stack+4096-16;r[14]=0xffffffffu;
   auto rc=bridge.execute(r,&f,10000,0x1000);result=r[0];return rc;
 };
 uint32_t result=0;
 if(run("app0:/sce_module/missing.suprx",result)||result!=0x8002d01c||get(opts+8)!=0xabcdef01)return 10;
 if(run("app0:/sce_module/broken.suprx",result)||result!=0x8002d01e||get(opts+8)!=0xabcdef01)return 11;
 if(run("app0:/SCE_MODULE/ordinary.SUPRX",result)||result!=42||get(opts+8)||!get(opts+12)||guest.activeModules.size()!=1)return 12;
 auto uid=get(opts+12);if(uid!=guest.activeModules.back().uid)return 13;
 auto info=bridge.kernel.memory.allocate(0x1b8,4),ids=bridge.kernel.memory.allocate(16,4),count=bridge.kernel.memory.allocate(4,4);
 auto query=[&](uint32_t nid,uint32_t a,uint32_t b=0,uint32_t c=0){
   uint32_t regs[16]{};regs[0]=a;regs[1]=b;regs[2]=c;
   auto rc=Bridge::call(&bridge,0xeaed1616,nid,regs,guest.memory.data(),guest.base,guest.memory.size());if(rc)throw std::runtime_error("query bridge fault");return regs[0];
 };
 auto mainUid=query(0xf5798c7c,0x1000);
 auto base=guest.activeModules.back().arena;
 if(mainUid==uid||mainUid!=guest.module.moduleRecords.front().uid||query(0xf5798c7c,base+240)!=uid||query(0xf5798c7c,base+4095)!=0x8002d011)return 20;
 put(count,0);if(query(0x2ef2581f,0xff,0,count)||get(count)!=2)return 21;
 put(count,1);put(ids,0x12345678);if(query(0x2ef2581f,0xff,ids,count)!=0x80020009||get(ids)!=0x12345678||get(count)!=1)return 22;
 put(count,4);if(query(0x2ef2581f,0xff,ids,count)||get(count)!=2||get(ids)!=mainUid||get(ids+4)!=uid)return 23;
 put(info,0x1b8);
 if(query(0x36585daf,uid,info)||get(info+4)!=uid||get(info+44)!=base+224||get(info+48)!=base+248||
    get(info+340)!=24||get(info+344)!=5||get(info+348)!=base||get(info+352)!=256||get(info+356)!=256||get(info+436)!=6)return 24;
 auto pathBytes=bridge.kernel.memory.view(info+84,256);std::string logical(reinterpret_cast<const char*>(pathBytes.data()));
 if(logical!="app0:/sce_module/ordinary.suprx")return 25;
 put(info,1);if(query(0x36585daf,uid,info)!=0x80020009||get(info)!=1)return 26;
 put(info,0x1b8);if(query(0x36585daf,mainUid,info)!=0x80020004)return 27;

 if(run("ux0:/app/TEST00001/sce_module/ORDINARY.suprx",result)||result!=0x8002d014||guest.activeModules.size()!=1)return 14;
 auto stop=[&](uint32_t id){
   put(opts+8,0xabcdef01);
   uint32_t r[16]{},f=0;r[0]=id;r[4]=opts;r[5]=opts+8;r[13]=stack+4096-16;r[14]=0xffffffffu;
   auto rc=bridge.execute(r,&f,10000,0x1050);result=r[0];return rc;
 };
 if(stop(uid)||result||get(opts+8)||!guest.activeModules.empty())return 15;
 if(query(0xf5798c7c,base+240)!=0x8002d011||query(0x36585daf,uid,info)!=0x8002d011)return 28;
 put(count,4);if(query(0x2ef2581f,0xff,ids,count)||get(count)!=1||get(ids)!=mainUid)return 29;
 if(stop(uid)||result!=0x8002d011||get(opts+8)!=0xabcdef01)return 19;
 if(run("sce_module/ordinary.suprx",result)||result!=42)return 16;
 if(stop(guest.activeModules.back().uid)||result||!guest.activeModules.empty())return 17;
 auto pathView=bridge.kernel.memory.view(path,128);std::fill(pathView.begin(),pathView.end(),0);
 const std::string file="app0:/sce_module/ordinary.suprx";std::copy(file.begin(),file.end(),pathView.begin());
 auto lifeOpt=bridge.kernel.memory.allocate(16,4);std::fill(bridge.kernel.memory.view(lifeOpt,16).begin(),bridge.kernel.memory.view(lifeOpt,16).end(),0);put(lifeOpt,16);
 auto life=[&](uint32_t stub,uint32_t a0,uint32_t a1,uint32_t a2,uint32_t opt=0,uint32_t status=0){
   uint32_t regs[16]{},flags=0;regs[0]=a0;regs[1]=a1;regs[2]=a2;regs[4]=opt;regs[5]=status;regs[7]=stub;regs[13]=stack+4096-16;regs[14]=0xffffffffu;
   auto rc=bridge.execute(regs,&flags,10000,0x1090);result=regs[0];return rc;
 };
 if(life(0x1080,path,0,opts)||int32_t(result)<=0)return 32;
 auto separateUid=result;
 put(info,0x1b8);if(query(0x36585daf,separateUid,info)||get(info+436)!=2)return 33;
 put(opts+8,0xabcdef01);
 if(life(0x1084,separateUid,4,opts+4,lifeOpt,opts+8)||result||get(opts+8)||query(0x36585daf,separateUid,info)||get(info+436)!=6)return 34;
 put(opts+8,0xabcdef01);
 if(life(0x1084,separateUid,4,opts+4,lifeOpt,opts+8)||result!=0x8002d014||get(opts+8)!=0xabcdef01)return 35;
 if(life(0x108c,separateUid,0,opts)||result!=0x8002d016)return 36;
 if(life(0x1088,separateUid,0,0,lifeOpt,opts+8)||result||get(opts+8)||query(0x36585daf,separateUid,info)||get(info+436)!=9)return 37;
 if(life(0x1088,separateUid,0,0,lifeOpt,opts+8)||result!=0x8002d015)return 38;
 if(life(0x108c,separateUid,0,opts)||result||query(0x36585daf,separateUid,info)!=0x8002d011)return 39;
 if(life(0x1080,path,0,opts)||int32_t(result)<=0)return 40;
 auto readyUid=result;
 if(life(0x108c,readyUid,0,opts)||result||!guest.activeModules.empty())return 41;
 if(run("app0:/other/loader.suprx",result)!=-6||!guest.activeModules.empty())return 18;
 if(run("app0:/sce_module/protected.suprx",result)!=-6||!guest.activeModules.empty()||get(opts+8)!=0xabcdef01)return 30;
 put(opts+4,8);
 if(run("app0:/sce_module/ordinary.suprx",result)!=-6||!bridge.moduleTransitionFault||get(opts+8)!=0xabcdef01||get(opts+12))return 31;
 return 0;
}
int main(){
 if(auto rc=guest_load_start_test())return rc;
 LocalGuest guest(root());Bridge bridge([](const std::string&){});guest.attach(bridge);
 auto arena=bridge.kernel.memory.allocate(4096,4096),stack=bridge.kernel.memory.allocate(4096,16);
 auto run=[&](uint32_t pc,uint32_t& result){uint32_t r[16]{},f=0;r[13]=stack+4096-16;r[14]=0xffffffffu;int rc=bridge.execute(r,&f,1000,pc);result=r[0];return rc;};
 uint32_t result=0;
 if(run(0x1000,result)!=-6)return 1;
 auto uid=guest.activate_module(bridge,library(arena),arena,4096);
 if(!uid||!guest.activeModules.back().started||run(0x1000,result)||result!=42)return 2;
 if(guest.activate_module(bridge,library(arena),arena,4096))return 3;
 if(guest.deactivate_module(bridge,*uid+1))return 4;
 if(!guest.deactivate_module(bridge,*uid)||!guest.activeModules.empty()||run(0x1000,result)!=-6)return 5;
 if(run(arena,result)!=-3)return 6;
 auto bytes=bridge.kernel.memory.view(arena,28);if(!std::all_of(bytes.begin(),bytes.end(),[](auto b){return !b;}))return 7;
 auto bad=library(arena);bad.tls.memorySize=4;if(guest.activate_module(bridge,std::move(bad),arena,4096))return 8;
 if(guest.activate_module(bridge,library(arena,true),arena,4096)||!bridge.moduleTransitionFault||run(0x1000,result)!=-4)return 9;
 std::cout<<"Guest module activation: start, imported ARM call, stop, removal and failure verified\n";
}
