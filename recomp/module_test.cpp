#include <cstdint>
#include <cstddef>
#include <vector>
#include <iostream>
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){
 auto base=pitaya_guest_base();std::vector<uint8_t> memory(pitaya_guest_size());
 if(!pitaya_guest_init(memory.data(),memory.size()))return 1;
 uint32_t r[16]{},f=0;r[13]=base+uint32_t(memory.size())-16;
 if(pitaya_guest_entry(r,&f,memory.data(),base,memory.size(),1000)||r[0]!=42)return 2;
 std::cout<<"Native call crosses original SCE modules, returns 42 without HLE\n";
}
