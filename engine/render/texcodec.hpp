#pragma once
// Block compression (BC7 / BC4 / BC5) and a DDS container for texture arrays. GPU-free: used by the
// offline texture baker, the loader and the tests.
//
// BC7 and BC5 are core in OpenGL 4.2+ (BPTC / RGTC), so baked textures work on every GL 4.5 GPU,
// including old Intel iGPUs, at 1 byte per texel instead of 4 (and ~4x less sampling bandwidth).
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mm {
class JobSystem;

namespace tex {

/** DXGI format codes used in DDS DX10 headers. */
enum DxgiFormat : uint32_t {
    DXGI_BC5_UNORM = 83,
    DXGI_BC7_UNORM = 98,
    DXGI_BC7_UNORM_SRGB = 99,
};

/**
 * Encodes one 4x4 RGBA8 block (row-major, 64 bytes) as BC7. Mode 6 (single subset, joint RGBA, 4-bit indices)
 * first; blocks it cannot represent within ~1 level RMS also try modes 5 and 4 (separate colour and alpha
 * indices), which win where alpha (roughness) varies independently of the colour. The 2-subset modes are not
 * searched: modes 0-3 force alpha to 255 and mode 7's 5-bit endpoints lose on photographic gradients.
 */
void encodeBC7(const uint8_t rgba[64], uint8_t out[16]);
/** Decodes a BC7 block of modes 4, 5 and 6 (what encodeBC7 writes); returns false for other modes. */
bool decodeBC7(const uint8_t in[16], uint8_t rgba[64]);
/** BC7 mode of a block (0..7, -1 = reserved). */
int bc7Mode(const uint8_t in[16]);
/** One channel, 4x4 block (16 bytes) -> 8 bytes. */
void encodeBC4(const uint8_t v[16], uint8_t out[8]);
void decodeBC4(const uint8_t in[8], uint8_t v[16]);

/** Compresses a w x h image (any size; partial edge blocks are padded by clamping). */
std::vector<uint8_t> compressBC7(const uint8_t* rgba, int w, int h, JobSystem* jobs = nullptr);
/** `rg` holds two interleaved channels per texel. */
std::vector<uint8_t> compressBC5(const uint8_t* rg, int w, int h, JobSystem* jobs = nullptr);

constexpr int blockBytes(uint32_t /*dxgi: all supported formats use 16-byte blocks*/) { return 16; }
inline size_t levelBytes(uint32_t fmt, int w, int h) {
    return size_t((w + 3) / 4) * size_t((h + 3) / 4) * size_t(blockBytes(fmt));
}

/** A block-compressed 2D texture array with a full or partial mip chain, as stored in DDS. */
struct DdsTexture {
    uint32_t format = DXGI_BC7_UNORM_SRGB;
    int width = 0, height = 0, layers = 1, mips = 1;
    std::vector<uint8_t> data;  // layer-major: for each layer, mip 0..mips-1

    int mipWidth(int mip) const { return width >> mip > 0 ? width >> mip : 1; }
    int mipHeight(int mip) const { return height >> mip > 0 ? height >> mip : 1; }
    size_t levelSize(int mip) const { return levelBytes(format, mipWidth(mip), mipHeight(mip)); }
    size_t layerSize() const;
    size_t offset(int layer, int mip) const;
};

bool writeDds(const std::string& path, const DdsTexture& t);
/** Byte offset of the texel data in files written by writeDds (magic + header + DX10 header). */
constexpr size_t DDS_DATA_OFFSET = 4 + 124 + 20;
/** Reads and validates only the header (format, size, layers, mips; `data` stays empty) and checks the file
 *  is long enough. Used by the streaming loader, which reads individual levels at DDS_DATA_OFFSET + offset(). */
bool readDdsHeader(const std::string& path, DdsTexture& t, std::string& error);
/** Reads files written by writeDds (DX10 header, 2D (array), BC5/BC7). On failure sets `error`. */
bool readDds(const std::string& path, DdsTexture& t, std::string& error);

/**
 * BC7 sRGB texture array with a full mip chain from square RGBA8 layers (`rgba` holds `layers` images of
 * size x size, rgb sRGB, alpha linear). Mips are 2x2 box filtered in linear light.
 */
DdsTexture bakeBC7Array(const uint8_t* rgba, int size, int layers, JobSystem* jobs = nullptr);

/**
 * BC5 tangent-space normal array (xy, z is reconstructed in the shader) with a full mip chain from square
 * RGBA8 layers (rgb = normal * 0.5 + 0.5, alpha ignored). Each mip averages the decoded normals of 2x2
 * texels of the level above and renormalises the result, so flat regions stay exactly flat.
 */
DdsTexture bakeBC5NormalArray(const uint8_t* rgba, int size, int layers, JobSystem* jobs = nullptr);

DdsTexture bakeBC5MaskArray(const uint8_t* rgba, int size, int layers, JobSystem* jobs = nullptr);

}  // namespace tex
}  // namespace mm
