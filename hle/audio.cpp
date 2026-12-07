#include "audio.hpp"
#include <algorithm>
#include <bit>
#ifdef __ANDROID__
#include <aaudio/AAudio.h>
#include <android/log.h>
#endif
namespace pitaya::hle {
namespace { constexpr int32_t err(unsigned n){return int32_t(0x80260000u|n);} }
struct Audio::Impl {
 struct Port {
  uint32_t frames=0,channels=0,rate=0;
  uint32_t volume[2]{32768,32768};
#ifdef __ANDROID__
  AAudioStream* stream=nullptr;
  int64_t guestEnd=0;
  ~Port(){if(stream){AAudioStream_requestStop(stream);AAudioStream_close(stream);}}
  bool drain(){
   auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
   // A short final guest write may not satisfy the platform's start threshold.
   // Pad the hardware queue with silence, but require consumption of all guest frames.
   if(AAudioStream_getFramesRead(stream)<guestEnd){
    int32_t size=AAudioStream_getBufferSizeInFrames(stream);
    int64_t queued=std::max<int64_t>(0,AAudioStream_getFramesWritten(stream)-AAudioStream_getFramesRead(stream));
    if(size>0&&size<=65536&&queued<size){
     int32_t count=int32_t(size-queued);std::vector<int16_t> silence(size_t(count)*channels,0);
     auto n=AAudioStream_write(stream,silence.data(),count,1000000000LL);
     if(n<0){__android_log_print(ANDROID_LOG_ERROR,"PitayaAudio","drain padding: %s",AAudio_convertResultToText(n));return false;}
    }
   }
   while(AAudioStream_getFramesRead(stream)<guestEnd){
    if(AAudioStream_getState(stream)==AAUDIO_STREAM_STATE_DISCONNECTED||std::chrono::steady_clock::now()>=end){__android_log_print(ANDROID_LOG_ERROR,"PitayaAudio","drain failed state=%d read=%lld written=%lld",int(AAudioStream_getState(stream)),(long long)AAudioStream_getFramesRead(stream),(long long)AAudioStream_getFramesWritten(stream));return false;}
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
   }return true;
  }
#endif
 };
 mutable std::mutex lock;
 std::map<uint32_t,std::unique_ptr<Port>> ports;
 std::vector<int16_t> last;
};
Audio::Audio():p(std::make_unique<Impl>()){}
Audio::~Audio()=default;
int32_t Audio::open(uint32_t type,uint32_t frames,uint32_t rate,uint32_t mode){
 if(type!=0)return err(10); // MAIN only
 if(!frames||frames%64||frames>65472)return err(6);
 if(rate!=48000)return err(8);
 if(mode>1)return err(7);
 std::lock_guard g(p->lock);uint32_t id=0;while(p->ports.contains(id)&&id<8)++id;if(id==8)return err(5);
 auto port=std::make_unique<Impl::Port>();port->frames=frames;port->channels=mode+1;port->rate=rate;
#ifdef __ANDROID__
 AAudioStreamBuilder* builder=nullptr;
 if(AAudio_createStreamBuilder(&builder)!=AAUDIO_OK)return err(2);
 AAudioStreamBuilder_setDirection(builder,AAUDIO_DIRECTION_OUTPUT);
 AAudioStreamBuilder_setFormat(builder,AAUDIO_FORMAT_PCM_I16);
 AAudioStreamBuilder_setChannelCount(builder,port->channels);
 AAudioStreamBuilder_setSampleRate(builder,rate);
 AAudioStreamBuilder_setSharingMode(builder,AAUDIO_SHARING_MODE_SHARED);
 AAudioStreamBuilder_setPerformanceMode(builder,AAUDIO_PERFORMANCE_MODE_NONE);
 auto result=AAudioStreamBuilder_openStream(builder,&port->stream);AAudioStreamBuilder_delete(builder);
 if(result!=AAUDIO_OK||!port->stream)return err(2);
 if(AAudioStream_getSampleRate(port->stream)!=int32_t(rate)||AAudioStream_getChannelCount(port->stream)!=int32_t(port->channels)||AAudioStream_getFormat(port->stream)!=AAUDIO_FORMAT_PCM_I16)return err(7);
 if(AAudioStream_requestStart(port->stream)!=AAUDIO_OK)return err(2);
#endif
 p->ports.emplace(id,std::move(port));return int32_t(id);
}
int32_t Audio::output(Memory& mem,uint32_t id,uint32_t address){
 std::lock_guard g(p->lock);auto it=p->ports.find(id);if(it==p->ports.end())return err(3);auto& port=*it->second;
 if(!address){
#ifdef __ANDROID__
  return port.drain()?0:err(2);
#else
  return 0; // desktop deterministic PCM sink, no playback queue
#endif
 }
 std::vector<int16_t> pcm(size_t(port.frames)*port.channels);
 try{auto b=mem.view(address,pcm.size()*2);for(size_t i=0;i<pcm.size();++i){uint16_t v=uint16_t(b[2*i])|(uint16_t(b[2*i+1])<<8);pcm[i]=std::bit_cast<int16_t>(v);}}catch(...){return err(4);}
 for(size_t i=0;i<pcm.size();++i)pcm[i]=int16_t(int32_t(pcm[i])*int32_t(port.volume[i%port.channels])/32768);
#ifdef __ANDROID__
 uint32_t written=0;auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(written<port.frames){
  auto left=std::chrono::duration_cast<std::chrono::nanoseconds>(deadline-std::chrono::steady_clock::now()).count();if(left<=0)return err(2);
  auto n=AAudioStream_write(port.stream,pcm.data()+size_t(written)*port.channels,port.frames-written,left);
  if(n<0){__android_log_print(ANDROID_LOG_ERROR,"PitayaAudio","AAudio write failed: %s",AAudio_convertResultToText(n));return err(2);}written+=uint32_t(n);
 }
 port.guestEnd=AAudioStream_getFramesWritten(port.stream);
#endif
 p->last=std::move(pcm);return 0;
}
int32_t Audio::remaining(uint32_t id)const{
 std::lock_guard g(p->lock);auto it=p->ports.find(id);if(it==p->ports.end())return err(3);
#ifdef __ANDROID__
 auto& port=*it->second;
 auto queued=std::max<int64_t>(0,port.guestEnd-AAudioStream_getFramesRead(port.stream));
 return int32_t(std::min<int64_t>(queued,INT32_MAX));
#else
 return 0; // deterministic desktop sink consumes immediately
#endif
}
int32_t Audio::set_volume(Memory& mem,uint32_t id,uint32_t mask,uint32_t address){
 std::lock_guard g(p->lock);auto it=p->ports.find(id);if(it==p->ports.end())return err(3);
 uint32_t gain[2]{};
 try{auto bytes=mem.view(address,8);for(unsigned i=0;i<2;i++)for(unsigned j=0;j<4;j++)gain[i]|=uint32_t(bytes[i*4+j])<<(8*j);}catch(...){return err(4);}
 for(auto v:gain)if(v>32768)return err(9);
 for(unsigned i=0;i<2;i++)if(mask&(1u<<i))it->second->volume[i]=gain[i];
 return 0;
}
int32_t Audio::release(uint32_t id){
 std::lock_guard g(p->lock);auto it=p->ports.find(id);if(it==p->ports.end())return err(3);
#ifdef __ANDROID__
 bool ok=it->second->drain();p->ports.erase(it);return ok?0:err(2);
#else
 p->ports.erase(it);return 0;
#endif
}
std::vector<int16_t> Audio::samples() const {std::lock_guard g(p->lock);return p->last;}
}
