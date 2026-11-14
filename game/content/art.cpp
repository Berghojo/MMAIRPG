#include "game/content/art.hpp"

#include <cmath>
#include <string>

#include "engine/gfx/color.hpp"

namespace game {
using namespace mm;

namespace {

constexpr double TAU = 6.283185307179586;
double pn(int x, int y, uint32_t seed) { return hashToFloat(hash2(seed, x, y)); }

void noisy(Painter& p, uint32_t base, double amount, Rng& rng) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) p.set(x, y, shade(base, 1 + (rng.next() - 0.5) * amount));
}

void flame(Painter& p, int cx, int top, int frame) {
    const int sway = frame == 0 ? 0 : 1;
    p.rect(cx - 1, top + 2, 4, 3, 0xf0761c);
    p.rect(cx, top + 1, 2, 1, 0xf0761c);
    p.set(cx + sway, top, 0xf0761c);
    p.rect(cx, top + 2, 2, 3, 0xffb238);
    p.set(cx + sway, top + 1, 0xffb238);
    p.rect(cx, top + 3, 2, 2, 0xfff0a8);
    p.set(cx - 1 + sway * 3, top + 1, 0xc84010);
}

void humanoid(Painter& p, const Palette& pal, int frame) {
    // head
    p.rect(6, 1, 4, 1, pal.hair);
    p.rect(5, 2, 6, 2, pal.hair);
    p.rect(5, 4, 6, 3, pal.skin);
    p.set(5, 4, pal.hair);
    p.set(10, 4, pal.hair);
    p.set(6, 5, pal.eyes);
    p.set(9, 5, pal.eyes);
    p.rect(6, 6, 4, 1, shade(pal.skin, 0.88));
    // torso
    p.rect(5, 7, 6, 4, pal.tunic);
    p.rect(9, 7, 2, 4, pal.tunicDark);
    p.rect(5, 10, 6, 1, pal.belt);
    p.set(7, 10, 0xd8b04a);
    // arms swing while walking
    const int a = frame == 1 ? 1 : 0;
    p.rect(4, 7 + a, 1, 3, pal.tunicDark);
    p.set(4, 10 + a, pal.skin);
    p.rect(11, 8 - a, 1, 3, pal.tunicDark);
    p.set(11, 11 - a, pal.skin);
    // legs
    if (frame == 0) {
        p.rect(6, 11, 2, 3, pal.pants);
        p.rect(8, 11, 2, 3, shade(pal.pants, 0.85));
        p.rect(6, 14, 2, 1, pal.boots);
        p.rect(8, 14, 2, 1, pal.boots);
    } else {
        p.rect(5, 11, 2, 2, pal.pants);
        p.rect(5, 13, 2, 1, pal.boots);
        p.rect(9, 11, 2, 3, shade(pal.pants, 0.85));
        p.rect(9, 14, 2, 1, pal.boots);
    }
    const int hy = 11 - a;
    switch (pal.weapon) {
        case Weapon::Sword:
            p.line(12, hy - 6, 12, hy - 1, 0xd0d4e0);
            p.set(12, hy - 6, 0xffffff);
            p.rect(11, hy - 1, 3, 1, 0x8a6a2a);
            p.set(12, hy, 0x5a3a1c);
            break;
        case Weapon::Staff:
            p.line(12, hy - 8, 12, hy + 3, 0x7a5228);
            p.rect(11, hy - 9, 3, 2, 0x8ae0ff);
            break;
        case Weapon::Axe:
            p.line(12, hy - 6, 12, hy + 1, 0x7a5228);
            p.rect(13, hy - 6, 2, 3, 0xb8bcc8);
            break;
        case Weapon::None: break;
    }
    p.outline(0x16121a);
}

void waterFrame(Painter& p, int f, uint32_t base, uint32_t hi, uint32_t mid, uint32_t low, double thr) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const double v = std::sin(((x + y * 0.5) / 16) * TAU * 2 + f * TAU / 4) +
                             0.6 * std::sin(((x * 0.5 - y) / 16) * TAU * 2 + f * TAU / 2);
            uint32_t c = base;
            if (v > thr) c = hi;
            else if (v > thr - 0.55) c = mid;
            else if (v < -1.1) c = low;
            p.set(x, y, shade(c, 0.96 + pn(x, y, 3) * 0.08));
        }
}

void bricks(Painter& p, Rng& rng) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            uint32_t c;
            if (y < 2) {
                c = shade(0xaaa4ae, 1 + (rng.next() - 0.5) * 0.08);
            } else {
                const int row = (y - 2) >> 2;
                const int off = (row & 1) ? 4 : 0;
                if ((y - 2) % 4 == 3 || (x + off) % 8 == 7) c = 0x55515a;
                else c = shade(0x8b8590, (0.86 + pn(row, (x + off) >> 3, 77) * 0.2) * (1 + (rng.next() - 0.5) * 0.06));
            }
            if (y == 15) c = shade(c, 0.72);
            p.set(x, y, c);
        }
}

}  // namespace

Palette heroPalette() { return {0xf0c8a0, 0x6a3a1c, 0x2f62c8, 0x244c9c, 0x5a3a1c, 0x3a3a48, 0x2a2020, Weapon::Sword}; }

Palette skeletonPalette() {
    return {0xe8e4d8, 0xe8e4d8, 0xd8d4c8, 0xb8b4a8, 0x8a8478, 0xc8c4b8, 0xa8a498, Weapon::Axe, 0xff3a2a};
}

Palette adventurerPalette(uint32_t seed, int i) {
    static const uint32_t skins[] = {0xf0c8a0, 0xd8a47c, 0xa8724c, 0x7a5034};
    static const uint32_t hairs[] = {0x2a1a10, 0x6a3a1c, 0xd8b048, 0xa83a1a, 0xe8e8e8, 0x3a2a4a};
    static const Weapon weapons[] = {Weapon::Sword, Weapon::Staff, Weapon::Axe};
    Rng prng(seed * 31u + uint32_t(i) * 977u);
    const uint32_t tunic = hsl(std::fmod(double(i) / ADVENTURER_VARIANTS + prng.next() * 0.05, 1.0), 0.55, 0.45);
    const uint32_t skin = prng.pick(skins), hair = prng.pick(hairs);
    const uint32_t pants = hsl(prng.next(), 0.2, 0.3);
    return {skin, hair, tunic, shade(tunic, 0.75), 0x4a3018, pants, 0x2a2020, prng.pick(weapons)};
}

SpriteAtlas buildAtlas(uint32_t seed) {
    SpriteAtlas atlas(512, 16, seed);

    // ------------------------------------------------------------------ terrain
    atlas.add("void", 1, [](Painter& p, int, Rng&) { p.fill(0x000000); });

    atlas.add("grass", 4, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x4f8f3c, 0.16, rng);
        for (int i = 0; i < 9; ++i) {
            const int x = rng.intRange(0, 15), y = rng.intRange(1, 15);
            p.set(x, y, 0x6fae4e);
            p.set(x, y - 1, 0x62a046);
        }
        for (int i = 0; i < 6; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), 0x3d7330);
    });

    atlas.add("tallgrass", 2, [](Painter& p, int, Rng& rng) {
        static const uint32_t cols[] = {0x5fa043, 0x6db84c, 0x4a8a36};
        static const int leans[] = {-1, 0, 1};
        for (int i = 0; i < 7; ++i) {
            const int x = rng.intRange(1, 14), h = rng.intRange(4, 8), lean = rng.pick(leans);
            const uint32_t col = rng.pick(cols);
            const int base = rng.intRange(12, 15);
            for (int k = 0; k < h; ++k) p.set(x + int(std::lround(lean * k * 1.5 / h)), base - k, k >= h - 2 ? shade(col, 1.2) : col);
        }
    });

    atlas.add("flowers", 3, [](Painter& p, int, Rng& rng) {
        static const uint32_t petals[] = {0xe04848, 0xf4f4f4, 0xb060e0, 0x4f8ff0, 0xf0d040};
        const int n = rng.intRange(2, 4);
        for (int i = 0; i < n; ++i) {
            const int x = rng.intRange(2, 13), y = rng.intRange(3, 11);
            const uint32_t c = rng.pick(petals);
            p.line(x, y + 1, x, y + 3, 0x3d7330);
            p.set(x - 1, y, c);
            p.set(x + 1, y, c);
            p.set(x, y - 1, c);
            p.set(x, y + 1, c);
            p.set(x, y, 0xffe070);
        }
    });

    atlas.add("dirt", 3, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x80603e, 0.18, rng);
        for (int i = 0; i < 5; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), 0x5e4630);
        for (int i = 0; i < 3; ++i) p.rect(rng.intRange(0, 14), rng.intRange(0, 15), 2, 1, 0x9a7a54);
    });

    atlas.add("sand", 3, [](Painter& p, int, Rng& rng) {
        noisy(p, 0xd9c58c, 0.08, rng);
        for (int i = 0; i < 8; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), rng.chance(0.5) ? 0xc4ae74 : 0xeadaa4);
    });

    atlas.add("water", 4, [](Painter& p, int f, Rng&) { waterFrame(p, f, 0x2e6db4, 0x86c0ee, 0x4a88cc, 0x255d9e, 1.2); });
    atlas.add("deepwater", 4, [](Painter& p, int f, Rng&) { waterFrame(p, f, 0x1d4785, 0x3f72b4, 0x23528f, 0x163a6e, 1.35); });

    atlas.add("lava", 4, [](Painter& p, int f, Rng&) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const double v = std::sin(((x + y) / 16.0) * TAU + f * TAU / 4) +
                                 std::sin(((x - y * 0.5) / 16) * TAU * 2 - f * TAU / 4) + (pn(x, y, 9) - 0.5) * 0.8;
                p.set(x, y, v > 1.25 ? 0xffe070 : v > 0.55 ? 0xff8a2a : v < -1.0 ? 0x7a2010 : 0xc03c16);
            }
    });

    atlas.add("rockfloor", 3, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x5d5751, 0.14, rng);
        int x = rng.intRange(2, 13), y = rng.intRange(2, 13);
        for (int i = 0; i < 7; ++i) {
            p.set(x, y, 0x45403b);
            x += rng.intRange(-1, 1);
            y += rng.intRange(0, 1);
        }
        for (int i = 0; i < 4; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), 0x726b64);
    });

    atlas.add("rockwall_top", 1, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x34302c, 0.2, rng);
        for (int i = 0; i < 6; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), 0x443e39);
    });

    atlas.add("rockwall_face", 1, [](Painter& p, int, Rng& rng) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const uint32_t base = y < 2 ? 0x7a736c : y > 12 ? 0x3e3834 : mixHex(0x625a52, 0x4a433d, y / 13.0);
                p.set(x, y, shade(base, 1 + (rng.next() - 0.5) * 0.16));
            }
        for (int i = 0; i < 3; ++i) {
            int x = rng.intRange(1, 14);
            const int end = rng.intRange(8, 13);
            for (int y = 3; y < end; ++y) {
                p.set(x, y, 0x3a342f);
                if (rng.chance(0.3)) x += rng.chance(0.5) ? -1 : 1;
            }
        }
    });

    atlas.add("stonefloor", 3, [](Painter& p, int f, Rng& rng) {
        double slab[4];
        for (double& s : slab) s = rng.range(0.9, 1.06);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const int off = y >= 8 ? 4 : 0;
                const bool mortar = y % 8 == 0 || (x + off) % 8 == 0;
                const int si = (y >= 8 ? 2 : 0) + (((x + off) >> 3) & 1);
                p.set(x, y, mortar ? 0x67625a : shade(0x8c8579, slab[si] * (1 + (rng.next() - 0.5) * 0.08)));
            }
        if (f == 1) {
            int x = rng.intRange(3, 12), y = rng.intRange(2, 6);
            for (int i = 0; i < 6; ++i, ++y) {
                p.set(x, y, 0x5e5850);
                x += rng.intRange(-1, 1);
            }
        }
        if (f == 2)
            for (int i = 0; i < 9; ++i) p.set(rng.intRange(0, 6), rng.intRange(9, 15), rng.chance(0.5) ? 0x5d7a3e : 0x4e6a34);
    });

    atlas.add("stonewall_top", 1, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x46424c, 0.12, rng);
        for (int i = 0; i < 5; ++i) p.set(rng.intRange(1, 14), rng.intRange(1, 14), 0x524e58);
    });
    atlas.add("stonewall_face", 1, [](Painter& p, int, Rng& rng) { bricks(p, rng); });
    atlas.add("stonewall_torch", 2, [](Painter& p, int f, Rng&) {
        Rng fixed(4242);  // identical bricks in both frames
        bricks(p, fixed);
        p.rect(7, 10, 2, 3, 0x2b2725);
        p.rect(6, 9, 4, 1, 0x3a3532);
        flame(p, 7, 4, f);
    });

    atlas.add("torch", 2, [](Painter& p, int f, Rng&) {
        p.rect(7, 8, 2, 7, 0x6a4526);
        p.rect(8, 8, 1, 7, 0x50331c);
        p.rect(6, 14, 4, 2, 0x3a3532);
        p.rect(6, 7, 4, 2, 0x3a3532);
        flame(p, 7, 2, f);
        p.outline(0x1a1410);
    });

    atlas.add("tree", 2, [](Painter& p, int f, Rng&) {
        const uint32_t base = f == 0 ? 0x3a8a3a : 0x4f8a2c, hi = shade(base, 1.3), dark = shade(base, 0.68);
        p.rect(7, 11, 2, 5, 0x6a4526);
        p.rect(8, 11, 1, 5, 0x4e321b);
        p.set(6, 15, 0x5a3a20);
        p.set(9, 15, 0x5a3a20);
        for (int y = 0; y < 14; ++y)
            for (int x = 0; x < 16; ++x) {
                const double dx = x + 0.5 - 8, dy = y + 0.5 - 6.5;
                const double d = std::sqrt(dx * dx + dy * dy) + (pn(x, y, 11 + uint32_t(f)) - 0.5) * 1.8;
                if (d > 6.4) continue;
                const double l = (-dx - dy) / 9 + (pn(x, y, 5 + uint32_t(f)) - 0.5) * 0.4;
                p.set(x, y, l > 0.35 ? hi : l < -0.3 ? dark : base);
            }
        p.outline(0x1b3f1f);
    });

    atlas.add("pine", 2, [](Painter& p, int f, Rng&) {
        const uint32_t base = f == 0 ? 0x2d6a45 : 0x356e3a;
        p.rect(7, 12, 2, 4, 0x5a3a20);
        for (int y = 1; y < 13; ++y) {
            const int tier = (y - 1) / 4;
            const double w = 0.6 + ((y - 1) % 4) * 0.9 + tier * 1.1;
            for (int x = 0; x < 16; ++x) {
                const double dx = x + 0.5 - 8;
                if (std::abs(dx) > w) continue;
                p.set(x, y, dx < -w * 0.3 ? shade(base, 1.25) : dx > w * 0.4 ? shade(base, 0.72) : base);
            }
        }
        p.outline(0x163525);
    });

    atlas.add("crystal", 2, [](Painter& p, int f, Rng& rng) {
        struct Shard { int x, w, h; };
        for (const Shard s : {Shard{4, 2, 7}, Shard{7, 3, 11}, Shard{11, 2, 6}})
            for (int k = 0; k < s.h; ++k) {
                const int ww = k >= s.h - 2 ? 1 : s.w;
                for (int i = 0; i < ww; ++i)
                    p.set(s.x + i + (ww == 1 ? s.w / 2 : 0), 14 - k, i == 0 ? 0xc4f6ff : i == ww - 1 ? 0x2a90c0 : 0x5ad8ff);
            }
        if (f == 1)
            for (int i = 0; i < 3; ++i) p.set(rng.intRange(4, 12), rng.intRange(4, 12), 0xffffff);
        p.outline(0x103a52);
    });

    atlas.add("bones", 1, [](Painter& p, int, Rng&) {
        p.rect(4, 9, 4, 3, 0xe0d8c8);
        p.rect(5, 12, 2, 1, 0xc8c0b0);
        p.set(5, 10, 0x302a26);
        p.set(7, 10, 0x302a26);
        p.line(9, 13, 13, 11, 0xd8d0c0);
        p.set(9, 12, 0xe8e0d0);
        p.set(13, 10, 0xe8e0d0);
    });

    // ------------------------------------------------------------ 3D materials
    atlas.add("grass_side", 2, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x80603e, 0.18, rng);
        for (int i = 0; i < 4; ++i) p.set(rng.intRange(0, 15), rng.intRange(6, 15), 0x5e4630);
        for (int x = 0; x < 16; ++x) {
            const int depth = 3 + int(pn(x, 0, 21) * 3);
            for (int y = 0; y < depth; ++y) p.set(x, y, shade(y == depth - 1 ? 0x3d7330 : 0x4f8f3c, 1 + (rng.next() - 0.5) * 0.15));
        }
    });
    atlas.add("log", 1, [](Painter& p, int, Rng& rng) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const double stripe = (x % 4 == 0) ? 0.78 : (x % 4 == 2 ? 1.08 : 1.0);
                p.set(x, y, shade(0x6a4526, stripe * (1 + (rng.next() - 0.5) * 0.12)));
            }
        for (int i = 0; i < 3; ++i) p.rect(rng.intRange(1, 13), rng.intRange(0, 13), 2, 2, 0x4a2e18);
    });
    atlas.add("leaves", 2, [](Painter& p, int f, Rng& rng) {
        const uint32_t base = f == 0 ? 0x3a8a3a : 0x5a8a2a;
        noisy(p, base, 0.22, rng);
        for (int i = 0; i < 18; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), shade(base, 0.6));
        for (int i = 0; i < 12; ++i) p.set(rng.intRange(0, 15), rng.intRange(0, 15), shade(base, 1.35));
    });
    atlas.add("pine_leaves", 1, [](Painter& p, int, Rng& rng) {
        noisy(p, 0x2d6a45, 0.2, rng);
        for (int y = 1; y < 16; y += 3)
            for (int x = 0; x < 16; ++x)
                if ((x + y) % 4 == 0) p.set(x, y, 0x1f4a30);
    });
    atlas.add("flame", 2, [](Painter& p, int f, Rng&) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const double v = pn(x, y + f * 5, 41) * 0.6 + (1 - y / 16.0) * 0.5;
                p.set(x, y, v > 0.75 ? 0xfff0a8 : v > 0.5 ? 0xffb238 : 0xf0761c);
            }
    });

    // ----------------------------------------------------------------- entities
    const Palette hero = heroPalette();
    atlas.add("hero", 2, [hero](Painter& p, int f, Rng&) { humanoid(p, hero, f); });
    for (int i = 0; i < ADVENTURER_VARIANTS; ++i) {
        const Palette pal = adventurerPalette(seed, i);
        atlas.add("adventurer" + std::to_string(i), 2, [pal](Painter& p, int f, Rng&) { humanoid(p, pal, f); });
    }

    atlas.add("skeleton", 2, [](Painter& p, int f, Rng&) {
        humanoid(p, skeletonPalette(), f);
        p.line(6, 8, 9, 8, 0x8a8478);
        p.line(6, 9, 9, 9, 0x8a8478);
    });

    // greyscale so each monster can be tinted
    atlas.add("slime", 2, [](Painter& p, int f, Rng&) {
        const double ry = f == 0 ? 4.2 : 3.4, rx = f == 0 ? 5.6 : 6.4, cy = 15 - ry;
        p.ellipse(8, cy, rx, ry, 0xe6e6e6);
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x)
                if (p.alpha(x, y) && y > cy + 1) p.set(x, y, 0xb4b4b4);
        const int ey = int(std::lround(cy));
        p.set(5, ey - 2, 0xffffff);
        p.set(6, ey - 2, 0xffffff);
        p.set(6, ey, 0x1a1a1a);
        p.set(10, ey, 0x1a1a1a);
        p.outline(0x2a2a2a);
    });

    atlas.add("bat", 2, [](Painter& p, int f, Rng&) {
        const uint32_t body = 0x4a3a5a, wing = 0x5e4a72;
        for (int i = 0; i < 6; ++i) {
            if (f == 0) {
                p.line(7 - i, 7 - i / 2, 7 - i, 8, wing);
                p.line(9 + i, 7 - i / 2, 9 + i, 8, wing);
            } else {
                p.line(7 - i, 8, 7 - i, 9 + i / 2, wing);
                p.line(9 + i, 8, 9 + i, 9 + i / 2, wing);
            }
        }
        p.circle(8, 8.5, 2.3, body);
        p.set(7, 5, body);
        p.set(9, 5, body);
        p.set(7, 8, 0xff4a4a);
        p.set(9, 8, 0xff4a4a);
        p.outline(0x140e1a);
    });

    // -------------------------------------------------------------------- fx/ui
    atlas.add("shadow", 1, [](Painter& p, int, Rng&) { p.ellipse(8, 14, 5.5, 1.8, 0x000000, 110); });
    atlas.add("spark", 1, [](Painter& p, int, Rng&) {
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const double a = 1 - std::hypot(x + 0.5 - 8, y + 0.5 - 8) / 8;
                if (a > 0) p.set(x, y, 0xffffff, uint8_t(std::lround(255 * std::pow(a, 1.6))));
            }
    });
    atlas.add("white", 1, [](Painter& p, int, Rng&) { p.fill(0xffffff); });
    atlas.add("cursor", 1, [](Painter& p, int, Rng&) {
        const int corners[4][4] = {{0, 0, 1, 1}, {15, 0, -1, 1}, {0, 15, 1, -1}, {15, 15, -1, -1}};
        for (const auto& c : corners)
            for (int i = 0; i < 4; ++i) {
                p.set(c[0] + c[2] * i, c[1], 0xffffff);
                p.set(c[0], c[1] + c[3] * i, 0xffffff);
            }
    });
    return atlas;
}

}  // namespace game
