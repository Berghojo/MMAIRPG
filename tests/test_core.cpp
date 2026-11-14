#include <set>

#include "engine/core/math.hpp"
#include "engine/core/noise.hpp"
#include "engine/core/rng.hpp"
#include "engine/gfx/image.hpp"
#include "tests/test.hpp"

using namespace mm;

TEST("Rng ist pro Seed deterministisch") {
    Rng a(42), b(42), c(43);
    bool differs = false;
    for (int i = 0; i < 8; ++i) {
        const uint32_t va = a.nextU32();
        CHECK_EQ(va, b.nextU32());
        differs |= va != c.nextU32();
    }
    CHECK(differs);
}

TEST("Rng::intRange deckt inklusive Grenzen ab") {
    Rng r(1);
    std::set<int> seen;
    for (int i = 0; i < 2000; ++i) {
        const int v = r.intRange(-2, 2);
        CHECK(v >= -2 && v <= 2);
        seen.insert(v);
    }
    CHECK_EQ(seen.size(), size_t(5));
}

TEST("hash2 unterscheidet Nachbarn und negative Koordinaten") {
    const std::set<uint32_t> v = {hash2(1, 0, 0), hash2(1, 1, 0), hash2(1, 0, 1), hash2(1, -1, 0), hash2(1, 0, -1), hash2(2, 0, 0)};
    CHECK_EQ(v.size(), size_t(6));
    CHECK_EQ(hashString("abc"), hashString("abc"));
    CHECK(hashString("abc") != hashString("abd"));
}

TEST("packColor nutzt Bytereihenfolge r,g,b,a") {
    const uint32_t c = packColor(1, 2, 3, 4);
    const auto* b = reinterpret_cast<const uint8_t*>(&c);
    CHECK(b[0] == 1 && b[1] == 2 && b[2] == 3 && b[3] == 4);
}

TEST("Simplex-Noise ist begrenzt, deterministisch und stetig") {
    SimplexNoise n(7), m(7);
    double lo = 1, hi = -1;
    for (int i = 0; i < 5000; ++i) {
        const double x = i * 0.173, y = i * 0.091 - 40;
        const double v = n.noise2(x, y);
        CHECK_EQ(v, m.noise2(x, y));
        CHECK(std::abs(n.noise2(x + 0.001, y) - v) < 0.05);
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    CHECK(lo >= -1 && hi <= 1 && hi - lo > 1);
    for (int i = 0; i < 1000; ++i) {
        const double r = n.ridged(i * 0.37, i * 0.11);
        CHECK(r >= 0 && r <= 1);
    }
}

TEST("PNG-Writer erzeugt eine gueltige Signatur") {
    std::vector<uint8_t> px(4 * 3 * 4, 200);
    const std::string path = "mm_test_image.png";
    CHECK(writePng(path, 4, 3, px));
    FILE* f = std::fopen(path.c_str(), "rb");
    CHECK(f != nullptr);
    unsigned char sig[8] = {};
    CHECK_EQ(std::fread(sig, 1, 8, f), size_t(8));
    std::fclose(f);
    std::remove(path.c_str());
    CHECK(sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G');
}
