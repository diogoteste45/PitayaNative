#include "diagnostic_state.hpp"
#include <algorithm>
#include <thread>
int main(){
 pitaya::engine::DiagnosticState state;
 state.loaded("original.so");state.loaded("original.so");state.unloaded("original.so");
 if(state.modules_text().find("original.so\t1\t2")==std::string::npos)return 1;
 state.unloaded("original.so");state.unloaded("original.so");
 if(state.modules_text().find("original.so\t0\t2")==std::string::npos)return 2;
 for(unsigned i=1;i<=250;++i)state.hle(1,i,2);
 auto s=state.hle_text();
 if(s.find("\n50\t")!=std::string::npos||s.find("\n51\t2\t0x1\t0x33\n")==std::string::npos||s.find("\n250\t2\t0x1\t0xfa\n")==std::string::npos||std::count(s.begin(),s.end(),'\n')!=201)return 3;
 std::thread a([&]{for(unsigned i=0;i<300;++i)state.hle(2,i,3);}),b([&]{for(unsigned i=0;i<300;++i)state.hle(3,i,4);});a.join();b.join();
 s=state.hle_text();if(s.find("\n651\t")==std::string::npos||s.find("\n850\t")==std::string::npos||std::count(s.begin(),s.end(),'\n')!=201)return 4;
 return 0;
}
