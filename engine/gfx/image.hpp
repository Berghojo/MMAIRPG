#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mm {

struct DecodedImage {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;
};

bool writePng(const std::string& path, int width, int height, const std::vector<uint8_t>& rgba);
bool decodePng(const uint8_t* data, size_t size, DecodedImage& out);
bool loadPngFile(const std::string& path, DecodedImage& out);

}  // namespace mm
