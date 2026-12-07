#include <cstdint>
#include <cstddef>
#include <vector>
#include <iostream>
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,void*,void*);
int main(){
 std::vector<uint8_t> mem(pitaya_guest_size());if(!pitaya_guest_init(mem.data(),mem.size()))return 1;
 auto run=[&](uint32_t start,uint32_t* r,uint32_t& flags){r[14]=0xffffffffu;return pitaya_guest_run(r,&flags,mem.data(),pitaya_guest_base(),mem.size(),64,start,nullptr,nullptr);};
 for(uint32_t i=0;i<3;i++)for(unsigned wide=0;wide<2;wide++){
   uint32_t r[16]{},flags=0;r[0]=i;
   auto status=run(wide?0x1021u:0x1001u,r,flags);
   if(status||r[0]!=(wide?40u:10u)+10*i){std::cerr<<"switch "<<wide<<" index "<<i<<" status "<<status<<" value "<<r[0];return 2;}
 }
 uint32_t r[16]{},flags=0x20000000u;r[1]=3;r[2]=4;
 if(run(0x1041,r,flags)||r[0]!=19||r[3]!=11||flags!=0x20000000u)return 3;
 return 0;
}
