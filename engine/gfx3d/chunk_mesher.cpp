#include "engine/gfx3d/chunk_mesher.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/math.hpp"
#include "engine/core/rng.hpp"

namespace mm {
namespace {

constexpr float BOTTOM = -3;  // lowest drawn level
constexpr int DX[4] = {1, -1, 0, 0};
constexpr int DZ[4] = {0, 0, 1, -1};
constexpr int FACE_DIR[4] = {0, 1, 4, 5};  // MeshBuilder::boxFace direction per neighbour

float aoValue(bool s1, bool s2, bool c) {
    const int occ = (s1 && s2) ? 3 : int(s1) + int(s2) + int(c);
    static const float table[4] = {1.0f, 0.78f, 0.62f, 0.48f};
    return table[occ];
}

uint32_t tintPacked(uint32_t hex, float jitter, uint32_t h, uint8_t alpha = 255) {
    const float b = 1 - jitter * float((h >> 12) & 255) / 255.f;
    auto ch = [&](int s) { return uint32_t(std::lround(float((hex >> s) & 255) * b)); };
    return packColor(ch(16), ch(8), ch(0), alpha);
}

}  // namespace

ChunkMesher::ChunkMesher(World& world, const SpriteAtlas& atlas) : world_(world), atlas_(atlas) {
    const TileRegistry& reg = world.registry();
    for (const TileDef& d : reg.defs()) {
        TileStyle s;
        const std::string& topName = d.top.empty() ? d.sprite : d.top;
        const std::string& sideName = !d.side.empty() ? d.side : !d.face.empty() ? d.face : topName;
        const std::string& lowerName = d.sideLower.empty() ? sideName : d.sideLower;
        s.top = atlas.index(topName);
        s.topCount = std::max(1, atlas.count(topName));
        s.side = atlas.index(sideName);
        s.sideCount = std::max(1, atlas.count(sideName));
        s.lower = atlas.index(lowerName);
        s.lowerCount = std::max(1, atlas.count(lowerName));
        s.surface = atlas.index(d.sprite);
        s.surfaceCount = std::max(1, atlas.count(d.sprite));
        s.animated = d.animated;
        s.under = d.under.empty() ? -1 : d.under == "auto" ? -2 : int(reg.id(d.under));
        styles_.push_back(s);
    }
}

float ChunkMesher::groundTopOf(uint8_t tile, int x, int z, uint8_t g) const {
    const TileDef& d = world_.registry().get(tile);
    switch (d.shape) {
        case Shape::Wall: return float(g) + d.wallHeight + float(hash2(0x3d11, x, z) % 2) * (d.wallHeight >= 3 ? 1.f : 0.f);
        case Shape::Liquid: return float(g) - 1;
        default: return float(g);
    }
}

float ChunkMesher::columnTop(int x, int z) { return groundTopOf(world_.getTile(x, z), x, z, world_.heightAt(x, z)); }

float ChunkMesher::standHeight(int x, int z) {
    const uint8_t t = world_.getTile(x, z);
    const TileDef& d = world_.registry().get(t);
    if (d.shape == Shape::Liquid) return float(world_.heightAt(x, z)) - 0.2f;
    return columnTop(x, z);
}

uint8_t ChunkMesher::autoGround(int x, int z) {
    const TileRegistry& reg = world_.registry();
    for (int k = 0; k < 4; ++k) {
        const uint8_t t = world_.getTile(x + DX[k], z + DZ[k]);
        if (reg.solid[t] || styles_[t].under == -2) continue;
        return styles_[t].under >= 0 ? uint8_t(styles_[t].under) : t;
    }
    return reg.defaultGround;
}

void ChunkMesher::build(const Chunk& chunk, ChunkMeshData& out) {
    out.opaque.clear();
    out.water.clear();
    out.lights.clear();
    out.minY = 1e9f;
    out.maxY = -1e9f;
    const TileRegistry& reg = world_.registry();
    const int ox = chunk.tileX(), oz = chunk.tileY();

    // column tops including a 1-tile border (for side faces and AO)
    constexpr int N = CHUNK_SIZE + 2;
    std::array<float, N * N> tops{};
    for (int z = -1; z <= CHUNK_SIZE; ++z)
        for (int x = -1; x <= CHUNK_SIZE; ++x) {
            const bool inside = x >= 0 && z >= 0 && x < CHUNK_SIZE && z < CHUNK_SIZE;
            const int wx = ox + x, wz = oz + z;
            tops[size_t((z + 1) * N + x + 1)] =
                inside ? groundTopOf(chunk.get(x, z), wx, wz, chunk.height[size_t(Chunk::index(x, z))]) : columnTop(wx, wz);
        }
    auto topAt = [&](int lx, int lz) { return tops[size_t((lz + 1) * N + lx + 1)]; };

    for (int lz = 0; lz < CHUNK_SIZE; ++lz)
        for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
            const uint8_t id = chunk.get(lx, lz);
            const TileDef& def = reg.get(id);
            const TileStyle& st = styles_[id];
            const int wx = ox + lx, wz = oz + lz;
            const uint8_t g = chunk.height[size_t(Chunk::index(lx, lz))];
            const uint32_t h = hash2(0x7a11, wx, wz);
            const float top = topAt(lx, lz);
            const float fx = float(lx), fz = float(lz);
            out.minY = std::min(out.minY, BOTTOM);
            out.maxY = std::max(out.maxY, top + 4);

            // ground / wall style: plants and models stand on their `under` tile
            const TileStyle* ground = &st;
            const TileDef* groundDef = &def;
            if (def.shape == Shape::Cross || def.shape == Shape::Decal || def.shape == Shape::Model) {
                int u = st.under;
                if (u == -2) u = autoGround(wx, wz);
                if (u >= 0) {
                    ground = &styles_[size_t(u)];
                    groundDef = &reg.get(uint8_t(u));
                }
            }
            const bool emissiveGround = groundDef->emissive > 0;
            QuadStyle base;
            base.color = tintPacked(groundDef->tint, groundDef->jitter, h);
            if (emissiveGround) {
                base.flags |= VF_EMISSIVE;
                base.color = (base.color & 0x00ffffffu) | (uint32_t(std::min(255.f, groundDef->emissive * 64)) << 24);
            }

            // top face with AO from the 8 neighbours (liquids: the bed under the surface)
            if (def.shape != Shape::Liquid || def.emissive == 0) {
                QuadStyle s = base;
                const bool liquidBed = def.shape == Shape::Liquid;
                s.layer = layerFor(ground->top, ground->topCount, ground->animated && !liquidBed, h);
                s.frames = uint8_t(ground->animated && !liquidBed ? ground->topCount : 1);
                if (liquidBed) {
                    s.flags = 0;
                    s.color = tintPacked(0xffffff, 0.1f, h);
                }
                float ao[4];
                const int cdx[4] = {-1, 1, 1, -1}, cdz[4] = {1, 1, -1, -1};
                for (int c = 0; c < 4; ++c)
                    ao[c] = aoValue(topAt(lx + cdx[c], lz) > top, topAt(lx, lz + cdz[c]) > top, topAt(lx + cdx[c], lz + cdz[c]) > top);
                out.opaque.boxFace({fx, top - 1, fz}, {fx + 1, top, fz + 1}, 2, s, ao);
            }

            // side faces, one quad per block so textures tile
            for (int k = 0; k < 4; ++k) {
                const float nt = std::max(topAt(lx + DX[k], lz + DZ[k]), BOTTOM);
                if (nt >= top) continue;
                for (float y = top; y > nt; y -= 1) {
                    const float y0 = std::max(nt, y - 1);
                    const bool upper = y == top;
                    QuadStyle s = base;
                    if (upper) {
                        s.layer = layerFor(st.side, st.sideCount, st.animated, h + uint32_t(k));
                        s.frames = uint8_t(st.animated ? st.sideCount : 1);
                    } else {
                        s.layer = layerFor(st.lower, st.lowerCount, false, h + uint32_t(k) + uint32_t(y * 7));
                    }
                    if (def.shape == Shape::Liquid || def.shape == Shape::Cross || def.shape == Shape::Decal || def.shape == Shape::Model) {
                        // columns under plants/models use their ground's side textures
                        s.layer = layerFor(upper ? ground->side : ground->lower, upper ? ground->sideCount : ground->lowerCount, false, h);
                        s.frames = 1;
                    }
                    const float bottomAo = y0 <= nt + 0.01f ? 0.55f : 1.f;
                    const float ao[4] = {bottomAo, bottomAo, 1.f, 1.f};
                    // keep the texture aligned to whole blocks for partial (top) segments
                    out.opaque.boxFace({fx, y0, fz}, {fx + 1, y, fz + 1}, FACE_DIR[k], s, ao);
                }
            }

            // liquids
            if (def.shape == Shape::Liquid) {
                const float surface = float(g) - 0.2f;
                QuadStyle s;
                s.layer = float(st.surface);
                s.frames = uint8_t(st.surfaceCount);
                s.flags = VF_LIQUID;
                s.color = tintPacked(def.tint, 0, h);
                if (def.emissive > 0) {
                    s.flags |= VF_EMISSIVE;
                    s.color = (s.color & 0x00ffffffu) | (uint32_t(std::min(255.f, def.emissive * 64)) << 24);
                    out.opaque.boxFace({fx, surface - 1, fz}, {fx + 1, surface, fz + 1}, 2, s);
                } else {
                    out.water.boxFace({fx, surface - 1, fz}, {fx + 1, surface, fz + 1}, 2, s);
                }
            }

            // plants / decals
            QuadStyle sprite;
            sprite.layer = layerFor(st.top, st.topCount, st.animated, h);
            sprite.frames = uint8_t(st.animated ? st.topCount : 1);
            sprite.flags = VF_CUTOUT;
            sprite.color = tintPacked(def.tint, def.jitter, h);
            if (def.emissive > 0) {
                sprite.flags |= VF_EMISSIVE;
                sprite.color = (sprite.color & 0x00ffffffu) | (uint32_t(std::min(255.f, def.emissive * 64)) << 24);
            }
            if (def.shape == Shape::Cross) {
                if (!def.emissive) sprite.flags |= VF_WIND;
                const float jx = (float((h >> 4) & 15) / 15.f - 0.5f) * 0.3f, jz = (float((h >> 8) & 15) / 15.f - 0.5f) * 0.3f;
                out.opaque.cross({fx + 0.5f + jx, top, fz + 0.5f + jz}, 0.55f, 1.0f, sprite);
            } else if (def.shape == Shape::Decal) {
                static const float uv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
                const Vec3 p[4] = {{fx, top + 0.02f, fz + 1}, {fx + 1, top + 0.02f, fz + 1}, {fx + 1, top + 0.02f, fz}, {fx, top + 0.02f, fz}};
                out.opaque.quad(p, uv, {0, 1, 0}, sprite);
            }

            // custom models + lights
            const size_t lightsBefore = out.lights.size();
            if (!def.model.empty()) {
                auto it = models_.find(def.model);
                if (it != models_.end()) {
                    std::array<bool, 4> exposed{};
                    for (int k = 0; k < 4; ++k) exposed[size_t(k)] = topAt(lx + DX[k], lz + DZ[k]) < top - 0.5f;
                    const ModelContext ctx{wx, wz, fx, fz, float(g), top, h, exposed, atlas_, out.lights, double(ox), double(oz)};
                    it->second(out.opaque, ctx);
                }
            }
            if (def.light && out.lights.size() == lightsBefore) {
                Light3D l;
                l.x = wx + 0.5;
                l.z = wz + 0.5;
                l.y = (def.shape == Shape::Liquid ? g - 0.2 : top) + 0.7;
                l.color = def.light->color;
                l.radius = def.light->radius;
                l.intensity = def.light->intensity;
                l.flicker = def.light->flicker;
                out.lights.push_back(l);
            }
        }
}

}  // namespace mm
