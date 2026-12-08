#include "offscreen_probe.hpp"
#include "probe_vert.hpp"
#include "probe_frag.hpp"
#include <vector>
#include <chrono>
#include <stdexcept>
#include <sstream>
#include <cstdint>
namespace pitaya::vk {
namespace {
void check(VkResult r,const char* what){if(r!=VK_SUCCESS)throw std::runtime_error(std::string(what)+"="+std::to_string(int(r)));}
struct Resources{
 VkDevice device{};VkImage image{};VkDeviceMemory imageMemory{};VkImageView view{};
 VkBuffer buffer{};VkDeviceMemory bufferMemory{};VkRenderPass pass{};VkFramebuffer fb{};
 VkShaderModule vert{},frag{};VkPipelineLayout layout{};VkPipeline pipeline{};VkCommandPool pool{};VkFence fence{};
 ~Resources(){
  if(!device)return;
  if(fence)vkDestroyFence(device,fence,nullptr);
  if(pool)vkDestroyCommandPool(device,pool,nullptr);
  if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);
  if(layout)vkDestroyPipelineLayout(device,layout,nullptr);
  if(vert)vkDestroyShaderModule(device,vert,nullptr);
  if(frag)vkDestroyShaderModule(device,frag,nullptr);
  if(fb)vkDestroyFramebuffer(device,fb,nullptr);
  if(pass)vkDestroyRenderPass(device,pass,nullptr);
  if(view)vkDestroyImageView(device,view,nullptr);
  if(image)vkDestroyImage(device,image,nullptr);
  if(imageMemory)vkFreeMemory(device,imageMemory,nullptr);
  if(buffer)vkDestroyBuffer(device,buffer,nullptr);
  if(bufferMemory)vkFreeMemory(device,bufferMemory,nullptr);
  vkDestroyDevice(device,nullptr);
 }
};
}
ProbeResult offscreen_probe(VkPhysicalDevice physical){
 using Clock=std::chrono::steady_clock;
 auto begin=Clock::now();Resources r;
 try{
  constexpr uint32_t w=32,h=32,bytes=w*h*4;
  constexpr auto format=VK_FORMAT_R8G8B8A8_UNORM;
  VkFormatProperties fmt{};vkGetPhysicalDeviceFormatProperties(physical,format,&fmt);
  if(!(fmt.optimalTilingFeatures&VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT))return {"unsupported_color_format",{}};
  uint32_t count=0;vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,nullptr);
  if(!count||count>256)return {"no_graphics_queue",{}};
  std::vector<VkQueueFamilyProperties> families(count);vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,families.data());
  uint32_t family=0;while(family<count&&(!(families[family].queueFlags&VK_QUEUE_GRAPHICS_BIT)||!families[family].queueCount))++family;
  if(family==count)return {"no_graphics_queue",{}};
  float priority=1;VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
  VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};d.queueCreateInfoCount=1;d.pQueueCreateInfos=&q;
  check(vkCreateDevice(physical,&d,nullptr,&r.device),"create_device");
  VkQueue queue{};vkGetDeviceQueue(r.device,family,0,&queue);
  VkPhysicalDeviceMemoryProperties mem{};vkGetPhysicalDeviceMemoryProperties(physical,&mem);
  auto allocate=[&](VkMemoryRequirements req,VkMemoryPropertyFlags flags,VkDeviceMemory& out){
   uint32_t i=0;for(;i<mem.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(mem.memoryTypes[i].propertyFlags&flags)==flags)break;
   if(i==mem.memoryTypeCount)throw std::runtime_error("memory_type");
   VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=i;
   check(vkAllocateMemory(r.device,&a,nullptr,&out),"allocate_memory");
  };
  VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};image.imageType=VK_IMAGE_TYPE_2D;image.format=format;image.extent={w,h,1};image.mipLevels=1;image.arrayLayers=1;image.samples=VK_SAMPLE_COUNT_1_BIT;image.tiling=VK_IMAGE_TILING_OPTIMAL;image.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;image.sharingMode=VK_SHARING_MODE_EXCLUSIVE;image.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
  check(vkCreateImage(r.device,&image,nullptr,&r.image),"create_image");
  VkMemoryRequirements req{};vkGetImageMemoryRequirements(r.device,r.image,&req);allocate(req,0,r.imageMemory);
  check(vkBindImageMemory(r.device,r.image,r.imageMemory,0),"bind_image");
  VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};view.image=r.image;view.viewType=VK_IMAGE_VIEW_TYPE_2D;view.format=format;view.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  check(vkCreateImageView(r.device,&view,nullptr,&r.view),"image_view");
  VkBufferCreateInfo buf{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};buf.size=bytes;buf.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;buf.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
  check(vkCreateBuffer(r.device,&buf,nullptr,&r.buffer),"readback_buffer");vkGetBufferMemoryRequirements(r.device,r.buffer,&req);
  allocate(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,r.bufferMemory);
  check(vkBindBufferMemory(r.device,r.buffer,r.bufferMemory,0),"bind_buffer");
  VkAttachmentDescription color{};color.format=format;color.samples=VK_SAMPLE_COUNT_1_BIT;color.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;color.storeOp=VK_ATTACHMENT_STORE_OP_STORE;color.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;color.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;color.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;color.finalLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&ref;
  VkSubpassDependency dep{};dep.srcSubpass=VK_SUBPASS_EXTERNAL;dep.dstSubpass=0;dep.srcStageMask=VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};rp.attachmentCount=1;rp.pAttachments=&color;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=1;rp.pDependencies=&dep;
  check(vkCreateRenderPass(r.device,&rp,nullptr,&r.pass),"render_pass");
  VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fb.renderPass=r.pass;fb.attachmentCount=1;fb.pAttachments=&r.view;fb.width=w;fb.height=h;fb.layers=1;
  check(vkCreateFramebuffer(r.device,&fb,nullptr,&r.fb),"framebuffer");
  auto shader=[&](const unsigned char* code,size_t size,VkShaderModule& out){VkShaderModuleCreateInfo s{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};s.codeSize=size;s.pCode=reinterpret_cast<const uint32_t*>(code);check(vkCreateShaderModule(r.device,&s,nullptr,&out),"shader");};
  shader(probe_vert,sizeof probe_vert,r.vert);shader(probe_frag,sizeof probe_frag,r.frag);
  VkPipelineShaderStageCreateInfo stages[2]{};for(auto& s:stages){s.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;s.pName="main";}stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=r.vert;stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=r.frag;
  VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
  VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkViewport vp{0,0,float(w),float(h),0,1};VkRect2D rect{{0,0},{w,h}};VkPipelineViewportStateCreateInfo vs{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vs.viewportCount=1;vs.pViewports=&vp;vs.scissorCount=1;vs.pScissors=&rect;
  VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};rs.polygonMode=VK_POLYGON_MODE_FILL;rs.cullMode=VK_CULL_MODE_NONE;rs.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;rs.lineWidth=1;
  VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
  VkPipelineColorBlendAttachmentState attachment{};attachment.colorWriteMask=15;
  VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};blend.attachmentCount=1;blend.pAttachments=&attachment;
  VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};check(vkCreatePipelineLayout(r.device,&pl,nullptr,&r.layout),"pipeline_layout");
  VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};gp.stageCount=2;gp.pStages=stages;gp.pVertexInputState=&vi;gp.pInputAssemblyState=&ia;gp.pViewportState=&vs;gp.pRasterizationState=&rs;gp.pMultisampleState=&ms;gp.pColorBlendState=&blend;gp.layout=r.layout;gp.renderPass=r.pass;
  check(vkCreateGraphicsPipelines(r.device,VK_NULL_HANDLE,1,&gp,nullptr,&r.pipeline),"pipeline");
  VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.queueFamilyIndex=family;check(vkCreateCommandPool(r.device,&cp,nullptr,&r.pool),"command_pool");
  VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=r.pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;VkCommandBuffer cmd{};check(vkAllocateCommandBuffers(r.device,&ca,&cmd),"command_buffer");
  VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};check(vkCreateFence(r.device,&fc,nullptr,&r.fence),"fence");
  auto frame=Clock::now();VkCommandBufferBeginInfo cb{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};cb.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;check(vkBeginCommandBuffer(cmd,&cb),"begin");
  VkClearValue clear{};clear.color.float32[2]=1;clear.color.float32[3]=1;
  VkRenderPassBeginInfo bi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};bi.renderPass=r.pass;bi.framebuffer=r.fb;bi.renderArea=rect;bi.clearValueCount=1;bi.pClearValues=&clear;
  vkCmdBeginRenderPass(cmd,&bi,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,r.pipeline);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);
  VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};barrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;barrier.oldLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;barrier.srcQueueFamilyIndex=barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.image=r.image;barrier.subresourceRange=view.subresourceRange;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
  VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={w,h,1};vkCmdCopyImageToBuffer(cmd,r.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,r.buffer,1,&copy);
  VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;host.srcQueueFamilyIndex=host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=r.buffer;host.size=bytes;
  vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&host,0,nullptr);
  check(vkEndCommandBuffer(cmd),"end");
  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;check(vkQueueSubmit(queue,1,&submit,r.fence),"submit");
  auto wait=vkWaitForFences(r.device,1,&r.fence,VK_TRUE,5000000000ull);
  // Do not destroy resources while the command buffer is in flight. Driver hangs remain outside this probe's guarantees.
  if(wait!=VK_SUCCESS){vkDeviceWaitIdle(r.device);check(wait,"fence_wait");}
  void* mapped=nullptr;check(vkMapMemory(r.device,r.bufferMemory,0,bytes,0,&mapped),"map_readback");
  auto pixels=static_cast<const uint8_t*>(mapped);
  auto center=pixels+4*((h/2)*w+w/2);bool pass=center[0]<4&&center[1]>251&&center[2]<4&&center[3]>251&&pixels[0]<4&&pixels[1]<4&&pixels[2]>251&&pixels[3]>251;
  vkUnmapMemory(r.device,r.bufferMemory);
  auto us=[](auto start){return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();};
  std::ostringstream perf;perf<<"[PERF] probe=offscreen_triangle frame=1 frame_cpu_us="<<us(frame)<<" draw_calls=1 uploads=0 upload_bytes=0 barrier_calls=2 readback_bytes="<<bytes<<" init_and_frame_cpu_us="<<us(begin)<<" pixel_check="<<(pass?"pass":"fail");
  return {pass?"offscreen_triangle_pass":"offscreen_triangle_pixel_mismatch",perf.str()};
 }catch(const std::exception& ex){return {std::string("offscreen_failed_")+ex.what(),{}};}
}
}
