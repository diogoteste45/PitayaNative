#include "kernel.hpp"
#include <stdexcept>
#include <algorithm>
namespace pitaya::hle {
namespace {
constexpr int32_t invalid=int32_t(0x80020005u),waitTimeout=int32_t(0x80028005u),unknownUid=int32_t(0x80028001u);
uint32_t getword(Memory& memory,uint32_t p){auto b=memory.view(p,4);uint32_t x=0;for(unsigned i=0;i<4;++i)x|=uint32_t(b[i])<<(8*i);return x;}
void putword(Memory& memory,uint32_t p,uint32_t x){auto b=memory.view(p,4);for(unsigned i=0;i<4;++i)b[i]=uint8_t(x>>(8*i));}
}

std::string Kernel::guest_string(uint32_t p){std::string s;for(unsigned i=0;i<1024;++i){if(uint64_t(p)+i>UINT32_MAX)throw std::runtime_error("string overflow");auto c=memory.view(p+i,1)[0];if(!c)return s;s+=char(c);}throw std::runtime_error("unterminated guest path");}
Kernel::Kernel(size_t bytes,std::function<void(const std::string&)> logger):memory(bytes){
  imports.set_logger(logger);
  auto bind=[&](uint32_t nid,const char* name,size_t argc,auto fn){
    imports.name(nid,name);
    imports.bind(nid,[=](std::span<const uint32_t> a)->int32_t{
      try{if(a.size()<argc)throw std::runtime_error("missing arguments");return fn(a);}
      catch(const std::exception& e){if(logger)logger(std::string("[HLE] ")+name+": "+e.what());return unsupported;}
    });
  };
  // Only default options/attributes are supported. Nondefault modes fail explicitly.
  bind(0x0D76458E,"_sceKernelCreateSema",5,[this](auto a){if(a[1]||a[4])return unsupported;return int32_t(insert(semas,std::make_shared<Semaphore>(a[2],a[3])));});
  bind(0xE6B761D1,"sceKernelSignalSema",2,[this](auto a){return get(semas,a[0])->signal(a[1])?0:unsupported;});
  bind(0x45389B6B,"_sceKernelWaitSema",3,[this](auto a){
    uint32_t us=a[2]?getword(memory,a[2]):5000000;
    if(us>5000000||!a[1])return invalid;
    auto now=std::chrono::steady_clock::now();
    bool ok=get(semas,a[0])->wait(a[1],std::chrono::milliseconds((us+999)/1000));
    if(a[2]){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();putword(memory,a[2],elapsed>=us?0:us-uint32_t(elapsed));}
    return ok?0:waitTimeout;
  });
  bind(0xDB32948A,"sceKernelDeleteSema",1,[this](auto a){return remove(semas,a[0]);});
  bind(0x38AA5E8E,"_sceKernelCreateEventFlag",4,[this](auto a){if(a[1]||a[3])return unsupported;auto e=std::make_shared<Event>();e->set(a[2]);return int32_t(insert(events,e));});
  bind(0xEC94DFF7,"sceKernelSetEventFlag",2,[this](auto a){get(events,a[0])->set(a[1]);return 0;});
  bind(0x4CB87CA7,"sceKernelClearEventFlag",2,[this](auto a){get(events,a[0])->clear(a[1]);return 0;});
  bind(0x5840162C,"sceKernelDeleteEventFlag",1,[this](auto a){return remove(events,a[0]);});
  bind(0x92667AE5,"_sceKernelCreateMutex",4,[this](auto a){
    if(a[1]||a[2]||a[3])return unsupported;return int32_t(insert(mutexes,std::make_shared<Mutex>()));
  });
  bind(0x7FA945AD,"_sceKernelLockMutex",3,[this](auto a){
    if(a[1]!=1)return invalid;auto m=get(mutexes,a[0]);std::unique_lock lk(m->guard);
    if(m->locked&&m->owner==std::this_thread::get_id())return int32_t(0x80028142u);
    uint32_t us=a[2]?getword(memory,a[2]):5000000;if(us>5000000)return invalid;
    auto now=std::chrono::steady_clock::now();
    bool ok=m->cv.wait_for(lk,std::chrono::microseconds(us),[&]{return !m->locked||m->deleted;});
    if(a[2]){auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-now).count();putword(memory,a[2],elapsed>=us?0:us-uint32_t(elapsed));}
    if(m->deleted)return int32_t(0x800281a2u);
    if(!ok)return waitTimeout;m->locked=true;m->owner=std::this_thread::get_id();return 0;
  });
  bind(0x1A372EC8,"sceKernelUnlockMutex",2,[this](auto a){
    if(a[1]!=1)return unsupported;auto m=get(mutexes,a[0]);std::lock_guard lk(m->guard);
    if(!m->locked||m->owner!=std::this_thread::get_id())return int32_t(0x80028146u);m->locked=false;m->owner={};m->cv.notify_one();return 0;
  });
  bind(0xCB78710D,"sceKernelDeleteMutex",1,[this](auto a){
    auto m=get(mutexes,a[0]);std::lock_guard lk(m->guard);if(m->locked)return unsupported;m->deleted=true;m->cv.notify_all();return remove(mutexes,a[0]);
  });
  bind(0xF51523CB,"_sceDisplaySetFrameBuf",3,[this](auto a)->int32_t{
    if(a[1]!=1)return int32_t(0x80290006u); // next-frame mode only
    if(!a[0]){frame={};return 0;}
    auto desc=memory.view(a[0],24);
    auto word=[&](size_t pos){uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(desc[pos+i])<<(8*i);return v;};
    auto len=word(0),addr=word(4),pitch=word(8),format=word(12),width=word(16),height=word(20);
    if(len!=24)return int32_t(0x80290001u);
    if(!addr||(addr&255u))return int32_t(0x80290002u);
    if(format!=0)return int32_t(0x80290003u);
    if((pitch&63u)||pitch<width||pitch-width>=512)return int32_t(0x80290004u);
    if(!((width==960&&height==544)||(width==480&&height==272)||(width==640&&height==368)||(width==720&&height==408)))return int32_t(0x80290005u);
    auto source=memory.view(addr,size_t(pitch)*height*4);
    Frame next;next.width=width;next.height=height;next.rgba.resize(size_t(width)*height*4);
    for(uint32_t y=0;y<height;++y)std::copy_n(source.data()+size_t(y)*pitch*4,size_t(width)*4,next.rgba.data()+size_t(y)*width*4);
    frame=std::move(next);display.frames++;return 0;
  });
  bind(0xB6FDE0BA,"sceDisplayGetVcount",0,[this](auto){return int32_t(display.frames.load());});
  bind(0x4B675D05,"sceKernelDelayThread",1,[](auto a){if(a[0]>1000000)return unsupported;std::this_thread::sleep_for(std::chrono::microseconds(a[0]));return 0;});
  imports.bind(0x1BD67366,[this](auto a){return imports.invoke(0x0D76458E,a);});
  imports.bind(0x0C7B834B,[this](auto a){return imports.invoke(0x45389B6B,a);});
  imports.name(0x1BD67366,"sceKernelCreateSema");
  imports.name(0x0C7B834B,"sceKernelWaitSema");
  imports.name(0xF4EE4FA9,"sceKernelGetSystemTimeWide");
  imports.name(0x7595D9AA,"sceKernelExitProcess");
  imports.name(0xC053DC6B,"_sceKernelExitProcessForUser");
  imports.name(0x0FB972F9,"sceKernelGetThreadId");
  imports.name(0xB0F1E4EC,"sceGxmInitialize");
  imports.name(0xE84CE5B4,"sceGxmCreateContext");
  imports.name(0x8734FF4E,"sceGxmBeginScene");
  imports.name(0xFE300E2F,"sceGxmEndScene");
  imports.name(0xBC059AFC,"sceGxmDraw");
  imports.name(0xEC5C26B5,"sceGxmDisplayQueueAddEntry");
  imports.name(0xC0FAF6A3,"sceKernelCreateThreadForUser");
  imports.name(0xC30B1745,"_sceKernelStartThread");
  bind(0xB9D5EBDE,"sceKernelAllocMemBlock",4,[this](auto a)->int32_t{
    uint32_t align=4096;if(a[1]==0x09408060)align=256*1024;else if(a[1]==0x0C80D060)align=1024*1024;else if(a[1]!=0x0C20D060&&a[1]!=0x0C208060)return int32_t(0x80024B01u);
    if(!a[2]||a[2]%align||a[3])return int32_t(0x80024B05u);
    uint32_t addr;try{addr=memory.allocate(a[2],align);}catch(const std::bad_alloc&){return int32_t(0x8002710Bu);}
    try{return int32_t(insert(blocks,std::make_shared<MemBlock>(MemBlock{addr,a[2],a[1]})));}catch(...){memory.release(addr);throw;}
  });
  bind(0xB8EF5818,"sceKernelGetMemBlockBase",2,[this](auto a)->int32_t{
    std::lock_guard g(guard);auto it=blocks.find(a[0]);if(it==blocks.end())return unknownUid;
    if(!a[1])return invalid;putword(memory,a[1],it->second->address);return 0;
  });
  bind(0xA91E15EE,"sceKernelFreeMemBlock",1,[this](auto a)->int32_t{
    std::lock_guard g(guard);auto it=blocks.find(a[0]);if(it==blocks.end())return unknownUid;
    memory.release(it->second->address);blocks.erase(it);return 0;
  });
  imports.name(0xFCE2F728,"_sceKernelWaitEventFlag");
  auto open=[this](auto a){
    if(!filesystem||a[1]!=1)return unsupported; // SCE_O_RDONLY only
    auto path=filesystem->resolve(guest_string(a[0]));
    if(!std::filesystem::is_regular_file(path))return unsupported;
    auto f=std::make_shared<File>(path);if(!f->stream)return unsupported;
    return int32_t(insert(files,f));
  };
  bind(0xCC67B6FD,"_sceIoOpen",3,open);bind(0x6C60AC61,"sceIoOpen",3,open);
  auto read=[this](auto a){
    if(a[2]>16*1024*1024)return unsupported;auto f=get(files,a[0]);auto dest=memory.view(a[1],a[2]);
    std::lock_guard lk(f->lock);f->stream.read(reinterpret_cast<char*>(dest.data()),dest.size());
    if(f->stream.bad())return unsupported;return int32_t(f->stream.gcount());
  };
  bind(0xFDB32293,"sceIoRead",3,read);bind(0x713523E1,"sceIoRead2",3,read);
  bind(0xC70B8886,"sceIoClose",1,[this](auto a){return remove(files,a[0]);});
  bind(0xF5C6F098,"sceIoClose2",1,[this](auto a){return remove(files,a[0]);});
  auto dopen=[this](auto a){
    if(!filesystem)return unsupported;auto dir=std::make_shared<Directory>();
    for(auto& entry:std::filesystem::directory_iterator(filesystem->resolve(guest_string(a[0])))){
      if(dir->entries.size()>=4096)return unsupported;dir->entries.push_back(entry);
    }return int32_t(insert(directories,dir));
  };
  bind(0xE6E614B5,"_sceIoDopen",1,dopen);bind(0xA9283DD0,"sceIoDopen",1,dopen);
  bind(0x422A221A,"sceIoDclose",1,[this](auto a){return remove(directories,a[0]);});
  imports.name(0xA9C3CED6,"sceCtrlPeekBufferPositive");
  imports.name(0xFF082DF0,"sceTouchPeek");
}
}
