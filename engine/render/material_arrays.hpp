#pragma once
#include <string>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/render/texgen.hpp"

namespace mm {

/**
 * GPU material layers as three 2D texture arrays:
 *   albedo  sRGB rgb + roughness (opaque) | opacity (cutout)   binding 1 (terrain) / 3 (vegetation)
 *   normal  tangent-space xy (z is reconstructed)              binding 2 / 4
 *   aux     ambient occlusion, height                          binding 8 / 9
 */
struct MaterialArrays {
    GpuTexture albedo, normal, aux;
    int size = 0, layers = 0;
    bool compressed = false;
    size_t bytes = 0;  // GPU memory of all three arrays incl. mips
};

/**
 * Loads `<dir>/<prefix>_{albedo,normal,aux}.dds` written by mm_texbake. `skipMips` drops that many of the
 * largest levels (halves the resolution each, for low-memory presets).
 */
bool loadMaterialArrays(const std::string& dir, const std::string& prefix, int expectedLayers, int skipMips, MaterialArrays& out,
                        std::string& error);

/**
 * Loads one DDS array with `skipMips` as above: BC7 colour (e.g. the human skin detail layers) or, with
 * `normalMap`, a BC5 tangent-space normal array (mm_texbake --rgba-normal).
 */
bool loadTextureArray(const std::string& path, int skipMips, GpuTexture& out, int& layers, std::string& error, bool normalMap = false);

/** Uncompressed upload of layers generated at runtime (fallback when no baked textures are found). */
MaterialArrays uploadMaterialArrays(const std::vector<MaterialPixels>& layers);

}  // namespace mm
