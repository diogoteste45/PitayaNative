#include <cstdint>
#include <cstddef>
#include <vector>
#include <iostream>
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size();
extern "C" size_t pitaya_guest_heap();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" size_t pitaya_guest_tls_size();
extern "C" bool pitaya_guest_tls_init(uint8_t*,size_t);
extern "C" void pitaya_guest_set_tls(uint32_t);
extern "C" size_t pitaya_guest_module_init_count();
extern "C" uint32_t pitaya_guest_module_init_address(size_t);
using Import=int(*)(void*,uint32_t,uint32_t,uint32_t*,uint8_t*,uint32_t,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,Import,void*);
extern "C" int pitaya_guest_entry(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t);
int main(){
 auto base=pitaya_guest_base();std::vector<uint8_t> memory(pitaya_guest_size());
 if(!pitaya_guest_init(memory.data(),memory.size()))return 1;
 auto tls=pitaya_guest_heap();auto size=pitaya_guest_tls_size();
 if(size!=16||!pitaya_guest_tls_init(memory.data()+tls,size)||memory[tls]!=7)return 2;
 pitaya_guest_set_tls(base+uint32_t(tls));
 if(pitaya_guest_module_init_count()!=1||pitaya_guest_module_init_address(1))return 3;
 uint32_t r[16]{},f=0;r[13]=base+uint32_t(memory.size())-16;r[14]=0xffffffffu;
 if(pitaya_guest_run(r,&f,memory.data(),base,memory.size(),1000,pitaya_guest_module_init_address(0),nullptr,nullptr)||r[0]||memory[tls]!=42)return 4;
 r[13]=base+uint32_t(memory.size())-16;
 if(pitaya_guest_entry(r,&f,memory.data(),base,memory.size(),1000)||r[0]!=42)return 5;
 pitaya_guest_set_tls(0);
 std::cout<<"SCE module initializer and imported call share initialized library-local TLS\n";
}
