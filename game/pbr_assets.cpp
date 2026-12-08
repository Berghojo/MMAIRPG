#include "game/pbr_assets.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "engine/core/math.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/items.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {

void remapSkin(const GlbAsset& asset, int skinIdx, MeshData& mesh, const Skeleton& canonical) {
    if (mesh.skin.empty()) {
        SkinInfluence inf{};
        inf.bone[0] = 0;
        inf.weight[0] = 255;
        mesh.skin.assign(mesh.vertices.size(), inf);
        return;
    }
    if (skinIdx < 0 || size_t(skinIdx) >= asset.skins.size()) return;
    const GlbSkin& sk = asset.skins[size_t(skinIdx)];
    if (sk.jointNames.empty()) return;
    std::vector<uint8_t> remap(sk.jointNames.size(), 0);
    for (size_t j = 0; j < sk.jointNames.size(); ++j) {
        const int idx = humanoidBoneIndexByName(sk.jointNames[j]);
        remap[j] = uint8_t(std::clamp(idx, 0, int(canonical.size()) - 1));
    }
    for (SkinInfluence& s : mesh.skin) {
        for (int k = 0; k < 4; ++k) {
            if (s.weight[k] == 0) continue;
            const size_t ji = size_t(s.bone[k]);
            if (ji < remap.size()) s.bone[k] = remap[ji];
        }
    }
}

const char* classFolderName(ClassId c) {
    switch (c) {
        case ClassId::Bollwerk: return "bollwerk";
        case ClassId::Feldscher: return "feldscher";
        case ClassId::Klinge: return "klinge";
        case ClassId::Schuetze: return "schuetze";
        default: return "schuetze";
    }
}

const char* slotFolderName(EquipSlot s) {
    switch (s) {
        case EQ_HEAD: return "head";
        case EQ_SHOULDERS: return "shoulders";
        case EQ_TOP: return "torso";
        case EQ_TROUSERS: return "legs";
        case EQ_SHOES: return "boots";
        case EQ_BACKPACK: return "back";
        default: return "misc";
    }
}

Mat4 blendRigidXf(const Mat4& a, const Mat4& b, float t) {
    auto split = [](const Mat4& m, Vec3& tr, Quat& q, Vec3& sc) {
        const Vec3 c0{m.m[0], m.m[1], m.m[2]}, c1{m.m[4], m.m[5], m.m[6]}, c2{m.m[8], m.m[9], m.m[10]};
        sc = {length(c0), length(c1), length(c2)};
        const Vec3 x = c0 / std::max(sc.x, 1e-6f), y = c1 / std::max(sc.y, 1e-6f), z = c2 / std::max(sc.z, 1e-6f);
        const float tr3 = x.x + y.y + z.z;
        if (tr3 > 0) {
            const float k = 0.5f / std::sqrt(tr3 + 1.0f);
            q = {(y.z - z.y) * k, (z.x - x.z) * k, (x.y - y.x) * k, 0.25f / k};
        } else if (x.x > y.y && x.x > z.z) {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + x.x - y.y - z.z));
            q = {0.25f * k, (y.x + x.y) / k, (z.x + x.z) / k, (y.z - z.y) / k};
        } else if (y.y > z.z) {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + y.y - x.x - z.z));
            q = {(y.x + x.y) / k, 0.25f * k, (z.y + y.z) / k, (z.x - x.z) / k};
        } else {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + z.z - x.x - y.y));
            q = {(z.x + x.z) / k, (z.y + y.z) / k, 0.25f * k, (x.y - y.x) / k};
        }
        tr = {m.m[12], m.m[13], m.m[14]};
    };
    Vec3 ta, tb, sa, sb;
    Quat qa, qb;
    split(a, ta, qa, sa);
    split(b, tb, qb, sb);
    return Mat4::trs(lerp3(ta, tb, t), Quat::slerp(qa, qb, t), lerp3(sa, sb, t));
}

StowReach weaponStow(int itemId, Mat4& outHand, Mat4& outStow, int& outStowBone) {
    const HumanoidRig& r = humanoidRig();
    outHand = Mat4{};
    if (itemId == IT_RIFLE) {
        outStowBone = r.chest;
        outStow = Mat4::translate({-0.14f, 0.08f, -0.17f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, 0.65f)) *
                  Mat4::rotate(Quat::axisAngle({0, 1, 0}, 3.14159f));
        return StowReach::Back;
    }
    if (itemId == IT_HAMMER || itemId == IT_LANTERN_STAFF) {
        outStowBone = r.chest;
        outStow = Mat4::translate({-0.12f, 0.06f, -0.18f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, 0.55f));
        return StowReach::Back;
    }
    outStowBone = r.pelvis;
    outStow = Mat4::translate({0.18f, -0.02f, -0.06f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, 1.35f));
    return StowReach::Hip;
}

std::string sharedImageKey(const GlbImageData& image) {
    if (image.uri.empty() || image.uri.rfind("data:", 0) == 0) return {};
    return "file:" + image.uri;
}

}  // namespace

const UploadedGlb* PbrAssetBank::preloadGlb(const std::string& relPath, MeshPool& pool) {
    if (relPath.empty()) return nullptr;
    auto it = glbs_.find(relPath);
    if (it != glbs_.end()) return &it->second;
    const std::string full = resolveAssetPath(relPath);
    if (full.empty()) return nullptr;
    GlbAsset asset;
    if (!loadGlbAsset(full, asset)) return nullptr;
    for (GlbImageData& image : asset.images) {
        const std::string key = sharedImageKey(image);
        if (key.empty()) continue;
        if (!sharedImagesLoaded_.insert(key).second) image.bytes.clear();
    }

    UploadedGlb up;
    const Skeleton& canonical = skeleton();
    for (size_t i = 0; i < asset.primitives.size(); ++i) {
        GlbPrimitive gp = asset.primitives[i];
        if (!gp.mesh.skin.empty()) remapSkin(asset, gp.skinIndex, gp.mesh, canonical);
        UploadedSubmesh sub;
        sub.mesh = pool.add(gp.mesh);
        if (gp.materialIndex >= 0 && size_t(gp.materialIndex) < asset.materials.size())
            sub.material = asset.materials[size_t(gp.materialIndex)];
        else
            sub.material.baseColor = gp.baseColor;
        if (i == 0) sub.images = std::move(asset.images);
        sub.assetKey = relPath;
        sub.bodyRegionBit = gp.bodyRegionBit;
        up.parts.push_back(std::move(sub));
    }
    order_.push_back(relPath);
    auto [ins, ok] = glbs_.emplace(relPath, std::move(up));
    return &ins->second;
}

void PbrAssetBank::preloadAllCharacterAssets(MeshPool& pool, bool heroes) {
    for (const char* extra : {"models/characters/street_walker.glb", "models/characters/raid_boss_0.glb",
                              "models/characters/raid_boss_1.glb", "models/characters/raid_boss_2.glb"})
        preloadGlb(extra, pool);
    for (const char* hero : {"models/heroes_deep/schuetze_m.glb", "models/heroes_deep/schuetze_f.glb",
                             "models/heroes_deep/bollwerk_m.glb", "models/heroes_deep/bollwerk_f.glb",
                             "models/heroes_deep/feldscher_m.glb", "models/heroes_deep/feldscher_f.glb",
                             "models/heroes_deep/klinge_m.glb", "models/heroes_deep/klinge_f.glb",
                             "models/heroes_deep/body_female.glb", "models/heroes_deep/body_male.glb",
                             "models/heroes_deep/hair_female_ponytail.glb", "models/heroes_deep/hair_female_waves.glb",
                             "models/heroes_deep/hair_female_twin_braids.glb", "models/heroes_deep/hair_male_hero_swept.glb",
                             "models/heroes_deep/hair_male_paladin_crop.glb", "models/heroes_deep/hair_male_long_mane.glb"})
        preloadGlb(hero, pool);
    for (const char* outfit : {"models/outfits_pbr/schuetze_m.glb", "models/outfits_pbr/schuetze_f.glb",
                               "models/outfits_pbr/bollwerk_m.glb", "models/outfits_pbr/bollwerk_f.glb",
                               "models/outfits_pbr/feldscher_m.glb", "models/outfits_pbr/feldscher_f.glb",
                               "models/outfits_pbr/klinge_m.glb", "models/outfits_pbr/klinge_f.glb"})
        preloadGlb(outfit, pool);
    if (!heroes) return;
    for (const char* b : {"models/bodies/human_m.glb", "models/bodies/human_f.glb", "models/bodies/automaton.glb", "models/bodies/ratfolk.glb"})
        preloadGlb(b, pool);
    for (int h = 1; h < int(Hair::Count); ++h) {
        preloadGlb(resolveHairGlb(Hair(h), Sex::Male), pool);
        preloadGlb(resolveHairGlb(Hair(h), Sex::Female), pool);
    }
    for (int w : {IT_SABRE, IT_CLEAVER, IT_HAMMER, IT_LANTERN_STAFF, IT_RIFLE, IT_TOWER_SHIELD})
        preloadGlb(resolveWeaponGlb(w), pool);
    for (const CustomArmorSpec& spec : customArmorCatalog()) {
        for (const char* sx : {"m", "f"}) {
            const std::string p = std::string("models/armor/") + classFolderName(spec.cls) + "/" + slotFolderName(spec.slot) + "/" + spec.slug + "_" + sx + ".glb";
            preloadGlb(p, pool);
        }
    }
    for (const std::string& p : customGarmentGlbPaths()) preloadGlb(p, pool);
}

void PbrAssetBank::preloadAllEnvAssets(MeshPool& pool) {
    const std::string dir = resolveAssetDir("models/env");
    if (dir.empty()) return;
    std::error_code ec;
    std::vector<std::string> rels;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != ".glb") continue;
        const auto rel = std::filesystem::relative(entry.path(), std::filesystem::path(dir), ec);
        if (ec) continue;
        std::string r = "models/env/" + rel.generic_string();
        if (r.rfind("models/env/districts/", 0) == 0) continue;
        rels.push_back(std::move(r));
    }
    std::sort(rels.begin(), rels.end());
    for (const std::string& r : rels) preloadGlb(r, pool);
}

void PbrAssetBank::forgetSince(size_t count) {
    if (count >= order_.size()) return;
    for (size_t i = count; i < order_.size(); ++i) glbs_.erase(order_[i]);
    order_.resize(count);
    registered_ = std::min(registered_, count);
}

void PbrAssetBank::registerMaterials(PbrMaterialLibrary& lib) {
    for (size_t oi = registered_; oi < order_.size(); ++oi) {
        const std::string& path = order_[oi];
        UploadedGlb& g = glbs_.at(path);
        const UploadedGlb* src = &g;
        if (src->parts.empty()) continue;
        std::vector<uint32_t> imgTexIds;
        if (!src->parts[0].images.empty()) {
            const auto& imgs = src->parts[0].images;
            std::vector<uint8_t> isSrgb(imgs.size(), 1);
            for (const UploadedSubmesh& s : g.parts) {
                if (s.material.normalTex >= 0 && size_t(s.material.normalTex) < isSrgb.size()) isSrgb[size_t(s.material.normalTex)] = 0;
                if (s.material.ormTex >= 0 && size_t(s.material.ormTex) < isSrgb.size()) isSrgb[size_t(s.material.ormTex)] = 0;
                if (s.material.dyeMaskTex >= 0 && size_t(s.material.dyeMaskTex) < isSrgb.size()) isSrgb[size_t(s.material.dyeMaskTex)] = 0;
            }
            imgTexIds.resize(imgs.size(), 0);
            for (size_t ii = 0; ii < imgs.size(); ++ii) {
                const std::string key = sharedImageKey(imgs[ii]).empty() ? path + "#img" + std::to_string(ii) : sharedImageKey(imgs[ii]);
                imgTexIds[ii] = lib.uploadTextureFromMemory(key, imgs[ii].bytes, isSrgb[ii] != 0, true);
            }
        }
        for (UploadedSubmesh& s : g.parts) {
            s.materialId = lib.registerMaterial(s.material, imgTexIds);
            s.images.clear();
            s.images.shrink_to_fit();
        }
    }
    registered_ = order_.size();
    lib.uploadMaterialBuffer();
}

const UploadedGlb* PbrAssetBank::find(const std::string& relPath) const {
    auto it = glbs_.find(relPath);
    return it == glbs_.end() ? nullptr : &it->second;
}

const Skeleton& PbrAssetBank::skeleton() const { return extendedHumanoidSkeleton(); }

const std::vector<Mat4>& PbrAssetBank::inverseBind() const {
    static const std::vector<Mat4> inv = [] {
        const Skeleton& sk = extendedHumanoidSkeleton();
        Pose p = characterBindRotations();
        p.rotation.resize(sk.size());
        std::vector<Mat4> world;
        computeWorld(sk, p, Mat4{}, world);
        std::vector<Mat4> out;
        out.reserve(world.size());
        for (const Mat4& w : world) out.push_back(w.inverse());
        return out;
    }();
    return inv;
}

StowReach PbrAssetBank::characterStowReach(const Appearance& a) const {
    if (a.equipment[EQ_WEAPON] == ITEM_NONE) return StowReach::None;
    Mat4 h, s;
    int sb = -1;
    return weaponStow(a.equipment[EQ_WEAPON], h, s, sb);
}

void PbrAssetBank::appendCharacterPbr(const Appearance& a, ClassId cls, Sex sex, int boneBase, const std::vector<Mat4>& boneWorld,
                                      float weaponDrawn, bool hideWeapons, std::vector<PbrDrawItem>& out, int64_t* outTriangles) const {
    uint32_t hideMask = 0;
    struct ResolvedPiece {
        int slot;
        const UploadedGlb* glb;
    };
    std::vector<ResolvedPiece> pieces;
    pieces.reserve(EQ_ARMOUR_SLOTS);
    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s) {
        const ItemId id = ItemId(a.equipment[size_t(s)]);
        if (id == ITEM_NONE) continue;
        for (const EquipmentGlb& eg : resolveEquipmentGlbs(id, cls, sex)) {
            if (const UploadedGlb* g = find(eg.relPath)) {
                hideMask |= eg.hideBodyMask;
                for (const UploadedSubmesh& sub : g->parts) hideMask |= sub.material.hideBodyMask;
                pieces.push_back({s, g});
            }
        }
    }

    auto emitSkinned = [&](const UploadedGlb* glb, int slot, bool filterRegions) {
        if (!glb) return;
        std::array<Vec3, 4> dyes{};
        uint8_t dyeMask = 0;
        if (slot >= 0 && slot < EQ_ARMOUR_SLOTS && a.equipment[size_t(slot)] != ITEM_NONE) {
            const auto channels = pieceChannels(a.equipment[size_t(slot)]);
            for (int c = 0; c < PIECE_COLOURS; ++c) {
                const uint8_t idx = a.pieceColours[size_t(slot)][size_t(c)];
                if (idx > 0) {
                    dyes[size_t(c)] = srgb(paletteColour(colourOf(channels[size_t(c)]), a.species, idx - 1));
                    dyeMask |= uint8_t(1u << c);
                }
            }
        }
        for (const UploadedSubmesh& sub : glb->parts) {
            if (filterRegions && sub.bodyRegionBit != 0 && (hideMask & sub.bodyRegionBit) != 0) continue;
            PbrDrawItem item;
            item.mesh = sub.mesh;
            item.materialId = sub.materialId;
            item.boneBase = boneBase;
            item.castsShadow = true;
            item.isCharacter = true;
            item.dyeColors = dyes;
            item.dyeMask = dyeMask;
            out.push_back(item);
            if (outTriangles) *outTriangles += sub.mesh.indexCount / 3;
        }
    };

    emitSkinned(find(resolveBodyGlb(a, sex)), -1, true);
    for (const ResolvedPiece& rp : pieces) emitSkinned(rp.glb, rp.slot, false);
    if ((hideMask & BODY_SCALP) == 0 && a.species == Species::Human) {
        emitSkinned(find(resolveHairGlb(a.hair(), sex)), -1, false);
    }

    if (!hideWeapons && !boneWorld.empty()) {
        const HumanoidRig& rig = humanoidRig();
        const float grip = smoothRange(0.42f, 0.58f, weaponDrawn);
        auto emitWeapon = [&](int itemId, int handBone, bool mainHand) {
            if (itemId == ITEM_NONE) return;
            const UploadedGlb* g = find(resolveWeaponGlb(itemId));
            if (!g) return;
            Mat4 handLocal{}, stowLocal{};
            int stowBone = -1;
            weaponStow(itemId, handLocal, stowLocal, stowBone);
            Mat4 xf = boneWorld[size_t(handBone)] * handLocal;
            if (mainHand && stowBone >= 0 && grip < 1.0f) {
                const Mat4 st = boneWorld[size_t(stowBone)] * stowLocal;
                xf = grip <= 0.0f ? st : blendRigidXf(st, xf, grip);
            }
            for (const UploadedSubmesh& sub : g->parts) {
                PbrDrawItem item;
                item.mesh = sub.mesh;
                item.materialId = sub.materialId;
                item.model = xf;
                item.boneBase = -1;
                item.castsShadow = true;
                item.isCharacter = true;
                out.push_back(item);
                if (outTriangles) *outTriangles += sub.mesh.indexCount / 3;
            }
        };
        emitWeapon(a.equipment[EQ_WEAPON], rig.hand[1], true);
        emitWeapon(a.equipment[EQ_OFFHAND], rig.hand[0], false);
    }
}

void PbrAssetBank::appendPropPbr(const std::string& relPath, const Mat4& model, bool castsShadow, std::vector<PbrDrawItem>& out) const {
    const UploadedGlb* g = find(relPath);
    if (!g) return;
    for (const UploadedSubmesh& sub : g->parts) {
        PbrDrawItem item;
        item.mesh = sub.mesh;
        item.materialId = sub.materialId;
        item.model = model;
        item.boneBase = -1;
        item.castsShadow = castsShadow;
        item.isCharacter = false;
        out.push_back(item);
    }
}

}  // namespace game
