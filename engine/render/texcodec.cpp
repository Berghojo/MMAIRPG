#include "engine/render/texcodec.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>

#include "engine/core/jobs.hpp"

namespace mm::tex {
namespace {

constexpr int BC7_W4[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

struct BitWriter {
    uint8_t* out;
    int pos = 0;
    void put(uint32_t v, int bits) {
        for (int i = 0; i < bits; ++i, ++pos)
            if ((v >> i) & 1u) out[pos >> 3] = uint8_t(out[pos >> 3] | (1u << (pos & 7)));
    }
};
struct BitReader {
    const uint8_t* in;
    int pos = 0;
    uint32_t get(int bits) {
        uint32_t v = 0;
        for (int i = 0; i < bits; ++i, ++pos) v |= uint32_t((in[pos >> 3] >> (pos & 7)) & 1u) << i;
        return v;
    }
};

using C4 = std::array<float, 4>;

inline int bc7Interp(int e0, int e1, int i) { return ((64 - BC7_W4[i]) * e0 + BC7_W4[i] * e1 + 32) >> 6; }

/** Quantised mode-6 endpoint: 7 bits per channel + shared p-bit -> 8-bit value (q << 1) | p. */
struct Endpoint {
    int q[4];
    int p;
    int value(int c) const { return (q[c] << 1) | p; }
};
Endpoint quantize(const C4& e, int p) {
    Endpoint r{};
    r.p = p;
    for (int c = 0; c < 4; ++c) r.q[c] = std::clamp(int(std::lround((e[size_t(c)] - float(p)) * 0.5f)), 0, 127);
    return r;
}

/** Best index per pixel for a quantised endpoint pair; returns the total squared error. */
int assignIndices(const uint8_t* px, const Endpoint& a, const Endpoint& b, int idx[16]) {
    int pal[16][4];
    for (int i = 0; i < 16; ++i)
        for (int c = 0; c < 4; ++c) pal[i][c] = bc7Interp(a.value(c), b.value(c), i);
    int total = 0;
    for (int p = 0; p < 16; ++p) {
        int best = 1 << 30, bi = 0;
        for (int i = 0; i < 16; ++i) {
            int e = 0;
            for (int c = 0; c < 4; ++c) {
                const int d = pal[i][c] - px[p * 4 + c];
                e += d * d;
            }
            if (e < best) best = e, bi = i;
        }
        idx[p] = bi;
        total += best;
    }
    return total;
}

}  // namespace

// ------------------------------------------------------------------------------------------- BC7

namespace {
void encodeMode6(const uint8_t rgba[64], uint8_t out[16]) {
    // principal axis of the block's colours (power iteration on the covariance)
    C4 mean{0, 0, 0, 0};
    for (int p = 0; p < 16; ++p)
        for (int c = 0; c < 4; ++c) mean[size_t(c)] += float(rgba[p * 4 + c]) / 16.0f;
    float cov[4][4] = {};
    for (int p = 0; p < 16; ++p)
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                cov[i][j] += (float(rgba[p * 4 + i]) - mean[size_t(i)]) * (float(rgba[p * 4 + j]) - mean[size_t(j)]);
    C4 axis{1, 1, 1, 0.5f};
    for (int it = 0; it < 8; ++it) {
        C4 n{0, 0, 0, 0};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) n[size_t(i)] += cov[i][j] * axis[size_t(j)];
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2] + n[3] * n[3]);
        if (len < 1e-6f) break;
        for (float& v : n) v /= len;
        axis = n;
    }
    float tmin = 1e9f, tmax = -1e9f;
    for (int p = 0; p < 16; ++p) {
        float t = 0;
        for (int c = 0; c < 4; ++c) t += (float(rgba[p * 4 + c]) - mean[size_t(c)]) * axis[size_t(c)];
        tmin = std::min(tmin, t);
        tmax = std::max(tmax, t);
    }
    C4 e0, e1;
    for (int c = 0; c < 4; ++c) {
        e0[size_t(c)] = std::clamp(mean[size_t(c)] + axis[size_t(c)] * tmin, 0.0f, 255.0f);
        e1[size_t(c)] = std::clamp(mean[size_t(c)] + axis[size_t(c)] * tmax, 0.0f, 255.0f);
    }

    Endpoint bestA{}, bestB{};
    int bestIdx[16] = {}, bestErr = 1 << 30;
    for (int iter = 0; iter < 3; ++iter) {
        // try all p-bit combinations for the current float endpoints
        for (int pa = 0; pa < 2; ++pa)
            for (int pb = 0; pb < 2; ++pb) {
                const Endpoint a = quantize(e0, pa), b = quantize(e1, pb);
                int idx[16];
                const int err = assignIndices(rgba, a, b, idx);
                if (err < bestErr) {
                    bestErr = err;
                    bestA = a;
                    bestB = b;
                    std::copy(idx, idx + 16, bestIdx);
                }
            }
        if (bestErr == 0) break;
        // least-squares refit of the float endpoints for the chosen weights
        float aa = 0, ab = 0, bb = 0;
        C4 ax{0, 0, 0, 0}, bx{0, 0, 0, 0};
        for (int p = 0; p < 16; ++p) {
            const float w = float(BC7_W4[bestIdx[p]]) / 64.0f, iw = 1.0f - w;
            aa += iw * iw;
            ab += iw * w;
            bb += w * w;
            for (int c = 0; c < 4; ++c) {
                ax[size_t(c)] += iw * float(rgba[p * 4 + c]);
                bx[size_t(c)] += w * float(rgba[p * 4 + c]);
            }
        }
        const float det = aa * bb - ab * ab;
        if (std::abs(det) < 1e-6f) break;
        for (int c = 0; c < 4; ++c) {
            e0[size_t(c)] = std::clamp((ax[size_t(c)] * bb - bx[size_t(c)] * ab) / det, 0.0f, 255.0f);
            e1[size_t(c)] = std::clamp((bx[size_t(c)] * aa - ax[size_t(c)] * ab) / det, 0.0f, 255.0f);
        }
    }

    // anchor: the first index must have its top bit clear (it is stored with 3 bits)
    if (bestIdx[0] >= 8) {
        std::swap(bestA, bestB);
        for (int& i : bestIdx) i = 15 - i;
    }
    std::memset(out, 0, 16);
    BitWriter bw{out};
    bw.put(1u << 6, 7);  // mode 6
    for (int c = 0; c < 4; ++c) {
        bw.put(uint32_t(bestA.q[c]), 7);
        bw.put(uint32_t(bestB.q[c]), 7);
    }
    bw.put(uint32_t(bestA.p), 1);
    bw.put(uint32_t(bestB.p), 1);
    bw.put(uint32_t(bestIdx[0]), 3);
    for (int p = 1; p < 16; ++p) bw.put(uint32_t(bestIdx[p]), 4);
}

constexpr int BC7_W2[4] = {0, 21, 43, 64};
constexpr int BC7_W3[8] = {0, 9, 18, 27, 37, 46, 55, 64};
inline int interpW(int e0, int e1, int w) { return ((64 - w) * e0 + w * e1 + 32) >> 6; }
/** BC7 endpoint expansion of an n-bit value to 8 bits (replicates the top bits). */
inline int unq(int v, int n) { return n >= 8 ? v : (v << (8 - n)) | (v >> (2 * n - 8)); }

/**
 * Single-subset endpoint fit without p-bits for `nch` channels starting at `c0` (modes 4 and 5: colour = 3
 * channels, alpha = 1): principal axis, quantise, best indices, two least-squares refits. Returns the squared
 * error over those channels.
 */
int fitChannels(const uint8_t* px, int c0, int nch, const int* W, int nIdx, int bits, int q0[3], int q1[3], int idx[16]) {
    float mean[3] = {0, 0, 0};
    for (int p = 0; p < 16; ++p)
        for (int c = 0; c < nch; ++c) mean[c] += float(px[p * 4 + c0 + c]) / 16.0f;
    float axis[3] = {1, 1, 1};
    if (nch > 1) {
        float cov[3][3] = {};
        for (int p = 0; p < 16; ++p)
            for (int i = 0; i < nch; ++i)
                for (int j = 0; j < nch; ++j)
                    cov[i][j] += (float(px[p * 4 + c0 + i]) - mean[i]) * (float(px[p * 4 + c0 + j]) - mean[j]);
        for (int it = 0; it < 6; ++it) {
            float n[3] = {0, 0, 0};
            for (int i = 0; i < nch; ++i)
                for (int j = 0; j < nch; ++j) n[i] += cov[i][j] * axis[j];
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (len < 1e-6f) break;
            for (int i = 0; i < 3; ++i) axis[i] = n[i] / len;
        }
    }
    float tmin = 1e9f, tmax = -1e9f;
    for (int p = 0; p < 16; ++p) {
        float t = 0;
        for (int c = 0; c < nch; ++c) t += (float(px[p * 4 + c0 + c]) - mean[c]) * axis[c];
        tmin = std::min(tmin, t), tmax = std::max(tmax, t);
    }
    float e0[3], e1[3];
    for (int c = 0; c < nch; ++c) {
        e0[c] = std::clamp(mean[c] + axis[c] * tmin, 0.0f, 255.0f);
        e1[c] = std::clamp(mean[c] + axis[c] * tmax, 0.0f, 255.0f);
    }
    const int maxQ = (1 << bits) - 1;
    int bestErr = 1 << 30;
    for (int iter = 0; iter < 3; ++iter) {
        int a[3], b[3], pa[3], pb[3];
        for (int c = 0; c < nch; ++c) {
            a[c] = std::clamp(int(std::lround(e0[c] * float(maxQ) / 255.0f)), 0, maxQ);
            b[c] = std::clamp(int(std::lround(e1[c] * float(maxQ) / 255.0f)), 0, maxQ);
            pa[c] = unq(a[c], bits);
            pb[c] = unq(b[c], bits);
        }
        int pal[8][3];
        for (int i = 0; i < nIdx; ++i)
            for (int c = 0; c < nch; ++c) pal[i][c] = interpW(pa[c], pb[c], W[i]);
        int err = 0, cur[16];
        for (int p = 0; p < 16; ++p) {
            int best = 1 << 30, bi = 0;
            for (int i = 0; i < nIdx; ++i) {
                int e = 0;
                for (int c = 0; c < nch; ++c) {
                    const int d = pal[i][c] - px[p * 4 + c0 + c];
                    e += d * d;
                }
                if (e < best) best = e, bi = i;
            }
            cur[p] = bi;
            err += best;
        }
        if (err < bestErr) {
            bestErr = err;
            for (int c = 0; c < nch; ++c) q0[c] = a[c], q1[c] = b[c];
            std::copy(cur, cur + 16, idx);
        }
        if (bestErr == 0) break;
        float aa = 0, ab = 0, bb = 0, ax[3] = {0, 0, 0}, bx[3] = {0, 0, 0};
        for (int p = 0; p < 16; ++p) {
            const float w = float(W[cur[p]]) / 64.0f, iw = 1.0f - w;
            aa += iw * iw, ab += iw * w, bb += w * w;
            for (int c = 0; c < nch; ++c) ax[c] += iw * float(px[p * 4 + c0 + c]), bx[c] += w * float(px[p * 4 + c0 + c]);
        }
        const float det = aa * bb - ab * ab;
        if (std::abs(det) < 1e-6f) break;
        for (int c = 0; c < nch; ++c) {
            e0[c] = std::clamp((ax[c] * bb - bx[c] * ab) / det, 0.0f, 255.0f);
            e1[c] = std::clamp((bx[c] * aa - ax[c] * ab) / det, 0.0f, 255.0f);
        }
    }
    return bestErr;
}

/** Anchor rule: pixel 0's index must have its top bit clear; otherwise swap the endpoints and mirror. */
void fixAnchor(int q0[3], int q1[3], int nch, int idx[16], int nIdx) {
    if (idx[0] < nIdx / 2) return;
    for (int c = 0; c < nch; ++c) std::swap(q0[c], q1[c]);
    for (int p = 0; p < 16; ++p) idx[p] = nIdx - 1 - idx[p];
}

/** Mode 4 (idxMode 0: colour 2-bit, alpha 3-bit; 1: swapped) or mode 5, rotation 0. Returns the RGBA error. */
int encodeMode45(const uint8_t rgba[64], int mode, int idxMode, uint8_t out[16]) {
    const bool m4 = mode == 4;
    const int cBits = m4 ? 5 : 7, aBits = m4 ? 6 : 8;
    const bool c3 = m4 && idxMode == 1, a3 = m4 && idxMode == 0;
    const int* cW = c3 ? BC7_W3 : BC7_W2;
    const int* aW = a3 ? BC7_W3 : BC7_W2;
    const int cN = c3 ? 8 : 4, aN = a3 ? 8 : 4;
    int cq0[3] = {}, cq1[3] = {}, ci[16] = {}, aq0[3] = {}, aq1[3] = {}, ai[16] = {};
    const int err = fitChannels(rgba, 0, 3, cW, cN, cBits, cq0, cq1, ci) + fitChannels(rgba, 3, 1, aW, aN, aBits, aq0, aq1, ai);
    fixAnchor(cq0, cq1, 3, ci, cN);
    fixAnchor(aq0, aq1, 1, ai, aN);
    std::memset(out, 0, 16);
    BitWriter bw{out};
    bw.put(1u << mode, mode + 1);
    bw.put(0, 2);  // rotation
    if (m4) bw.put(uint32_t(idxMode), 1);
    for (int c = 0; c < 3; ++c) {
        bw.put(uint32_t(cq0[c]), cBits);
        bw.put(uint32_t(cq1[c]), cBits);
    }
    bw.put(uint32_t(aq0[0]), aBits);
    bw.put(uint32_t(aq1[0]), aBits);
    // the 2-bit index set is stored first (colour unless mode 4 swaps them via idxMode)
    const int* first = (m4 && idxMode == 1) ? ai : ci;
    const int* second = (m4 && idxMode == 1) ? ci : ai;
    const int b1 = 2, b2 = m4 ? 3 : 2;
    for (int p = 0; p < 16; ++p) bw.put(uint32_t(first[p]), p == 0 ? b1 - 1 : b1);
    for (int p = 0; p < 16; ++p) bw.put(uint32_t(second[p]), p == 0 ? b2 - 1 : b2);
    return err;
}

int blockError(const uint8_t a[64], const uint8_t b[64]) {
    int e = 0;
    for (int i = 0; i < 64; ++i) e += (int(a[i]) - int(b[i])) * (int(a[i]) - int(b[i]));
    return e;
}
}  // namespace

void encodeBC7(const uint8_t rgba[64], uint8_t out[16]) {
    uint8_t dec[64];
    encodeMode6(rgba, out);
    decodeBC7(out, dec);
    int best = blockError(rgba, dec);
    // ~1 level of RMS error per channel is invisible: only harder blocks try the split colour/alpha modes,
    // which win where roughness (alpha) varies independently of the colour
    if (best <= 64) return;
    uint8_t cand[16];
    const int tries[3][2] = {{5, 0}, {4, 0}, {4, 1}};
    for (const auto& t : tries) {
        encodeMode45(rgba, t[0], t[1], cand);
        decodeBC7(cand, dec);
        const int e = blockError(rgba, dec);
        if (e < best) {
            best = e;
            std::memcpy(out, cand, 16);
        }
    }
}

int bc7Mode(const uint8_t in[16]) {
    for (int m = 0; m < 8; ++m)
        if (in[0] & (1u << m)) return m;
    return -1;
}

bool decodeBC7(const uint8_t in[16], uint8_t rgba[64]) {
    const int mode = bc7Mode(in);
    BitReader br{in};
    br.get(mode + 1);
    if (mode == 6) {
        int q[2][4];
        for (int c = 0; c < 4; ++c) {
            q[0][c] = int(br.get(7));
            q[1][c] = int(br.get(7));
        }
        const int p0 = int(br.get(1)), p1 = int(br.get(1));
        for (int p = 0; p < 16; ++p) {
            const int i = int(br.get(p == 0 ? 3 : 4));
            for (int c = 0; c < 4; ++c) rgba[p * 4 + c] = uint8_t(bc7Interp((q[0][c] << 1) | p0, (q[1][c] << 1) | p1, i));
        }
        return true;
    }
    if (mode != 4 && mode != 5) return false;
    const bool m4 = mode == 4;
    const int rot = int(br.get(2)), idxMode = m4 ? int(br.get(1)) : 0;
    const int cBits = m4 ? 5 : 7, aBits = m4 ? 6 : 8;
    int e[2][4];
    for (int c = 0; c < 3; ++c) {
        e[0][c] = unq(int(br.get(cBits)), cBits);
        e[1][c] = unq(int(br.get(cBits)), cBits);
    }
    e[0][3] = unq(int(br.get(aBits)), aBits);
    e[1][3] = unq(int(br.get(aBits)), aBits);
    int i1[16], i2[16];
    const int b2 = m4 ? 3 : 2;
    for (int p = 0; p < 16; ++p) i1[p] = int(br.get(p == 0 ? 1 : 2));
    for (int p = 0; p < 16; ++p) i2[p] = int(br.get(p == 0 ? b2 - 1 : b2));
    const bool swap = m4 && idxMode == 1;
    const int* W1 = BC7_W2;
    const int* W2 = m4 ? BC7_W3 : BC7_W2;
    for (int p = 0; p < 16; ++p) {
        const int cw = swap ? W2[i2[p]] : W1[i1[p]], aw = swap ? W1[i1[p]] : W2[i2[p]];
        int v[4];
        for (int c = 0; c < 3; ++c) v[c] = interpW(e[0][c], e[1][c], cw);
        v[3] = interpW(e[0][3], e[1][3], aw);
        if (rot > 0) std::swap(v[3], v[rot - 1]);
        for (int c = 0; c < 4; ++c) rgba[p * 4 + c] = uint8_t(v[c]);
    }
    return true;
}

// ------------------------------------------------------------------------------------------- BC4

namespace {
void bc4Palette(int r0, int r1, int pal[8]) {
    pal[0] = r0;
    pal[1] = r1;
    if (r0 > r1) {
        for (int i = 2; i < 8; ++i) pal[i] = ((8 - i) * r0 + (i - 1) * r1 + 3) / 7;
    } else {
        for (int i = 2; i < 6; ++i) pal[i] = ((6 - i) * r0 + (i - 1) * r1 + 2) / 5;
        pal[6] = 0;
        pal[7] = 255;
    }
}
}  // namespace

void encodeBC4(const uint8_t v[16], uint8_t out[8]) {
    int lo = 255, hi = 0;
    for (int i = 0; i < 16; ++i) lo = std::min(lo, int(v[i])), hi = std::max(hi, int(v[i]));
    // 8-value mode (r0 > r1); try the plain range plus slightly inset ranges, keep the best
    int bestR0 = hi, bestR1 = lo, bestErr = 1 << 30;
    uint64_t bestBits = 0;
    const int range = hi - lo;
    for (int inset = 0; inset <= 2 && hi > lo; ++inset) {
        const int r0 = hi - range * inset / 32, r1 = lo + range * inset / 32;
        if (r0 <= r1) break;
        int pal[8];
        bc4Palette(r0, r1, pal);
        uint64_t bits = 0;
        int err = 0;
        for (int p = 0; p < 16; ++p) {
            int be = 1 << 30, bi = 0;
            for (int i = 0; i < 8; ++i) {
                const int d = pal[i] - int(v[p]);
                if (d * d < be) be = d * d, bi = i;
            }
            err += be;
            bits |= uint64_t(bi) << (3 * p);
        }
        if (err < bestErr) bestErr = err, bestR0 = r0, bestR1 = r1, bestBits = bits;
    }
    if (hi == lo) {  // flat block: r0 == r1 selects the 6-value mode, index 0 = r0
        bestR0 = bestR1 = hi;
        bestBits = 0;
    }
    out[0] = uint8_t(bestR0);
    out[1] = uint8_t(bestR1);
    for (int i = 0; i < 6; ++i) out[2 + i] = uint8_t(bestBits >> (8 * i));
}

void decodeBC4(const uint8_t in[8], uint8_t v[16]) {
    int pal[8];
    bc4Palette(in[0], in[1], pal);
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= uint64_t(in[2 + i]) << (8 * i);
    for (int p = 0; p < 16; ++p) v[p] = uint8_t(pal[(bits >> (3 * p)) & 7]);
}

// ------------------------------------------------------------------------------------------- images

namespace {
template <class F>
void forBlockRows(int blocksY, JobSystem* jobs, F&& f) {
    if (jobs) jobs->parallelFor(blocksY, 4, [&](int y0, int y1) { for (int y = y0; y < y1; ++y) f(y); });
    else
        for (int y = 0; y < blocksY; ++y) f(y);
}
}  // namespace

std::vector<uint8_t> compressBC7(const uint8_t* rgba, int w, int h, JobSystem* jobs) {
    const int bw = (w + 3) / 4, bh = (h + 3) / 4;
    std::vector<uint8_t> out(size_t(bw) * size_t(bh) * 16);
    forBlockRows(bh, jobs, [&](int by) {
        uint8_t block[64];
        for (int bx = 0; bx < bw; ++bx) {
            for (int p = 0; p < 16; ++p) {
                const int x = std::min(bx * 4 + (p & 3), w - 1), y = std::min(by * 4 + (p >> 2), h - 1);
                std::memcpy(block + p * 4, rgba + (size_t(y) * size_t(w) + size_t(x)) * 4, 4);
            }
            encodeBC7(block, out.data() + (size_t(by) * size_t(bw) + size_t(bx)) * 16);
        }
    });
    return out;
}

std::vector<uint8_t> compressBC5(const uint8_t* rg, int w, int h, JobSystem* jobs) {
    const int bw = (w + 3) / 4, bh = (h + 3) / 4;
    std::vector<uint8_t> out(size_t(bw) * size_t(bh) * 16);
    forBlockRows(bh, jobs, [&](int by) {
        uint8_t r[16], g[16];
        for (int bx = 0; bx < bw; ++bx) {
            for (int p = 0; p < 16; ++p) {
                const int x = std::min(bx * 4 + (p & 3), w - 1), y = std::min(by * 4 + (p >> 2), h - 1);
                const size_t i = (size_t(y) * size_t(w) + size_t(x)) * 2;
                r[p] = rg[i];
                g[p] = rg[i + 1];
            }
            uint8_t* dst = out.data() + (size_t(by) * size_t(bw) + size_t(bx)) * 16;
            encodeBC4(r, dst);
            encodeBC4(g, dst + 8);
        }
    });
    return out;
}

// ------------------------------------------------------------------------------------------- DDS

DdsTexture bakeBC7Array(const uint8_t* rgba, int size, int layers, JobSystem* jobs) {
    DdsTexture t;
    t.format = DXGI_BC7_UNORM_SRGB;
    t.width = t.height = size;
    t.layers = layers;
    t.mips = 1;
    for (int s = size; s > 1; s >>= 1) ++t.mips;
    std::array<float, 256> toLinear{};
    for (int i = 0; i < 256; ++i) {
        const float c = float(i) / 255.0f;
        toLinear[size_t(i)] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }
    auto toSrgb = [](float c) {
        c = std::clamp(c, 0.0f, 1.0f);
        const float s = c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
        return uint8_t(std::lround(s * 255.0f));
    };
    for (int l = 0; l < layers; ++l) {
        std::vector<uint8_t> level(rgba + size_t(l) * size_t(size) * size_t(size) * 4, rgba + size_t(l + 1) * size_t(size) * size_t(size) * 4);
        for (int m = 0, s = size; m < t.mips; ++m, s = std::max(1, s / 2)) {
            const std::vector<uint8_t> blocks = compressBC7(level.data(), s, s, jobs);
            t.data.insert(t.data.end(), blocks.begin(), blocks.end());
            if (s == 1) break;
            const int h = s / 2;
            std::vector<uint8_t> halved(size_t(h) * size_t(h) * 4);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < h; ++x)
                    for (int c = 0; c < 4; ++c) {
                        float sum = 0;
                        for (int k = 0; k < 4; ++k) {
                            const uint8_t v = level[(size_t(2 * y + k / 2) * size_t(s) + size_t(2 * x + k % 2)) * 4 + size_t(c)];
                            sum += c < 3 ? toLinear[v] : float(v) / 255.0f;
                        }
                        sum *= 0.25f;
                        halved[(size_t(y) * size_t(h) + size_t(x)) * 4 + size_t(c)] = c < 3 ? toSrgb(sum) : uint8_t(std::lround(sum * 255.0f));
                    }
            level = std::move(halved);
        }
    }
    return t;
}

DdsTexture bakeBC5NormalArray(const uint8_t* rgba, int size, int layers, JobSystem* jobs) {
    DdsTexture t;
    t.format = DXGI_BC5_UNORM;
    t.width = t.height = size;
    t.layers = layers;
    t.mips = 1;
    for (int s = size; s > 1; s >>= 1) ++t.mips;
    auto unorm = [](float v) { return uint8_t(std::lround(std::clamp(v * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f)); };
    const size_t n0 = size_t(size) * size_t(size);
    for (int l = 0; l < layers; ++l) {
        // unit normals of the current level in float: mips average them, never the quantised bytes
        std::vector<float> level(n0 * 3);
        for (size_t i = 0; i < n0; ++i) {
            const uint8_t* px = rgba + (size_t(l) * n0 + i) * 4;
            float v[3];
            for (int c = 0; c < 3; ++c) v[c] = float(px[c]) / 127.5f - 1.0f;
            const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            for (int c = 0; c < 3; ++c) level[i * 3 + size_t(c)] = len > 1e-6f ? v[c] / len : (c == 2 ? 1.0f : 0.0f);
        }
        for (int m = 0, s = size; m < t.mips; ++m, s = std::max(1, s / 2)) {
            const size_t n = size_t(s) * size_t(s);
            std::vector<uint8_t> rg(n * 2);
            for (size_t i = 0; i < n; ++i) {
                rg[i * 2] = unorm(level[i * 3]);
                rg[i * 2 + 1] = unorm(level[i * 3 + 1]);
            }
            const std::vector<uint8_t> blocks = compressBC5(rg.data(), s, s, jobs);
            t.data.insert(t.data.end(), blocks.begin(), blocks.end());
            if (s == 1) break;
            const int h = s / 2;
            std::vector<float> halved(size_t(h) * size_t(h) * 3);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < h; ++x) {
                    float v[3] = {0, 0, 0};
                    for (int k = 0; k < 4; ++k)
                        for (int c = 0; c < 3; ++c) v[c] += level[(size_t(2 * y + k / 2) * size_t(s) + size_t(2 * x + k % 2)) * 3 + size_t(c)];
                    float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                    if (len < 1e-6f) v[0] = v[1] = 0, v[2] = len = 1;
                    for (int c = 0; c < 3; ++c) halved[(size_t(y) * size_t(h) + size_t(x)) * 3 + size_t(c)] = v[c] / len;
                }
            level = std::move(halved);
        }
    }
    return t;
}

DdsTexture bakeBC5MaskArray(const uint8_t* rgba, int size, int layers, JobSystem* jobs) {
    DdsTexture t;
    t.format = DXGI_BC5_UNORM;
    t.width = t.height = size;
    t.layers = layers;
    t.mips = 1;
    for (int s = size; s > 1; s >>= 1) ++t.mips;
    const size_t texels = size_t(size) * size_t(size);
    for (int l = 0; l < layers; ++l) {
        std::vector<float> level(texels * 2);
        for (size_t i = 0; i < texels; ++i)
            for (size_t c = 0; c < 2; ++c) level[i * 2 + c] = float(rgba[(size_t(l) * texels + i) * 4 + c]);
        for (int m = 0, s = size; m < t.mips; ++m, s = std::max(1, s / 2)) {
            const size_t count = size_t(s) * size_t(s);
            std::vector<uint8_t> rg(count * 2);
            for (size_t i = 0; i < count * 2; ++i) rg[i] = uint8_t(std::lround(std::clamp(level[i], 0.0f, 255.0f)));
            const std::vector<uint8_t> blocks = compressBC5(rg.data(), s, s, jobs);
            t.data.insert(t.data.end(), blocks.begin(), blocks.end());
            if (s == 1) break;
            const int half = s / 2;
            std::vector<float> halved(size_t(half) * size_t(half) * 2);
            for (int y = 0; y < half; ++y)
                for (int x = 0; x < half; ++x)
                    for (size_t c = 0; c < 2; ++c) {
                        float sum = 0;
                        for (int k = 0; k < 4; ++k) sum += level[(size_t(2 * y + k / 2) * size_t(s) + size_t(2 * x + k % 2)) * 2 + c];
                        halved[(size_t(y) * size_t(half) + size_t(x)) * 2 + c] = sum * 0.25f;
                    }
            level = std::move(halved);
        }
    }
    return t;
}

size_t DdsTexture::layerSize() const {
    size_t s = 0;
    for (int m = 0; m < mips; ++m) s += levelSize(m);
    return s;
}
size_t DdsTexture::offset(int layer, int mip) const {
    size_t o = size_t(layer) * layerSize();
    for (int m = 0; m < mip; ++m) o += levelSize(m);
    return o;
}

namespace {
constexpr uint32_t DDS_MAGIC = 0x20534444;  // "DDS "
constexpr uint32_t FOURCC_DX10 = 0x30315844;  // "DX10"
struct DdsPixelFormat {
    uint32_t size = 32, flags = 0x4 /*FOURCC*/, fourCC = FOURCC_DX10, rgbBits = 0, r = 0, g = 0, b = 0, a = 0;
};
struct DdsHeader {
    uint32_t size = 124;
    uint32_t flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000;  // CAPS|HEIGHT|WIDTH|PIXELFORMAT|MIPMAPCOUNT|LINEARSIZE
    uint32_t height = 0, width = 0, linearSize = 0, depth = 0, mipCount = 0;
    uint32_t reserved1[11] = {};
    DdsPixelFormat pf;
    uint32_t caps = 0x1000 | 0x400000 | 0x8;  // TEXTURE|MIPMAP|COMPLEX
    uint32_t caps2 = 0, caps3 = 0, caps4 = 0, reserved2 = 0;
};
struct DdsHeaderDx10 {
    uint32_t dxgiFormat = 0, resourceDimension = 3 /*TEXTURE2D*/, miscFlag = 0, arraySize = 1, miscFlags2 = 0;
};
static_assert(sizeof(DdsHeader) == 124 && sizeof(DdsHeaderDx10) == 20);
}  // namespace

bool writeDds(const std::string& path, const DdsTexture& t) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    DdsHeader h;
    h.width = uint32_t(t.width);
    h.height = uint32_t(t.height);
    h.mipCount = uint32_t(t.mips);
    h.linearSize = uint32_t(t.levelSize(0));
    DdsHeaderDx10 x;
    x.dxgiFormat = t.format;
    x.arraySize = uint32_t(t.layers);
    const uint32_t magic = DDS_MAGIC;
    f.write(reinterpret_cast<const char*>(&magic), 4);
    f.write(reinterpret_cast<const char*>(&h), sizeof h);
    f.write(reinterpret_cast<const char*>(&x), sizeof x);
    f.write(reinterpret_cast<const char*>(t.data.data()), std::streamsize(t.data.size()));
    return bool(f);
}

namespace {
bool readHeader(std::ifstream& f, const std::string& path, DdsTexture& t, std::string& error) {
    uint32_t magic = 0;
    DdsHeader h;
    DdsHeaderDx10 x;
    f.read(reinterpret_cast<char*>(&magic), 4);
    f.read(reinterpret_cast<char*>(&h), sizeof h);
    f.read(reinterpret_cast<char*>(&x), sizeof x);
    if (!f || magic != DDS_MAGIC || h.size != 124 || h.pf.fourCC != FOURCC_DX10) {
        error = path + ": kein DDS mit DX10-Header";
        return false;
    }
    if (x.dxgiFormat != DXGI_BC5_UNORM && x.dxgiFormat != DXGI_BC7_UNORM && x.dxgiFormat != DXGI_BC7_UNORM_SRGB) {
        error = path + ": nicht unterstuetztes Format " + std::to_string(x.dxgiFormat);
        return false;
    }
    if (x.resourceDimension != 3 || h.width == 0 || h.height == 0 || h.width > 16384 || h.height > 16384 || x.arraySize == 0 ||
        x.arraySize > 2048 || h.mipCount == 0 || h.mipCount > 15) {
        error = path + ": ungueltige Abmessungen";
        return false;
    }
    t.format = x.dxgiFormat;
    t.width = int(h.width);
    t.height = int(h.height);
    t.layers = int(x.arraySize);
    t.mips = int(h.mipCount);
    t.data.clear();
    return true;
}
}  // namespace

bool readDdsHeader(const std::string& path, DdsTexture& t, std::string& error) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) {
        error = path + ": nicht lesbar";
        return false;
    }
    const auto fileSize = size_t(f.tellg());
    f.seekg(0);
    if (!readHeader(f, path, t, error)) return false;
    if (fileSize < DDS_DATA_OFFSET + t.layerSize() * size_t(t.layers)) {
        error = path + ": Datei zu kurz";
        return false;
    }
    return true;
}

bool readDds(const std::string& path, DdsTexture& t, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = path + ": nicht lesbar";
        return false;
    }
    if (!readHeader(f, path, t, error)) return false;
    t.data.resize(t.layerSize() * size_t(t.layers));
    f.read(reinterpret_cast<char*>(t.data.data()), std::streamsize(t.data.size()));
    if (!f) {
        error = path + ": Datei zu kurz";
        return false;
    }
    return true;
}

}  // namespace mm::tex
