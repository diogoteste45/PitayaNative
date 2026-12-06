#pragma once
#include <android/native_window.h>
#include <memory>
namespace pitaya::vk {
class Triangle {
  struct Impl;
  std::unique_ptr<Impl> p;
public:
  explicit Triangle(ANativeWindow* window);
  ~Triangle();
  void draw();
};
}
