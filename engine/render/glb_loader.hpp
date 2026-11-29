#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "engine/render/mesh.hpp"

namespace mm {

bool parseGlb(const uint8_t* data, size_t size, MeshData& out, std::string* err = nullptr);
bool loadGlbFile(const std::string& path, MeshData& out, std::string* err = nullptr);

}
