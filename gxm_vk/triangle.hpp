#pragma once
#include <android/native_window.h>
#include <memory>
#include <filesystem>
namespace pitaya::vk {
class Triangle {
  struct Impl;
  std::unique_ptr<Impl> p;
public:
  explicit Triangle(ANativeWindow* window,const std::filesystem::path& cache={});
  ~Triangle();
  void draw();
};
}
