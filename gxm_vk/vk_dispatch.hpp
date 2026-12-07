#pragma once
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <stdexcept>
#include <string>
namespace pitaya::vk {
// All objects in one session use the same function table. Never mix a custom
// driver's handles with Android's linked system loader. A driver is trusted
// executable code and must be explicitly imported by the owner.
struct VulkanDispatch {
 void* library=nullptr;
 PFN_vkGetInstanceProcAddr gipa=nullptr;
 PFN_vkGetDeviceProcAddr gdpa=nullptr;
 PFN_vkAcquireNextImageKHR vkAcquireNextImageKHR=nullptr;
 PFN_vkAllocateCommandBuffers vkAllocateCommandBuffers=nullptr;
 PFN_vkAllocateDescriptorSets vkAllocateDescriptorSets=nullptr;
 PFN_vkAllocateMemory vkAllocateMemory=nullptr;
 PFN_vkBeginCommandBuffer vkBeginCommandBuffer=nullptr;
 PFN_vkBindBufferMemory vkBindBufferMemory=nullptr;
 PFN_vkBindImageMemory vkBindImageMemory=nullptr;
 PFN_vkCmdBeginRenderPass vkCmdBeginRenderPass=nullptr;
 PFN_vkCmdBindDescriptorSets vkCmdBindDescriptorSets=nullptr;
 PFN_vkCmdBindIndexBuffer vkCmdBindIndexBuffer=nullptr;
 PFN_vkCmdBindPipeline vkCmdBindPipeline=nullptr;
 PFN_vkCmdBindVertexBuffers vkCmdBindVertexBuffers=nullptr;
 PFN_vkCmdCopyBufferToImage vkCmdCopyBufferToImage=nullptr;
 PFN_vkCmdCopyImageToBuffer vkCmdCopyImageToBuffer=nullptr;
 PFN_vkCmdDispatch vkCmdDispatch=nullptr;
 PFN_vkCmdDraw vkCmdDraw=nullptr;
 PFN_vkCmdDrawIndexed vkCmdDrawIndexed=nullptr;
 PFN_vkCmdEndRenderPass vkCmdEndRenderPass=nullptr;
 PFN_vkCmdPipelineBarrier vkCmdPipelineBarrier=nullptr;
 PFN_vkCmdPushConstants vkCmdPushConstants=nullptr;
 PFN_vkCreateAndroidSurfaceKHR vkCreateAndroidSurfaceKHR=nullptr;
 PFN_vkCreateBuffer vkCreateBuffer=nullptr;
 PFN_vkCreateCommandPool vkCreateCommandPool=nullptr;
 PFN_vkCreateComputePipelines vkCreateComputePipelines=nullptr;
 PFN_vkCreateDescriptorPool vkCreateDescriptorPool=nullptr;
 PFN_vkCreateDescriptorSetLayout vkCreateDescriptorSetLayout=nullptr;
 PFN_vkCreateDevice vkCreateDevice=nullptr;
 PFN_vkCreateFence vkCreateFence=nullptr;
 PFN_vkCreateFramebuffer vkCreateFramebuffer=nullptr;
 PFN_vkCreateGraphicsPipelines vkCreateGraphicsPipelines=nullptr;
 PFN_vkCreateImage vkCreateImage=nullptr;
 PFN_vkCreateImageView vkCreateImageView=nullptr;
 PFN_vkCreateInstance vkCreateInstance=nullptr;
 PFN_vkCreatePipelineCache vkCreatePipelineCache=nullptr;
 PFN_vkCreatePipelineLayout vkCreatePipelineLayout=nullptr;
 PFN_vkCreateRenderPass vkCreateRenderPass=nullptr;
 PFN_vkCreateSampler vkCreateSampler=nullptr;
 PFN_vkCreateSemaphore vkCreateSemaphore=nullptr;
 PFN_vkCreateShaderModule vkCreateShaderModule=nullptr;
 PFN_vkCreateSwapchainKHR vkCreateSwapchainKHR=nullptr;
 PFN_vkDestroyBuffer vkDestroyBuffer=nullptr;
 PFN_vkDestroyCommandPool vkDestroyCommandPool=nullptr;
 PFN_vkDestroyDescriptorPool vkDestroyDescriptorPool=nullptr;
 PFN_vkDestroyDescriptorSetLayout vkDestroyDescriptorSetLayout=nullptr;
 PFN_vkDestroyDevice vkDestroyDevice=nullptr;
 PFN_vkDestroyFence vkDestroyFence=nullptr;
 PFN_vkDestroyFramebuffer vkDestroyFramebuffer=nullptr;
 PFN_vkDestroyImage vkDestroyImage=nullptr;
 PFN_vkDestroyImageView vkDestroyImageView=nullptr;
 PFN_vkDestroyInstance vkDestroyInstance=nullptr;
 PFN_vkDestroyPipeline vkDestroyPipeline=nullptr;
 PFN_vkDestroyPipelineCache vkDestroyPipelineCache=nullptr;
 PFN_vkDestroyPipelineLayout vkDestroyPipelineLayout=nullptr;
 PFN_vkDestroyRenderPass vkDestroyRenderPass=nullptr;
 PFN_vkDestroySampler vkDestroySampler=nullptr;
 PFN_vkDestroySemaphore vkDestroySemaphore=nullptr;
 PFN_vkDestroyShaderModule vkDestroyShaderModule=nullptr;
 PFN_vkDestroySurfaceKHR vkDestroySurfaceKHR=nullptr;
 PFN_vkDestroySwapchainKHR vkDestroySwapchainKHR=nullptr;
 PFN_vkDeviceWaitIdle vkDeviceWaitIdle=nullptr;
 PFN_vkEndCommandBuffer vkEndCommandBuffer=nullptr;
 PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices=nullptr;
 PFN_vkFreeMemory vkFreeMemory=nullptr;
 PFN_vkGetBufferMemoryRequirements vkGetBufferMemoryRequirements=nullptr;
 PFN_vkGetDeviceQueue vkGetDeviceQueue=nullptr;
 PFN_vkGetImageMemoryRequirements vkGetImageMemoryRequirements=nullptr;
 PFN_vkGetPhysicalDeviceFormatProperties vkGetPhysicalDeviceFormatProperties=nullptr;
 PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties=nullptr;
 PFN_vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties=nullptr;
 PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties=nullptr;
 PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR vkGetPhysicalDeviceSurfaceCapabilitiesKHR=nullptr;
 PFN_vkGetPhysicalDeviceSurfaceFormatsKHR vkGetPhysicalDeviceSurfaceFormatsKHR=nullptr;
 PFN_vkGetPhysicalDeviceSurfaceSupportKHR vkGetPhysicalDeviceSurfaceSupportKHR=nullptr;
 PFN_vkGetPipelineCacheData vkGetPipelineCacheData=nullptr;
 PFN_vkGetSwapchainImagesKHR vkGetSwapchainImagesKHR=nullptr;
 PFN_vkMapMemory vkMapMemory=nullptr;
 PFN_vkQueuePresentKHR vkQueuePresentKHR=nullptr;
 PFN_vkQueueSubmit vkQueueSubmit=nullptr;
 PFN_vkQueueWaitIdle vkQueueWaitIdle=nullptr;
 PFN_vkResetCommandBuffer vkResetCommandBuffer=nullptr;
 PFN_vkResetFences vkResetFences=nullptr;
 PFN_vkUnmapMemory vkUnmapMemory=nullptr;
 PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets=nullptr;
 PFN_vkWaitForFences vkWaitForFences=nullptr;
 VulkanDispatch()=default;
 VulkanDispatch(const VulkanDispatch&)=delete;
 VulkanDispatch& operator=(const VulkanDispatch&)=delete;
 ~VulkanDispatch(){if(library)dlclose(library);}
 template<class T> static T require(PFN_vkVoidFunction ptr,const char* name){
   if(!ptr)throw std::runtime_error(std::string("Vulkan entry point missing: ")+name);
   return reinterpret_cast<T>(ptr);
 }
 void open(const std::filesystem::path& path){
   if(path.empty())gipa=::vkGetInstanceProcAddr;
   else{
     std::error_code ec;
     auto size=std::filesystem::file_size(path,ec);
     if(ec||size<64||size>128*1024*1024||!std::filesystem::is_regular_file(path))throw std::runtime_error("invalid driver file size/path");
     std::array<unsigned char,64> h{};std::ifstream f(path,std::ios::binary);
     if(!f.read(reinterpret_cast<char*>(h.data()),h.size())||h[0]!=0x7f||h[1]!='E'||h[2]!='L'||h[3]!='F'||h[4]!=2||h[5]!=1||h[16]!=3||h[17]!=0)throw std::runtime_error("driver must be little-endian ELF64 shared object");
#if defined(__aarch64__)
     constexpr unsigned machine=183;
#elif defined(__x86_64__)
     constexpr unsigned machine=62;
#else
     constexpr unsigned machine=0;
#endif
     if((unsigned(h[18])|(unsigned(h[19])<<8))!=machine)throw std::runtime_error("driver ELF architecture mismatch");
     library=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);
     if(!library){const char* e=dlerror();throw std::runtime_error(std::string("driver dlopen: ")+(e?e:"unknown"));}
     gipa=reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library,"vkGetInstanceProcAddr"));
     if(!gipa){
       // Standalone ICDs exposing their public loader negotiation interface.
       using Negotiate=VkResult(*)(uint32_t*);
       auto negotiate=reinterpret_cast<Negotiate>(dlsym(library,"vk_icdNegotiateLoaderICDInterfaceVersion"));
       uint32_t version=5;
       if(!negotiate||negotiate(&version)!=VK_SUCCESS||version<3)throw std::runtime_error("unsupported ICD loader interface");
       gipa=reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library,"vk_icdGetInstanceProcAddr"));
     }
     if(!gipa)throw std::runtime_error("driver has no Vulkan instance resolver");
   }
   vkCreateInstance=require<PFN_vkCreateInstance>(gipa(VK_NULL_HANDLE,"vkCreateInstance"),"vkCreateInstance");
 }
 void instanceFunctions(VkInstance instance){
   vkDestroyInstance=require<PFN_vkDestroyInstance>(gipa(instance,"vkDestroyInstance"),"vkDestroyInstance");
  vkCreateAndroidSurfaceKHR=require<PFN_vkCreateAndroidSurfaceKHR>(gipa(instance,"vkCreateAndroidSurfaceKHR"),"vkCreateAndroidSurfaceKHR");
  vkDestroySurfaceKHR=require<PFN_vkDestroySurfaceKHR>(gipa(instance,"vkDestroySurfaceKHR"),"vkDestroySurfaceKHR");
  vkEnumeratePhysicalDevices=require<PFN_vkEnumeratePhysicalDevices>(gipa(instance,"vkEnumeratePhysicalDevices"),"vkEnumeratePhysicalDevices");
  vkGetPhysicalDeviceFormatProperties=require<PFN_vkGetPhysicalDeviceFormatProperties>(gipa(instance,"vkGetPhysicalDeviceFormatProperties"),"vkGetPhysicalDeviceFormatProperties");
  vkGetPhysicalDeviceMemoryProperties=require<PFN_vkGetPhysicalDeviceMemoryProperties>(gipa(instance,"vkGetPhysicalDeviceMemoryProperties"),"vkGetPhysicalDeviceMemoryProperties");
  vkGetPhysicalDeviceProperties=require<PFN_vkGetPhysicalDeviceProperties>(gipa(instance,"vkGetPhysicalDeviceProperties"),"vkGetPhysicalDeviceProperties");
  vkGetPhysicalDeviceQueueFamilyProperties=require<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(gipa(instance,"vkGetPhysicalDeviceQueueFamilyProperties"),"vkGetPhysicalDeviceQueueFamilyProperties");
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR=require<PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR>(gipa(instance,"vkGetPhysicalDeviceSurfaceCapabilitiesKHR"),"vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
  vkGetPhysicalDeviceSurfaceFormatsKHR=require<PFN_vkGetPhysicalDeviceSurfaceFormatsKHR>(gipa(instance,"vkGetPhysicalDeviceSurfaceFormatsKHR"),"vkGetPhysicalDeviceSurfaceFormatsKHR");
  vkGetPhysicalDeviceSurfaceSupportKHR=require<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(gipa(instance,"vkGetPhysicalDeviceSurfaceSupportKHR"),"vkGetPhysicalDeviceSurfaceSupportKHR");
  vkCreateDevice=require<PFN_vkCreateDevice>(gipa(instance,"vkCreateDevice"),"vkCreateDevice");
   gdpa=require<PFN_vkGetDeviceProcAddr>(gipa(instance,"vkGetDeviceProcAddr"),"vkGetDeviceProcAddr");
 }
 void deviceFunctions(VkDevice device){
   vkDestroyDevice=require<PFN_vkDestroyDevice>(gdpa(device,"vkDestroyDevice"),"vkDestroyDevice");
  vkDeviceWaitIdle=require<PFN_vkDeviceWaitIdle>(gdpa(device,"vkDeviceWaitIdle"),"vkDeviceWaitIdle");
  vkAcquireNextImageKHR=require<PFN_vkAcquireNextImageKHR>(gdpa(device,"vkAcquireNextImageKHR"),"vkAcquireNextImageKHR");
  vkAllocateCommandBuffers=require<PFN_vkAllocateCommandBuffers>(gdpa(device,"vkAllocateCommandBuffers"),"vkAllocateCommandBuffers");
  vkAllocateDescriptorSets=require<PFN_vkAllocateDescriptorSets>(gdpa(device,"vkAllocateDescriptorSets"),"vkAllocateDescriptorSets");
  vkAllocateMemory=require<PFN_vkAllocateMemory>(gdpa(device,"vkAllocateMemory"),"vkAllocateMemory");
  vkBeginCommandBuffer=require<PFN_vkBeginCommandBuffer>(gdpa(device,"vkBeginCommandBuffer"),"vkBeginCommandBuffer");
  vkBindBufferMemory=require<PFN_vkBindBufferMemory>(gdpa(device,"vkBindBufferMemory"),"vkBindBufferMemory");
  vkBindImageMemory=require<PFN_vkBindImageMemory>(gdpa(device,"vkBindImageMemory"),"vkBindImageMemory");
  vkCmdBeginRenderPass=require<PFN_vkCmdBeginRenderPass>(gdpa(device,"vkCmdBeginRenderPass"),"vkCmdBeginRenderPass");
  vkCmdBindDescriptorSets=require<PFN_vkCmdBindDescriptorSets>(gdpa(device,"vkCmdBindDescriptorSets"),"vkCmdBindDescriptorSets");
  vkCmdBindIndexBuffer=require<PFN_vkCmdBindIndexBuffer>(gdpa(device,"vkCmdBindIndexBuffer"),"vkCmdBindIndexBuffer");
  vkCmdBindPipeline=require<PFN_vkCmdBindPipeline>(gdpa(device,"vkCmdBindPipeline"),"vkCmdBindPipeline");
  vkCmdBindVertexBuffers=require<PFN_vkCmdBindVertexBuffers>(gdpa(device,"vkCmdBindVertexBuffers"),"vkCmdBindVertexBuffers");
  vkCmdCopyBufferToImage=require<PFN_vkCmdCopyBufferToImage>(gdpa(device,"vkCmdCopyBufferToImage"),"vkCmdCopyBufferToImage");
  vkCmdCopyImageToBuffer=require<PFN_vkCmdCopyImageToBuffer>(gdpa(device,"vkCmdCopyImageToBuffer"),"vkCmdCopyImageToBuffer");
  vkCmdDispatch=require<PFN_vkCmdDispatch>(gdpa(device,"vkCmdDispatch"),"vkCmdDispatch");
  vkCmdDraw=require<PFN_vkCmdDraw>(gdpa(device,"vkCmdDraw"),"vkCmdDraw");
  vkCmdDrawIndexed=require<PFN_vkCmdDrawIndexed>(gdpa(device,"vkCmdDrawIndexed"),"vkCmdDrawIndexed");
  vkCmdEndRenderPass=require<PFN_vkCmdEndRenderPass>(gdpa(device,"vkCmdEndRenderPass"),"vkCmdEndRenderPass");
  vkCmdPipelineBarrier=require<PFN_vkCmdPipelineBarrier>(gdpa(device,"vkCmdPipelineBarrier"),"vkCmdPipelineBarrier");
  vkCmdPushConstants=require<PFN_vkCmdPushConstants>(gdpa(device,"vkCmdPushConstants"),"vkCmdPushConstants");
  vkCreateBuffer=require<PFN_vkCreateBuffer>(gdpa(device,"vkCreateBuffer"),"vkCreateBuffer");
  vkCreateCommandPool=require<PFN_vkCreateCommandPool>(gdpa(device,"vkCreateCommandPool"),"vkCreateCommandPool");
  vkCreateComputePipelines=require<PFN_vkCreateComputePipelines>(gdpa(device,"vkCreateComputePipelines"),"vkCreateComputePipelines");
  vkCreateDescriptorPool=require<PFN_vkCreateDescriptorPool>(gdpa(device,"vkCreateDescriptorPool"),"vkCreateDescriptorPool");
  vkCreateDescriptorSetLayout=require<PFN_vkCreateDescriptorSetLayout>(gdpa(device,"vkCreateDescriptorSetLayout"),"vkCreateDescriptorSetLayout");
  vkCreateFence=require<PFN_vkCreateFence>(gdpa(device,"vkCreateFence"),"vkCreateFence");
  vkCreateFramebuffer=require<PFN_vkCreateFramebuffer>(gdpa(device,"vkCreateFramebuffer"),"vkCreateFramebuffer");
  vkCreateGraphicsPipelines=require<PFN_vkCreateGraphicsPipelines>(gdpa(device,"vkCreateGraphicsPipelines"),"vkCreateGraphicsPipelines");
  vkCreateImage=require<PFN_vkCreateImage>(gdpa(device,"vkCreateImage"),"vkCreateImage");
  vkCreateImageView=require<PFN_vkCreateImageView>(gdpa(device,"vkCreateImageView"),"vkCreateImageView");
  vkCreatePipelineCache=require<PFN_vkCreatePipelineCache>(gdpa(device,"vkCreatePipelineCache"),"vkCreatePipelineCache");
  vkCreatePipelineLayout=require<PFN_vkCreatePipelineLayout>(gdpa(device,"vkCreatePipelineLayout"),"vkCreatePipelineLayout");
  vkCreateRenderPass=require<PFN_vkCreateRenderPass>(gdpa(device,"vkCreateRenderPass"),"vkCreateRenderPass");
  vkCreateSampler=require<PFN_vkCreateSampler>(gdpa(device,"vkCreateSampler"),"vkCreateSampler");
  vkCreateSemaphore=require<PFN_vkCreateSemaphore>(gdpa(device,"vkCreateSemaphore"),"vkCreateSemaphore");
  vkCreateShaderModule=require<PFN_vkCreateShaderModule>(gdpa(device,"vkCreateShaderModule"),"vkCreateShaderModule");
  vkCreateSwapchainKHR=require<PFN_vkCreateSwapchainKHR>(gdpa(device,"vkCreateSwapchainKHR"),"vkCreateSwapchainKHR");
  vkDestroyBuffer=require<PFN_vkDestroyBuffer>(gdpa(device,"vkDestroyBuffer"),"vkDestroyBuffer");
  vkDestroyCommandPool=require<PFN_vkDestroyCommandPool>(gdpa(device,"vkDestroyCommandPool"),"vkDestroyCommandPool");
  vkDestroyDescriptorPool=require<PFN_vkDestroyDescriptorPool>(gdpa(device,"vkDestroyDescriptorPool"),"vkDestroyDescriptorPool");
  vkDestroyDescriptorSetLayout=require<PFN_vkDestroyDescriptorSetLayout>(gdpa(device,"vkDestroyDescriptorSetLayout"),"vkDestroyDescriptorSetLayout");
  vkDestroyFence=require<PFN_vkDestroyFence>(gdpa(device,"vkDestroyFence"),"vkDestroyFence");
  vkDestroyFramebuffer=require<PFN_vkDestroyFramebuffer>(gdpa(device,"vkDestroyFramebuffer"),"vkDestroyFramebuffer");
  vkDestroyImage=require<PFN_vkDestroyImage>(gdpa(device,"vkDestroyImage"),"vkDestroyImage");
  vkDestroyImageView=require<PFN_vkDestroyImageView>(gdpa(device,"vkDestroyImageView"),"vkDestroyImageView");
  vkDestroyPipeline=require<PFN_vkDestroyPipeline>(gdpa(device,"vkDestroyPipeline"),"vkDestroyPipeline");
  vkDestroyPipelineCache=require<PFN_vkDestroyPipelineCache>(gdpa(device,"vkDestroyPipelineCache"),"vkDestroyPipelineCache");
  vkDestroyPipelineLayout=require<PFN_vkDestroyPipelineLayout>(gdpa(device,"vkDestroyPipelineLayout"),"vkDestroyPipelineLayout");
  vkDestroyRenderPass=require<PFN_vkDestroyRenderPass>(gdpa(device,"vkDestroyRenderPass"),"vkDestroyRenderPass");
  vkDestroySampler=require<PFN_vkDestroySampler>(gdpa(device,"vkDestroySampler"),"vkDestroySampler");
  vkDestroySemaphore=require<PFN_vkDestroySemaphore>(gdpa(device,"vkDestroySemaphore"),"vkDestroySemaphore");
  vkDestroyShaderModule=require<PFN_vkDestroyShaderModule>(gdpa(device,"vkDestroyShaderModule"),"vkDestroyShaderModule");
  vkDestroySwapchainKHR=require<PFN_vkDestroySwapchainKHR>(gdpa(device,"vkDestroySwapchainKHR"),"vkDestroySwapchainKHR");
  vkEndCommandBuffer=require<PFN_vkEndCommandBuffer>(gdpa(device,"vkEndCommandBuffer"),"vkEndCommandBuffer");
  vkFreeMemory=require<PFN_vkFreeMemory>(gdpa(device,"vkFreeMemory"),"vkFreeMemory");
  vkGetBufferMemoryRequirements=require<PFN_vkGetBufferMemoryRequirements>(gdpa(device,"vkGetBufferMemoryRequirements"),"vkGetBufferMemoryRequirements");
  vkGetDeviceQueue=require<PFN_vkGetDeviceQueue>(gdpa(device,"vkGetDeviceQueue"),"vkGetDeviceQueue");
  vkGetImageMemoryRequirements=require<PFN_vkGetImageMemoryRequirements>(gdpa(device,"vkGetImageMemoryRequirements"),"vkGetImageMemoryRequirements");
  vkGetPipelineCacheData=require<PFN_vkGetPipelineCacheData>(gdpa(device,"vkGetPipelineCacheData"),"vkGetPipelineCacheData");
  vkGetSwapchainImagesKHR=require<PFN_vkGetSwapchainImagesKHR>(gdpa(device,"vkGetSwapchainImagesKHR"),"vkGetSwapchainImagesKHR");
  vkMapMemory=require<PFN_vkMapMemory>(gdpa(device,"vkMapMemory"),"vkMapMemory");
  vkQueuePresentKHR=require<PFN_vkQueuePresentKHR>(gdpa(device,"vkQueuePresentKHR"),"vkQueuePresentKHR");
  vkQueueSubmit=require<PFN_vkQueueSubmit>(gdpa(device,"vkQueueSubmit"),"vkQueueSubmit");
  vkQueueWaitIdle=require<PFN_vkQueueWaitIdle>(gdpa(device,"vkQueueWaitIdle"),"vkQueueWaitIdle");
  vkResetCommandBuffer=require<PFN_vkResetCommandBuffer>(gdpa(device,"vkResetCommandBuffer"),"vkResetCommandBuffer");
  vkResetFences=require<PFN_vkResetFences>(gdpa(device,"vkResetFences"),"vkResetFences");
  vkUnmapMemory=require<PFN_vkUnmapMemory>(gdpa(device,"vkUnmapMemory"),"vkUnmapMemory");
  vkUpdateDescriptorSets=require<PFN_vkUpdateDescriptorSets>(gdpa(device,"vkUpdateDescriptorSets"),"vkUpdateDescriptorSets");
  vkWaitForFences=require<PFN_vkWaitForFences>(gdpa(device,"vkWaitForFences"),"vkWaitForFences");
 }
};
}
