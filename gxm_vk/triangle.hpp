#pragma once
#include <android/native_window.h>
#include <memory>
#include <filesystem>
#include <vector>
#include <cstdint>
#include <string>
#include "draw.hpp"
namespace pitaya::vk {
class Triangle {
  struct Impl;
  std::unique_ptr<Impl> p;
public:
  explicit Triangle(ANativeWindow* window,const std::filesystem::path& cache={});
  Triangle(ANativeWindow* window,const std::filesystem::path& cache,uint32_t width,uint32_t height,std::vector<uint8_t> pixels);
  Triangle(ANativeWindow* window,const std::filesystem::path& cache,gxm::Draw draw);
  ~Triangle();
  void draw();
  void set_matrix(const std::array<float,16>& matrix);
  std::vector<uint8_t> pixels() const;
  std::string device_info() const;
  bool verify_quad() const;
  bool verify_cube() const;
};
}
