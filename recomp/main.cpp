#include "cfg.hpp"
#include <iostream>
int main(int argc,char** argv){
 if(argc!=3){std::cerr<<"usage: pitaya-recomp ELF OUTPUT_DIR\n";return 2;}
 try{auto module=pitaya::load_guest_file(argv[1]);pitaya::generate_module(module,argv[2]);std::cout<<"recompiled "<<module.name<<", "<<module.symbols.size()<<" NID entries\n";}
 catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
