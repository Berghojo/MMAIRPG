#include <utility>

#include "game/content/sculpt.hpp"

namespace game::sculpt {

namespace {

constexpr float HAND_MADE_ARMOUR_CREASE = 35.0f;

mm::hs::Soup placed(const mm::hs::Soup& local, const mm::Mat4& boneBind, bool mirrored, float scale) {
    mm::hs::Soup out;
    out.p.reserve(local.p.size());
    for (const mm::Vec3& p : local.p) out.p.push_back(boneBind.transformPoint(mm::Vec3{mirrored ? -p.x : p.x, p.y, p.z} * scale));
    out.idx = local.idx;
    if (mirrored)
        for (size_t t = 0; t + 2 < out.idx.size(); t += 3) std::swap(out.idx[t + 1], out.idx[t + 2]);
    return out;
}

}  // namespace

bool emitArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, float scale) {
    const std::string path = "armour/" + name + ".mmm";
    const std::optional<ModelAsset>& asset = cachedModelAsset(path);
    if (!asset) return false;
    const mm::Mat4& bind = S.B[size_t(bone)];
    const bool mirrored = side == 1;
    for (const ModelAssetPart& part : asset->parts) {
        Sculptor::Modelled piece;
        piece.bone = bone;
        piece.slot = resolveSlot(part.slot, roles);
        piece.crease = HAND_MADE_ARMOUR_CREASE;
        piece.soup = placed(part.lods.front(), bind, mirrored, scale);
        for (size_t lod = 1; lod < part.lods.size(); ++lod) piece.fartherLods.push_back(placed(part.lods[lod], bind, mirrored, scale));
        if (piece.fartherLods.empty()) piece.fartherLods.push_back(piece.soup);
        S.modelled.push_back(std::move(piece));
    }
    return true;
}

}  // namespace game::sculpt
