#include "engine.hpp"
#include "kernel.hpp"
#include <array>
#include <algorithm>
#include <cerrno>
#include <charconv>
#include <jni.h>
#include <vulkan/vulkan.h>
#include "../gxm_vk/offscreen_probe.hpp"
#include <sstream>
#include <chrono>
#include <cstring>
#include <exception>
#include <signal.h>
#include <unistd.h>
namespace {
struct Utf {JNIEnv* e;jstring s;const char* p;Utf(JNIEnv* env,jstring str):e(env),s(str),p(str?env->GetStringUTFChars(str,nullptr):nullptr){}~Utf(){if(p)e->ReleaseStringUTFChars(s,p);}};
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeEngineInit(JNIEnv* e,jobject,jstring path){
  Utf p(e,path);if(!p.p)return e->NewStringUTF("ERROR: invalid log path");
  try{return e->NewStringUTF(pitaya::engine::initialize(p.p).c_str());}catch(const std::exception& ex){return e->NewStringUTF(ex.what());}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeCompile(JNIEnv* e,jobject,jstring input,jstring output){
  Utf in(e,input),out(e,output);if(!in.p||!out.p)return e->NewStringUTF("ERROR: invalid path");
  try{return e->NewStringUTF(pitaya::engine::prepare(in.p,out.p).c_str());}catch(...){return e->NewStringUTF("ERROR: compatibility analysis failed");}
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeHasSdkGuest(JNIEnv*,jobject){return pitaya::engine::has_sdk_guest()?JNI_TRUE:JNI_FALSE;}
extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetSdkMode(JNIEnv*,jobject,jint mode){pitaya::engine::request_sdk(mode);}

extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetSdkInput(JNIEnv*,jobject,jint bits){pitaya::engine::set_sdk_input(uint32_t(bits));}

extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_VulkanActivity_nativeSetDriverPath(JNIEnv* e,jobject,jstring path){Utf p(e,path);pitaya::engine::request_driver(p.p?std::filesystem::path(p.p):std::filesystem::path{});}

extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeDiagnostics(JNIEnv* e,jobject,jint kind){return e->NewStringUTF(pitaya::engine::diagnostic_snapshot(unsigned(kind)).c_str());}

extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeWatchdogProbe(JNIEnv*,jobject){try{return pitaya::engine::run_watchdog_probe()?JNI_TRUE:JNI_FALSE;}catch(...){return JNI_FALSE;}}

// Fixed synthetic probe only: no external guest library or arbitrary path accepted.
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_GuestProbeService_nativeProbe(JNIEnv* e,jobject){
  try{if(pitaya::engine::run_watchdog_probe())return e->NewStringUTF(pitaya::engine::diagnostic_snapshot(3).c_str());}catch(...){}
  return e->NewStringUTF("");
}
extern "C" JNIEXPORT void JNICALL Java_com_pitaya_nativeapp_GuestProbeService_nativeTerminateProbe(JNIEnv*,jobject){
  // Deliberate abrupt native-process death, not a simulated SIGSEGV or recovery handler.
  kill(getpid(),SIGKILL);
  _exit(86);
}

namespace {
struct AttachedEnv {
 JavaVM* vm;JNIEnv* e=nullptr;bool attached=false;
 explicit AttachedEnv(JavaVM* v):vm(v){
   auto result=vm->GetEnv(reinterpret_cast<void**>(&e),JNI_VERSION_1_6);
   if(result==JNI_EDETACHED){if(vm->AttachCurrentThread(&e,nullptr)==JNI_OK)attached=true;else e=nullptr;}
   else if(result!=JNI_OK)e=nullptr;
 }
 ~AttachedEnv(){if(attached)vm->DetachCurrentThread();}
};
struct GlobalBackend {
 JavaVM* vm=nullptr;jobject ref=nullptr;
 ~GlobalBackend(){if(vm&&ref){AttachedEnv env(vm);if(env.e)env.e->DeleteGlobalRef(ref);}}
};
pitaya::hle::AppBackend saf_backend(JNIEnv* e,jobject backend){
 if(!backend)return {};
 auto shared=std::make_shared<GlobalBackend>();
 if(e->GetJavaVM(&shared->vm)!=JNI_OK)throw std::runtime_error("Java VM unavailable");
 shared->ref=e->NewGlobalRef(backend);
 if(!shared->ref){if(e->ExceptionCheck())e->ExceptionClear();throw std::runtime_error("SAF global reference");}
 auto cls=e->GetObjectClass(backend);
 if(!cls)throw std::runtime_error("SAF class unavailable");
 auto open=e->GetMethodID(cls,"openReadOnlyFd","(Ljava/lang/String;)I");
 auto stat=open?e->GetMethodID(cls,"statReadOnly","(Ljava/lang/String;)[J"):nullptr;
 auto list=stat?e->GetMethodID(cls,"listReadOnly","(Ljava/lang/String;)[Ljava/lang/String;"):nullptr;
 e->DeleteLocalRef(cls);
 if(!open||!stat||!list){if(e->ExceptionCheck())e->ExceptionClear();throw std::runtime_error("SAF ABI");}
    pitaya::hle::AppBackend source;
    source.open=[shared,open](const std::string& path){
      AttachedEnv env(shared->vm);auto e=env.e;auto backend=shared->ref;if(!e)return -EIO;
      auto s=e->NewStringUTF(path.c_str());if(!s)return -ENOMEM;
      auto fd=e->CallIntMethod(backend,open,s);e->DeleteLocalRef(s);
      if(e->ExceptionCheck()){e->ExceptionClear();return -EIO;}return int(fd);
    };
    source.stat=[shared,stat](const std::string& path,pitaya::hle::AppEntry& entry){
      AttachedEnv env(shared->vm);auto e=env.e;auto backend=shared->ref;if(!e)return -EIO;
      auto s=e->NewStringUTF(path.c_str());if(!s)return -ENOMEM;
      auto arr=static_cast<jlongArray>(e->CallObjectMethod(backend,stat,s));e->DeleteLocalRef(s);
      if(e->ExceptionCheck()){e->ExceptionClear();return -EIO;}if(!arr)return -EIO;
      jsize n=e->GetArrayLength(arr);jlong v[3]{};if(n==1||n==3)e->GetLongArrayRegion(arr,0,n,v);e->DeleteLocalRef(arr);
      if(n==1&&v[0]<0&&v[0]>=-4095)return int(v[0]);
      if(n!=3||v[0]<0||v[0]>1||v[1]<0||v[2]<0)return -EIO;
      entry.directory=v[0]!=0;entry.size=uint64_t(v[1]);entry.modified=v[2];return 0;
    };
    source.list=[shared,list](const std::string& path,std::vector<pitaya::hle::AppEntry>& out){
      AttachedEnv env(shared->vm);auto e=env.e;auto backend=shared->ref;if(!e)return -EIO;
      auto s=e->NewStringUTF(path.c_str());if(!s)return -ENOMEM;
      auto arr=static_cast<jobjectArray>(e->CallObjectMethod(backend,list,s));e->DeleteLocalRef(s);
      if(e->ExceptionCheck()){e->ExceptionClear();return -EIO;}if(!arr)return -EIO;
      auto get=[&](jsize i){auto v=static_cast<jstring>(e->GetObjectArrayElement(arr,i));std::string result;{Utf u(e,v);if(u.p)result=u.p;}if(v)e->DeleteLocalRef(v);return result;};
      auto parse=[](const std::string& s,int64_t& v){auto r=std::from_chars(s.data(),s.data()+s.size(),v);return r.ec==std::errc{}&&r.ptr==s.data()+s.size();};
      jsize n=e->GetArrayLength(arr);
      if(n==1){int64_t err=0;bool ok=parse(get(0),err);e->DeleteLocalRef(arr);return ok&&err<0&&err>=-4095?int(err):-EIO;}
      if(n%4||n>4096*4){e->DeleteLocalRef(arr);return -EIO;}
      for(jsize i=0;i<n;i+=4){
        auto name=get(i),dir=get(i+1);int64_t size=0,modified=0;
        if(name.empty()||name.size()>255||name.find('/')!=std::string::npos||(dir!="0"&&dir!="1")||!parse(get(i+2),size)||!parse(get(i+3),modified)||size<0||modified<0){e->DeleteLocalRef(arr);return -EIO;}
        out.push_back({std::move(name),dir=="1",uint64_t(size),modified});
      }
      e->DeleteLocalRef(arr);return 0;
    };
 return source;
}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeGuestBoot(JNIEnv* e,jobject,jobject backend,jstring app,jstring save,jstring title){
 Utf a(e,app),s(e,save),t(e,title);
 if(!a.p||!s.p||!t.p)return e->NewStringUTF("ERROR: caminhos do jogo inválidos");
 try{return e->NewStringUTF(pitaya::engine::boot_guest(a.p,s.p,t.p,saf_backend(e,backend)).c_str());}
 catch(...){return e->NewStringUTF("ERROR: falha nativa na inicialização do guest");}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeLocalBoot(JNIEnv* e,jobject,jobject backend,jstring input,jstring modules,jstring app,jstring save,jstring title){
 Utf i(e,input),m(e,modules),a(e,app),s(e,save),t(e,title);
 if(!i.p||!m.p||!a.p||!s.p||!t.p)return e->NewStringUTF("ERROR: caminhos inválidos");
 try{return e->NewStringUTF(pitaya::engine::boot_local_guest(i.p,m.p,a.p,s.p,t.p,saf_backend(e,backend)).c_str());}
 catch(...){return e->NewStringUTF("ERROR: falha local");}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeGuestBootProbe(JNIEnv* e,jobject,jobject backend,jstring save,jstring title){
 Utf s(e,save),t(e,title);
 if(!s.p||!t.p)return e->NewStringUTF("ERROR: probe paths");
 try{return e->NewStringUTF(pitaya::engine::boot_guest(s.p,s.p,t.p,saf_backend(e,backend),true).c_str());}
 catch(...){return e->NewStringUTF("ERROR: probe failed");}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeSafMountProbe(JNIEnv* e,jobject,jobject backend,jstring title,jstring savePath,jstring relative){
  Utf id(e,title),save(e,savePath),rel(e,relative);if(!id.p||!save.p||!rel.p||!backend)return JNI_FALSE;
  try{
    auto source=saf_backend(e,backend);
    pitaya::hle::Kernel k(65536);k.mount(save.p,save.p,id.p,std::move(source));
    auto put=[&](const std::string& s){auto p=k.memory.allocate(s.size()+1,4);auto m=k.memory.view(p,s.size()+1);std::copy(s.begin(),s.end(),m.begin());return p;};
    auto call=[&](uint32_t nid,std::initializer_list<uint32_t> args){return k.imports.invoke(nid,{args.begin(),args.size()});};
    uint32_t buf=k.memory.allocate(4,4);
    std::array<uint8_t,4> first{};
    unsigned pass=0;
    for(auto path:{std::string("app0:/")+rel.p,std::string("UX0:/APP/")+id.p+"/"+rel.p}){
      auto fd=call(0x6C60AC61,{put(path),1,0});if(fd<1)return JNI_FALSE;
      if(call(0xFDB32293,{uint32_t(fd),buf,4})!=4||k.seek(fd,0,0)!=0)return JNI_FALSE;
      auto bytes=k.memory.view(buf,4);
      if(pass++==0)std::copy(bytes.begin(),bytes.end(),first.begin());else if(!std::equal(bytes.begin(),bytes.end(),first.begin()))return JNI_FALSE;
      if(call(0xC70B8886,{uint32_t(fd)}))return JNI_FALSE;
      auto st=k.memory.allocate(0x58,8);if(call(0xBCA5B623,{put(path),st}))return JNI_FALSE;
    }
    if(call(0x6C60AC61,{put("app0:/eboot.bin"),0x402,0})!=int32_t(0x8001000du))return JNI_FALSE;
    if(call(0x6C60AC61,{put("app0:/__pitaya_missing_fixture__"),1,0})!=int32_t(0x80010002u))return JNI_FALSE;
    if(call(0x6C60AC61,{put("app0:/../eboot.bin"),1,0})!=int32_t(0x8001000du))return JNI_FALSE;
    auto root=put("app0:/"),meta=k.memory.allocate(0x58,8);
    if(call(0xBCA5B623,{root,meta}))return JNI_FALSE;
    auto dir=call(0xA9283DD0,{root});if(dir<1)return JNI_FALSE;
    auto entry=k.memory.allocate(0x160,8);unsigned seen=0;
    while(true){auto n=call(0x9C8B6624,{uint32_t(dir),entry});if(n<0)return JNI_FALSE;if(!n)break;if(++seen>4096)return JNI_FALSE;}
    if(!seen||call(0x422A221A,{uint32_t(dir)}))return JNI_FALSE;
    return JNI_TRUE;
  }catch(...){return JNI_FALSE;}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_pitaya_nativeapp_MainActivity_nativeVulkanProbe(JNIEnv* e,jobject){
 // Surface-free system loader probe, followed by one original offscreen triangle.
 auto started=std::chrono::steady_clock::now();
 std::ostringstream out;
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.pApplicationName="Pitaya diagnostic";app.apiVersion=VK_API_VERSION_1_0;
 auto enumerateVersion=reinterpret_cast<PFN_vkEnumerateInstanceVersion>(vkGetInstanceProcAddr(nullptr,"vkEnumerateInstanceVersion"));
 uint32_t version=VK_API_VERSION_1_0;
 if(enumerateVersion&&enumerateVersion(&version)==VK_SUCCESS&&version>=VK_API_VERSION_1_1)app.apiVersion=VK_API_VERSION_1_1;
 VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};create.pApplicationInfo=&app;
 VkInstance instance=VK_NULL_HANDLE;
 auto status=vkCreateInstance(&create,nullptr,&instance);
 if(status!=VK_SUCCESS){out<<"[Vulkan] probe_failed create_instance="<<int(status);return e->NewStringUTF(out.str().c_str());}
 struct Cleanup{VkInstance instance;~Cleanup(){vkDestroyInstance(instance,nullptr);}} cleanup{instance};
 uint32_t count=0;status=vkEnumeratePhysicalDevices(instance,&count,nullptr);
 if(status!=VK_SUCCESS||!count||count>32){out<<"[Vulkan] probe_failed enumerate_devices="<<int(status)<<" count="<<count;return e->NewStringUTF(out.str().c_str());}
 std::vector<VkPhysicalDevice> devices(count);status=vkEnumeratePhysicalDevices(instance,&count,devices.data());
 if(status!=VK_SUCCESS){out<<"[Vulkan] probe_failed enumerate_devices="<<int(status);return e->NewStringUTF(out.str().c_str());}
 auto getProps2=reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2>(vkGetInstanceProcAddr(instance,"vkGetPhysicalDeviceProperties2"));
 for(uint32_t i=0;i<count;++i){
  VkPhysicalDeviceProperties p{};vkGetPhysicalDeviceProperties(devices[i],&p);
  out<<"[Vulkan] loader=system probe=surface_free GPU="<<p.deviceName<<" API="<<VK_VERSION_MAJOR(p.apiVersion)<<'.'<<VK_VERSION_MINOR(p.apiVersion)<<'.'<<VK_VERSION_PATCH(p.apiVersion)<<" driverVersion=0x"<<std::hex<<p.driverVersion<<" vendor=0x"<<p.vendorID<<" device=0x"<<p.deviceID<<std::dec<<"\n";
  uint32_t extCount=0;std::vector<VkExtensionProperties> ext;
  if(vkEnumerateDeviceExtensionProperties(devices[i],nullptr,&extCount,nullptr)==VK_SUCCESS&&extCount<=4096){
    ext.resize(extCount);if(vkEnumerateDeviceExtensionProperties(devices[i],nullptr,&extCount,ext.data())!=VK_SUCCESS)ext.clear();else ext.resize(extCount);
  }
  auto has=[&](const char* name){return std::any_of(ext.begin(),ext.end(),[&](const auto& x){return std::strcmp(x.extensionName,name)==0;});};
  if(getProps2&&app.apiVersion>=VK_API_VERSION_1_1&&(p.apiVersion>=VK_API_VERSION_1_2||has("VK_KHR_driver_properties"))){
   VkPhysicalDeviceDriverProperties d{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};VkPhysicalDeviceProperties2 props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};props.pNext=&d;getProps2(devices[i],&props);
   out<<"[Vulkan] probe_driver device_index="<<i<<" name="<<d.driverName<<" info="<<d.driverInfo<<"\n";
  }
  out<<"[Vulkan] probe_extensions device_index="<<i;
  for(auto name:{"VK_KHR_swapchain","VK_KHR_driver_properties","VK_KHR_synchronization2","VK_KHR_dynamic_rendering","VK_KHR_maintenance1","VK_KHR_maintenance4","VK_EXT_descriptor_indexing","VK_EXT_memory_budget"})out<<' '<<name<<'='<<has(name);
  out<<"\n";
 }
 auto rendered=pitaya::vk::offscreen_probe(devices[0]);
 if(!rendered.performance.empty())pitaya::engine::log(rendered.performance);
 out<<"[Vulkan] probe_cpu_us="<<std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count()<<" render_test="<<rendered.status;
 return e->NewStringUTF(out.str().c_str());
}
