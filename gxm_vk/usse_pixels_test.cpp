#include "secondary_ir.hpp"
#include <vulkan/vulkan.h>
#include <array>
#include <vector>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <span>
#include <algorithm>
using namespace pitaya::gxm;
namespace {
void check(VkResult r,const char* where){if(r!=VK_SUCCESS)throw std::runtime_error(std::string(where)+": "+std::to_string(r));}
constexpr unsigned W=32,H=32;
using Pixel=std::array<uint8_t,4>;
struct Buffer{VkBuffer handle{};VkDeviceMemory memory{};};
struct Image{VkImage handle{};VkDeviceMemory memory{};VkImageView view{};};
struct Context{
 VkInstance instance{};VkPhysicalDevice physical{};VkDevice device{};VkQueue queue{};uint32_t family=0;
 VkCommandPool commands{};VkCommandBuffer cmd{};
 VkRenderPass pass{};VkFramebuffer frame{};VkPipelineLayout layout{};VkPipeline pipeline{};
 VkShaderModule vs{},fs{};VkDescriptorSetLayout setLayout{};VkDescriptorPool pool{};VkDescriptorSet set{};VkSampler sampler{};
 std::vector<Buffer> buffers;std::vector<Image> images;
 ~Context(){
  if(device){vkDeviceWaitIdle(device);if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);if(layout)vkDestroyPipelineLayout(device,layout,nullptr);
   if(pool)vkDestroyDescriptorPool(device,pool,nullptr);if(setLayout)vkDestroyDescriptorSetLayout(device,setLayout,nullptr);
   if(sampler)vkDestroySampler(device,sampler,nullptr);if(vs)vkDestroyShaderModule(device,vs,nullptr);if(fs)vkDestroyShaderModule(device,fs,nullptr);
   if(frame)vkDestroyFramebuffer(device,frame,nullptr);if(pass)vkDestroyRenderPass(device,pass,nullptr);
   if(commands)vkDestroyCommandPool(device,commands,nullptr);
   for(auto i:images){if(i.view)vkDestroyImageView(device,i.view,nullptr);if(i.handle)vkDestroyImage(device,i.handle,nullptr);if(i.memory)vkFreeMemory(device,i.memory,nullptr);}
   for(auto b:buffers){if(b.handle)vkDestroyBuffer(device,b.handle,nullptr);if(b.memory)vkFreeMemory(device,b.memory,nullptr);}
   vkDestroyDevice(device,nullptr);}
  if(instance)vkDestroyInstance(instance,nullptr);
 }
 void init(){
  VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_0;
  VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ic.pApplicationInfo=&app;check(vkCreateInstance(&ic,nullptr,&instance),"instance");
  uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr),"physical count");if(!n)throw std::runtime_error("no Vulkan physical device");
  std::vector<VkPhysicalDevice> devs(n);check(vkEnumeratePhysicalDevices(instance,&n,devs.data()),"physical devices");
  for(auto d:devs){uint32_t k=0;vkGetPhysicalDeviceQueueFamilyProperties(d,&k,nullptr);std::vector<VkQueueFamilyProperties> props(k);vkGetPhysicalDeviceQueueFamilyProperties(d,&k,props.data());
    for(unsigned i=0;i<k;++i)if(props[i].queueCount&&(props[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){physical=d;family=i;break;}if(physical)break;}
  if(!physical)throw std::runtime_error("no graphics queue");
  float priority=1;VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
  VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&q;check(vkCreateDevice(physical,&di,nullptr,&device),"device");vkGetDeviceQueue(device,family,0,&queue);
  VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pi.queueFamilyIndex=family;check(vkCreateCommandPool(device,&pi,nullptr,&commands),"command pool");
  VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=commands;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;check(vkAllocateCommandBuffers(device,&ca,&cmd),"command buffer");
 }
 VkDeviceMemory allocate(VkMemoryRequirements req,VkMemoryPropertyFlags flags){
  VkPhysicalDeviceMemoryProperties props{};vkGetPhysicalDeviceMemoryProperties(physical,&props);unsigned i=0;
  for(;i<props.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(props.memoryTypes[i].propertyFlags&flags)==flags)break;
  if(i==props.memoryTypeCount)throw std::runtime_error("memory type");
  VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=i;VkDeviceMemory m{};check(vkAllocateMemory(device,&a,nullptr,&m),"allocate");return m;
 }
 Buffer buffer(size_t size,VkBufferUsageFlags usage,const void* data=nullptr){
  buffers.emplace_back();auto& b=buffers.back();
  VkBufferCreateInfo i{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};i.size=size;i.usage=usage;i.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateBuffer(device,&i,nullptr,&b.handle),"buffer");VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,b.handle,&req);
  b.memory=allocate(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);check(vkBindBufferMemory(device,b.handle,b.memory,0),"bind buffer");
  if(data){void* p=nullptr;check(vkMapMemory(device,b.memory,0,size,0,&p),"map upload");std::memcpy(p,data,size);vkUnmapMemory(device,b.memory);}return b;
 }
 Image image(unsigned w,unsigned h,VkImageUsageFlags usage,unsigned mipLevels=1){
  images.emplace_back();auto& im=images.back();VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  i.imageType=VK_IMAGE_TYPE_2D;i.format=VK_FORMAT_R8G8B8A8_UNORM;i.extent={w,h,1};i.mipLevels=mipLevels;i.arrayLayers=1;i.samples=VK_SAMPLE_COUNT_1_BIT;i.tiling=VK_IMAGE_TILING_OPTIMAL;i.usage=usage;i.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateImage(device,&i,nullptr,&im.handle),"image");VkMemoryRequirements req{};vkGetImageMemoryRequirements(device,im.handle,&req);im.memory=allocate(req,0);check(vkBindImageMemory(device,im.handle,im.memory,0),"bind image");
  VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};v.image=im.handle;v.viewType=VK_IMAGE_VIEW_TYPE_2D;v.format=i.format;v.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,mipLevels,0,1};check(vkCreateImageView(device,&v,nullptr,&im.view),"view");return im;
 }
 Image texture(unsigned width,std::span<const Pixel> pixels,bool mip=false){
  if(pixels.size()!=width||(mip&&width!=2))throw std::runtime_error("texture fixture width");
  std::vector<Pixel> data(pixels.begin(),pixels.end());if(mip)data.push_back({0,0,255,255});
  auto im=image(width,1,VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,mip?2:1);auto b=buffer(data.size()*sizeof(Pixel),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,data.data());
  VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};bar.srcQueueFamilyIndex=bar.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;bar.image=im.handle;bar.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,mip?2u:1u,0,1};
  bar.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;bar.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;bar.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&bar);
  VkBufferImageCopy copy[2]{};copy[0].imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy[0].imageExtent={width,1,1};
  copy[1].bufferOffset=width*sizeof(Pixel);copy[1].imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,1,0,1};copy[1].imageExtent={1,1,1};
  vkCmdCopyBufferToImage(cmd,b.handle,im.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,mip?2:1,copy);
  bar.oldLayout=bar.newLayout;bar.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;bar.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;bar.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&bar);return im;
 }
 void bind_textures(bool dual=true,bool mip=false){
  const std::array<Pixel,1> first{{{64,128,192,255}}};const std::array<Pixel,2> second{{{255,0,0,255},{0,255,0,255}}};
  auto a=texture(1,first);Image b{};if(dual)b=texture(2,second,mip);
  VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};si.magFilter=si.minFilter=VK_FILTER_NEAREST;si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;si.maxLod=mip?1.f:0.f;si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  check(vkCreateSampler(device,&si,nullptr,&sampler),"sampler");
  std::array<VkDescriptorSetLayoutBinding,2> bindings{};for(unsigned i=0;i<2;++i)bindings[i]={i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
  VkDescriptorSetLayoutCreateInfo li{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};li.bindingCount=dual?2:1;li.pBindings=bindings.data();check(vkCreateDescriptorSetLayout(device,&li,nullptr,&setLayout),"set layout");
  VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,dual?2u:1u};VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pi.maxSets=1;pi.poolSizeCount=1;pi.pPoolSizes=&size;check(vkCreateDescriptorPool(device,&pi,nullptr,&pool),"descriptor pool");
  VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};ai.descriptorPool=pool;ai.descriptorSetCount=1;ai.pSetLayouts=&setLayout;check(vkAllocateDescriptorSets(device,&ai,&set),"descriptor set");
  VkDescriptorImageInfo info[]={{sampler,a.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},{sampler,b.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
  VkWriteDescriptorSet writes[2]{};for(unsigned i=0;i<2;++i){writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;writes[i].dstSet=set;writes[i].dstBinding=i;writes[i].descriptorCount=1;writes[i].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[i].pImageInfo=info+i;}
  vkUpdateDescriptorSets(device,dual?2:1,writes,0,nullptr);
 }
 VkShaderModule shader(const std::filesystem::path& path){
  std::ifstream f(path,std::ios::binary|std::ios::ate);if(!f)throw std::runtime_error("missing shader fixture");auto n=f.tellg();if(n<20||n>1024*1024||n%4)throw std::runtime_error("invalid shader fixture");f.seekg(0);
  std::vector<uint32_t> code(size_t(n)/4);if(!f.read(reinterpret_cast<char*>(code.data()),n))throw std::runtime_error("shader read");
  VkShaderModuleCreateInfo i{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};i.codeSize=code.size()*4;i.pCode=code.data();VkShaderModule result{};check(vkCreateShaderModule(device,&i,nullptr,&result),"shader");return result;
 }
 std::vector<Pixel> render(const std::filesystem::path& dir,bool offset,float value,bool gamma=false,unsigned branchMode=0){
  init();auto color=image(W,H,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT);auto readback=buffer(W*H*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;check(vkBeginCommandBuffer(cmd,&begin),"begin");
  if(!offset)bind_textures(!gamma,branchMode==3);
  const std::array<float,18> offsetVerts{-.9f,-.8f,.9f,0,0,0, -.1f,-.8f,.9f,0,0,0, -.5f,.8f,.9f,0,0,0};
  const std::array<float,18> textureVerts{-1,-1,0,1,.5f,.5f, 3,-1,0,1,.5f,.5f, -1,3,0,1,.5f,.5f};
  auto vertices=buffer(sizeof(offsetVerts),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,offset?offsetVerts.data():textureVerts.data());
  VkAttachmentDescription attachment{};attachment.format=VK_FORMAT_R8G8B8A8_UNORM;attachment.samples=VK_SAMPLE_COUNT_1_BIT;attachment.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachment.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachment.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachment.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachment.finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&ref;
  VkSubpassDependency deps[2]{};deps[0]={VK_SUBPASS_EXTERNAL,0,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,0};deps[1]={0,VK_SUBPASS_EXTERNAL,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,0};
  VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};rp.attachmentCount=1;rp.pAttachments=&attachment;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=2;rp.pDependencies=deps;check(vkCreateRenderPass(device,&rp,nullptr,&pass),"render pass");
  VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fi.renderPass=pass;fi.attachmentCount=1;fi.pAttachments=&color.view;fi.width=W;fi.height=H;fi.layers=1;check(vkCreateFramebuffer(device,&fi,nullptr,&frame),"framebuffer");
  vs=shader(dir/(offset?"offset.vert.spv":"texture.vert.spv"));fs=shader(dir/(offset?"guest.frag.spv":gamma?"gamma.frag.spv":branchMode==1?"branch-gradient.frag.spv":branchMode==2?"branch-alpha.frag.spv":branchMode==3?"dual-gradient.frag.spv":"external-sa-pixel.frag.spv"));
  VkPipelineShaderStageCreateInfo stages[2]{};for(auto& s:stages){s.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;s.pName="main";}stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vs;stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fs;
  VkVertexInputBindingDescription binding{0,24,VK_VERTEX_INPUT_RATE_VERTEX};VkVertexInputAttributeDescription attrs[]={{0,0,offset?VK_FORMAT_R32G32_SFLOAT:VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,offset?VK_FORMAT_R32G32B32A32_SFLOAT:VK_FORMAT_R32G32_SFLOAT,offset?8u:16u}};
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};vi.vertexBindingDescriptionCount=1;vi.pVertexBindingDescriptions=&binding;vi.vertexAttributeDescriptionCount=2;vi.pVertexAttributeDescriptions=attrs;
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkViewport vp{0,0,float(W),float(H),0,1};VkRect2D rect{{0,0},{W,H}};VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};viewport.viewportCount=viewport.scissorCount=1;viewport.pViewports=&vp;viewport.pScissors=&rect;
  VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
  VkPipelineColorBlendAttachmentState blend{};blend.colorWriteMask=15;VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&blend;
  VkPushConstantRange push{offset?VK_SHADER_STAGE_VERTEX_BIT:VK_SHADER_STAGE_FRAGMENT_BIT,offset?0u:64u,offset||gamma||branchMode?16u:32u};
  VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};li.pushConstantRangeCount=branchMode==3?0:1;li.pPushConstantRanges=&push;if(!offset){li.setLayoutCount=1;li.pSetLayouts=&setLayout;}check(vkCreatePipelineLayout(device,&li,nullptr,&layout),"pipeline layout");
  VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};gp.stageCount=2;gp.pStages=stages;gp.pVertexInputState=&vi;gp.pInputAssemblyState=&ia;gp.pViewportState=&viewport;gp.pRasterizationState=&raster;gp.pMultisampleState=&ms;gp.pColorBlendState=&cb;gp.layout=layout;gp.renderPass=pass;
  check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&gp,nullptr,&pipeline),"pipeline");
  VkClearValue clear{};clear.color.float32[3]=1.f;VkRenderPassBeginInfo ri{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};ri.renderPass=pass;ri.framebuffer=frame;ri.renderArea=rect;ri.clearValueCount=1;ri.pClearValues=&clear;
  vkCmdBeginRenderPass(cmd,&ri,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);VkDeviceSize zero=0;vkCmdBindVertexBuffers(cmd,0,1,&vertices.handle,&zero);
  if(offset){std::array<float,4> u{value,0,0,0};vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_VERTEX_BIT,0,16,u.data());}
  else if(branchMode==3){vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);}
  else if(branchMode){
   Program p{};p.defaultUniformBase=0;p.defaultUniformWords=p.defaultContainerWords=4;
   p.secondary={(6ull<<59)|(1ull<<55)|(1ull<<50)|(2ull<<32)|(2ull<<30)|(1ull<<21)|1};
   auto u=secondary_push_values(prepare_secondary_uniforms(p),std::array<float,4>{value,0,0,0});
   vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_FRAGMENT_BIT,64,16,u.data());
  }
  else if(gamma){std::array<float,4> u{value,0,0,0};vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_FRAGMENT_BIT,64,16,u.data());}
  else{
   Program p{};p.defaultUniformBase=0;p.defaultUniformWords=p.defaultContainerWords=4;
   // Original VRCP SA10.x = SA0.x, same generated fixture ABI.
   p.secondary={(6ull<<59)|(1ull<<55)|(1ull<<50)|(2ull<<32)|(2ull<<30)|(5ull<<21)|1};
   auto plan=prepare_secondary_uniforms(p);auto u=secondary_push_values(plan,std::array<float,4>{value,0,0,0});
   vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,nullptr);vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_FRAGMENT_BIT,64,32,u.data());
  }
  vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);
  VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={W,H,1};vkCmdCopyImageToBuffer(cmd,color.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
  VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=readback.handle;host.size=VK_WHOLE_SIZE;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&host,0,nullptr);
  check(vkEndCommandBuffer(cmd),"end");VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"submit");check(vkQueueWaitIdle(queue),"wait");
  void* p=nullptr;check(vkMapMemory(device,readback.memory,0,W*H*4,0,&p),"readback");std::vector<Pixel> result(W*H);std::memcpy(result.data(),p,W*H*4);vkUnmapMemory(device,readback.memory);return result;
 }
};
}
int main(int argc,char** argv){
 try{if(argc!=2)return 1;std::filesystem::path dir=argv[1];const Pixel red{255,0,0,255},green{0,255,0,255},black{0,0,0,255};
  auto left=Context{}.render(dir,false,1.f),right=Context{}.render(dir,false,.5f);
  if(left[W*16+16]!=red||right[W*16+16]!=green)throw std::runtime_error("external SA did not change dependent sampled pixel");
  auto moved=Context{}.render(dir,true,.25f),clipped=Context{}.render(dir,true,2.f);
  if(moved[W*16+22]!=red||moved[W*16+8]!=black||!std::all_of(clipped.begin(),clipped.end(),[&](Pixel p){return p==black;}))throw std::runtime_error("offset position or uniform clip pixel mismatch");
  auto linear=Context{}.render(dir,false,1.f,true),squared=Context{}.render(dir,false,2.f,true);
  auto near=[](Pixel a,Pixel b){for(unsigned i=0;i<4;++i)if(std::abs(int(a[i])-int(b[i]))>1)return false;return true;};
  if(!near(linear[W*16+16],Pixel{64,128,192,255})||!near(squared[W*16+16],Pixel{16,64,145,255}))throw std::runtime_error("scalar gamma pixel mismatch");
  auto branchRed=Context{}.render(dir,false,.125f,false,1),branchGreen=Context{}.render(dir,false,.5f,false,1);
  if(branchRed[W*16+16]!=red||branchGreen[W*16+16]!=green)throw std::runtime_error("conditional gradient color selection mismatch");
  auto killed=Context{}.render(dir,false,-.5f,false,2),kept=Context{}.render(dir,false,.5f,false,2);
  if(killed[W*16+16]!=black||kept[W*16+16]!=green)throw std::runtime_error("conditional alpha discard mismatch");
  auto mip=Context{}.render(dir,false,0.f,false,3);
  if(mip[W*16+16]!=Pixel{0,0,255,255})throw std::runtime_error("explicit Grad did not select the mip level");
  std::cout<<"Vulkan pixels: conditional gradients, discard and explicit mip verified; scalar gamma verified;  external SA reciprocal selects red/green; vertex offset and depth clip verified\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
