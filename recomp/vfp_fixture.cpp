#include "cfg.hpp"
int main(int argc,char** argv){
 if(argc!=2)return 1;
 pitaya::MappedElf image;image.entry=0x1001;
 // Original Thumb fixture: scalar/vector constants, save/restore VFP registers,
 // read back bit patterns, rotated and unrotated logical immediates.
 pitaya::Region r{0x1000,5,{}};
 for(uint16_t h:{0xeeb7,0x0a00,0xeef8,0x0a00,0xef87,0x2f58,0xed2d,0x0b08,0xeeb0,0x0a08,0xef80,0x2f50,0xecbd,0x0b08,0xee10,0x0a10,0xee10,0x1a90,0xee12,0x2a10,0xf013,0x4300,0xeb44,0x0407,0xf015,0x05ff,0xeb46,0x0607,0x4770}){
   r.data.push_back(uint8_t(h));r.data.push_back(uint8_t(h>>8));
 }
 image.regions.push_back(std::move(r));pitaya::generate_cfg(image,argv[1]);
}
