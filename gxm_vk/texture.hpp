#pragma once
#include <cstdint>
#include <cstddef>
#include <span>
#include <vector>
namespace pitaya::gxm {
enum class Layout { Linear, Swizzled, Tiled };
struct TextureDesc { uint32_t width,height,format; Layout layout; };
size_t texture_bytes(TextureDesc desc);
// Float RGBA preserves values outside [0,1] for floating point formats.
std::vector<float> decode_texture(TextureDesc desc,std::span<const uint8_t> bytes);
}
