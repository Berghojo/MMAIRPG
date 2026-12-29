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
    out.uv = local.uv;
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

bool emitFootArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles) {
    const mm::Mat4& bind = S.B[size_t(bone)];
    const FootSize size = S.mh ? footSizeOf(S.look.species) : FootSize{};
    return emitPlaced(S, name, bone, side, roles, [&](mm::Vec3 p) { return bind.transformPoint({p.x * size.across, p.y, p.z * size.along}); });
}

bool emitWrappedArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, const Loft& limb) {
    const mm::Mat4& bind = S.B[size_t(bone)];
    return emitPlaced(S, name, bone, side, roles, [&](mm::Vec3 p) { return wrapAroundLimb(limb, bind.transformPoint(p)); });
}

constexpr float RAT_HEADGEAR = 1.34f;

bool emitHeadArmourAsset(Sculptor& S, const std::string& name, const MaterialRoles& roles, float scale) {
    if (S.rat() && S.carvedBody) scale *= RAT_HEADGEAR;
    return emitPlaced(S, name, S.r.head, 0, roles, [&](mm::Vec3 p) { return S.P(S.r.head, p * scale); });
}

bool emitHairAsset(Sculptor& S, const std::string& name, float maxY, bool dualBoneTail) {
    const std::string path = "hair/" + name + ".mmm";
    const std::optional<ModelAsset>& asset = cachedModelAsset(path);
    if (!asset) return false;
    const MaterialRoles roles{HAIR, TRIM, LEATHER};
    auto place = [&](mm::Vec3 p) {
        if (maxY < 10.0f && p.y > maxY) p.y = maxY;
        return S.P(S.r.head, p);
    };
    for (const ModelAssetPart& part : asset->parts) {
        Sculptor::Modelled piece;
        piece.bone = S.r.head;
        piece.slot = resolveSlot(part.slot, roles);
        piece.crease = 68.0f;
        if (dualBoneTail && piece.slot == HAIR) {
            piece.bone2 = S.r.chest;
            piece.ga = S.P(S.r.head, {0.0f, 0.14f, -0.10f});
            piece.gb = S.P(S.r.chest, {0.0f, 0.10f, -0.14f});
            piece.w2a = 0.0f;
            piece.w2b = 0.85f;
        }
        piece.soup = placed(part.lods.front(), false, place);
        for (size_t lod = 1; lod < part.lods.size(); ++lod) piece.fartherLods.push_back(placed(part.lods[lod], false, place));
        if (piece.fartherLods.empty()) piece.fartherLods.push_back(piece.soup);
        S.modelled.push_back(std::move(piece));
    }
    return true;
}

bool emitHeadwearAsset(Sculptor& S, Headwear head, int material, int trimSlot, int strapSlot) {
    const char* name = nullptr;
    switch (head) {
        case Headwear::Goggles: name = "goggles"; break;
        case Headwear::TopHat: name = "hat_top"; break;
        case Headwear::WideHat: name = "hat_wide"; break;
        case Headwear::GunnerHat: name = "hat_gunner"; break;
        case Headwear::Bowler: name = "hat_bowler"; break;
        case Headwear::FlatCap: name = "cap_flat"; break;
        case Headwear::Hood: name = "hood"; break;
        case Headwear::PlagueMask: name = "plague_mask"; break;
        default: return false;
    }
    return emitHeadArmourAsset(S, name, {material, trimSlot, strapSlot});
}

bool emitBackAsset(Sculptor& S, Back back, int material, int trimSlot, int strapSlot) {
    const char* name = nullptr;
    switch (back) {
        case Back::Boiler: name = "boiler_pack"; break;
        case Back::Satchel: name = "satchel"; break;
        case Back::Quiver: name = "quiver"; break;
        case Back::Thruster: name = "thruster"; break;
        case Back::AetherPack: name = "aether_pack"; break;
        default: return false;
    }
    return emitArmourAsset(S, name, S.r.chest, 0, {material, trimSlot, strapSlot}, 1.0f);
}

bool emitFittedArmourAsset(Sculptor& S, const std::string& name, int bone, const MaterialRoles& roles,
                           const std::function<mm::Vec3(mm::Vec3)>& ontoBody) {
    return emitPlaced(S, name, bone, 0, roles, ontoBody);
}

bool emitLoftArmourAsset(Sculptor& S, const std::string& name, int bone, const MaterialRoles& roles, const Loft& loft, float axisOrigin,
                         float nominalRadius, float lift) {
    return emitPlaced(S, name, bone, 0, roles, [&](mm::Vec3 p) {
        const float height = std::sqrt(p.x * p.x + p.z * p.z) - nominalRadius;
        return loft.point(axisOrigin + p.y, std::atan2(p.x, p.z), height + lift);
    });
}

}  // namespace game::sculpt
