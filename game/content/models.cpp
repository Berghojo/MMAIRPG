#include "game/content/models.hpp"

#include "engine/core/math.hpp"

namespace game {
using namespace mm;

namespace {

QuadStyle tex(const SpriteAtlas& atlas, const char* name, int variant = 0, uint32_t color = 0xffffffffu) {
    QuadStyle s;
    s.layer = float(atlas.index(name) + variant % std::max(1, atlas.count(name)));
    s.color = color;
    return s;
}

QuadStyle flame(const SpriteAtlas& atlas, float strength) {
    QuadStyle s;
    s.layer = float(atlas.index("flame"));
    s.frames = 2;
    s.flags = VF_EMISSIVE;
    s.color = packColor(255, 255, 255, uint32_t(std::min(255.f, strength * 64)));
    return s;
}

Light3D torchLight(double x, double y, double z) {
    Light3D l;
    l.x = x;
    l.y = y;
    l.z = z;
    l.color = 0xffa04a;
    l.radius = 8;
    l.intensity = 1.6f;
    l.flicker = 1;
    return l;
}

}  // namespace

void registerWorldModels(ChunkMesher& mesher) {
    mesher.registerModel("tree", [](MeshBuilder& mb, const ModelContext& c) {
        const float x = c.lx + 0.5f, z = c.lz + 0.5f, g = c.ground;
        const float trunkH = 1.3f + float(c.hash % 5) * 0.1f;
        const float size = 0.85f + float((c.hash >> 3) % 4) * 0.07f;
        const int variant = int((c.hash >> 6) % 2);
        mb.box({x - 0.12f, g, z - 0.12f}, {x + 0.12f, g + trunkH, z + 0.12f}, tex(c.atlas, "log"));
        QuadStyle leaves = tex(c.atlas, "leaves", variant);
        leaves.flags = VF_CUTAWAY;
        mb.box({x - size / 2, g + trunkH - 0.2f, z - size / 2}, {x + size / 2, g + trunkH + 0.8f, z + size / 2}, leaves);
        const float s2 = size * 0.62f;
        mb.box({x - s2 / 2, g + trunkH + 0.8f, z - s2 / 2}, {x + s2 / 2, g + trunkH + 1.25f, z + s2 / 2}, leaves);
    });

    mesher.registerModel("pine", [](MeshBuilder& mb, const ModelContext& c) {
        const float x = c.lx + 0.5f, z = c.lz + 0.5f, g = c.ground;
        const float scale = 0.9f + float(c.hash % 4) * 0.08f;
        mb.box({x - 0.1f, g, z - 0.1f}, {x + 0.1f, g + 0.7f, z + 0.1f}, tex(c.atlas, "log"));
        QuadStyle needles = tex(c.atlas, "pine_leaves");
        needles.flags = VF_CUTAWAY;
        float y = g + 0.5f;
        for (float w : {0.95f, 0.72f, 0.48f, 0.22f}) {
            const float hw = w * scale / 2, hh = 0.55f * scale;
            mb.box({x - hw, y, z - hw}, {x + hw, y + hh, z + hw}, needles);
            y += hh * 0.85f;
        }
    });

    mesher.registerModel("torch", [](MeshBuilder& mb, const ModelContext& c) {
        const float x = c.lx + 0.5f, z = c.lz + 0.5f, g = c.ground;
        mb.box({x - 0.06f, g, z - 0.06f}, {x + 0.06f, g + 0.85f, z + 0.06f}, tex(c.atlas, "log"));
        mb.box({x - 0.1f, g + 0.85f, z - 0.1f}, {x + 0.1f, g + 1.12f, z + 0.1f}, flame(c.atlas, 3));
        c.lights.push_back(torchLight(c.wx + 0.5, g + 1.25, c.wz + 0.5));
    });

    mesher.registerModel("wall_torch", [](MeshBuilder& mb, const ModelContext& c) {
        // a sconce on (up to two) exposed faces of the wall
        constexpr float DX[4] = {1, -1, 0, 0}, DZ[4] = {0, 0, 1, -1};
        int placed = 0;
        for (int k = 0; k < 4 && placed < 2; ++k) {
            if (!c.exposed[size_t(k)]) continue;
            ++placed;
            const float cx = c.lx + 0.5f + DX[k] * 0.6f, cz = c.lz + 0.5f + DZ[k] * 0.6f, y = c.top - 0.9f;
            mb.box({cx - 0.06f, y - 0.25f, cz - 0.06f}, {cx + 0.06f, y, cz + 0.06f}, tex(c.atlas, "log", 0, 0xff404040u));
            mb.box({cx - 0.09f, y, cz - 0.09f}, {cx + 0.09f, y + 0.24f, cz + 0.09f}, flame(c.atlas, 3));
            if (placed == 1) c.lights.push_back(torchLight(c.wx + 0.5 + DX[k] * 0.9, y + 0.3, c.wz + 0.5 + DZ[k] * 0.9));
        }
        if (placed == 0) c.lights.push_back(torchLight(c.wx + 0.5, c.top + 0.4, c.wz + 0.5));
    });
}

}  // namespace game
