#pragma once
#include <filesystem>
#include <string>
namespace pitaya::engine {
std::string initialize(const std::filesystem::path& logPath);
std::filesystem::path cache_path();
void log(const std::string& message);
std::string prepare(const std::filesystem::path& input,const std::filesystem::path& output);
}
