#include "game/content/headgear_fit.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/math.hpp"

namespace game {
using mm::Vec3;

namespace {
constexpr float SAMPLE_STEP = 0.003f;
constexpr int MOST_SAMPLES_PER_EDGE = 64;
constexpr float TIGHT_GAP = 0.006f, TIGHTEST = 0.80f, TOUCHING_SHARE = 0.04f, EAR_THROUGH_GEAR = 0.92f;
constexpr int FEWEST_CONTACTS = 12;
constexpr float FIT_FROM_HEIGHT = 0.12f, FIT_TO_HEIGHT = 0.75f, MOSTLY_ONE_WAY = 0.75f;
constexpr float FACE_FRONT = 0.72f, FACE_LOW = -0.45f, FACE_HIGH = 0.35f, CLOSED_SHARE = 0.85f;
constexpr float PLATE_THICKNESS = 0.006f, SMALLEST_CLOSED = 0.6f;
constexpr float HAIR_BELOW_GEAR = 0.004f, HAIR_GIVES_WAY = 0.030f, EAR_BELOW_GEAR = 0.003f, FACE_BEHIND_MASK = 0.003f;
constexpr float NAPE_TALL = 0.15f, NAPE_WIDE = 0.12f;

Vec3 positionOf(const mm::MeshVertex& v) { return {v.px, v.py, v.pz}; }

float touchingScale(std::vector<float>& ratios) {
    if (int(ratios.size()) < FEWEST_CONTACTS) return 1.0f;
    const auto touching = ratios.begin() + std::ptrdiff_t(float(ratios.size()) * TOUCHING_SHARE);
    std::nth_element(ratios.begin(), touching, ratios.end());
    return std::clamp(1.0f / *touching, TIGHTEST, 1.0f);
}

float middleShare(std::vector<float>& shares) {
    if (int(shares.size()) < FEWEST_CONTACTS) return 1.0f;
    const auto middle = shares.begin() + std::ptrdiff_t(shares.size() / 2);
    std::nth_element(shares.begin(), middle, shares.end());
    return std::clamp(*middle, SMALLEST_CLOSED, 1.0f);
}

bool mostlyOneWay(Vec3 way) { return std::max({std::abs(way.x), way.y, std::abs(way.z)}) > MOSTLY_ONE_WAY; }

float pushedInside(const DirectionalDepth& cover, float gap, mm::MeshVertex& v) {
    const Vec3 fromMiddle = positionOf(v) - cover.middle();
    const float distance = length(fromMiddle), room = std::max(cover.towards(positionOf(v)) - gap, 0.0f);
    if (distance <= room) return 0.0f;
    const Vec3 inside = cover.middle() + fromMiddle * (room / distance);
    v.px = inside.x, v.py = inside.y, v.pz = inside.z;
    return distance - room;
}

void dropTrianglesTouching(const std::vector<uint8_t>& dropped, mm::MeshData& mesh) {
    std::vector<uint32_t> kept;
    kept.reserve(mesh.indices.size());
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const uint32_t a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        if (!dropped[a] && !dropped[b] && !dropped[c]) kept.insert(kept.end(), {a, b, c});
    }
    mesh.indices = std::move(kept);
}
}  // namespace

size_t DirectionalDepth::cellOf(Vec3 fromMiddle) {
    const float around = std::atan2(fromMiddle.x, fromMiddle.z) / (2.0f * mm::PI) + 0.5f;
    const float up = std::atan2(fromMiddle.y, std::hypot(fromMiddle.x, fromMiddle.z)) / mm::PI + 0.5f;
    const int column = std::clamp(int(around * float(COLUMNS)), 0, COLUMNS - 1), row = std::clamp(int(up * float(ROWS)), 0, ROWS - 1);
    return size_t(row * COLUMNS + column);
}

Vec3 DirectionalDepth::direction(int column, int row) {
    const float around = ((float(column) + 0.5f) / float(COLUMNS) - 0.5f) * 2.0f * mm::PI;
    const float up = ((float(row) + 0.5f) / float(ROWS) - 0.5f) * mm::PI;
    return {std::sin(around) * std::cos(up), std::sin(up), std::cos(around) * std::cos(up)};
}

void DirectionalDepth::addPoint(Vec3 position) {
    const Vec3 fromMiddle = position - middle_;
    float& nearest = depth_[cellOf(fromMiddle)];
    nearest = std::min(nearest, length(fromMiddle));
}

void DirectionalDepth::add(const mm::MeshData& mesh) {
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const Vec3 a = positionOf(mesh.vertices[mesh.indices[t]]), ab = positionOf(mesh.vertices[mesh.indices[t + 1]]) - a, ac = positionOf(mesh.vertices[mesh.indices[t + 2]]) - a;
        const float longest = std::max({length(ab), length(ac), length(ac - ab)});
        const int steps = std::clamp(int(std::ceil(longest / SAMPLE_STEP)), 1, MOST_SAMPLES_PER_EDGE);
        for (int i = 0; i <= steps; ++i)
            for (int j = 0; j <= steps - i; ++j) addPoint(a + ab * (float(i) / float(steps)) + ac * (float(j) / float(steps)));
    }
}

void HeadgearFit::apply(mm::MeshData& gear) const {
    if (across == 1.0f && along == 1.0f && up == 1.0f) return;
    for (mm::MeshVertex& v : gear.vertices) {
        v.px = middle.x + (v.px - middle.x) * across;
        v.pz = middle.z + (v.pz - middle.z) * along;
        const float upright = v.py > middle.y || wholeHelmet ? up : 1.0f;
        v.py = middle.y + (v.py - middle.y) * upright;
        const Vec3 n = mm::unpackNormal10(v.normal);
        v.normal = mm::packNormal(mm::normalize(Vec3{n.x / across, n.y / upright, n.z / along}));
    }
}

HeadgearFit tightenedOnto(const DirectionalDepth& skull, const DirectionalDepth& gear) {
    std::vector<float> across, along;
    for (int row = 0; row < DirectionalDepth::ROWS; ++row)
        for (int column = 0; column < DirectionalDepth::COLUMNS; ++column) {
            const float bone = skull.at(column, row), worn = gear.at(column, row);
            const Vec3 way = DirectionalDepth::direction(column, row);
            if (bone == DirectionalDepth::NOTHING || worn == DirectionalDepth::NOTHING || way.y < FIT_FROM_HEIGHT || way.y > FIT_TO_HEIGHT) continue;
            const float level = std::hypot(way.x, way.z), room = worn / (bone + TIGHT_GAP);
            if (room < EAR_THROUGH_GEAR) continue;
            if (std::abs(way.x) > MOSTLY_ONE_WAY * level) across.push_back(room);
            if (std::abs(way.z) > MOSTLY_ONE_WAY * level) along.push_back(room);
        }
    return {skull.middle(), touchingScale(across), touchingScale(along)};
}

bool closesTheFace(const DirectionalDepth& gear) {
    int looked = 0, covered = 0;
    for (int row = 0; row < DirectionalDepth::ROWS; ++row)
        for (int column = 0; column < DirectionalDepth::COLUMNS; ++column) {
            const Vec3 way = DirectionalDepth::direction(column, row);
            if (way.z < FACE_FRONT || way.y < FACE_LOW || way.y > FACE_HIGH) continue;
            ++looked;
            covered += gear.at(column, row) != DirectionalDepth::NOTHING;
        }
    return float(covered) > CLOSED_SHARE * float(looked);
}

HeadgearFit inPlaceOfTheHead(const DirectionalDepth& skull, const DirectionalDepth& gear) {
    std::vector<float> shares;
    for (int row = 0; row < DirectionalDepth::ROWS; ++row)
        for (int column = 0; column < DirectionalDepth::COLUMNS; ++column) {
            const float bone = skull.at(column, row), worn = gear.at(column, row);
            const Vec3 way = DirectionalDepth::direction(column, row);
            if (bone == DirectionalDepth::NOTHING || worn == DirectionalDepth::NOTHING || way.y < FACE_LOW) continue;
            if (mostlyOneWay(way)) shares.push_back(bone / (worn + PLATE_THICKNESS));
        }
    const float even = middleShare(shares);
    return {skull.middle(), even, even, even, true};
}

void tuckHairUnder(const DirectionalDepth& gear, mm::MeshData& hair) {
    std::vector<uint8_t> dropped(hair.vertices.size(), 0);
    for (size_t i = 0; i < hair.vertices.size(); ++i) dropped[i] = pushedInside(gear, HAIR_BELOW_GEAR, hair.vertices[i]) > HAIR_GIVES_WAY;
    dropTrianglesTouching(dropped, hair);
}

void pressFaceBehind(const DirectionalDepth& gear, mm::MeshData& face) {
    for (mm::MeshVertex& v : face.vertices) pushedInside(gear, FACE_BEHIND_MASK, v);
}

void hideHeadUnder(const DirectionalDepth& helmet, float earsFrom, mm::MeshData& head) {
    std::vector<uint8_t> dropped(head.vertices.size(), 0);
    for (size_t i = 0; i < head.vertices.size(); ++i) {
        const Vec3 position = positionOf(head.vertices[i]), fromMiddle = position - helmet.middle();
        const bool ear = std::abs(fromMiddle.x) > earsFrom && fromMiddle.y > -earsFrom && fromMiddle.z < 0;
        dropped[i] = !ear && length(fromMiddle) > helmet.towards(position) - FACE_BEHIND_MASK;
    }
    dropTrianglesTouching(dropped, head);
}

void hideNapeUnder(const DirectionalDepth& helmet, mm::MeshData& skin) {
    std::vector<uint8_t> dropped(skin.vertices.size(), 0);
    for (size_t i = 0; i < skin.vertices.size(); ++i) {
        const Vec3 position = positionOf(skin.vertices[i]), fromMiddle = position - helmet.middle();
        const bool nape = fromMiddle.z < 0 && fromMiddle.y > -NAPE_TALL && std::abs(fromMiddle.x) < NAPE_WIDE;
        dropped[i] = nape && length(fromMiddle) > helmet.towards(position) - FACE_BEHIND_MASK;
    }
    dropTrianglesTouching(dropped, skin);
}

void hideEarsUnder(const DirectionalDepth& gear, float sideways, mm::MeshData& skin) {
    std::vector<uint8_t> dropped(skin.vertices.size(), 0);
    for (size_t i = 0; i < skin.vertices.size(); ++i) {
        const Vec3 position = positionOf(skin.vertices[i]);
        dropped[i] = std::abs(position.x - gear.middle().x) > sideways && length(position - gear.middle()) > gear.towards(position) - EAR_BELOW_GEAR;
    }
    dropTrianglesTouching(dropped, skin);
}

}  // namespace game
