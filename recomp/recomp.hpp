#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace pitaya {
struct Segment { uint32_t va, offset, size; };
struct Image { std::vector<uint8_t> bytes; std::vector<Segment> executable; uint32_t entry; };
Image load_elf(std::vector<uint8_t> bytes);
Image load_file(const std::filesystem::path& file);
std::string lift_leaf(const Image& image, uint32_t address);
void generate(const Image& image, const std::filesystem::path& dir);
}
