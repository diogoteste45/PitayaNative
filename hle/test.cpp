#include "runtime.hpp"
#include <iostream>
using namespace pitaya::hle;
using namespace std::chrono_literals;
int main(){
  Memory m(65536);auto p=m.allocate(64,64);if(p%64)return 1;m.view(p,1)[0]=42;if(m.view(p,1)[0]!=42)return 2;
  Semaphore s(0,2);if(s.wait(1,1ms))return 3;
  Event e;std::thread t([&]{s.signal(1);e.set(3);});
  bool ok=s.wait(1,1s)&&e.wait_all(3,1s);t.join();if(!ok)return 4;
  Imports imports;imports.bind(42,[](auto a){return int32_t(a.size());});if(imports.invoke(42,{})!=0 || imports.invoke(99,{})!=unsupported)return 5;
  auto tmp=std::filesystem::temp_directory_path();
  Filesystem fs(tmp/"pitaya-app",tmp/"pitaya-data");
  if(fs.resolve("ux0:/app/test").filename()!="test")return 6;
  bool rejected=false;try{fs.resolve("ux0:/app/../test");}catch(...){rejected=true;}if(!rejected)return 7;
  std::cout<<"HLE primitive tests passed\n";
}
