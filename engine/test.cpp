#include "engine.hpp"
#include <fstream>
#include <iterator>
#include <iostream>
int main(){auto p=std::filesystem::temp_directory_path()/"pitaya-engine-test.log";std::filesystem::remove(p);
  if(pitaya::engine::initialize(p)!="engine loaded")return 1;
  std::ifstream f(p);std::string s;std::getline(f,s);std::filesystem::remove(p);
  if(s!="engine loaded")return 2;std::cout<<s<<"\n";}
