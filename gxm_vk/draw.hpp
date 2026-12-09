#pragma once
#include <vector>
#include <array>
#include <cstdint>
#include <optional>
namespace pitaya::gxm {
struct Blend {
 uint8_t mask=15,colorFunc=0,alphaFunc=0,colorSrc=1,colorDst=0,alphaSrc=1,alphaDst=0;
};
inline std::optional<Blend> decode_blend(uint32_t raw){
 Blend s{uint8_t(raw&255),uint8_t((raw>>8)&15),uint8_t((raw>>12)&15),
   uint8_t((raw>>16)&15),uint8_t((raw>>20)&15),uint8_t((raw>>24)&15),uint8_t(raw>>28)};
 if(s.mask>15||s.colorFunc>5||s.alphaFunc>5||s.colorSrc>10||s.colorDst>9||
    s.alphaSrc>9||s.alphaDst>9)return {};
 return s;
}
struct Draw {
 std::vector<uint32_t> vs,fs;
 std::vector<float> vertices;
 std::vector<uint16_t> indices;
 uint32_t width=0,height=0;
 bool queued=false;
 uint32_t stride=16,texWidth=0,texHeight=0,minFilter=0,magFilter=0,uAddr=2,vAddr=2;
 std::vector<uint8_t> texRgba;
 bool depthEnabled=false,depthWrite=true;
 uint32_t depthCompare=1;
 float clearDepth=1.f;
 bool matrixEnabled=false;
 std::array<float,16> matrix{};
 Blend blend{};
 uint32_t fragmentUniformBytes=0;
 std::array<float,16> fragmentUniform{};
 struct AdditionalTexture {uint32_t width=0,height=0,minFilter=0,magFilter=0,uAddr=2,vAddr=2;std::vector<uint8_t> rgba;};
 AdditionalTexture texture1;
 bool offsetVertex=false;std::array<float,4> vertexOffsetUniform{};
};
}
