#include "engine/render/material_arrays.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

#include "engine/render/scan_material.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/render/texture_stream.hpp"

namespace mm {
namespace {

TextureDesc layerDesc(int size, int layers, int levels, gl::GLenum format) {
    TextureDesc d;
    d.width = d.height = size;
    d.layers = layers;
    d.levels = levels;
    d.format = format;
    d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    d.wrap = gl::REPEAT;
    d.anisotropy = materialAnisotropy();
    return d;
}

}  // namespace

float materialAnisotropy() {
    static const float a = std::min(16.0f, maxAnisotropy());
    return a;
}

texbudget::SetInfo TextureSet::budgetInfo(int priority, int minSize) const {
    texbudget::SetInfo s;
    s.size = size();
    s.priority = priority;
    s.minSize = minSize;
    if (headers.empty()) return s;
    s.levelBytes.assign(size_t(headers[0].mips), 0);
    for (const tex::DdsTexture& h : headers)
        for (int m = 0; m < h.mips && m < headers[0].mips; ++m) s.levelBytes[size_t(m)] += h.levelSize(m) * size_t(h.layers);
    return s;
}

bool probeMaterialArrays(const std::string& dir, const std::string& prefix, int expectedLayers, TextureSet& out, std::string& error) {
    const char* parts[3] = {"albedo", "normal", "aux"};
    TextureSet set;
    set.name = prefix;
    set.headers.resize(3);
    for (int i = 0; i < 3; ++i) {
        set.paths.push_back(dir + "/" + prefix + "_" + parts[i] + ".dds");
        if (!tex::readDdsHeader(set.paths.back(), set.headers[size_t(i)], error)) return false;
    }
    const tex::DdsTexture& a = set.headers[0];
    for (const tex::DdsTexture& t : set.headers)
        if (t.width != a.width || t.height != a.height || t.layers != a.layers || t.mips != a.mips || t.width != t.height) {
            error = prefix + ": Texturdateien passen nicht zusammen";
            return false;
        }
    if (a.layers != expectedLayers) {
        error = prefix + ": " + std::to_string(a.layers) + " Ebenen statt " + std::to_string(expectedLayers) + " (Texturen neu backen)";
        return false;
    }
    if (set.headers[0].format != tex::DXGI_BC7_UNORM_SRGB || set.headers[1].format != tex::DXGI_BC5_UNORM ||
        set.headers[2].format != tex::DXGI_BC5_UNORM) {
        error = prefix + ": unerwartete Texturformate";
        return false;
    }
    out = std::move(set);
    return true;
}

bool probeTextureArray(const std::string& path, bool normalMap, TextureSet& out, std::string& error) {
    TextureSet set;
    set.name = path.substr(path.find_last_of('/') + 1);
    set.paths = {path};
    set.headers.resize(1);
    if (!tex::readDdsHeader(path, set.headers[0], error)) return false;
    const tex::DdsTexture& d = set.headers[0];
    if ((d.format == tex::DXGI_BC5_UNORM) != normalMap || d.width != d.height) {
        error = path + ": unerwartetes Texturformat";
        return false;
    }
    out = std::move(set);
    return true;
}

bool openMaterialArrays(TextureStreamer& streamer, const TextureSet& set, int skip, int priority, MaterialArrays& out, std::string& error) {
    if (set.headers.size() != 3) {
        error = set.name + ": kein Materialsatz";
        return false;
    }
    MaterialArrays m;
    GpuTexture* targets[3] = {&m.albedo, &m.normal, &m.aux};
    const size_t before = streamer.allocatedBytes();
    for (size_t i = 0; i < 3; ++i)
        if (!streamer.open(set.paths[i], set.headers[i], skip, priority, i == 2 ? std::min(4.0f, materialAnisotropy()) : materialAnisotropy(),
                           *targets[i], error))  // aux (ao, height) is low frequency: 4x anisotropy is plenty
            return false;
    m.size = m.albedo.desc().width;
    m.layers = set.headers[0].layers;
    m.compressed = true;
    m.bytes = streamer.allocatedBytes() - before;
    const std::string& albedoPath = set.paths[0];
    const std::string albedoSuffix = "_albedo.dds";
    if (albedoPath.size() > albedoSuffix.size() && albedoPath.ends_with(albedoSuffix)) {
        std::ifstream tiles(albedoPath.substr(0, albedoPath.size() - albedoSuffix.size()) + "_tiles.txt");
        m.tileMetres = scan::readTileSizes(tiles);
    }
    out = std::move(m);
    return true;
}

bool openTextureArray(TextureStreamer& streamer, const TextureSet& set, int skip, int priority, GpuTexture& out, int& layers,
                      std::string& error) {
    if (set.headers.size() != 1 || !streamer.open(set.paths[0], set.headers[0], skip, priority, materialAnisotropy(), out, error)) {
        if (error.empty()) error = set.name + ": keine einzelne Textur";
        return false;
    }
    layers = set.headers[0].layers;
    return true;
}

MaterialArrays uploadMaterialArrays(const std::vector<MaterialPixels>& layers) {
    MaterialArrays m;
    if (layers.empty()) return m;
    m.size = layers[0].size;
    m.layers = int(layers.size());
    m.albedo = GpuTexture(layerDesc(m.size, m.layers, 0, gl::SRGB8_ALPHA8));
    m.normal = GpuTexture(layerDesc(m.size, m.layers, 0, gl::RG8));
    m.aux = GpuTexture(layerDesc(m.size, m.layers, 0, gl::RG8));
    const size_t n = size_t(m.size) * size_t(m.size);
    std::vector<uint8_t> nrm(n * 2), aux(n * 2);
    for (size_t l = 0; l < layers.size(); ++l) {
        const MaterialPixels& p = layers[l];
        for (size_t i = 0; i < n; ++i) {
            nrm[i * 2] = p.normal[i * 4];
            nrm[i * 2 + 1] = p.normal[i * 4 + 1];
            aux[i * 2] = p.normal[i * 4 + 2];
            aux[i * 2 + 1] = p.normal[i * 4 + 3];
        }
        m.albedo.upload(0, int(l), gl::RGBA, gl::UNSIGNED_BYTE, p.albedo.data());
        m.normal.upload(0, int(l), gl::RG, gl::UNSIGNED_BYTE, nrm.data());
        m.aux.upload(0, int(l), gl::RG, gl::UNSIGNED_BYTE, aux.data());
    }
    m.albedo.generateMips();
    m.normal.generateMips();
    m.aux.generateMips();
    m.bytes = n * size_t(m.layers) * (4 + 2 + 2) * 4 / 3;
    return m;
}

}  // namespace mm
