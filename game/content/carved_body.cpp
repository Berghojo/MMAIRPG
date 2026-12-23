#include "game/content/carved_body.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

#include "game/content/carved_head.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/sculpt.hpp"

namespace game {

using mm::MeshData;
using mm::MeshVertex;
using mm::SkinInfluence;
using mm::Vec3;
using sculpt::Sculptor;

namespace {

constexpr float CENTIMETRE = 0.01f, BONE_STEPS = 255.0f;
constexpr float CREASE_DARKENS = 0.62f;
constexpr float DRAWN_IN = 0.008f, FINGERS_DRAWN_IN = 0.0015f;
constexpr size_t ANCHORS = 6;
constexpr int LEAST_BONE_WEIGHT = 90;

struct Anchor {
    std::array<uint32_t, ANCHORS> vertex{};
    std::array<float, ANCHORS> share{};
};

using PartAnchors = std::vector<Anchor>;

constexpr float PACKED_NORMAL_STEP = 1.0f / 511.0f;

Vec3 packedNormal(uint32_t packed) {
    return Vec3{float(int32_t(packed << 22) >> 22), float(int32_t(packed << 12) >> 22), float(int32_t(packed << 2) >> 22)} * PACKED_NORMAL_STEP;
}

int boneOf(const CarvedVertex& v) { return int(std::lround(v.jaw * BONE_STEPS)); }

Vec3 position(const MeshVertex& v) { return {v.px, v.py, v.pz}; }

int weightOn(const SkinInfluence& skin, int bone) {
    int weight = 0;
    for (int k = 0; k < 4; ++k)
        if (skin.bone[k] == bone) weight += skin.weight[k];
    return weight;
}

Anchor nearestOnBone(const HumanBody& body, int bone, Vec3 p) {
    Anchor anchor;
    std::array<float, ANCHORS> nearest;
    nearest.fill(1e9f);
    for (size_t i = 0; i < body.body.vertices.size(); ++i) {
        if (weightOn(body.body.skin[i], bone) < LEAST_BONE_WEIGHT) continue;
        const Vec3 away = position(body.body.vertices[i]) - p;
        const float distance = mm::dot(away, away);
        if (distance >= nearest.back()) continue;
        size_t at = ANCHORS - 1;
        for (; at > 0 && nearest[at - 1] > distance; --at) nearest[at] = nearest[at - 1], anchor.vertex[at] = anchor.vertex[at - 1];
        nearest[at] = distance, anchor.vertex[at] = uint32_t(i);
    }
    float sum = 0;
    for (size_t k = 0; k < ANCHORS; ++k) sum += anchor.share[k] = 1.0f / (nearest[k] + 1e-4f);
    for (float& share : anchor.share) share /= sum;
    return anchor;
}

struct FittedAsset {
    HumanBody reference;
    std::vector<std::array<PartAnchors, CHARACTER_LODS>> anchors;
};

const FittedAsset& fittedAsset(const std::string& name, const CarvedAsset& asset, Species species, bool feminine) {
    static std::mutex guard;
    static std::map<std::string, FittedAsset> known;
    const std::lock_guard<std::mutex> lock(guard);
    const auto found = known.find(name);
    if (found != known.end()) return found->second;
    FittedAsset fitted{buildHumanBody(nakedAppearance(species, feminine)), {}};
    fitted.anchors.resize(asset.parts.size());
    for (size_t part = 0; part < asset.parts.size(); ++part)
        for (size_t lod = 0; lod < CHARACTER_LODS; ++lod)
            for (const CarvedVertex& v : asset.parts[part].lods[lod].vertices)
                fitted.anchors[part][lod].push_back(nearestOnBone(fitted.reference, boneOf(v), v.pos * CENTIMETRE));
    return known.emplace(name, std::move(fitted)).first->second;
}

std::string carvedBodyName(const Appearance& look) {
    if (look.species != Species::Ratfolk && look.species != Species::Automaton) return {};
    return std::string(look.species == Species::Ratfolk ? "ratfolk" : "automaton") + (feminineSkin(look) ? "_f" : "_m");
}

bool replacedByProsthetic(const Sculptor& S, int bone) {
    for (size_t side = 0; side < 2; ++side) {
        const bool otherArm = S.look.prosthetic(ProstheticSlot(P_ARM_L + int(side))) > 0, otherLeg = S.look.prosthetic(ProstheticSlot(P_LEG_L + int(side))) > 0;
        if (otherArm && (bone == S.r.foreArm[side] || bone == S.r.hand[side])) return true;
        if (otherLeg && (bone == S.r.shin[side] || bone == S.r.foot[side])) return true;
    }
    return false;
}

MeshVertex rendered(const CarvedVertex& v, Vec3 at) {
    MeshVertex out{};
    out.px = at.x, out.py = at.y, out.pz = at.z;
    out.normal = mm::packNormal(v.normal);
    out.tangent = mm::packTangent({1, 0, 0});
    out.wind = uint8_t(std::lround(255.0f * std::max(v.edge, 0.0f)));
    out.ao = uint8_t(std::lround(255.0f * (1.0f + CREASE_DARKENS * std::min(v.edge, 0.0f))));
    return out;
}

MeshData moved(const Sculptor& S, const FittedAsset& fitted, const CarvedMesh& mesh, const PartAnchors& anchors) {
    MeshData out;
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        const CarvedVertex& v = mesh.vertices[i];
        Vec3 shift{};
        for (size_t k = 0; k < ANCHORS; ++k) {
            const uint32_t at = anchors[i].vertex[k];
            shift += (position(S.mh->body.vertices[at]) - position(fitted.reference.body.vertices[at])) * anchors[i].share[k];
        }
        out.vertices.push_back(rendered(v, v.pos * CENTIMETRE + shift));
        SkinInfluence skin;
        skin.bone[0] = uint8_t(boneOf(v));
        skin.weight[0] = 255;
        out.skin.push_back(skin);
    }
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
        if (!replacedByProsthetic(S, boneOf(mesh.vertices[mesh.indices[t]]))) out.indices.insert(out.indices.end(), {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]});
    return out;
}

}  // namespace

bool hasCarvedBody(const Appearance& look) {
    const std::string name = carvedBodyName(look);
    return !name.empty() && humanBodyAvailable() && cachedCarvedAsset(name, "bodies") != nullptr;
}

MeshData underPlates(const MeshData& skin, const HumanoidRig& rig) {
    MeshData out = skin;
    for (size_t i = 0; i < out.vertices.size(); ++i) {
        MeshVertex& v = out.vertices[i];
        const float hand = float(weightOn(out.skin[i], rig.hand[0]) + weightOn(out.skin[i], rig.hand[1])) / 255.0f;
        const Vec3 inward = packedNormal(v.normal) * (hand * (DRAWN_IN - FINGERS_DRAWN_IN) - DRAWN_IN);
        v.px += inward.x, v.py += inward.y, v.pz += inward.z;
        v.u = v.v = 0;
    }
    return out;
}

std::array<CharacterLod, CHARACTER_LODS> carvedBodyParts(const Sculptor& S) {
    std::array<CharacterLod, CHARACTER_LODS> out;
    const std::string name = carvedBodyName(S.look);
    const CarvedAsset* asset = cachedCarvedAsset(name, "bodies");
    if (!asset || !S.mh) return out;
    const FittedAsset& fitted = fittedAsset(name, *asset, S.look.species, feminineSkin(S.look));
    for (size_t part = 0; part < asset->parts.size(); ++part)
        for (size_t lod = 0; lod < CHARACTER_LODS; ++lod)
            out[lod].slots[size_t(asset->parts[part].slot)] = moved(S, fitted, asset->parts[part].lods[lod], fitted.anchors[part][lod]);
    return out;
}

}  // namespace game
