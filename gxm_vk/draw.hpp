#pragma once
#include <vector>
#include <array>
#include <cstdint>
namespace pitaya::gxm {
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
};
}
