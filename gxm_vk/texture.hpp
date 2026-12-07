#pragma once
#include <cstdint>
#include <array>
#include <cstddef>
#include <span>
#include <vector>
namespace pitaya::gxm {
enum class Layout { Linear, Swizzled, Tiled };
struct TextureDesc { uint32_t width,height,format; Layout layout; };
// Original 16-byte Vita texture control words; only base-level layouts supported.
std::array<uint32_t,4> texture_words(TextureDesc desc,uint32_t data);
TextureDesc texture_desc(std::array<uint32_t,4> words);
size_t texture_bytes(TextureDesc desc);
// Float RGBA preserves values outside [0,1] for floating point formats.
std::vector<float> decode_texture(TextureDesc desc,std::span<const uint8_t> bytes);
}
