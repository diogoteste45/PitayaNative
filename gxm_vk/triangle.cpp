#include "triangle.hpp"
#include <vulkan/vulkan.h>
#include <android/log.h>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <cstring>
#include "triangle_vert.hpp"
#include "triangle_frag.hpp"
namespace pitaya::vk {
static void check(VkResult r,const char* where){if(r!=VK_SUCCESS && r!=VK_SUBOPTIMAL_KHR)throw std::runtime_error(std::string(where)+": "+std::to_string(r));}
struct Triangle::Impl {
  VkInstance instance{};VkSurfaceKHR surface{};VkPhysicalDevice physical{};VkDevice device{};VkQueue queue{};
  VkSwapchainKHR swap{};VkRenderPass pass{};VkPipelineLayout layout{};VkPipeline pipeline{};VkPipelineCache cache{};
  VkShaderModule vs{},fs{};VkCommandPool pool{};VkCommandBuffer cmd{};VkSemaphore acquired{},finished{};
  VkExtent2D extent{};std::vector<VkImageView> views;std::vector<VkFramebuffer> frames;
  ~Impl(){
    if(device){
      vkDeviceWaitIdle(device);
      if(finished)vkDestroySemaphore(device,finished,nullptr);if(acquired)vkDestroySemaphore(device,acquired,nullptr);
      if(pool)vkDestroyCommandPool(device,pool,nullptr);
      for(auto x:frames)if(x)vkDestroyFramebuffer(device,x,nullptr);
      if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);if(cache)vkDestroyPipelineCache(device,cache,nullptr);
      if(layout)vkDestroyPipelineLayout(device,layout,nullptr);
      if(vs)vkDestroyShaderModule(device,vs,nullptr);if(fs)vkDestroyShaderModule(device,fs,nullptr);
      if(pass)vkDestroyRenderPass(device,pass,nullptr);
      for(auto x:views)if(x)vkDestroyImageView(device,x,nullptr);
      if(swap)vkDestroySwapchainKHR(device,swap,nullptr);vkDestroyDevice(device,nullptr);
    }
    if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);if(instance)vkDestroyInstance(instance,nullptr);
  }
  VkShaderModule shader(const unsigned char* data,size_t size){
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};ci.codeSize=size;ci.pCode=reinterpret_cast<const uint32_t*>(data);
    VkShaderModule s{};check(vkCreateShaderModule(device,&ci,nullptr,&s),"shader");return s;
  }
  void init(ANativeWindow* w){
    const char* ie[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.pApplicationName="Pitaya Native";app.apiVersion=VK_API_VERSION_1_0;
    VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ic.pApplicationInfo=&app;ic.enabledExtensionCount=2;ic.ppEnabledExtensionNames=ie;
    check(vkCreateInstance(&ic,nullptr,&instance),"instance");
    VkAndroidSurfaceCreateInfoKHR sc{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};sc.window=w;
    check(vkCreateAndroidSurfaceKHR(instance,&sc,nullptr,&surface),"android surface");
    uint32_t n=0;check(vkEnumeratePhysicalDevices(instance,&n,nullptr),"physical count");
    std::vector<VkPhysicalDevice> pd(n);check(vkEnumeratePhysicalDevices(instance,&n,pd.data()),"physical devices");
    uint32_t family=0;
    for(auto p:pd){
      uint32_t qn=0;vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,nullptr);
      std::vector<VkQueueFamilyProperties> qp(qn);vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,qp.data());
      for(uint32_t i=0;i<qn;++i){VkBool32 supports=0;check(vkGetPhysicalDeviceSurfaceSupportKHR(p,i,surface,&supports),"surface support");if(supports&&(qp[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)){physical=p;family=i;break;}}
      if(physical)break;
    }
    if(!physical)throw std::runtime_error("no graphics/present queue");
    VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(physical,&props);
    __android_log_print(ANDROID_LOG_INFO,"PitayaVK","device=%s api=%u.%u",props.deviceName,VK_VERSION_MAJOR(props.apiVersion),VK_VERSION_MINOR(props.apiVersion));
    float priority=1;VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};qi.queueFamilyIndex=family;qi.queueCount=1;qi.pQueuePriorities=&priority;
    const char* de[]={VK_KHR_SWAPCHAIN_EXTENSION_NAME};VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&qi;dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=de;
    check(vkCreateDevice(physical,&dc,nullptr,&device),"device");vkGetDeviceQueue(device,family,0,&queue);
    VkSurfaceCapabilitiesKHR caps{};check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps),"capabilities");
    n=0;check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,nullptr),"format count");
    if(!n)throw std::runtime_error("no surface formats");std::vector<VkSurfaceFormatKHR> formats(n);check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&n,formats.data()),"formats");
    auto format=formats[0];if(format.format==VK_FORMAT_UNDEFINED)format.format=VK_FORMAT_R8G8B8A8_UNORM;
    extent=caps.currentExtent;if(extent.width==UINT32_MAX){extent.width=std::clamp(uint32_t(std::max(1,ANativeWindow_getWidth(w))),caps.minImageExtent.width,caps.maxImageExtent.width);extent.height=std::clamp(uint32_t(std::max(1,ANativeWindow_getHeight(w))),caps.minImageExtent.height,caps.maxImageExtent.height);}
    if(!extent.width||!extent.height||!(caps.supportedUsageFlags&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))throw std::runtime_error("invalid surface");
    uint32_t count=caps.minImageCount+1;if(caps.maxImageCount)count=std::min(count,caps.maxImageCount);
    VkSwapchainCreateInfoKHR sw{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};sw.surface=surface;sw.minImageCount=count;sw.imageFormat=format.format;sw.imageColorSpace=format.colorSpace;sw.imageExtent=extent;sw.imageArrayLayers=1;sw.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;sw.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;sw.preTransform=caps.currentTransform;sw.presentMode=VK_PRESENT_MODE_FIFO_KHR;sw.clipped=VK_TRUE;
    for(auto a:{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})if(caps.supportedCompositeAlpha&a){sw.compositeAlpha=a;break;}
    check(vkCreateSwapchainKHR(device,&sw,nullptr,&swap),"swapchain");
    n=0;check(vkGetSwapchainImagesKHR(device,swap,&n,nullptr),"image count");std::vector<VkImage> images(n);check(vkGetSwapchainImagesKHR(device,swap,&n,images.data()),"images");
    VkAttachmentDescription attachment{};attachment.format=format.format;attachment.samples=VK_SAMPLE_COUNT_1_BIT;attachment.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachment.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachment.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachment.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachment.finalLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&ref;
    VkSubpassDependency dep{};dep.srcSubpass=VK_SUBPASS_EXTERNAL;dep.dstSubpass=0;dep.srcStageMask=dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};rp.attachmentCount=1;rp.pAttachments=&attachment;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=1;rp.pDependencies=&dep;check(vkCreateRenderPass(device,&rp,nullptr,&pass),"render pass");
    views.resize(n);frames.resize(n);
    for(uint32_t i=0;i<n;++i){
      VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.image=images[i];vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=format.format;vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};check(vkCreateImageView(device,&vi,nullptr,&views[i]),"image view");
      VkFramebufferCreateInfo fb{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fb.renderPass=pass;fb.attachmentCount=1;fb.pAttachments=&views[i];fb.width=extent.width;fb.height=extent.height;fb.layers=1;check(vkCreateFramebuffer(device,&fb,nullptr,&frames[i]),"framebuffer");
    }
    vs=shader(triangle_vert,sizeof(triangle_vert));fs=shader(triangle_frag,sizeof(triangle_frag));
    VkPipelineShaderStageCreateInfo stages[2]={{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO},{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
    stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vs;stages[0].pName="main";stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fs;stages[1].pName="main";
    VkPipelineVertexInputStateCreateInfo vertex{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport viewport{0,0,float(extent.width),float(extent.height),0,1};VkRect2D rect{{0,0},extent};VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vp.viewportCount=vp.scissorCount=1;vp.pViewports=&viewport;vp.pScissors=&rect;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState blend{};blend.colorWriteMask=15;VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&blend;
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};check(vkCreatePipelineLayout(device,&pl,nullptr,&layout),"pipeline layout");
    VkPipelineCacheCreateInfo pc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};check(vkCreatePipelineCache(device,&pc,nullptr,&cache),"pipeline cache");
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};gp.stageCount=2;gp.pStages=stages;gp.pVertexInputState=&vertex;gp.pInputAssemblyState=&ia;gp.pViewportState=&vp;gp.pRasterizationState=&raster;gp.pMultisampleState=&ms;gp.pColorBlendState=&cb;gp.layout=layout;gp.renderPass=pass;
    check(vkCreateGraphicsPipelines(device,cache,1,&gp,nullptr,&pipeline),"pipeline");
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.queueFamilyIndex=family;cp.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;check(vkCreateCommandPool(device,&cp,nullptr,&pool),"command pool");
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ca.commandPool=pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;check(vkAllocateCommandBuffers(device,&ca,&cmd),"command buffer");
    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};check(vkCreateSemaphore(device,&sem,nullptr,&acquired),"acquire semaphore");check(vkCreateSemaphore(device,&sem,nullptr,&finished),"present semaphore");
  }
  void draw(){
    uint32_t i=0;check(vkAcquireNextImageKHR(device,swap,5000000000ULL,acquired,VK_NULL_HANDLE,&i),"acquire");
    check(vkResetCommandBuffer(cmd,0),"reset command");VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};check(vkBeginCommandBuffer(cmd,&begin),"begin command");
    VkClearValue clear{};clear.color.float32[0]=0.035f;clear.color.float32[1]=0.045f;clear.color.float32[2]=0.07f;clear.color.float32[3]=1;
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};rp.renderPass=pass;rp.framebuffer=frames.at(i);rp.renderArea={{0,0},extent};rp.clearValueCount=1;rp.pClearValues=&clear;
    vkCmdBeginRenderPass(cmd,&rp,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);vkCmdDraw(cmd,3,1,0,0);vkCmdEndRenderPass(cmd);check(vkEndCommandBuffer(cmd),"end command");
    VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.waitSemaphoreCount=1;submit.pWaitSemaphores=&acquired;submit.pWaitDstStageMask=&wait;submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;submit.signalSemaphoreCount=1;submit.pSignalSemaphores=&finished;
    check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"submit");
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};present.waitSemaphoreCount=1;present.pWaitSemaphores=&finished;present.swapchainCount=1;present.pSwapchains=&swap;present.pImageIndices=&i;check(vkQueuePresentKHR(queue,&present),"present");check(vkQueueWaitIdle(queue),"queue idle");
    __android_log_print(ANDROID_LOG_INFO,"PitayaVK","triangle submitted and presented %ux%u",extent.width,extent.height);
  }
};
Triangle::Triangle(ANativeWindow* w):p(std::make_unique<Impl>()){p->init(w);}
Triangle::~Triangle()=default;
void Triangle::draw(){p->draw();}
}
