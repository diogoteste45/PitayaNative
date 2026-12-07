#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
namespace pitaya::engine {
std::string initialize(const std::filesystem::path& logPath);
std::filesystem::path cache_path();
struct GuestFrame {uint32_t width=0,height=0;std::vector<uint8_t> rgba;};
#ifdef __ANDROID__
bool has_sdk_guest();
void request_sdk(bool enabled);
bool take_sdk_request();
GuestFrame run_sdk_frame();
#endif
void log(const std::string& message);
std::string prepare(const std::filesystem::path& input,const std::filesystem::path& output);
}
