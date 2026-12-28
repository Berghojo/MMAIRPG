#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mm {

/** Stable ascending radix sort by the 64-bit `key` member; `scratch` keeps its memory between calls. */
template <typename Entry>
void sortByKey(std::vector<Entry>& entries, std::vector<Entry>& scratch) {
    constexpr int DIGITS = 8, VALUES = 256;
    std::array<std::array<uint32_t, VALUES>, DIGITS> counts{};
    for (const Entry& e : entries)
        for (int d = 0; d < DIGITS; ++d) ++counts[size_t(d)][size_t(e.key >> (8 * d) & 0xff)];
    scratch.resize(entries.size());
    for (int d = 0; d < DIGITS; ++d) {
        std::array<uint32_t, VALUES>& count = counts[size_t(d)];
        const bool sameDigitEverywhere = std::any_of(count.begin(), count.end(), [&](uint32_t c) { return c == entries.size(); });
        if (sameDigitEverywhere) continue;
        uint32_t next = 0;
        for (uint32_t& c : count) {
            const uint32_t size = c;
            c = next;
            next += size;
        }
        for (const Entry& e : entries) scratch[count[size_t(e.key >> (8 * d) & 0xff)]++] = e;
        entries.swap(scratch);
    }
}

}  // namespace mm
