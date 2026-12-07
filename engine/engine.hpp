#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
#include "../gxm_vk/draw.hpp"
namespace pitaya::engine {
std::string initialize(const std::filesystem::path& logPath);
std::filesystem::path cache_path();
struct GuestFrame {uint32_t width=0,height=0;std::vector<uint8_t> rgba;gxm::Draw draw;std::vector<gxm::Draw> frames;};
#ifdef __ANDROID__
bool has_sdk_guest();
bool run_watchdog_probe();
void request_sdk(int mode);
void set_sdk_input(uint32_t bits);
uint32_t sdk_input();
int take_sdk_request();
void request_driver(std::filesystem::path path);
std::filesystem::path take_driver_request();
GuestFrame run_sdk_frame(int mode);
#endif
void log(const std::string& message);
std::string diagnostic_snapshot(unsigned kind);
std::string prepare(const std::filesystem::path& input,const std::filesystem::path& output);
}
