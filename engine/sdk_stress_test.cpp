#include "bridge.hpp"
#include <vector>
#include <iostream>
#include <mutex>
using namespace pitaya::engine;
extern "C" uint32_t pitaya_guest_base();
extern "C" size_t pitaya_guest_size(),pitaya_guest_heap();
extern "C" bool pitaya_guest_init(uint8_t*,size_t);
extern "C" int pitaya_guest_run(uint32_t*,uint32_t*,uint8_t*,uint32_t,size_t,uint32_t,uint32_t,decltype(&Bridge::call),void*);
int main(){
 std::string trace;std::mutex lock;Bridge bridge([&](auto s){std::lock_guard guard(lock);trace+=s+"\n";});
 std::vector<uint8_t> mem(pitaya_guest_size());if(!pitaya_guest_init(mem.data(),mem.size()))return 1;
 auto base=pitaya_guest_base();bridge.attach(mem.data(),base,mem.size(),pitaya_guest_heap());bridge.run=pitaya_guest_run;
 bridge.kernel.controller.buttons=0x4000;pitaya::hle::Kernel::TouchPoint p{0,128,960,544};bridge.kernel.set_touch(0,{&p,1});
 uint32_t r[16]{},f=0;r[13]=base+uint32_t(mem.size())-16;r[14]=0xffffffff;
 auto status=pitaya_guest_run(r,&f,mem.data(),base,mem.size(),1000000,0,Bridge::call,&bridge);bridge.finish_threads();
 auto pcm=bridge.kernel.audio.samples();
 bool ok=status==0&&r[0]==0&&pcm.size()==128&&pcm[0]==0&&pcm[32]==16000&&pcm[33]==-16000&&pcm[96]==-16000;
 for(auto name:{"sceCtrlPeekBufferPositive","sceTouchPeek","sceKernelCreateThread","sceKernelStartThread","sceGxmTextureInitLinear","sceGxmTextureSetMinFilter","sceAudioOutOpenPort","sceAudioOutReleasePort","sceKernelWaitThreadEnd","sceKernelDeleteThread"})if(trace.find(std::string("call ")+name)==std::string::npos)ok=false;
 std::cout<<trace<<"SDK multi-file media/thread fixture status="<<status<<" r0="<<r[0]<<" PCM="<<pcm.size()<<"\n";
 return !ok||trace.find("unimplemented NID")!=std::string::npos;
}
