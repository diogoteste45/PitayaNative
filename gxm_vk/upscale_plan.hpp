#pragma once
#include <cstdint>
#include <optional>
namespace pitaya {
struct ComputeExtent { uint32_t width,height; };
struct UpscalePlan {
    ComputeExtent input,output,groups;
    uint64_t intermediateBytes;
};
// Preparation only; not wired to a Vulkan queue or user profile.
// Intermediate and output require separate RGBA8 storage images.
inline std::optional<UpscalePlan> plan_upscale(ComputeExtent in,ComputeExtent out,uint32_t maxDimension,uint32_t maxGroupX,uint32_t maxGroupY) {
    if(!in.width||!in.height||!out.width||!out.height||in.width>out.width||in.height>out.height||
       out.width>maxDimension||out.height>maxDimension) return {};
    uint32_t gx=out.width/8+(out.width%8!=0),gy=out.height/8+(out.height%8!=0);
    if(gx>maxGroupX||gy>maxGroupY) return {};
    const uint64_t pixels=uint64_t(out.width)*out.height;
    if(pixels>UINT64_MAX/4) return {};
    return UpscalePlan{in,out,{gx,gy},pixels*4};
}
}
