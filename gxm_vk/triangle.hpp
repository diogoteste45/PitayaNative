#pragma once
#include <android/native_window.h>
#include <memory>
#include <filesystem>
#include <vector>
#include <span>
#include <cstdint>
#include <string>
#include "draw.hpp"
namespace pitaya::vk {
class Triangle {
  struct Impl;
  std::unique_ptr<Impl> p;
public:
  explicit Triangle(ANativeWindow* window,const std::filesystem::path& cache={},const std::filesystem::path& driver={});
  Triangle(ANativeWindow* window,const std::filesystem::path& cache,uint32_t width,uint32_t height,std::vector<uint8_t> pixels,bool diagnostic=false,bool fsr=false,const std::filesystem::path& driver={});
  Triangle(ANativeWindow* window,const std::filesystem::path& cache,gxm::Draw draw,const std::filesystem::path& driver={},bool fsr=false);
  ~Triangle();
  void draw();
  void update_pixels(std::span<const uint8_t> rgba);
  unsigned fsr_reference_error()const;
  bool verify_solid(unsigned channel)const;
  void set_matrix(const std::array<float,16>& matrix);
  std::vector<uint8_t> pixels() const;
  std::string device_info() const;
  std::string performance_info() const;
  bool verify_quad() const;
  bool verify_cube(unsigned channel=0) const;
};
}
