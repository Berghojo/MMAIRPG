#include "game/content/ally_gear.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace game {
using namespace mm;

namespace {

constexpr int DONOR_LOD = 1;
constexpr float CELL = 0.06f;
constexpr float SEAM_HALF_WIDTH = 0.04f, KNEE_HEIGHT = 0.5f, CROTCH_HEIGHT = 0.72f;
constexpr int WIDEST_RING = 12;
constexpr int BONES = 256;

struct Cell {
    int x, y, z;
};

Cell cellOf(Vec3 p) { return {int(std::floor(p.x / CELL)), int(std::floor(p.y / CELL)), int(std::floor(p.z / CELL))}; }

uint64_t keyOf(Cell c) {
    const auto part = [](int v) { return uint64_t(v + 1024) & 0xffffu; };
    return part(c.x) | part(c.y) << 16 | part(c.z) << 32;
}

template <class Visit>
void eachOnRing(Cell c, int ring, Visit&& visit) {
    for (int x = -ring; x <= ring; ++x)
        for (int y = -ring; y <= ring; ++y)
            for (int z = -ring; z <= ring; ++z)
                if (std::max({std::abs(x), std::abs(y), std::abs(z)}) == ring) visit(Cell{c.x + x, c.y + y, c.z + z});
}

SkinInfluence strongestFour(const std::array<float, BONES>& weight, std::vector<uint8_t>& touched) {
    std::sort(touched.begin(), touched.end(), [&](uint8_t a, uint8_t b) { return weight[a] != weight[b] ? weight[a] > weight[b] : a < b; });
    const size_t kept = std::min<size_t>(4, touched.size());
    float sum = 0;
    for (size_t i = 0; i < kept; ++i) sum += weight[touched[i]];
    SkinInfluence out{};
    int left = 255;
    for (size_t i = kept; i-- > 0;) {
        const int share = i == 0 ? left : int(std::lround(weight[touched[i]] / sum * 255.0f));
        out.bone[i] = touched[i], out.weight[i] = uint8_t(share);
        left -= share;
    }
    return out;
}

}  // namespace

GearFitting::GearFitting(const CivilShapeModel& shape, const CivilianLook& look) {
    const CivilAssembly assembly = assembleCivilian(civilCatalog(), look, DONOR_LOD);
    for (int p = 0; p < assembly.count; ++p) {
        const CivilPiece& piece = assembly.pieces[size_t(p)];
        if (piece.kind == CivilPieceKind::Body) add(shape.body, false);
        if (piece.kind == CivilPieceKind::Garment) add(shape.garments[size_t(piece.index)], true);
    }
}

void GearFitting::add(const CivilLods& lods, bool garment) {
    for (const CivilMesh& m : lods[DONOR_LOD]) {
        if (m.mesh.skin.size() != m.mesh.vertices.size()) continue;
        for (size_t v = 0; v < m.mesh.vertices.size(); ++v) {
            const Vec3 at{m.mesh.vertices[v].px, m.mesh.vertices[v].py, m.mesh.vertices[v].pz};
            cells_[keyOf(cellOf(at))].push_back(uint32_t(places_.size()));
            places_.push_back(at);
            influences_.push_back(m.mesh.skin[v]);
            skirted_ |= garment && at.z < 0 && std::abs(at.x) < SEAM_HALF_WIDTH && at.y > KNEE_HEIGHT && at.y < CROTCH_HEIGHT;
        }
    }
}

SkinInfluence GearFitting::influenceAt(Vec3 at, float blendMetres) const {
    thread_local std::vector<std::pair<float, uint32_t>> found;
    found.clear();
    const Cell home = cellOf(at);
    float nearest = 1e9f;
    for (int ring = 0; ring <= WIDEST_RING && float(ring - 1) * CELL <= nearest + blendMetres; ++ring)
        eachOnRing(home, ring, [&](Cell c) {
            const auto cell = cells_.find(keyOf(c));
            if (cell == cells_.end()) return;
            for (uint32_t i : cell->second) {
                const float d = length(places_[i] - at);
                nearest = std::min(nearest, d);
                found.push_back({d, i});
            }
        });
    if (found.empty())
        for (uint32_t i = 0; i < places_.size(); ++i) {
            const float d = length(places_[i] - at);
            nearest = std::min(nearest, d);
            found.push_back({d, i});
        }
    std::array<float, BONES> weight{};
    thread_local std::vector<uint8_t> touched;
    touched.clear();
    for (const auto& [distance, i] : found) {
        const float beyond = (distance - nearest) / blendMetres;
        if (beyond > 1.0f) continue;
        const float share = (1.0f - beyond) * (1.0f - beyond) + 1e-4f;
        for (int k = 0; k < 4; ++k) {
            const uint8_t bone = influences_[i].bone[k];
            if (influences_[i].weight[k] == 0) continue;
            if (weight[bone] == 0) touched.push_back(bone);
            weight[bone] += share * float(influences_[i].weight[k]);
        }
    }
    return strongestFour(weight, touched);
}

void GearFitting::fit(MeshData& piece, float blendMetres, float overSkirtMetres) const {
    piece.skin.resize(piece.vertices.size());
    for (size_t v = 0; v < piece.vertices.size(); ++v) {
        const Vec3 at{piece.vertices[v].px, piece.vertices[v].py, piece.vertices[v].pz};
        piece.skin[v] = influenceAt(at, skirted_ && at.z < 0 ? std::min(blendMetres, overSkirtMetres) : blendMetres);
    }
}

}  // namespace game
