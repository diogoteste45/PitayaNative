#include "recomp.hpp"
#include <iostream>
int main(int argc,char** argv) {
  if(argc!=3) {std::cerr<<"usage: pitaya-recomp ELF OUTPUT_DIR\n";return 2;}
  try {pitaya::generate(pitaya::load_file(argv[1]),argv[2]);}
  catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
