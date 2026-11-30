#include <cmath>
#include <utility>

#include "game/content/sculpt.hpp"

namespace game::sculpt {

namespace {

constexpr float HAND_MADE_ARMOUR_CREASE = 35.0f;

mm::Vec3 mirroredIf(bool mirrored, mm::Vec3 p) { return {mirrored ? -p.x : p.x, p.y, p.z}; }

template <class Place>
mm::hs::Soup placed(const mm::hs::Soup& local, bool mirrored, const Place& place) {
    mm::hs::Soup out;
    out.p.reserve(local.p.size());
    for (const mm::Vec3& p : local.p) out.p.push_back(place(mirroredIf(mirrored, p)));
    out.idx = local.idx;
    if (mirrored)
        for (size_t t = 0; t + 2 < out.idx.size(); t += 3) std::swap(out.idx[t + 1], out.idx[t + 2]);
    return out;
}

template <class Place>
bool emitPlaced(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, const Place& place) {
    const std::string path = "armour/" + name + ".mmm";
    const std::optional<ModelAsset>& asset = cachedModelAsset(path);
    if (!asset) return false;
    const bool mirrored = side == 1;
    for (const ModelAssetPart& part : asset->parts) {
        Sculptor::Modelled piece;
        piece.bone = bone;
        piece.slot = resolveSlot(part.slot, roles);
        piece.crease = HAND_MADE_ARMOUR_CREASE;
        piece.soup = placed(part.lods.front(), mirrored, place);
        for (size_t lod = 1; lod < part.lods.size(); ++lod) piece.fartherLods.push_back(placed(part.lods[lod], mirrored, place));
        if (piece.fartherLods.empty()) piece.fartherLods.push_back(piece.soup);
        S.modelled.push_back(std::move(piece));
    }
    return true;
}

}  // namespace

mm::Vec3 wrapAroundLimb(const Loft& limb, mm::Vec3 nominal) {
    const mm::Vec3 rel = nominal - limb.o;
    const float t = dot(rel, limb.ay), x = dot(rel, limb.ax), z = dot(rel, limb.az);
    const float height = std::sqrt(x * x + z * z) - NOMINAL_LIMB_RADIUS;
    return limb.point(t, std::atan2(x, z), height);
}

bool emitArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, float scale) {
    const mm::Mat4& bind = S.B[size_t(bone)];
    return emitPlaced(S, name, bone, side, roles, [&](mm::Vec3 p) { return bind.transformPoint(p * scale); });
}

bool emitWrappedArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, const Loft& limb) {
    const mm::Mat4& bind = S.B[size_t(bone)];
    return emitPlaced(S, name, bone, side, roles, [&](mm::Vec3 p) { return wrapAroundLimb(limb, bind.transformPoint(p)); });
}

}  // namespace game::sculpt
