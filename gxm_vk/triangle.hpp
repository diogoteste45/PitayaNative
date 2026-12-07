#pragma once
#include <android/native_window.h>
#include <memory>
#include <filesystem>
#include <vector>
#include <cstdint>
namespace pitaya::vk {
class Triangle {
  struct Impl;
  std::unique_ptr<Impl> p;
public:
  explicit Triangle(ANativeWindow* window,const std::filesystem::path& cache={});
  Triangle(ANativeWindow* window,const std::filesystem::path& cache,uint32_t width,uint32_t height,std::vector<uint8_t> pixels);
  ~Triangle();
  void draw();
};
}
