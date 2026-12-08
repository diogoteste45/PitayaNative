#pragma once
#include <vulkan/vulkan.h>
#include <string>
namespace pitaya::vk {
struct ProbeResult {std::string status,performance;};
ProbeResult offscreen_probe(VkPhysicalDevice physical);
}
