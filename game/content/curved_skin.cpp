#include "game/content/curved_skin.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <utility>

namespace game {
using namespace mm;

namespace {

constexpr float VISIBLE_BEND = 0.00015f;
constexpr int SPLIT_ROUNDS = 2;
constexpr float CREASE_COSINE = 0.5f;
constexpr size_t INFLUENCES = 4;

Vec3 positionOf(const MeshVertex& v) { return {v.px, v.py, v.pz}; }

/** How far the curved surface lies away from the middle of the edge a-b (cubic edge of a PN triangle). */
Vec3 bendOfEdge(const MeshVertex& a, const MeshVertex& b) {
    const Vec3 na = normalize(unpackPackedVec3(a.normal)), nb = normalize(unpackPackedVec3(b.normal));
    if (dot(na, nb) < CREASE_COSINE) return {0, 0, 0};
    const Vec3 along = positionOf(b) - positionOf(a);
    return na * (-dot(along, na) / 8.0f) + nb * (dot(along, nb) / 8.0f);
}

uint8_t middle(uint8_t a, uint8_t b) { return uint8_t((int(a) + int(b) + 1) / 2); }

MeshVertex middleVertex(const MeshVertex& a, const MeshVertex& b, Vec3 bend) {
    MeshVertex out = a;
    const Vec3 p = (positionOf(a) + positionOf(b)) * 0.5f + bend;
    out.px = p.x, out.py = p.y, out.pz = p.z;
    out.normal = packNormal(normalize(unpackPackedVec3(a.normal) + unpackPackedVec3(b.normal)));
    const Vec3 tangent = unpackPackedVec3(a.tangent) + unpackPackedVec3(b.tangent);
    if (length(tangent) > 0.1f) out.tangent = packTangent(normalize(tangent), unpackTangentSign(a.tangent));
    out.u = (a.u + b.u) * 0.5f, out.v = (a.v + b.v) * 0.5f;
    out.wind = middle(a.wind, b.wind), out.ao = middle(a.ao, b.ao);
    out.r = middle(a.r, b.r), out.g = middle(a.g, b.g), out.b = middle(a.b, b.b), out.a = middle(a.a, b.a);
    return out;
}

SkinInfluence middleInfluence(const SkinInfluence& a, const SkinInfluence& b) {
    std::array<std::pair<int, int>, INFLUENCES * 2> shares{};
    size_t used = 0;
    for (const SkinInfluence* side : {&a, &b})
        for (size_t k = 0; k < INFLUENCES; ++k) {
            if (side->weight[k] == 0) continue;
            const int bone = side->bone[k];
            const auto known = std::find_if(shares.begin(), shares.begin() + long(used), [&](const auto& share) { return share.second == bone; });
            if (known != shares.begin() + long(used)) known->first += side->weight[k];
            else shares[used++] = {int(side->weight[k]), bone};
        }
    std::sort(shares.begin(), shares.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
    used = std::min(used, INFLUENCES);
    int total = 0;
    for (size_t k = 0; k < used; ++k) total += shares[k].first;
    SkinInfluence out;
    if (total == 0) return a;
    int left = 255;
    for (size_t k = used; k-- > 1;) {
        out.bone[k] = uint8_t(shares[k].second);
        out.weight[k] = uint8_t(shares[k].first * 255 / total);
        left -= out.weight[k];
    }
    out.bone[0] = uint8_t(shares[0].second);
    out.weight[0] = uint8_t(left);
    return out;
}

class EdgeSplitter {
public:
    explicit EdgeSplitter(const MeshData& source) : out_{source.vertices, {}, source.skin} {}

    void split(const uint32_t* corner) {
        std::array<std::optional<uint32_t>, 3> mid;
        int splits = 0;
        for (size_t k = 0; k < 3; ++k) {
            mid[k] = middleOf(corner[k], corner[(k + 1) % 3]);
            splits += mid[k].has_value();
        }
        size_t first = 0;
        if (splits == 1)
            while (!mid[first]) ++first;
        if (splits == 2)
            while (mid[(first + 2) % 3]) ++first;
        const uint32_t a = corner[first], b = corner[(first + 1) % 3], c = corner[(first + 2) % 3];
        const auto ab = mid[first], bc = mid[(first + 1) % 3], ca = mid[(first + 2) % 3];
        if (splits == 0) add(a, b, c);
        if (splits == 1) add(a, *ab, c), add(*ab, b, c);
        if (splits == 2) add(*ab, b, *bc), add(a, *ab, *bc), add(a, *bc, c);
        if (splits == 3) add(a, *ab, *ca), add(*ab, b, *bc), add(*ca, *bc, c), add(*ab, *bc, *ca);
    }
    MeshData take() { return std::move(out_); }

private:
    void add(uint32_t a, uint32_t b, uint32_t c) { out_.indices.insert(out_.indices.end(), {a, b, c}); }

    std::optional<uint32_t> middleOf(uint32_t from, uint32_t to) {
        const std::pair<uint32_t, uint32_t> edge = std::minmax(from, to);
        const auto known = middles_.find(edge);
        if (known != middles_.end()) return known->second;
        std::optional<uint32_t> index;
        const MeshVertex a = out_.vertices[edge.first], b = out_.vertices[edge.second];
        const Vec3 bend = bendOfEdge(a, b);
        if (length(bend) > VISIBLE_BEND) {
            index = uint32_t(out_.vertices.size());
            out_.vertices.push_back(middleVertex(a, b, bend));
            if (!out_.skin.empty()) out_.skin.push_back(middleInfluence(out_.skin[edge.first], out_.skin[edge.second]));
        }
        middles_.emplace(edge, index);
        return index;
    }

    MeshData out_;
    std::map<std::pair<uint32_t, uint32_t>, std::optional<uint32_t>> middles_;
};

}  // namespace

MeshData roundedAlongNormals(const MeshData& md) {
    MeshData mesh = md;
    for (int round = 0; round < SPLIT_ROUNDS; ++round) {
        EdgeSplitter splitter(mesh);
        for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) splitter.split(&mesh.indices[t]);
        mesh = splitter.take();
    }
    return mesh;
}

}  // namespace game
