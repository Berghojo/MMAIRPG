#include "engine/render/material_arrays.hpp"

#include <algorithm>

#include "engine/render/texcodec.hpp"

namespace mm {
namespace {

gl::GLenum glFormat(uint32_t dxgi) {
    switch (dxgi) {
        case tex::DXGI_BC7_UNORM_SRGB: return gl::COMPRESSED_SRGB_ALPHA_BPTC_UNORM;
        case tex::DXGI_BC7_UNORM: return gl::COMPRESSED_RGBA_BPTC_UNORM;
        case tex::DXGI_BC5_UNORM: return gl::COMPRESSED_RG_RGTC2;
        default: return 0;
    }
}

TextureDesc layerDesc(int size, int layers, int levels, gl::GLenum format) {
    TextureDesc d;
    d.width = d.height = size;
    d.layers = layers;
    d.levels = levels;
    d.format = format;
    d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    d.wrap = gl::REPEAT;
    d.anisotropy = 8;
    return d;
}

}  // namespace

bool loadMaterialArrays(const std::string& dir, const std::string& prefix, int expectedLayers, int skipMips, MaterialArrays& out,
                        std::string& error) {
    const char* parts[3] = {"albedo", "normal", "aux"};
    tex::DdsTexture dds[3];
    for (int i = 0; i < 3; ++i)
        if (!tex::readDds(dir + "/" + prefix + "_" + parts[i] + ".dds", dds[i], error)) return false;
    const tex::DdsTexture& a = dds[0];
    for (const tex::DdsTexture& t : dds)
        if (t.width != a.width || t.height != a.height || t.layers != a.layers || t.mips != a.mips || t.width != t.height) {
            error = prefix + ": Texturdateien passen nicht zusammen";
            return false;
        }
    if (a.layers != expectedLayers) {
        error = prefix + ": " + std::to_string(a.layers) + " Ebenen statt " + std::to_string(expectedLayers) + " (Texturen neu backen)";
        return false;
    }
    if (dds[0].format != tex::DXGI_BC7_UNORM_SRGB || dds[1].format != tex::DXGI_BC5_UNORM || dds[2].format != tex::DXGI_BC5_UNORM) {
        error = prefix + ": unerwartete Texturformate";
        return false;
    }
    const int skip = std::clamp(skipMips, 0, std::max(0, a.mips - 3));  // keep at least 4x4
    MaterialArrays m;
    m.size = a.mipWidth(skip);
    m.layers = a.layers;
    m.compressed = true;
    GpuTexture* targets[3] = {&m.albedo, &m.normal, &m.aux};
    for (int i = 0; i < 3; ++i) {
        const gl::GLenum fmt = glFormat(dds[i].format);
        *targets[i] = GpuTexture(layerDesc(m.size, m.layers, a.mips - skip, fmt));
        for (int l = 0; l < a.layers; ++l)
            for (int mip = skip; mip < a.mips; ++mip) {
                const size_t bytes = dds[i].levelSize(mip);
                gl::CompressedTextureSubImage3D(targets[i]->id(), mip - skip, 0, 0, l, dds[i].mipWidth(mip), dds[i].mipHeight(mip), 1, fmt,
                                                gl::GLsizei(bytes), dds[i].data.data() + dds[i].offset(l, mip));
                m.bytes += bytes;
            }
    }
    out = std::move(m);
    return true;
}

bool loadTextureArray(const std::string& path, int skipMips, GpuTexture& out, int& layers, std::string& error, bool normalMap) {
    tex::DdsTexture d;
    if (!tex::readDds(path, d, error)) return false;
    const gl::GLenum fmt = glFormat(d.format);
    if (fmt == 0 || (d.format == tex::DXGI_BC5_UNORM) != normalMap || d.width != d.height) {
        error = path + ": unerwartetes Texturformat";
        return false;
    }
    const int skip = std::clamp(skipMips, 0, std::max(0, d.mips - 3));
    GpuTexture t(layerDesc(d.mipWidth(skip), d.layers, d.mips - skip, fmt));
    for (int l = 0; l < d.layers; ++l)
        for (int mip = skip; mip < d.mips; ++mip)
            gl::CompressedTextureSubImage3D(t.id(), mip - skip, 0, 0, l, d.mipWidth(mip), d.mipHeight(mip), 1, fmt, gl::GLsizei(d.levelSize(mip)),
                                            d.data.data() + d.offset(l, mip));
    out = std::move(t);
    layers = d.layers;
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
