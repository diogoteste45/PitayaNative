#include "triangle.hpp"
#include <vulkan/vulkan.h>
#include <android/log.h>
#include <vector>
#include <algorithm>
#include <array>
#include <span>
#include <stdexcept>
#include <string>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <chrono>
#include "triangle_vert.hpp"
#include "triangle_frag.hpp"
#include "frame_vert.hpp"
#include "frame_frag.hpp"
#include "easu_comp.hpp"
#include "rcas_comp.hpp"
#include "vk_dispatch.hpp"
namespace pitaya::vk {
static void check(VkResult r,const char* where){if(r!=VK_SUCCESS && r!=VK_SUBOPTIMAL_KHR)throw std::runtime_error(std::string(where)+": "+std::to_string(r));}
struct Triangle::Impl : VulkanDispatch {
  VkInstance instance{};VkSurfaceKHR surface{};VkPhysicalDevice physical{};VkDevice device{};VkQueue queue{};
  VkSwapchainKHR swap{};VkRenderPass pass{};VkPipelineLayout layout{};VkPipeline pipeline{};VkPipelineCache cache{};
  VkShaderModule vs{},fs{};VkCommandPool pool{};VkCommandBuffer cmd{};VkSemaphore acquired{},finished{};
  VkImage texture{};VkDeviceMemory textureMemory{};VkImageView textureView{};VkSampler sampler{};VkDescriptorSetLayout setLayout{};VkDescriptorPool descriptors{};VkDescriptorSet set{};bool uploaded=false;
  VkImage texture1{};VkDeviceMemory textureMemory1{};VkImageView textureView1{};VkSampler sampler1{};bool uploaded1=false;
  struct UploadSlot {VkBuffer buffer{};VkDeviceMemory memory{};VkCommandBuffer command{};VkFence fence{};bool submitted=false;};
  std::array<UploadSlot,4> uploads{};VkCommandPool uploadPool{};size_t uploadCursor=0;bool framebufferReadback=false;
  bool readback_enabled()const{return sampled()||framebufferReadback;}
  std::filesystem::path cachePath;
  std::string deviceInfo;
  VkImage depthImage{};VkDeviceMemory depthMemory{};VkImageView depthView{};VkFormat depthFormat=VK_FORMAT_UNDEFINED;
  VkBuffer readback{};VkDeviceMemory readbackMemory{};bool bgra=false;
  std::vector<VkImage> swapImages;
  std::vector<uint8_t> readbackPixels;
  gxm::Draw guestDraw;
  VkBuffer vertexBuffer{},indexBuffer{};VkDeviceMemory vertexMemory{},indexMemory{};
  uint32_t texWidth=2,texHeight=2;
  bool sampled() const{return guestDraw.queued&&!guestDraw.texRgba.empty();}
  std::vector<uint8_t> guestPixels;
  bool fsr=false,fsrReady=false;
  using Clock=std::chrono::steady_clock;
  static uint64_t microseconds(Clock::time_point from){return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-from).count());}
  uint64_t totalDraws=0,totalUploads=0,totalBytes=0,totalBarriers=0,totalDispatches=0,initUs=0,uploadUs=0,recordUs=0,queueUs=0,readbackUs=0,framesDrawn=0,frameCpuUs=0;
  uint64_t frameDraws=0,frameUploads=0,frameBytes=0,frameBarriers=0,frameDispatches=0,priorUploads=0,priorBytes=0,priorBarriers=0,priorDispatches=0;
  void trackedBarrier(VkCommandBuffer cb,VkPipelineStageFlags before,VkPipelineStageFlags after,VkDependencyFlags flags,uint32_t mc,const VkMemoryBarrier* m,uint32_t bc,const VkBufferMemoryBarrier* b,uint32_t ic,const VkImageMemoryBarrier* i){
    ++totalBarriers;vkCmdPipelineBarrier(cb,before,after,flags,mc,m,bc,b,ic,i);
  }
  struct ComputeImage {VkImage image{};VkDeviceMemory memory{};VkImageView view{};};
  ComputeImage intermediate,upscaled;VkDescriptorSetLayout computeSetLayout{};VkDescriptorPool computePool{};VkDescriptorSet computeSets[2]{};VkPipelineLayout computeLayout{};VkPipeline computePipelines[2]{};VkBuffer fsrReadback{};VkDeviceMemory fsrReadbackMemory{};unsigned fsrError=0;
  ComputeImage sceneColor;VkRenderPass scenePass{};VkFramebuffer sceneFrame{};VkPipeline presentPipeline{};VkPipelineLayout presentLayout{};VkShaderModule presentVs{},presentFs{};VkSampler fsrSampler{};VkDescriptorSetLayout presentSetLayout{};VkDescriptorPool presentPool{};VkDescriptorSet presentSet{};
  bool gxmFsr()const{return fsr&&guestDraw.queued;}
  uint32_t fsrWidth()const{return gxmFsr()?guestDraw.width:texWidth;}
  uint32_t fsrHeight()const{return gxmFsr()?guestDraw.height:texHeight;}
  VkExtent2D renderExtent()const{return gxmFsr()?VkExtent2D{guestDraw.width,guestDraw.height}:extent;}
  VkExtent2D extent{};std::vector<VkImageView> views;std::vector<VkFramebuffer> frames;
  ~Impl(){
    if(device){
      if(vkDeviceWaitIdle)vkDeviceWaitIdle(device);
      if(finished)vkDestroySemaphore(device,finished,nullptr);if(acquired)vkDestroySemaphore(device,acquired,nullptr);
      if(pool)vkDestroyCommandPool(device,pool,nullptr);
      for(auto x:frames)if(x)vkDestroyFramebuffer(device,x,nullptr);
      if(sceneFrame){vkDestroyFramebuffer(device,sceneFrame,nullptr);sceneFrame={};}
      if(depthView)vkDestroyImageView(device,depthView,nullptr);if(depthImage)vkDestroyImage(device,depthImage,nullptr);if(depthMemory)vkFreeMemory(device,depthMemory,nullptr);
      if(presentPipeline)vkDestroyPipeline(device,presentPipeline,nullptr);
      if(presentLayout)vkDestroyPipelineLayout(device,presentLayout,nullptr);
      if(presentPool)vkDestroyDescriptorPool(device,presentPool,nullptr);
      if(presentSetLayout)vkDestroyDescriptorSetLayout(device,presentSetLayout,nullptr);
      if(presentVs)vkDestroyShaderModule(device,presentVs,nullptr);
      if(presentFs)vkDestroyShaderModule(device,presentFs,nullptr);
      if(sceneFrame)vkDestroyFramebuffer(device,sceneFrame,nullptr);
      if(scenePass)vkDestroyRenderPass(device,scenePass,nullptr);
      if(fsrSampler)vkDestroySampler(device,fsrSampler,nullptr);
      if(sceneColor.view)vkDestroyImageView(device,sceneColor.view,nullptr);
      if(sceneColor.image)vkDestroyImage(device,sceneColor.image,nullptr);
      if(sceneColor.memory)vkFreeMemory(device,sceneColor.memory,nullptr);
      if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);
      if(cache){
        try{size_t bytes=0;if(!cachePath.empty()&&vkGetPipelineCacheData(device,cache,&bytes,nullptr)==VK_SUCCESS&&bytes<=4*1024*1024){
          std::vector<char> data(bytes);if(vkGetPipelineCacheData(device,cache,&bytes,data.data())==VK_SUCCESS){
            std::ofstream f(cachePath,std::ios::binary|std::ios::trunc);f.write(data.data(),bytes);
          }
        }}catch(...){}
        vkDestroyPipelineCache(device,cache,nullptr);
      }
      for(auto p:computePipelines)if(p)vkDestroyPipeline(device,p,nullptr);
      if(computeLayout)vkDestroyPipelineLayout(device,computeLayout,nullptr);
      if(computePool)vkDestroyDescriptorPool(device,computePool,nullptr);
      if(computeSetLayout)vkDestroyDescriptorSetLayout(device,computeSetLayout,nullptr);
      for(auto* img:{&intermediate,&upscaled}){if(img->view)vkDestroyImageView(device,img->view,nullptr);if(img->image)vkDestroyImage(device,img->image,nullptr);if(img->memory)vkFreeMemory(device,img->memory,nullptr);}
      if(fsrReadback)vkDestroyBuffer(device,fsrReadback,nullptr);if(fsrReadbackMemory)vkFreeMemory(device,fsrReadbackMemory,nullptr);
      if(descriptors)vkDestroyDescriptorPool(device,descriptors,nullptr);
      if(layout)vkDestroyPipelineLayout(device,layout,nullptr);
      if(setLayout)vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
      if(sampler1)vkDestroySampler(device,sampler1,nullptr);if(textureView1)vkDestroyImageView(device,textureView1,nullptr);if(texture1)vkDestroyImage(device,texture1,nullptr);if(textureMemory1)vkFreeMemory(device,textureMemory1,nullptr);
      if(sampler)vkDestroySampler(device,sampler,nullptr);
      if(textureView)vkDestroyImageView(device,textureView,nullptr);
      if(texture)vkDestroyImage(device,texture,nullptr);
      if(textureMemory)vkFreeMemory(device,textureMemory,nullptr);
      if(vertexBuffer)vkDestroyBuffer(device,vertexBuffer,nullptr);if(vertexMemory)vkFreeMemory(device,vertexMemory,nullptr);
      if(indexBuffer)vkDestroyBuffer(device,indexBuffer,nullptr);if(indexMemory)vkFreeMemory(device,indexMemory,nullptr);
      if(readback)vkDestroyBuffer(device,readback,nullptr);if(readbackMemory)vkFreeMemory(device,readbackMemory,nullptr);
      for(auto& slot:uploads){if(slot.fence)vkDestroyFence(device,slot.fence,nullptr);if(slot.buffer)vkDestroyBuffer(device,slot.buffer,nullptr);if(slot.memory)vkFreeMemory(device,slot.memory,nullptr);}
      if(uploadPool)vkDestroyCommandPool(device,uploadPool,nullptr);
      if(vs)vkDestroyShaderModule(device,vs,nullptr);if(fs)vkDestroyShaderModule(device,fs,nullptr);
      if(pass)vkDestroyRenderPass(device,pass,nullptr);
      for(auto x:views)if(x)vkDestroyImageView(device,x,nullptr);
      if(swap)vkDestroySwapchainKHR(device,swap,nullptr);if(vkDestroyDevice)vkDestroyDevice(device,nullptr);
    }
    if(surface&&vkDestroySurfaceKHR)vkDestroySurfaceKHR(instance,surface,nullptr);if(instance&&vkDestroyInstance)vkDestroyInstance(instance,nullptr);
  }
  VkShaderModule shader(const unsigned char* data,size_t size){
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};ci.codeSize=size;ci.pCode=reinterpret_cast<const uint32_t*>(data);
    VkShaderModule s{};check(vkCreateShaderModule(device,&ci,nullptr,&s),"shader");return s;
  }
  uint32_t memoryType(uint32_t mask,VkMemoryPropertyFlags flags){
    VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(physical,&p);
    for(uint32_t i=0;i<p.memoryTypeCount;++i)if((mask&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;
    throw std::runtime_error("texture memory type unavailable");
  }
  void hostBuffer(VkBuffer& buf,VkDeviceMemory& mem,const void* data,size_t size,VkBufferUsageFlags usage){
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};info.size=size;info.usage=usage;info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    check(vkCreateBuffer(device,&info,nullptr,&buf),"GXM buffer");
    VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,buf,&req);
    VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    check(vkAllocateMemory(device,&a,nullptr,&mem),"GXM buffer memory");check(vkBindBufferMemory(device,buf,mem,0),"GXM buffer bind");
    void* mapped=nullptr;check(vkMapMemory(device,mem,0,size,0,&mapped),"GXM map");std::memcpy(mapped,data,size);vkUnmapMemory(device,mem);
  }
  void initSampledImage(VkImage& texture,VkDeviceMemory& textureMemory,VkImageView& textureView,VkSampler& sampler,uint32_t texWidth,uint32_t texHeight,uint32_t minFilter,uint32_t magFilter,uint32_t uAddr,uint32_t vAddr){
    VkMemoryRequirements req{};
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};im.imageType=VK_IMAGE_TYPE_2D;im.format=VK_FORMAT_R8G8B8A8_UNORM;im.extent={texWidth,texHeight,1};im.mipLevels=1;im.arrayLayers=1;im.samples=VK_SAMPLE_COUNT_1_BIT;im.tiling=VK_IMAGE_TILING_OPTIMAL;im.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;im.sharingMode=VK_SHARING_MODE_EXCLUSIVE;im.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    check(vkCreateImage(device,&im,nullptr,&texture),"texture image");vkGetImageMemoryRequirements(device,texture,&req);
    alloc.allocationSize=req.size;alloc.memoryTypeIndex=memoryType(req.memoryTypeBits,0);
    check(vkAllocateMemory(device,&alloc,nullptr,&textureMemory),"texture memory");check(vkBindImageMemory(device,texture,textureMemory,0),"bind texture");
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=texture;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=im.format;vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    check(vkCreateImageView(device,&vi,nullptr,&textureView),"texture view");
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};si.magFilter=si.minFilter=VK_FILTER_NEAREST;si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;si.maxLod=0;
    auto wrap=[](uint32_t x){return x==0?VK_SAMPLER_ADDRESS_MODE_REPEAT:x==1?VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;};si.minFilter=minFilter?VK_FILTER_LINEAR:VK_FILTER_NEAREST;si.magFilter=magFilter?VK_FILTER_LINEAR:VK_FILTER_NEAREST;si.addressModeU=wrap(uAddr);si.addressModeV=wrap(vAddr);
    check(vkCreateSampler(device,&si,nullptr,&sampler),"texture sampler");
  }
  void initTexture(){
    initSampledImage(texture,textureMemory,textureView,sampler,texWidth,texHeight,sampled()?guestDraw.minFilter:0,sampled()?guestDraw.magFilter:0,sampled()?guestDraw.uAddr:0,sampled()?guestDraw.vAddr:0);
    const auto& t=guestDraw.texture1;bool dual=sampled()&&!t.rgba.empty();
    if(dual)initSampledImage(texture1,textureMemory1,textureView1,sampler1,t.width,t.height,t.minFilter,t.magFilter,t.uAddr,t.vAddr);
    VkDescriptorSetLayoutBinding bindings[2]{};
    for(unsigned i=0;i<2;++i){bindings[i].binding=i;bindings[i].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;bindings[i].descriptorCount=1;bindings[i].stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT;}
    VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};li.bindingCount=dual?2:1;li.pBindings=bindings;
    check(vkCreateDescriptorSetLayout(device,&li,nullptr,&setLayout),"texture layout");
    VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,dual?2u:1u};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pi.maxSets=1;pi.poolSizeCount=1;pi.pPoolSizes=&poolSize;
    check(vkCreateDescriptorPool(device,&pi,nullptr,&descriptors),"descriptor pool");
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};ai.descriptorPool=descriptors;ai.descriptorSetCount=1;ai.pSetLayouts=&setLayout;
    check(vkAllocateDescriptorSets(device,&ai,&set),"descriptor set");
    VkDescriptorImageInfo info{sampler,textureView,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=set;write.dstBinding=0;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&info;vkUpdateDescriptorSets(device,1,&write,0,nullptr);
    if(dual){VkDescriptorImageInfo info1{sampler1,textureView1,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};write.dstBinding=1;write.pImageInfo=&info1;vkUpdateDescriptorSets(device,1,&write,0,nullptr);}
  }
  // A bounded transfer ring. Queue ordering + image barriers protect the
  // image; each staging allocation is reused only after its own submission fence.
  void submitTexture(std::span<const uint8_t> pixels,bool second=false){
    auto texture=second?texture1:this->texture;auto& uploaded=second?uploaded1:this->uploaded;
    auto texWidth=second?guestDraw.texture1.width:this->texWidth;auto texHeight=second?guestDraw.texture1.height:this->texHeight;
    auto started=Clock::now();
    if(!texture||!uploadPool||pixels.size()!=size_t(texWidth)*texHeight*4)throw std::runtime_error("invalid texture upload");
    auto& slot=second?uploads[3]:uploads[uploadCursor++%3];
    if(slot.submitted){check(vkWaitForFences(device,1,&slot.fence,VK_TRUE,5000000000ULL),"texture staging fence");slot.submitted=false;}
    if(!slot.buffer){
      hostBuffer(slot.buffer,slot.memory,pixels.data(),pixels.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
      VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=uploadPool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;check(vkAllocateCommandBuffers(device,&ca,&slot.command),"upload command");
      VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};check(vkCreateFence(device,&fi,nullptr,&slot.fence),"upload fence");
    }else{
      void* dst=nullptr;check(vkMapMemory(device,slot.memory,0,pixels.size(),0,&dst),"map upload slot");std::memcpy(dst,pixels.data(),pixels.size());vkUnmapMemory(device,slot.memory);
      check(vkResetCommandBuffer(slot.command,0),"reset upload command");check(vkResetFences(device,1,&slot.fence),"reset upload fence");
    }
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;check(vkBeginCommandBuffer(slot.command,&begin),"begin upload");
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.oldLayout=uploaded?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=texture;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};b.srcAccessMask=uploaded?VK_ACCESS_SHADER_READ_BIT:0;b.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    trackedBarrier(slot.command,uploaded?(VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|(fsr?VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT:0)):VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);
    VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={texWidth,texHeight,1};
    vkCmdCopyBufferToImage(slot.command,slot.buffer,texture,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
    b.oldLayout=b.newLayout;b.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    trackedBarrier(slot.command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|(fsr?VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT:0),0,0,nullptr,0,nullptr,1,&b);
    check(vkEndCommandBuffer(slot.command),"end upload");VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&slot.command;
    check(vkQueueSubmit(queue,1,&submit,slot.fence),"submit upload");slot.submitted=true;uploaded=true;++totalUploads;totalBytes+=pixels.size();uploadUs+=microseconds(started);
  }
  void allocateFsrImage(ComputeImage& img,uint32_t w,uint32_t h,VkImageUsageFlags usage){
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};ci.imageType=VK_IMAGE_TYPE_2D;ci.format=VK_FORMAT_R8G8B8A8_UNORM;ci.extent={w,h,1};ci.mipLevels=ci.arrayLayers=1;ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=usage;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    check(vkCreateImage(device,&ci,nullptr,&img.image),"FSR image");VkMemoryRequirements req{};vkGetImageMemoryRequirements(device,img.image,&req);VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};alloc.allocationSize=req.size;alloc.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkAllocateMemory(device,&alloc,nullptr,&img.memory),"FSR image memory");check(vkBindImageMemory(device,img.image,img.memory,0),"FSR bind");
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=img.image;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=ci.format;vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};check(vkCreateImageView(device,&vi,nullptr,&img.view),"FSR image view");
  }
  void initFsr(const VkPhysicalDeviceProperties& props){
    auto w=fsrWidth(),h=fsrHeight();
    if(!w||!h||(!gxmFsr()&&guestPixels.empty())||w>props.limits.maxImageDimension2D/2||h>props.limits.maxImageDimension2D/2||
       uint64_t(w)*h>2*1024*1024||(w*2+7)/8>props.limits.maxComputeWorkGroupCount[0]||(h*2+7)/8>props.limits.maxComputeWorkGroupCount[1])
      throw std::runtime_error("FSR final framebuffer extent unsupported");
    VkFormatProperties f{};vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_R8G8B8A8_UNORM,&f);
    if((f.optimalTilingFeatures&(VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))!=(VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))
      throw std::runtime_error("FSR RGBA8 storage image unsupported");
    for(auto* img:{&intermediate,&upscaled})allocateFsrImage(*img,w*2,h*2,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    if(gxmFsr()){
      VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};si.magFilter=si.minFilter=VK_FILTER_NEAREST;si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;check(vkCreateSampler(device,&si,nullptr,&fsrSampler),"FSR sampler");
      VkDescriptorSetLayoutBinding b{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};li.bindingCount=1;li.pBindings=&b;check(vkCreateDescriptorSetLayout(device,&li,nullptr,&presentSetLayout),"FSR present layout");
      VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1};VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pi.maxSets=1;pi.poolSizeCount=1;pi.pPoolSizes=&ps;check(vkCreateDescriptorPool(device,&pi,nullptr,&presentPool),"FSR present pool");
      VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};ai.descriptorPool=presentPool;ai.descriptorSetCount=1;ai.pSetLayouts=&presentSetLayout;check(vkAllocateDescriptorSets(device,&ai,&presentSet),"FSR present set");
      VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pl.setLayoutCount=1;pl.pSetLayouts=&presentSetLayout;check(vkCreatePipelineLayout(device,&pl,nullptr,&presentLayout),"FSR present pipeline layout");
    }
    VkSampler sample=gxmFsr()?fsrSampler:sampler;
    VkDescriptorSetLayoutBinding bindings[2]={{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr},{1,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr}};
    VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};li.bindingCount=2;li.pBindings=bindings;check(vkCreateDescriptorSetLayout(device,&li,nullptr,&computeSetLayout),"FSR descriptor layout");
    VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,2}};VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};dpi.maxSets=2;dpi.poolSizeCount=2;dpi.pPoolSizes=sizes;check(vkCreateDescriptorPool(device,&dpi,nullptr,&computePool),"FSR descriptor pool");
    VkDescriptorSetLayout layouts[]={computeSetLayout,computeSetLayout};VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};da.descriptorPool=computePool;da.descriptorSetCount=2;da.pSetLayouts=layouts;check(vkAllocateDescriptorSets(device,&da,computeSets),"FSR descriptor sets");
    for(unsigned i=0;i<2;++i){
      VkDescriptorImageInfo inputs{sample,i?intermediate.view:(gxmFsr()?sceneColor.view:textureView),VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},outputs{VK_NULL_HANDLE,i?upscaled.view:intermediate.view,VK_IMAGE_LAYOUT_GENERAL};
      VkWriteDescriptorSet writes[2]={{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET},{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}};
      for(unsigned j=0;j<2;++j){writes[j].dstSet=computeSets[i];writes[j].dstBinding=j;writes[j].descriptorCount=1;writes[j].descriptorType=j?VK_DESCRIPTOR_TYPE_STORAGE_IMAGE:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[j].pImageInfo=j?&outputs:&inputs;}
      vkUpdateDescriptorSets(device,2,writes,0,nullptr);
    }
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pl.setLayoutCount=1;pl.pSetLayouts=&computeSetLayout;check(vkCreatePipelineLayout(device,&pl,nullptr,&computeLayout),"FSR pipeline layout");
    for(unsigned i=0;i<2;++i){
      VkShaderModule mod=i?shader(rcas_comp,sizeof(rcas_comp)):shader(easu_comp,sizeof(easu_comp));
      VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};cp.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;cp.stage.module=mod;cp.stage.pName="main";cp.layout=computeLayout;
      auto result=vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&cp,nullptr,&computePipelines[i]);vkDestroyShaderModule(device,mod,nullptr);check(result,"FSR compute pipeline");
    }
    VkDescriptorImageInfo finalImage{sample,upscaled.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=gxmFsr()?presentSet:set;write.dstBinding=0;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&finalImage;vkUpdateDescriptorSets(device,1,&write,0,nullptr);
    // Diagnostic-only direct output readback, independent of swapchain scaling/color space.
    if(framebufferReadback){std::vector<uint8_t> zero(size_t(w)*h*16);hostBuffer(fsrReadback,fsrReadbackMemory,zero.data(),zero.size(),VK_BUFFER_USAGE_TRANSFER_DST_BIT);}
  }
  void runFsr(){
    auto barrier=[&](VkImage img,VkImageLayout old,VkImageLayout next,VkAccessFlags src,VkAccessFlags dst,VkPipelineStageFlags before,VkPipelineStageFlags after){
      VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.oldLayout=old;b.newLayout=next;b.srcAccessMask=src;b.dstAccessMask=dst;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=img;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};trackedBarrier(cmd,before,after,0,0,nullptr,0,nullptr,1,&b);
    };
    // The two independent storage-image transitions share identical stage/access masks.
    std::array<VkImageMemoryBarrier,2> transitions{};for(unsigned i=0;i<2;++i){auto& b=transitions[i];b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;b.oldLayout=fsrReady?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_GENERAL;b.srcAccessMask=fsrReady?VK_ACCESS_SHADER_READ_BIT:0;b.dstAccessMask=VK_ACCESS_SHADER_WRITE_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=i?upscaled.image:intermediate.image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};}
    trackedBarrier(cmd,fsrReady?(VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT):VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,nullptr,0,nullptr,2,transitions.data());
    for(unsigned i=0;i<2;++i){
      vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,computePipelines[i]);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,computeLayout,0,1,&computeSets[i],0,nullptr);vkCmdDispatch(cmd,(fsrWidth()*2+7)/8,(fsrHeight()*2+7)/8,1);++totalDispatches;
      if(i==0)barrier(intermediate.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    }
    if(fsrReadback){
      barrier(upscaled.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
      VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={fsrWidth()*2,fsrHeight()*2,1};vkCmdCopyImageToBuffer(cmd,upscaled.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,fsrReadback,1,&copy);
      VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=fsrReadback;host.size=VK_WHOLE_SIZE;
      trackedBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&host,0,nullptr);
      barrier(upscaled.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    }else barrier(upscaled.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    fsrReady=true;
  }
  void initDepth(){
    VkFormatProperties props{};
    for(auto candidate:{VK_FORMAT_D32_SFLOAT,VK_FORMAT_D16_UNORM}){vkGetPhysicalDeviceFormatProperties(physical,candidate,&props);if(props.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT){depthFormat=candidate;break;}}
    if(depthFormat==VK_FORMAT_UNDEFINED)throw std::runtime_error("no depth attachment format");
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};ci.imageType=VK_IMAGE_TYPE_2D;ci.format=depthFormat;ci.extent={renderExtent().width,renderExtent().height,1};ci.mipLevels=ci.arrayLayers=1;ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    check(vkCreateImage(device,&ci,nullptr,&depthImage),"depth image");VkMemoryRequirements req{};vkGetImageMemoryRequirements(device,depthImage,&req);
    VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkAllocateMemory(device,&a,nullptr,&depthMemory),"depth memory");check(vkBindImageMemory(device,depthImage,depthMemory,0),"bind depth");
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=depthImage;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=depthFormat;vi.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1};
    check(vkCreateImageView(device,&vi,nullptr,&depthView),"depth view");
  }
  void init(ANativeWindow* w,const std::filesystem::path& driver){
    open(driver);
    const char* ie[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_ANDROID_SURFACE_EXTENSION_NAME,VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME};
    // Optional Vulkan 1.0 extension path: never increase the minimum API just
    // to query descriptive metadata. Keep system/custom dispatch isolated.
    auto enumerateInstanceExt=reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(gipa(VK_NULL_HANDLE,"vkEnumerateInstanceExtensionProperties"));
    bool properties2=false;uint32_t extCount=0;
    if(enumerateInstanceExt&&enumerateInstanceExt(nullptr,&extCount,nullptr)==VK_SUCCESS&&extCount&&extCount<=4096){
      std::vector<VkExtensionProperties> extensions(extCount);
      if(enumerateInstanceExt(nullptr,&extCount,extensions.data())==VK_SUCCESS){
        properties2=std::any_of(extensions.begin(),extensions.end(),[](const auto& ext){return std::strcmp(ext.extensionName,VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)==0;});
      }
    }
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.pApplicationName="Pitaya Native";app.apiVersion=VK_API_VERSION_1_0;
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ic.pApplicationInfo=&app;ic.enabledExtensionCount=properties2?3:2;ic.ppEnabledExtensionNames=ie;
    check(vkCreateInstance(&ic,nullptr,&instance),"instance");instanceFunctions(instance);
    VkAndroidSurfaceCreateInfoKHR sc{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};sc.window=w;
    check(vkCreateAndroidSurfaceKHR(instance,&sc,nullptr,&surface),"android surface");
    uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr),"physical count");
    std::vector<VkPhysicalDevice> pd(n);check(vkEnumeratePhysicalDevices(instance,&n,pd.data()),"physical devices");
    uint32_t family=0;
    for(auto p:pd){
      uint32_t qn=0;vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,nullptr);
      std::vector<VkQueueFamilyProperties> qp(qn);vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,qp.data());
      for(uint32_t i=0;i<qn;++i){VkBool32 supports=0;check(vkGetPhysicalDeviceSurfaceSupportKHR(p,i,surface,&supports),"surface support");if(supports&&(qp[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)&&(!fsr||(qp[i].queueFlags&VK_QUEUE_COMPUTE_BIT))){physical=p;family=i;break;}}
      if(physical)break;
    }
    if(!physical)throw std::runtime_error("no graphics/present queue");
    VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(physical,&props);
    std::string driverName="unavailable",driverInfo;
    if(properties2){
      auto getProperties2=reinterpret_cast<PFN_vkGetPhysicalDeviceProperties2KHR>(gipa(instance,"vkGetPhysicalDeviceProperties2KHR"));
      auto enumerateDeviceExt=reinterpret_cast<PFN_vkEnumerateDeviceExtensionProperties>(gipa(instance,"vkEnumerateDeviceExtensionProperties"));
      bool supported=props.apiVersion>=VK_API_VERSION_1_2;uint32_t countExt=0;
      if(!supported&&enumerateDeviceExt&&enumerateDeviceExt(physical,nullptr,&countExt,nullptr)==VK_SUCCESS&&countExt&&countExt<=4096){
        std::vector<VkExtensionProperties> extensions(countExt);
        if(enumerateDeviceExt(physical,nullptr,&countExt,extensions.data())==VK_SUCCESS)
          supported=std::any_of(extensions.begin(),extensions.end(),[](const auto& ext){return std::strcmp(ext.extensionName,VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME)==0;});
      }
      if(supported&&getProperties2){
        VkPhysicalDeviceDriverProperties driverProps{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        VkPhysicalDeviceProperties2 queried{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};queried.pNext=&driverProps;getProperties2(physical,&queried);
        auto clean=[](const char* data,size_t size){std::string name(data,std::find(data,data+size,'\0'));for(auto& c:name)if(static_cast<unsigned char>(c)<32||c=='"')c=' ';return name;};
        auto name=clean(driverProps.driverName,sizeof(driverProps.driverName));if(!name.empty())driverName=std::move(name);
        driverInfo=clean(driverProps.driverInfo,sizeof(driverProps.driverInfo));
      }
    }
    {std::ostringstream info;info<<"[Vulkan] loader="<<(driver.empty()?"system":"custom")<<" GPU="<<props.deviceName<<" API="<<VK_VERSION_MAJOR(props.apiVersion)<<"."<<VK_VERSION_MINOR(props.apiVersion)<<"."<<VK_VERSION_PATCH(props.apiVersion)<<" driverVersion=0x"<<std::hex<<props.driverVersion<<" vendor=0x"<<props.vendorID<<" device=0x"<<props.deviceID<<" driverName=\""<<driverName<<"\"";if(!driverInfo.empty())info<<" driverInfo=\""<<driverInfo<<"\"";deviceInfo=info.str();}
    __android_log_print(ANDROID_LOG_INFO,"PitayaVK","%s",deviceInfo.c_str());
    float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;
    const char* de[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME};VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&qi;dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=de;
    check(vkCreateDevice(physical,&dc,nullptr,&device),"device");deviceFunctions(device);vkGetDeviceQueue(device,family,0,&queue);
    VkSurfaceCapabilitiesKHR caps{};check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps),"capabilities");
    n=0;check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,nullptr),"format count");
    if(!n)throw std::runtime_error("no surface formats");std::vector<VkSurfaceFormatKHR> formats(n);check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,formats.data()),"formats");
    auto format=formats[0];if(format.format==VK_FORMAT_UNDEFINED)format.format=VK_FORMAT_R8G8B8A8_UNORM;
    if(readback_enabled()){
      auto valid=[](VkFormat f){return f==VK_FORMAT_R8G8B8A8_UNORM||f==VK_FORMAT_B8G8R8A8_UNORM||f==VK_FORMAT_R8G8B8A8_SRGB||f==VK_FORMAT_B8G8R8A8_SRGB;};
      if(!valid(format.format)){auto it=std::find_if(formats.begin(),formats.end(),[&](auto x){return valid(x.format);});if(it==formats.end())throw std::runtime_error("no RGBA8 swapchain readback format");format=*it;}
      bgra=format.format==VK_FORMAT_B8G8R8A8_UNORM||format.format==VK_FORMAT_B8G8R8A8_SRGB;
    }
    extent=caps.currentExtent;if(extent.width==UINT32_MAX){extent.width=std::clamp(uint32_t(std::max(1,ANativeWindow_getWidth(w))),caps.minImageExtent.width,caps.maxImageExtent.width);extent.height=std::clamp(uint32_t(std::max(1,ANativeWindow_getHeight(w))),caps.minImageExtent.height,caps.maxImageExtent.height);}
    if(!extent.width||!extent.height||!(caps.supportedUsageFlags&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))throw std::runtime_error("invalid surface");
    if(readback_enabled()&&(!(caps.supportedUsageFlags&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)||uint64_t(extent.width)*extent.height>8*1024*1024))throw std::runtime_error("GXM diagnostic readback unavailable");
    uint32_t count=caps.minImageCount+1;if(caps.maxImageCount)count=std::min(count,caps.maxImageCount);
    VkSwapchainCreateInfoKHR sw{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};sw.surface=surface;sw.minImageCount=count;sw.imageFormat=format.format;sw.imageColorSpace=format.colorSpace;sw.imageExtent=extent;sw.imageArrayLayers=1;sw.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|(readback_enabled()?VK_IMAGE_USAGE_TRANSFER_SRC_BIT:0);sw.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;sw.preTransform=caps.currentTransform;sw.presentMode=VK_PRESENT_MODE_FIFO_KHR;sw.clipped=VK_TRUE;
    for(auto a:{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})if(caps.supportedCompositeAlpha&a){sw.compositeAlpha=a;break;}
    check(vkCreateSwapchainKHR(device,&sw,nullptr,&swap),"swapchain");
    n=0;check(vkGetSwapchainImagesKHR(device,swap,&n,nullptr),"image count");std::vector<VkImage> images(n);check(vkGetSwapchainImagesKHR(device,swap,&n,images.data()),"images");
    if(readback_enabled()){
      swapImages=images;VkBufferCreateInfo rb{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};rb.size=VkDeviceSize(extent.width)*extent.height*4;rb.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;rb.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
      check(vkCreateBuffer(device,&rb,nullptr,&readback),"readback buffer");VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,readback,&req);
      VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
      check(vkAllocateMemory(device,&a,nullptr,&readbackMemory),"readback memory");check(vkBindBufferMemory(device,readback,readbackMemory,0),"bind readback");
    }
    VkAttachmentDescription attachment{};attachment.format=format.format;attachment.samples=VK_SAMPLE_COUNT_1_BIT;attachment.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachment.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachment.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachment.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachment.finalLayout=readback_enabled()?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&ref;
    VkSubpassDependency dep{};dep.srcSubpass=VK_SUBPASS_EXTERNAL;dep.dstSubpass=0;dep.srcStageMask=dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkAttachmentDescription attachments[2]={attachment,{}};VkAttachmentReference depthRef{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    if(guestDraw.depthEnabled){initDepth();auto& z=attachments[1];z.format=depthFormat;z.samples=VK_SAMPLE_COUNT_1_BIT;z.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;z.storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;z.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;z.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;z.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;z.finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;sub.pDepthStencilAttachment=&depthRef;dep.srcStageMask|=VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;dep.dstStageMask|=VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;dep.dstAccessMask|=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;}
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};rp.attachmentCount=guestDraw.depthEnabled?2:1;rp.pAttachments=attachments;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=1;rp.pDependencies=&dep;
    if(gxmFsr()){
      auto re=renderExtent();if(!re.width||!re.height||re.width>props.limits.maxImageDimension2D/2||re.height>props.limits.maxImageDimension2D/2||uint64_t(re.width)*re.height>2*1024*1024)throw std::runtime_error("GXM FSR extent unsupported");
      VkFormatProperties support{};vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_R8G8B8A8_UNORM,&support);
      if(!(support.optimalTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))throw std::runtime_error("FSR scene color format unsupported");
      allocateFsrImage(sceneColor,re.width,re.height,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT);
      attachments[0].format=VK_FORMAT_R8G8B8A8_UNORM;attachments[0].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      check(vkCreateRenderPass(device,&rp,nullptr,&scenePass),"FSR scene render pass");
      VkImageView images[]={sceneColor.view,depthView};VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fb.renderPass=scenePass;fb.attachmentCount=rp.attachmentCount;fb.pAttachments=images;fb.width=re.width;fb.height=re.height;fb.layers=1;check(vkCreateFramebuffer(device,&fb,nullptr,&sceneFrame),"FSR scene framebuffer");
      attachments[0]=attachment;sub.pDepthStencilAttachment=nullptr;rp.attachmentCount=1;dep.srcStageMask=dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    }
    check(vkCreateRenderPass(device,&rp,nullptr,&pass),"render pass");
    views.resize(n);frames.resize(n);
    for(uint32_t i=0;i<n;++i){
      VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=images[i];vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=format.format;vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};check(vkCreateImageView(device,&vi,nullptr,&views[i]),"image view");
      VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fb.renderPass=pass;VkImageView fbViews[]={views[i],depthView};fb.attachmentCount=guestDraw.depthEnabled&&!gxmFsr()?2:1;fb.pAttachments=fbViews;fb.width=extent.width;fb.height=extent.height;fb.layers=1;check(vkCreateFramebuffer(device,&fb,nullptr,&frames[i]),"framebuffer");
    }
    if(guestDraw.queued){vs=shader(reinterpret_cast<const unsigned char*>(guestDraw.vs.data()),guestDraw.vs.size()*4);fs=shader(reinterpret_cast<const unsigned char*>(guestDraw.fs.data()),guestDraw.fs.size()*4);
      hostBuffer(vertexBuffer,vertexMemory,guestDraw.vertices.data(),guestDraw.vertices.size()*4,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
      hostBuffer(indexBuffer,indexMemory,guestDraw.indices.data(),guestDraw.indices.size()*2,VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    }else if(guestPixels.empty()){vs=shader(triangle_vert,sizeof(triangle_vert));fs=shader(triangle_frag,sizeof(triangle_frag));}else{vs=shader(frame_vert,sizeof(frame_vert));fs=shader(frame_frag,sizeof(frame_frag));}
    VkPipelineShaderStageCreateInfo stages[2]={{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO},{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vs;stages[0].pName="main";stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fs;stages[1].pName="main";
    VkPipelineVertexInputStateCreateInfo vertex{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkVertexInputBindingDescription binding{0,guestDraw.stride,VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attribute[]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,16}};
    if(guestDraw.offsetVertex){attribute[0].format=VK_FORMAT_R32G32_SFLOAT;attribute[1].format=VK_FORMAT_R32G32B32A32_SFLOAT;attribute[1].offset=guestDraw.stride-16;}
    if(guestDraw.stride==28){attribute[1].format=VK_FORMAT_R32G32B32A32_SFLOAT;attribute[1].offset=12;}
     if(guestDraw.matrixEnabled||guestDraw.stride==20){attribute[0].format=VK_FORMAT_R32G32B32_SFLOAT;if(guestDraw.stride==20)attribute[1].offset=12;}
    if(guestDraw.queued){vertex.vertexBindingDescriptionCount=1;vertex.pVertexBindingDescriptions=&binding;vertex.vertexAttributeDescriptionCount=guestDraw.stride>=20?2:1;vertex.pVertexAttributeDescriptions=attribute;}
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    auto re=renderExtent();VkViewport viewport{0,0,float(re.width),float(re.height),0,1};VkRect2D rect{{0,0},re};VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vp.viewportCount=vp.scissorCount=1;vp.pViewports=&viewport;vp.pScissors=&rect;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable=guestDraw.depthEnabled;ds.depthWriteEnable=guestDraw.depthEnabled&&guestDraw.depthWrite;ds.depthCompareOp=VkCompareOp(guestDraw.depthCompare);
    VkPipelineColorBlendAttachmentState blend{};
    const auto& g=guestDraw.blend;
    if(g.mask&1)blend.colorWriteMask|=VK_COLOR_COMPONENT_A_BIT;
    if(g.mask&2)blend.colorWriteMask|=VK_COLOR_COMPONENT_R_BIT;
    if(g.mask&4)blend.colorWriteMask|=VK_COLOR_COMPONENT_G_BIT;
    if(g.mask&8)blend.colorWriteMask|=VK_COLOR_COMPONENT_B_BIT;
    constexpr VkBlendFactor factors[]={VK_BLEND_FACTOR_ZERO,VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_SRC_COLOR,VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,
      VK_BLEND_FACTOR_SRC_ALPHA,VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,VK_BLEND_FACTOR_DST_COLOR,VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
      VK_BLEND_FACTOR_DST_ALPHA,VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,VK_BLEND_FACTOR_SRC_ALPHA_SATURATE};
    if(g.mask>15||g.colorFunc>5||g.alphaFunc>5||g.colorSrc>10||g.colorDst>9||g.alphaSrc>9||g.alphaDst>9)throw std::runtime_error("invalid GXM blend state");
    blend.blendEnable=g.colorFunc||g.alphaFunc;
    blend.colorBlendOp=g.colorFunc?VkBlendOp(g.colorFunc-1):VK_BLEND_OP_ADD;
    blend.alphaBlendOp=g.alphaFunc?VkBlendOp(g.alphaFunc-1):VK_BLEND_OP_ADD;
    blend.srcColorBlendFactor=g.colorFunc?factors[g.colorSrc]:VK_BLEND_FACTOR_ONE;
    blend.dstColorBlendFactor=g.colorFunc?factors[g.colorDst]:VK_BLEND_FACTOR_ZERO;
    blend.srcAlphaBlendFactor=g.alphaFunc?factors[g.alphaSrc]:VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor=g.alphaFunc?factors[g.alphaDst]:VK_BLEND_FACTOR_ZERO;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&blend;
    if(!guestDraw.queued||sampled())initTexture();
    if(fsr)initFsr(props);
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};if(!guestDraw.queued||sampled()){pl.setLayoutCount=1;pl.pSetLayouts=&setLayout;}std::array<VkPushConstantRange,2> ranges{};if(guestDraw.matrixEnabled)ranges[pl.pushConstantRangeCount++]={VK_SHADER_STAGE_VERTEX_BIT,0,64};else if(guestDraw.offsetVertex)ranges[pl.pushConstantRangeCount++]={VK_SHADER_STAGE_VERTEX_BIT,0,16};if(guestDraw.fragmentUniformBytes)ranges[pl.pushConstantRangeCount++]={VK_SHADER_STAGE_FRAGMENT_BIT,64,guestDraw.fragmentUniformBytes};pl.pPushConstantRanges=ranges.data();check(vkCreatePipelineLayout(device,&pl,nullptr,&layout),"pipeline layout");
    VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
    std::vector<char> cached;std::error_code cacheError;
    if(!cachePath.empty()){
      auto size=std::filesystem::file_size(cachePath,cacheError);
      if(!cacheError&&size>=32&&size<=4*1024*1024){
        cached.resize(size);std::ifstream f(cachePath,std::ios::binary);if(f.read(cached.data(),size)){
          uint32_t headerSize=0,version=0,vendor=0,dev=0;std::memcpy(&headerSize,cached.data(),4);std::memcpy(&version,cached.data()+4,4);std::memcpy(&vendor,cached.data()+8,4);std::memcpy(&dev,cached.data()+12,4);
          if(headerSize>=32&&headerSize<=size&&version==VK_PIPELINE_CACHE_HEADER_VERSION_ONE&&vendor==props.vendorID&&dev==props.deviceID&&!std::memcmp(cached.data()+16,props.pipelineCacheUUID,VK_UUID_SIZE)){pc.initialDataSize=size;pc.pInitialData=cached.data();}
        }
      }
    }
    if(vkCreatePipelineCache(device,&pc,nullptr,&cache)!=VK_SUCCESS){pc.initialDataSize=0;pc.pInitialData=nullptr;check(vkCreatePipelineCache(device,&pc,nullptr,&cache),"pipeline cache");}
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};gp.stageCount=2;gp.pStages=stages;gp.pVertexInputState=&vertex;gp.pInputAssemblyState=&ia;gp.pViewportState=&vp;gp.pRasterizationState=&raster;gp.pMultisampleState=&ms;gp.pColorBlendState=&cb;gp.pDepthStencilState=&ds;gp.layout=layout;gp.renderPass=gxmFsr()?scenePass:pass;
    check(vkCreateGraphicsPipelines(device,cache,1,&gp,nullptr,&pipeline),"pipeline");
    if(gxmFsr()){
      presentVs=shader(frame_vert,sizeof(frame_vert));presentFs=shader(frame_frag,sizeof(frame_frag));stages[0].module=presentVs;stages[1].module=presentFs;
      VkPipelineVertexInputStateCreateInfo empty{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};gp.pVertexInputState=&empty;
      VkPipelineDepthStencilStateCreateInfo noDepth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};gp.pDepthStencilState=&noDepth;
      viewport.width=float(extent.width);viewport.height=float(extent.height);rect.extent=extent;gp.layout=presentLayout;gp.renderPass=pass;
      check(vkCreateGraphicsPipelines(device,cache,1,&gp,nullptr,&presentPipeline),"FSR present pipeline");
    }
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.queueFamilyIndex=family;cp.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;check(vkCreateCommandPool(device,&cp,nullptr,&pool),"command pool");
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;check(vkAllocateCommandBuffers(device,&ca,&cmd),"command buffer");
    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};check(vkCreateSemaphore(device,&sem,nullptr,&acquired),"acquire semaphore");check(vkCreateSemaphore(device,&sem,nullptr,&finished),"present semaphore");
    if(texture){check(vkCreateCommandPool(device,&cp,nullptr,&uploadPool),"texture upload pool");const uint8_t pixels[]={255,255,255,255,90,110,125,255,90,110,125,255,255,255,255,255};if(guestPixels.empty())submitTexture(pixels);else submitTexture(guestPixels);if(texture1)submitTexture(guestDraw.texture1.rgba,true);}
  }
  template<class Setup> static std::unique_ptr<Impl> create(ANativeWindow* w,const std::filesystem::path& driver,Setup setup){
    auto make=[&](const std::filesystem::path& selected){auto p=std::make_unique<Impl>();auto started=Clock::now();setup(*p,!selected.empty());p->init(w,selected);p->initUs=microseconds(started);return p;};
    if(driver.empty())return make({});
    try{return make(driver);}catch(const std::exception& ex){
      std::string why=ex.what();
      // Failed session is fully destroyed before creating independent system objects.
      auto p=make({});p->deviceInfo+=" fallback=custom driver rejected: "+why;
      __android_log_print(ANDROID_LOG_WARN,"PitayaVK","%s",p->deviceInfo.c_str());return p;
    }
  }
  void draw(){
    auto recordStart=Clock::now();
    uint32_t i=0;check(vkAcquireNextImageKHR(device,swap,5000000000ULL,acquired,VK_NULL_HANDLE,&i),"acquire");
    check(vkResetCommandBuffer(cmd,0),"reset command");VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};check(vkBeginCommandBuffer(cmd,&begin),"begin command");

    if(fsr&&!gxmFsr())runFsr();
    VkClearValue clear[2]{};clear[0].color.float32[0]=0.035f;clear[0].color.float32[1]=0.045f;clear[0].color.float32[2]=0.07f;clear[0].color.float32[3]=1;clear[1].depthStencil={guestDraw.clearDepth,0};
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};rp.renderPass=gxmFsr()?scenePass:pass;rp.framebuffer=gxmFsr()?sceneFrame:frames.at(i);rp.renderArea={{0,0},renderExtent()};rp.clearValueCount=guestDraw.depthEnabled?2:1;rp.pClearValues=clear;
    vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);if(guestDraw.matrixEnabled)vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,64,guestDraw.matrix.data());else if(guestDraw.offsetVertex)vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,16,guestDraw.vertexOffsetUniform.data());if(guestDraw.fragmentUniformBytes)vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_FRAGMENT_BIT,64,guestDraw.fragmentUniformBytes,guestDraw.fragmentUniform.data());if(guestDraw.queued){VkDeviceSize offset=0;vkCmdBindVertexBuffers(cmd,0,1,&vertexBuffer,&offset);vkCmdBindIndexBuffer(cmd,indexBuffer,0,VK_INDEX_TYPE_UINT16);if(sampled())vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);vkCmdDrawIndexed(cmd,uint32_t(guestDraw.indices.size()),1,0,0,0);}else{vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);vkCmdDraw(cmd,3,1,0,0);}vkCmdEndRenderPass(cmd);++totalDraws;
    if(gxmFsr()){
      VkImageMemoryBarrier sceneBarrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};sceneBarrier.oldLayout=sceneBarrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;sceneBarrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;sceneBarrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;sceneBarrier.srcQueueFamilyIndex=sceneBarrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;sceneBarrier.image=sceneColor.image;sceneBarrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
      trackedBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,nullptr,0,nullptr,1,&sceneBarrier);
      runFsr();
      rp.renderPass=pass;rp.framebuffer=frames.at(i);rp.renderArea={{0,0},extent};rp.clearValueCount=1;
      vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,presentPipeline);vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,presentLayout,0,1,&presentSet,0,nullptr);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);++totalDraws;
    }
    if(readback_enabled()){
      VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};b.oldLayout=b.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;b.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;b.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=swapImages.at(i);b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
      trackedBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);
      VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={extent.width,extent.height,1};
      vkCmdCopyImageToBuffer(cmd,b.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback,1,&copy);
      VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=readback;host.size=VK_WHOLE_SIZE;
      trackedBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&host,0,nullptr);
      b.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;b.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;b.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;b.dstAccessMask=0;
      trackedBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&b);
    }
    check(vkEndCommandBuffer(cmd),"end command");recordUs=microseconds(recordStart);auto queueStart=Clock::now();
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&acquired;submit.pWaitDstStageMask=&wait;submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&finished;
    check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"submit");
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};present.waitSemaphoreCount=1;present.pWaitSemaphores=&finished;present.swapchainCount=1;present.pSwapchains=&swap;present.pImageIndices=&i;check(vkQueuePresentKHR(queue,&present),"present");check(vkQueueWaitIdle(queue),"queue idle");queueUs=microseconds(queueStart);auto readStart=Clock::now();
    if(readback_enabled()){
      size_t size=size_t(extent.width)*extent.height*4;readbackPixels.resize(size);void* mapped=nullptr;check(vkMapMemory(device,readbackMemory,0,size,0,&mapped),"readback map");std::memcpy(readbackPixels.data(),mapped,size);vkUnmapMemory(device,readbackMemory);
      if(bgra)for(size_t i=0;i<size;i+=4)std::swap(readbackPixels[i],readbackPixels[i+2]);
    }
    readbackUs=microseconds(readStart);frameCpuUs=microseconds(recordStart);++framesDrawn;frameDraws=gxmFsr()?2:1;frameUploads=totalUploads-priorUploads;frameBytes=totalBytes-priorBytes;frameBarriers=totalBarriers-priorBarriers;frameDispatches=totalDispatches-priorDispatches;priorUploads=totalUploads;priorBytes=totalBytes;priorBarriers=totalBarriers;priorDispatches=totalDispatches;
    __android_log_print(ANDROID_LOG_INFO,"PitayaVK",guestDraw.queued?"GXM indexed draw submitted and presented %ux%u":"textured triangle submitted and presented %ux%u",extent.width,extent.height);
  }
};
Triangle::Triangle(ANativeWindow* w,const std::filesystem::path& cache,const std::filesystem::path& driver):p(Impl::create(w,driver,[&](Impl& s,bool){s.cachePath=cache;})){}
Triangle::Triangle(ANativeWindow* w,const std::filesystem::path& cache,uint32_t width,uint32_t height,std::vector<uint8_t> pixels,bool diagnostic,bool fsr,const std::filesystem::path& driver){
 if(!width||!height||width>1920||height>1088||pixels.size()!=uint64_t(width)*height*4)throw std::runtime_error("invalid guest pixels");
 p=Impl::create(w,driver,[&](Impl& s,bool preserve){s.cachePath=cache;s.framebufferReadback=diagnostic;s.fsr=fsr;s.texWidth=width;s.texHeight=height;if(preserve)s.guestPixels=pixels;else s.guestPixels=std::move(pixels);});
}
Triangle::Triangle(ANativeWindow* w,const std::filesystem::path& cache,gxm::Draw draw,const std::filesystem::path& driver,bool fsr){
 if(!draw.queued||draw.vertices.empty()||(draw.stride!=16&&draw.stride!=24&&draw.stride!=20&&!(draw.matrixEnabled&&draw.stride==28)&&!(draw.offsetVertex&&draw.stride==32))||draw.vertices.size()%(draw.stride/4)||draw.indices.empty()||draw.vs.size()<5||draw.fs.size()<5)throw std::runtime_error("invalid GXM draw");
 if(draw.fragmentUniformBytes!=0&&draw.fragmentUniformBytes!=16&&draw.fragmentUniformBytes!=32&&draw.fragmentUniformBytes!=48&&draw.fragmentUniformBytes!=64)throw std::runtime_error("invalid fragment uniform size");
 if(draw.offsetVertex&&(draw.matrixEnabled||(draw.stride!=24&&draw.stride!=32)||!draw.texRgba.empty()))throw std::runtime_error("invalid offset vertex draw");
 if(!draw.texRgba.empty()&&((draw.stride!=24&&draw.stride!=20)||!draw.texWidth||!draw.texHeight||draw.texRgba.size()!=size_t(draw.texWidth)*draw.texHeight*4))throw std::runtime_error("invalid GXM texture");
 const auto& t=draw.texture1;if(!t.rgba.empty()&&(draw.texRgba.empty()||!t.width||!t.height||t.width>4096||t.height>4096||t.rgba.size()!=size_t(t.width)*t.height*4))throw std::runtime_error("invalid second GXM texture");
 p=Impl::create(w,driver,[&](Impl& s,bool preserve){s.cachePath=cache;s.fsr=fsr;if(preserve)s.guestDraw=draw;else s.guestDraw=std::move(draw);if(!s.guestDraw.texRgba.empty()){s.texWidth=s.guestDraw.texWidth;s.texHeight=s.guestDraw.texHeight;s.guestPixels=s.guestDraw.texRgba;}});
}
Triangle::~Triangle()=default;
void Triangle::draw(){p->draw();}
void Triangle::update_pixels(std::span<const uint8_t> rgba){if(!p->framebufferReadback)throw std::runtime_error("not an updateable framebuffer diagnostic");p->submitTexture(rgba);}
unsigned Triangle::fsr_reference_error()const{
 if(!p->fsrReady||!p->fsrReadback||p->texWidth!=480||p->texHeight!=272)throw std::runtime_error("FSR reference fixture not available");
 // Independent scalar reference evaluated for the original two-color SDK frame,
 // with clamp-to-edge, RGBA8 between passes and RCAS attenuation 1 stop.
 const unsigned rows[4][3]={{241,30,161},{221,55,150},{113,187,90},{94,211,79}};
 void* mapped=nullptr;size_t count=size_t(p->texWidth)*p->texHeight*16;check(p->vkMapMemory(p->device,p->fsrReadbackMemory,0,count,0,&mapped),"FSR reference map");auto data=static_cast<const uint8_t*>(mapped);unsigned maximum=0;
 for(unsigned y=0;y<544;++y)for(unsigned x=0;x<960;++x)for(unsigned c=0;c<4;++c){
   const unsigned top[]={240,32,160},bottom[]={96,208,80};unsigned expected=c==3?255:y<270?top[c]:y>=274?bottom[c]:rows[y-270][c];
   maximum=std::max(maximum,unsigned(std::abs(int(data[(size_t(y)*960+x)*4+c])-int(expected))));
 }
 p->vkUnmapMemory(p->device,p->fsrReadbackMemory);return maximum;
}
bool Triangle::verify_solid(unsigned channel)const{
 if(channel>2||p->readbackPixels.empty())return false;
 for(unsigned y:{1u,2u,3u})for(unsigned x:{1u,2u,3u}){size_t i=(size_t(p->extent.height*y/4)*p->extent.width+p->extent.width*x/4)*4;for(unsigned c=0;c<3;++c)if(std::abs(int(p->readbackPixels[i+c])-(c==channel?255:0))>4)return false;}
 return true;
}
void Triangle::set_matrix(const std::array<float,16>& matrix){if(!p->guestDraw.matrixEnabled)throw std::runtime_error("matrix shader not bound");p->guestDraw.matrix=matrix;}
std::vector<uint8_t> Triangle::pixels()const{return p->readbackPixels;}
std::string Triangle::device_info() const{return p->deviceInfo;}
std::string Triangle::performance_info()const{std::ostringstream o;o<<"[PERF] frame="<<p->framesDrawn<<" frame_cpu_us="<<p->frameCpuUs<<" draw_calls="<<p->frameDraws<<" uploads="<<p->frameUploads<<" upload_bytes="<<p->frameBytes<<" barrier_calls="<<p->frameBarriers<<" compute_dispatches="<<p->frameDispatches<<" init_cpu_us="<<p->initUs<<" upload_cpu_total_us="<<p->uploadUs<<" acquire_record_cpu_us="<<p->recordUs<<" submit_present_wait_cpu_us="<<p->queueUs<<" readback_cpu_us="<<p->readbackUs;return o.str();}
bool Triangle::verify_cube(unsigned channel) const{
 if(channel>2||!p->guestDraw.depthEnabled||p->guestDraw.indices.size()!=36||p->readbackPixels.empty()||p->extent.width<4||p->extent.height<4)return false;
 // The nearest face is red and is submitted before the far blue face.
 // The centre must stay red only if depth ordering is effective.
 for(int dx:{-1,0,1})for(int dy:{-1,0,1}){
  size_t x=p->extent.width/2+dx*int(p->extent.width/20),y=p->extent.height/2+dy*int(p->extent.height/20),off=(y*p->extent.width+x)*4;
  for(unsigned c=0;c<3;++c)if(std::abs(int(p->readbackPixels[off+c])-(c==channel?255:0))>4)return false;
 }
 return true;
}
bool Triangle::verify_quad() const{
 if(p->readbackPixels.empty()||p->extent.width<4||p->extent.height<4)return false;
 const unsigned colors[4][3]={{255,0,0},{0,255,0},{0,0,255},{255,255,255}};
 for(unsigned j=0;j<2;++j)for(unsigned i=0;i<2;++i){size_t x=p->extent.width*(1+2*i)/4,y=p->extent.height*(1+2*j)/4,off=(y*p->extent.width+x)*4;for(unsigned c=0;c<3;++c)if(std::abs(int(p->readbackPixels[off+c])-int(colors[2*j+i][c]))>4)return false;}
 return true;
}
}
