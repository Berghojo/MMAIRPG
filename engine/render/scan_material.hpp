#pragma once
// Photo-scanned material layers (tools/fetch_textures.py -> "MMSC" raw planes -> mm_texbake --scans). GPU-free.
//
// MMSC v1 (little endian): "MMSC", u32 version = 1, u32 size (power of two), u32 flags (bit 0: normal map in
// DirectX convention, green = -Y), f32 real-world tile size in metres (0 = unknown), then size*size planes: albedo rgb (sRGB), roughness, normal rgb
// (n * 0.5 + 0.5), ambient occlusion, height. The Python side only decodes the images; every conversion that
// matters for shading (normal convention, height range) happens here so the tests cover it.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/render/texgen.hpp"

namespace mm::scan {

struct ScanLayer {
    int size = 0;
    bool normalDirectX = false;
    float tileMetres = 0;
    std::vector<uint8_t> albedo;  // rgb, sRGB
    std::vector<uint8_t> rough;
    std::vector<uint8_t> normal;  // rgb
    std::vector<uint8_t> ao, height;
};

bool readScanLayer(const std::string& path, ScanLayer& out, std::string& error);
bool writeScanLayer(const std::string& path, const ScanLayer& l);

/** DirectX tangent-space normals (green = -Y, "Y down") to the OpenGL convention we sample (+Y up, matching
 *  the V direction of the UVs): only the green channel flips. */
void directXToOpenGL(std::vector<uint8_t>& rgbNormals);

/**
 * Full-precision field for bakeMaterialArrays: linear albedo, roughness in alpha, unit OpenGL normals, AO, and
 * height stretched so its 1st..99th percentile spans [0, 1] (the terrain's height blending compares heights
 * of different layers, so every layer must use the whole range).
 */
MaterialField toField(const ScanLayer& l);

/**
 * Art-direction calibration: scales the scan's linear albedo per channel so its mean moves towards the mean of
 * `reference` (the procedural recipe it replaces), by `strength` in [0, 1]. The scan keeps its detail and
 * contrast; the world keeps its palette (grass blades, distant terrain and fog were tuned to the recipes).
 * Returns the applied per-channel gains.
 */
std::array<float, 3> matchAlbedoMean(MaterialField& scan, const MaterialField& reference, float strength);

/**
 * Turns a scan into a modulation layer (MaterialSpec::modulation, e.g. character relief) like the recipe
 * `reference` it replaces: the albedo is scaled per channel to the recipe's mean multiplier (only the scan's
 * relative variation survives, desaturated to a fifth of its chroma; the slot palette keeps the colour), roughness becomes an offset around 0.5
 * (deviation from the scan's mean x `roughGain`). Height, normals and AO are kept.
 */
void toModulation(MaterialField& scan, const MaterialField& reference, float roughGain);

}  // namespace mm::scan
