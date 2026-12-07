#pragma once
#include <vector>
#include <cstdint>
namespace pitaya::gxm {
struct Draw {
 std::vector<uint32_t> vs,fs;
 std::vector<float> vertices;
 std::vector<uint16_t> indices;
 uint32_t width=0,height=0;
 bool queued=false;
};
}
