#pragma once
#include "runtime.hpp"
#include <memory>
namespace pitaya::hle {
class Audio {
 struct Impl;
 std::unique_ptr<Impl> p;
public:
 Audio();
 ~Audio();
 int32_t open(uint32_t type,uint32_t frames,uint32_t rate,uint32_t mode);
 int32_t output(Memory& mem,uint32_t id,uint32_t address);
 int32_t release(uint32_t id);
 // Last accepted PCM buffer for original fixture verification, not a recording API.
 std::vector<int16_t> samples() const;
};
}
