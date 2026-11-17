#pragma once
#include <string>
#include <vector>

#include "engine/gfx/gpu.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/render/texgen.hpp"
#include "engine/render/texture_budget.hpp"

namespace mm {
class TextureStreamer;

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
    /** Real-world tile size per layer in metres from `<prefix>_tiles.txt` (scans); 0 = the shader's default. */
    float tileMetres[16] = {};
};

/** Headers of the DDS files of one texture set (no texel data yet): what the VRAM budget is computed from. */
struct TextureSet {
    std::string name;
    std::vector<std::string> paths;
    std::vector<tex::DdsTexture> headers;
    int size() const { return headers.empty() ? 0 : headers[0].width; }
    /** Bytes per mip level over all files and layers, for texbudget::chooseSkips. */
    texbudget::SetInfo budgetInfo(int priority, int minSize = 256) const;
};

/** Finds `<dir>/<prefix>_{albedo,normal,aux}.dds` (mm_texbake) and checks formats, sizes and layer count. */
bool probeMaterialArrays(const std::string& dir, const std::string& prefix, int expectedLayers, TextureSet& out, std::string& error);
/** One DDS array: BC7 colour or, with `normalMap`, BC5 tangent-space normals. */
bool probeTextureArray(const std::string& path, bool normalMap, TextureSet& out, std::string& error);

/** Anisotropy used for material textures: 16x where the driver allows it. */
float materialAnisotropy();

/**
 * Creates the arrays of a probed set without their `skip` largest levels; the mip tail is resident on return,
 * larger levels arrive through `streamer` over the next frames.
 */
bool openMaterialArrays(TextureStreamer& streamer, const TextureSet& set, int skip, int priority, MaterialArrays& out, std::string& error);
bool openTextureArray(TextureStreamer& streamer, const TextureSet& set, int skip, int priority, GpuTexture& out, int& layers,
                      std::string& error);

/** Uncompressed upload of layers generated at runtime (fallback when no baked textures are found). */
MaterialArrays uploadMaterialArrays(const std::vector<MaterialPixels>& layers);

}  // namespace mm
