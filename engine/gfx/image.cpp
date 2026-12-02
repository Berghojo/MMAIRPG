#include "engine/gfx/image.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>

namespace mm {
namespace {

uint32_t crc32(const uint8_t* data, size_t n, uint32_t crc = 0) {
    static const auto table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xedb88320u ^ (c >> 1)) : (c >> 1);
            t[i] = c;
        }
        return t;
    }();
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ data[i]) & 255u] ^ (crc >> 8);
    return ~crc;
}

void put32(std::vector<uint8_t>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(uint8_t(x >> s));
}

uint32_t getU32BE(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

void chunk(std::ofstream& f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> buf;
    put32(buf, uint32_t(data.size()));
    buf.insert(buf.end(), type, type + 4);
    buf.insert(buf.end(), data.begin(), data.end());
    put32(buf, crc32(buf.data() + 4, buf.size() - 4));
    f.write(reinterpret_cast<const char*>(buf.data()), std::streamsize(buf.size()));
}

struct BitReader {
    const uint8_t* data = nullptr;
    size_t size = 0;
    size_t bytePos = 0;
    uint32_t bitBuf = 0;
    int bitCount = 0;

    bool ensure(int n) {
        while (bitCount < n) {
            if (bytePos >= size) return false;
            bitBuf |= uint32_t(data[bytePos++]) << bitCount;
            bitCount += 8;
        }
        return true;
    }
    bool readBits(int n, uint32_t& out) {
        if (n == 0) {
            out = 0;
            return true;
        }
        if (!ensure(n)) return false;
        out = bitBuf & ((1u << n) - 1u);
        bitBuf >>= n;
        bitCount -= n;
        return true;
    }
    void alignByte() {
        const int drop = bitCount & 7;
        bitBuf >>= drop;
        bitCount -= drop;
    }
    bool readBytes(uint8_t* dst, size_t n) {
        alignByte();
        for (size_t i = 0; i < n; ++i) {
            uint32_t b = 0;
            if (!readBits(8, b)) return false;
            dst[i] = uint8_t(b);
        }
        return true;
    }
};

struct HuffTree {
    static constexpr int MAX_BITS = 15;
    std::array<int, MAX_BITS + 1> count{};
    std::array<int, MAX_BITS + 1> firstCode{};
    std::array<int, MAX_BITS + 1> firstSym{};
    std::vector<int> symbols;

    bool build(const int* lengths, int numSyms) {
        count.fill(0);
        for (int i = 0; i < numSyms; ++i) {
            if (lengths[i] < 0 || lengths[i] > MAX_BITS) return false;
            if (lengths[i] > 0) ++count[size_t(lengths[i])];
        }
        int code = 0;
        int idx = 0;
        for (int bits = 1; bits <= MAX_BITS; ++bits) {
            code = (code + count[size_t(bits - 1)]) << 1;
            firstCode[size_t(bits)] = code;
            firstSym[size_t(bits)] = idx;
            idx += count[size_t(bits)];
        }
        symbols.assign(size_t(idx), 0);
        std::array<int, MAX_BITS + 1> offs = firstSym;
        for (int s = 0; s < numSyms; ++s) {
            const int len = lengths[s];
            if (len > 0) symbols[size_t(offs[size_t(len)]++)] = s;
        }
        return true;
    }

    bool decode(BitReader& br, int& sym) const {
        int code = 0;
        for (int len = 1; len <= MAX_BITS; ++len) {
            uint32_t bit = 0;
            if (!br.readBits(1, bit)) return false;
            code = (code << 1) | int(bit);
            const int cnt = count[size_t(len)];
            if (code - firstCode[size_t(len)] < cnt) {
                sym = symbols[size_t(firstSym[size_t(len)] + (code - firstCode[size_t(len)]))];
                return true;
            }
        }
        return false;
    }
};

bool buildFixedTrees(HuffTree& litTree, HuffTree& distTree) {
    std::array<int, 288> litLens{};
    for (int i = 0; i <= 143; ++i) litLens[size_t(i)] = 8;
    for (int i = 144; i <= 255; ++i) litLens[size_t(i)] = 9;
    for (int i = 256; i <= 279; ++i) litLens[size_t(i)] = 7;
    for (int i = 280; i <= 287; ++i) litLens[size_t(i)] = 8;
    std::array<int, 32> distLens{};
    distLens.fill(5);
    return litTree.build(litLens.data(), 288) && distTree.build(distLens.data(), 32);
}

bool decodeDynamicTrees(BitReader& br, HuffTree& litTree, HuffTree& distTree) {
    static constexpr int ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint32_t hlit = 0, hdist = 0, hclen = 0;
    if (!br.readBits(5, hlit) || !br.readBits(5, hdist) || !br.readBits(4, hclen)) return false;
    const int nLit = int(hlit) + 257;
    const int nDist = int(hdist) + 1;
    const int nCl = int(hclen) + 4;
    if (nLit > 286 || nDist > 30) return false;
    std::array<int, 19> clLens{};
    for (int i = 0; i < nCl; ++i) {
        uint32_t v = 0;
        if (!br.readBits(3, v)) return false;
        clLens[size_t(ORDER[i])] = int(v);
    }
    HuffTree clTree;
    if (!clTree.build(clLens.data(), 19)) return false;
    std::vector<int> allLens(size_t(nLit + nDist), 0);
    int i = 0;
    while (i < nLit + nDist) {
        int sym = 0;
        if (!clTree.decode(br, sym)) return false;
        if (sym < 16) {
            allLens[size_t(i++)] = sym;
        } else {
            int rep = 0;
            int val = 0;
            uint32_t extra = 0;
            if (sym == 16) {
                if (i == 0 || !br.readBits(2, extra)) return false;
                val = allLens[size_t(i - 1)];
                rep = 3 + int(extra);
            } else if (sym == 17) {
                if (!br.readBits(3, extra)) return false;
                rep = 3 + int(extra);
            } else if (sym == 18) {
                if (!br.readBits(7, extra)) return false;
                rep = 11 + int(extra);
            } else {
                return false;
            }
            if (i + rep > nLit + nDist) return false;
            for (int k = 0; k < rep; ++k) allLens[size_t(i++)] = val;
        }
    }
    return litTree.build(allLens.data(), nLit) && distTree.build(allLens.data() + nLit, nDist);
}

bool inflateZlib(const uint8_t* src, size_t len, std::vector<uint8_t>& out, size_t expectedSize) {
    if (len < 6) return false;
    const uint8_t cmf = src[0], flg = src[1];
    if ((cmf & 0x0f) != 8 || ((uint32_t(cmf) * 256u + uint32_t(flg)) % 31u) != 0) return false;
    size_t start = 2;
    if (flg & 0x20) start += 4;
    if (start >= len) return false;

    static constexpr int LEN_BASE[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr int LEN_EXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                        2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr int DIST_BASE[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                          193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static constexpr int DIST_EXT[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                         6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

    out.clear();
    if (expectedSize > 0) out.reserve(expectedSize);
    BitReader br{src + start, len - start};
    bool isLast = false;
    while (!isLast) {
        uint32_t bfinal = 0, btype = 0;
        if (!br.readBits(1, bfinal) || !br.readBits(2, btype)) return false;
        isLast = bfinal != 0;
        if (btype == 0) {
            uint8_t hdr[4]{};
            if (!br.readBytes(hdr, 4)) return false;
            const uint16_t blen = uint16_t(hdr[0]) | (uint16_t(hdr[1]) << 8);
            const uint16_t nlen = uint16_t(hdr[2]) | (uint16_t(hdr[3]) << 8);
            if (uint16_t(~blen) != nlen) return false;
            const size_t oldSz = out.size();
            out.resize(oldSz + blen);
            if (!br.readBytes(out.data() + oldSz, blen)) return false;
        } else if (btype == 1 || btype == 2) {
            HuffTree litTree, distTree;
            if (btype == 1) {
                if (!buildFixedTrees(litTree, distTree)) return false;
            } else {
                if (!decodeDynamicTrees(br, litTree, distTree)) return false;
            }
            while (true) {
                int sym = 0;
                if (!litTree.decode(br, sym)) return false;
                if (sym < 256) {
                    out.push_back(uint8_t(sym));
                } else if (sym == 256) {
                    break;
                } else {
                    const int lidx = sym - 257;
                    if (lidx < 0 || lidx >= 29) return false;
                    uint32_t lex = 0;
                    if (!br.readBits(LEN_EXT[lidx], lex)) return false;
                    const int matchLen = LEN_BASE[lidx] + int(lex);
                    int dsym = 0;
                    if (!distTree.decode(br, dsym) || dsym < 0 || dsym >= 30) return false;
                    uint32_t dex = 0;
                    if (!br.readBits(DIST_EXT[dsym], dex)) return false;
                    const size_t dist = size_t(DIST_BASE[dsym] + int(dex));
                    if (dist == 0 || dist > out.size()) return false;
                    for (int k = 0; k < matchLen; ++k) {
                        const uint8_t b = out[out.size() - dist];
                        out.push_back(b);
                    }
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

uint8_t paeth(int a, int b, int c) {
    const int p = a + b - c;
    const int pa = p >= a ? p - a : a - p;
    const int pb = p >= b ? p - b : b - p;
    const int pc = p >= c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return uint8_t(a);
    if (pb <= pc) return uint8_t(b);
    return uint8_t(c);
}

}  // namespace

bool inflateZlibData(const uint8_t* src, size_t len, std::vector<uint8_t>& out, size_t expectedSize) {
    return inflateZlib(src, len, out, expectedSize);
}

bool writePng(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    f.write(reinterpret_cast<const char*>(sig), 8);

    std::vector<uint8_t> ihdr;
    put32(ihdr, uint32_t(w));
    put32(ihdr, uint32_t(h));
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    chunk(f, "IHDR", ihdr);

    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (size_t(w) * 4 + 1));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba.begin() + ptrdiff_t(size_t(y) * size_t(w) * 4), rgba.begin() + ptrdiff_t(size_t(y + 1) * size_t(w) * 4));
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    for (size_t pos = 0; pos < raw.size() || pos == 0;) {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        const bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(uint8_t(n));
        z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n));
        z.push_back(uint8_t(~n >> 8));
        z.insert(z.end(), raw.begin() + ptrdiff_t(pos), raw.begin() + ptrdiff_t(pos + n));
        pos += n;
        if (last) break;
    }
    put32(z, (b << 16) | a);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    return bool(f);
}

bool decodePng(const uint8_t* data, size_t size, DecodedImage& out) {
    out = {};
    static constexpr uint8_t SIG[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (!data || size < 33 || std::memcmp(data, SIG, 8) != 0) return false;

    int w = 0, h = 0, bitDepth = 0, colorType = 0, interlace = 0;
    bool haveIhdr = false;
    std::vector<uint8_t> idat;
    std::vector<uint8_t> plte;
    std::vector<uint8_t> trns;

    size_t pos = 8;
    while (pos + 12 <= size) {
        const uint32_t cLen = getU32BE(data + pos);
        const uint8_t* cType = data + pos + 4;
        pos += 8;
        if (pos + cLen + 4 > size) return false;
        const uint8_t* cData = data + pos;
        if (std::memcmp(cType, "IHDR", 4) == 0 && cLen >= 13) {
            w = int(getU32BE(cData));
            h = int(getU32BE(cData + 4));
            bitDepth = cData[8];
            colorType = cData[9];
            interlace = cData[12];
            if (w <= 0 || h <= 0 || w > 16384 || h > 16384 || bitDepth != 8 || cData[10] != 0 || cData[11] != 0 || interlace != 0)
                return false;
            haveIhdr = true;
        } else if (std::memcmp(cType, "PLTE", 4) == 0) {
            plte.assign(cData, cData + cLen);
        } else if (std::memcmp(cType, "tRNS", 4) == 0) {
            trns.assign(cData, cData + cLen);
        } else if (std::memcmp(cType, "IDAT", 4) == 0) {
            idat.insert(idat.end(), cData, cData + cLen);
        } else if (std::memcmp(cType, "IEND", 4) == 0) {
            break;
        }
        pos += cLen + 4;
    }
    if (!haveIhdr || idat.empty()) return false;

    int spp = 0;
    if (colorType == 0) spp = 1;
    else if (colorType == 2) spp = 3;
    else if (colorType == 3) spp = 1;
    else if (colorType == 4) spp = 2;
    else if (colorType == 6) spp = 4;
    else return false;

    const size_t stride = size_t(w) * size_t(spp);
    const size_t expectedRaw = size_t(h) * (stride + 1);
    std::vector<uint8_t> raw;
    if (!inflateZlib(idat.data(), idat.size(), raw, expectedRaw) || raw.size() < expectedRaw) return false;

    std::vector<uint8_t> recon(size_t(h) * stride, 0);
    for (int y = 0; y < h; ++y) {
        const uint8_t filter = raw[size_t(y) * (stride + 1)];
        const uint8_t* line = raw.data() + size_t(y) * (stride + 1) + 1;
        uint8_t* dst = recon.data() + size_t(y) * stride;
        const uint8_t* prev = y > 0 ? (recon.data() + size_t(y - 1) * stride) : nullptr;
        for (size_t x = 0; x < stride; ++x) {
            const int a = x >= size_t(spp) ? dst[x - size_t(spp)] : 0;
            const int b = prev ? prev[x] : 0;
            const int c = (prev && x >= size_t(spp)) ? prev[x - size_t(spp)] : 0;
            uint8_t v = line[x];
            if (filter == 1) v = uint8_t(v + a);
            else if (filter == 2) v = uint8_t(v + b);
            else if (filter == 3) v = uint8_t(v + ((a + b) >> 1));
            else if (filter == 4) v = uint8_t(v + paeth(a, b, c));
            else if (filter != 0) return false;
            dst[x] = v;
        }
    }

    out.width = w;
    out.height = h;
    out.rgba.resize(size_t(w) * size_t(h) * 4);
    for (size_t i = 0; i < size_t(w) * size_t(h); ++i) {
        uint8_t r = 255, g = 255, b = 255, a = 255;
        if (colorType == 0) {
            r = g = b = recon[i];
        } else if (colorType == 2) {
            r = recon[i * 3 + 0];
            g = recon[i * 3 + 1];
            b = recon[i * 3 + 2];
        } else if (colorType == 3) {
            const size_t idx = recon[i];
            if (idx * 3 + 2 < plte.size()) {
                r = plte[idx * 3 + 0];
                g = plte[idx * 3 + 1];
                b = plte[idx * 3 + 2];
            }
            if (idx < trns.size()) a = trns[idx];
        } else if (colorType == 4) {
            r = g = b = recon[i * 2 + 0];
            a = recon[i * 2 + 1];
        } else if (colorType == 6) {
            r = recon[i * 4 + 0];
            g = recon[i * 4 + 1];
            b = recon[i * 4 + 2];
            a = recon[i * 4 + 3];
        }
        out.rgba[i * 4 + 0] = r;
        out.rgba[i * 4 + 1] = g;
        out.rgba[i * 4 + 2] = b;
        out.rgba[i * 4 + 3] = a;
    }
    return true;
}

bool loadPngFile(const std::string& path, DecodedImage& out) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamsize sz = in.tellg();
    if (sz <= 0) return false;
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) return false;
    return decodePng(buf.data(), buf.size(), out);
}

}  // namespace mm
