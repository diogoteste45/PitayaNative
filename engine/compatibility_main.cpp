#include "compatibility.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=3&&argc!=4)return 2;
 auto report=pitaya::engine::compatibility_file(argv[1],argc==4?std::filesystem::path(argv[3]):std::filesystem::path{});
 std::ofstream out(argv[2]);out<<report;
 if(!out)return 2;
 return report.find("loader=ok\n")==std::string::npos?1:0;
}
