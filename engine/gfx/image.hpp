#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace mm {

/** Minimal dependency-free PNG writer (RGBA8, stored deflate blocks). */
bool writePng(const std::string& path, int width, int height, const std::vector<uint8_t>& rgba);

}  // namespace mm
