#include "cfg.hpp"
#include <iostream>
#include <algorithm>
#include <string_view>
int main(int argc,char** argv){
 bool firstBoot=argc>1&&std::string_view(argv[1])=="--first-boot";
 if(firstBoot){++argv;--argc;}
 if(argc<3||argc>10){std::cerr<<"usage: pitaya-recomp [--first-boot] ELF OUTPUT_DIR [PLAIN_SCE_LIBRARY ...]\n";return 2;}
 try{
  std::vector<pitaya::VitaModule> modules;modules.push_back(pitaya::load_guest_file(argv[1]));
  for(int i=3;i<argc;++i){
   uint64_t next=0x81000000u;for(auto& m:modules)for(auto& r:m.image.regions)next=std::max(next,uint64_t(r.base)+r.data.size());
   next=(next+4095)&~4095ULL;if(next>UINT32_MAX)throw std::runtime_error("linked module address range");
   modules.push_back(pitaya::load_guest_file(argv[i],uint32_t(next),true));
  }
  auto module=pitaya::link_modules(std::move(modules));pitaya::generate_module(module,argv[2],firstBoot);
  std::cout<<"recompiled "<<module.name<<", "<<module.symbols.size()<<" NID entries\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
