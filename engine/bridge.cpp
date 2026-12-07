#include "bridge.hpp"
#include <array>
#include <cstdio>
namespace pitaya::engine {
int Bridge::call(void* ctx,uint32_t library,uint32_t nid,uint32_t* r,uint8_t*,uint32_t,size_t){
  if(!ctx||!r)return -4;
  auto& self=*static_cast<Bridge*>(ctx);
  std::array<uint32_t,8> args{};for(unsigned i=0;i<4;++i)args[i]=r[i];
  // AAPCS stack argument words, read only for signatures that need them.
  unsigned extra=(nid==0x0D76458E||nid==0x1BD67366)?1:0;
  try{for(unsigned i=0;i<extra;++i){if(uint64_t(r[13])+4*i>UINT32_MAX)return -2;auto b=self.kernel.memory.view(r[13]+4*i,4);for(unsigned j=0;j<4;++j)args[4+i]|=uint32_t(b[j])<<(8*j);}}
  catch(const std::exception&){return -2;}
  if(nid==0xF4EE4FA9){
    auto us=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-self.started).count());
    r[0]=uint32_t(us);r[1]=uint32_t(us>>32);if(self.logger)self.logger("[HLE] call sceKernelGetSystemTimeWide");return 0;
  }
  if(nid==0x7595D9AA||nid==0xC053DC6B){if(self.logger)self.logger("[HLE] call sceKernelExitProcess");self.exited=true;self.exitCode=int32_t(r[0]);return 1;}
  (void)library; // NID-only prototype; namespace collisions not yet resolved.
  r[0]=uint32_t(self.kernel.imports.invoke(nid,args));return 0;
}

}
