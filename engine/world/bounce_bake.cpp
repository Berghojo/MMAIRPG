#include "engine/world/bounce_bake.hpp"

#include <algorithm>
#include <cmath>

namespace mm {
namespace {
constexpr int RAYS = 48;
constexpr float REACH = 90.0f, SUN_REACH = 160.0f, SURFACE_GAP = 0.05f;
constexpr float MASONRY_ALBEDO = 0.5f;
constexpr float SKY_OFF_WALLS = 0.3f;
constexpr float COSINE_BAND = 2.0f / 3.0f;
constexpr float BURIED_DISTANCE = 0.35f, BURIED_SHARE = 0.4f;
constexpr float LAMP_CELL = 16.0f, LAMP_CORE = 0.1f;

std::array<Vec3, RAYS> evenDirections() {
    std::array<Vec3, RAYS> out;
    const float turn = PI * (3.0f - std::sqrt(5.0f));
    for (int i = 0; i < RAYS; ++i) {
        const float y = 1.0f - (2.0f * float(i) + 1.0f) / float(RAYS);
        const float ring = std::sqrt(1.0f - y * y), angle = turn * float(i);
        out[size_t(i)] = {std::cos(angle) * ring, y, std::sin(angle) * ring};
    }
    return out;
}

void gather(Vec4& field, Vec3 dir, float light) {
    const float mean = light / float(RAYS), towards = mean * 3.0f * COSINE_BAND;
    field.x += dir.x * towards;
    field.y += dir.y * towards;
    field.z += dir.z * towards;
    field.w += mean;
}
}  // namespace

LampGrid::LampGrid(std::vector<PointLight> lamps) : lamps_(std::move(lamps)) {
    if (lamps_.empty()) return;
    float x1 = -1e9f, z1 = -1e9f;
    x0_ = z0_ = 1e9f;
    for (const PointLight& l : lamps_) {
        x0_ = std::min(x0_, l.pos.x - l.radius);
        z0_ = std::min(z0_, l.pos.z - l.radius);
        x1 = std::max(x1, l.pos.x + l.radius);
        z1 = std::max(z1, l.pos.z + l.radius);
    }
    cols_ = int((x1 - x0_) / LAMP_CELL) + 1;
    rows_ = int((z1 - z0_) / LAMP_CELL) + 1;
    starts_.assign(size_t(cols_) * size_t(rows_) + 1, 0);
    const auto eachCell = [&](const PointLight& l, auto&& visit) {
        const int i0 = int((l.pos.x - l.radius - x0_) / LAMP_CELL), i1 = std::min(cols_ - 1, int((l.pos.x + l.radius - x0_) / LAMP_CELL));
        const int j0 = int((l.pos.z - l.radius - z0_) / LAMP_CELL), j1 = std::min(rows_ - 1, int((l.pos.z + l.radius - z0_) / LAMP_CELL));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) visit(size_t(j) * size_t(cols_) + size_t(i));
    };
    for (const PointLight& l : lamps_) eachCell(l, [&](size_t cell) { ++starts_[cell + 1]; });
    for (size_t c = 1; c < starts_.size(); ++c) starts_[c] += starts_[c - 1];
    members_.resize(starts_.back());
    std::vector<uint32_t> next(starts_.begin(), starts_.end() - 1);
    for (size_t k = 0; k < lamps_.size(); ++k) eachCell(lamps_[k], [&](size_t cell) { members_[next[cell]++] = uint32_t(k); });
}

int LampGrid::cellOf(float x, float z) const {
    if (cols_ == 0 || x < x0_ || z < z0_) return -1;
    const int i = int((x - x0_) / LAMP_CELL), j = int((z - z0_) / LAMP_CELL);
    return i < cols_ && j < rows_ ? j * cols_ + i : -1;
}

Vec3 LampGrid::arriving(Vec3 at, Vec3 normal) const {
    Vec3 sum{0, 0, 0};
    const int cell = cellOf(at.x, at.z);
    if (cell < 0) return sum;
    for (uint32_t m = starts_[size_t(cell)]; m < starts_[size_t(cell) + 1]; ++m) {
        const PointLight& l = lamps_[members_[m]];
        const Vec3 to = l.pos - at;
        const float d2 = dot(to, to), r2 = l.radius * l.radius;
        const float facing = dot(to, normal);
        if (d2 >= r2 || facing <= 0) continue;
        const float window = 1.0f - (d2 / r2) * (d2 / r2);
        sum = sum + l.colour * (window * window / (d2 + LAMP_CORE) * facing / std::sqrt(std::max(d2, 1e-6f)));
    }
    return sum;
}

BounceColumn bakeBounceColumn(const MeshCollisionBvh& world, const LampGrid& lamps, const std::array<Vec3, BOUNCE_SUNS>& suns, float x, float z,
                              float fallbackGround) {
    static const std::array<Vec3, RAYS> directions = evenDirections();
    BounceColumn out;
    out.ground = world.terrainHeight(x, z, fallbackGround);
    std::array<bool, BOUNCE_LAYERS> buried{};
    for (int layer = 0; layer < BOUNCE_LAYERS; ++layer) {
        const Vec3 at{x, out.ground + bounceLayerHeight(layer), z};
        Vec4 &sky = out.sky[size_t(layer)], &lamp = out.lamps[size_t(layer)];
        int touching = 0;
        for (const Vec3 dir : directions) {
            float reached = 0;
            Vec3 normal{0, 1, 0};
            if (!world.raycast(at, dir, REACH, reached, &normal)) {
                gather(sky, dir, 1.0f);
                continue;
            }
            if (dot(normal, dir) > 0) normal = normal * -1.0f;
            const bool floor = normal.y > 0.7f && dir.y < 0;
            if (reached < BURIED_DISTANCE && !floor) ++touching;
            gather(sky, dir, floor ? 1.0f : SKY_OFF_WALLS);
            const Vec3 hit = at + dir * reached + normal * SURFACE_GAP;
            for (int s = 0; s < BOUNCE_SUNS; ++s) {
                const Vec3 sun = suns[size_t(s)];
                const float facing = dot(normal, sun);
                float blocked = 0;
                if (sun.y <= 0 || facing <= 0 || world.raycast(hit, sun, SUN_REACH, blocked)) continue;
                gather(out.suns[size_t(s) * BOUNCE_LAYERS + size_t(layer)], dir, facing * MASONRY_ALBEDO / PI);
            }
            const Vec3 glow = lamps.arriving(hit, normal) * (MASONRY_ALBEDO / PI / float(RAYS));
            lamp.x += glow.x;
            lamp.y += glow.y;
            lamp.z += glow.z;
        }
        buried[size_t(layer)] = float(touching) > BURIED_SHARE * float(RAYS);
    }
    for (int layer = BOUNCE_LAYERS - 2; layer >= 0; --layer) {
        if (!buried[size_t(layer)]) continue;
        out.sky[size_t(layer)] = out.sky[size_t(layer) + 1];
        out.lamps[size_t(layer)] = out.lamps[size_t(layer) + 1];
        for (int s = 0; s < BOUNCE_SUNS; ++s) out.suns[size_t(s) * BOUNCE_LAYERS + size_t(layer)] = out.suns[size_t(s) * BOUNCE_LAYERS + size_t(layer) + 1];
    }
    return out;
}

}  // namespace mm
