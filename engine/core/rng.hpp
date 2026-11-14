#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace mm {

/**
 * Deterministic hashing + PRNG. Every procedural decision is derived from
 * (worldSeed, coordinates), so server and all clients generate identical chunks.
 */
constexpr uint32_t hashU32(uint32_t x) {  // "lowbias32" (Chris Wellons)
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

constexpr uint32_t hashCombine(uint32_t seed, int32_t value) {
    return hashU32(seed ^ (hashU32(uint32_t(value)) + 0x9e3779b9u + (seed << 6) + (seed >> 2)));
}

constexpr uint32_t hash2(uint32_t seed, int32_t x, int32_t y) { return hashCombine(hashCombine(seed, x), y); }
constexpr uint32_t hash3(uint32_t seed, int32_t x, int32_t y, int32_t z) { return hashCombine(hash2(seed, x, y), z); }

constexpr double hashToFloat(uint32_t h) { return double(h) / 4294967296.0; }

/** FNV-1a, turns textual seeds into numbers. */
constexpr uint32_t hashString(std::string_view s) {
    uint32_t h = 0x811c9dc5u;
    for (char c : s) {
        h ^= uint8_t(c);
        h *= 0x01000193u;
    }
    return h;
}

/** sfc32 - small, fast, good quality. */
class Rng {
public:
    explicit Rng(uint32_t seed)
        : a_(hashU32(seed ^ 0x9e3779b9u)), b_(hashU32(seed ^ 0x243f6a88u)), c_(hashU32(seed ^ 0xb7e15162u)) {
        for (int i = 0; i < 12; ++i) nextU32();
    }

    uint32_t nextU32() {
        const uint32_t t = a_ + b_ + d_++;
        a_ = b_ ^ (b_ >> 9);
        b_ = c_ + (c_ << 3);
        c_ = ((c_ << 21) | (c_ >> 11)) + t;
        return t;
    }

    /** [0, 1) */
    double next() { return nextU32() / 4294967296.0; }
    double range(double lo, double hi) { return lo + (hi - lo) * next(); }
    /** [lo, hi] inclusive */
    int intRange(int lo, int hi) { return lo + int(next() * double(hi - lo + 1)); }
    bool chance(double p) { return next() < p; }

    template <typename T>
    const T& pick(const std::vector<T>& v) { return v[size_t(next() * double(v.size()))]; }
    template <typename T, size_t N>
    const T& pick(const T (&arr)[N]) { return arr[size_t(next() * double(N))]; }

private:
    uint32_t a_, b_, c_, d_ = 1;
};

}  // namespace mm
