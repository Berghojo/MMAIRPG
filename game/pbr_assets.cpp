#include "game/pbr_assets.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "engine/core/math.hpp"
#include "engine/gfx/image.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/items.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {

constexpr size_t MODELS_AT_ONCE = 64, PICTURES_AT_ONCE = 16;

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

std::string imageKey(const std::string& model, const std::vector<GlbImageData>& images, size_t index) {
    const std::string shared = sharedImageKey(images[index]);
    return shared.empty() ? model + "#img" + std::to_string(index) : shared;
}

bool readModel(const std::string& relPath, GlbAsset& asset) {
    const std::string full = resolveAssetPath(relPath);
    return !full.empty() && loadGlbAsset(full, asset, nullptr, GlbContent::LinkedImages);
}

DecodedImage decoded(const GlbImageData& image) {
    DecodedImage picture;
    std::vector<uint8_t> file;
    if (image.bytes.empty()) {
        std::ifstream in(image.uri, std::ios::binary);
        file.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::vector<uint8_t>& bytes = image.bytes.empty() ? file : image.bytes;
    if (bytes.empty() || !decodePng(bytes.data(), bytes.size(), picture)) return {};
    return picture;
}

std::vector<uint8_t> colourPictures(const UploadedGlb& model) {
    const std::vector<GlbImageData>& images = model.parts[0].images;
    std::vector<uint8_t> isColour(images.size(), 1);
    for (const UploadedSubmesh& part : model.parts)
        for (const int data : {part.material.normalTex, part.material.ormTex, part.material.dyeMaskTex})
            if (data >= 0 && size_t(data) < isColour.size()) isColour[size_t(data)] = 0;
    return isColour;
}

}  // namespace

const UploadedGlb* PbrAssetBank::preloadGlb(const std::string& relPath, MeshPool& pool, GlbJoints joints) {
    if (relPath.empty()) return nullptr;
    if (const auto it = glbs_.find(relPath); it != glbs_.end()) return &it->second;
    GlbAsset asset;
    return readModel(relPath, asset) ? adopt(relPath, asset, pool, joints) : nullptr;
}

void PbrAssetBank::inParallel(int count, const std::function<void(int)>& work) const {
    const auto each = [&](int begin, int end) {
        for (int i = begin; i < end; ++i) work(i);
    };
    if (jobs_) jobs_->parallelFor(count, 1, each);
    else each(0, count);
}

void PbrAssetBank::preloadGlbs(const std::vector<std::string>& relPaths, MeshPool& pool, GlbJoints joints, const std::function<void(float)>& progress) {
    std::vector<std::string> wanted;
    std::unordered_set<std::string> seen;
    for (const std::string& path : relPaths)
        if (!path.empty() && glbs_.count(path) == 0 && seen.insert(path).second) wanted.push_back(path);
    for (size_t first = 0; first < wanted.size(); first += MODELS_AT_ONCE) {
        if (progress) progress(float(first) / float(wanted.size()));
        const size_t count = std::min(MODELS_AT_ONCE, wanted.size() - first);
        std::vector<GlbAsset> assets(count);
        std::vector<uint8_t> readable(count, 0);
        inParallel(int(count), [&](int i) { readable[size_t(i)] = readModel(wanted[first + size_t(i)], assets[size_t(i)]) ? 1 : 0; });
        for (size_t i = 0; i < count; ++i)
            if (readable[i]) adopt(wanted[first + i], assets[i], pool, joints);
    }
}

void PbrAssetBank::stock(const std::vector<std::string>& relPaths, MeshPool& pool, PbrMaterialLibrary& lib) {
    const size_t before = order_.size();
    preloadGlbs(relPaths, pool);
    for (const std::string& path : relPaths)
        if (!find(path)) missing_.insert(path);
    if (order_.size() == before) return;
    pool.upload();
    registerMaterials(lib);
}

const UploadedGlb* PbrAssetBank::adopt(const std::string& relPath, GlbAsset& asset, MeshPool& pool, GlbJoints joints) {
    UploadedGlb up;
    const Skeleton& canonical = skeleton();
    for (size_t i = 0; i < asset.primitives.size(); ++i) {
        GlbPrimitive& gp = asset.primitives[i];
        if (joints == GlbJoints::Humanoid && !gp.mesh.skin.empty()) remapSkin(asset, gp.skinIndex, gp.mesh, canonical);
        UploadedSubmesh sub;
        sub.mesh = pool.add(gp.mesh);
        if (gp.materialIndex >= 0 && size_t(gp.materialIndex) < asset.materials.size())
            sub.material = asset.materials[size_t(gp.materialIndex)];
        else
            sub.material.baseColor = gp.baseColor;
        if (i == 0) sub.images = std::move(asset.images);
        sub.assetKey = relPath;
        sub.bodyRegionBit = gp.bodyRegionBit;
        sub.nodeName = gp.nodeName;
        up.parts.push_back(std::move(sub));
    }
    up.skins = std::move(asset.skins);
    order_.push_back(relPath);
    auto [ins, ok] = glbs_.emplace(relPath, std::move(up));
    return &ins->second;
}

void PbrAssetBank::preloadAllCharacterAssets(MeshPool& pool, bool heroes) {
    for (const char* extra : {"models/characters/street_walker.glb", "models/characters/raid_boss_0.glb",
                              "models/characters/raid_boss_1.glb", "models/characters/raid_boss_2.glb",
                              "models/weapons_legendary/leg_aether_rifle.glb", "models/weapons_legendary/leg_abyssal_hammer.glb",
                              "models/weapons_legendary/leg_aegis_shield.glb", "models/weapons_legendary/leg_seraph_staff.glb",
                              "models/weapons_legendary/leg_eclipse_blade.glb"})
        preloadGlb(extra, pool);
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

void PbrAssetBank::preloadAllEnvAssets(MeshPool& pool, const std::function<void(float)>& progress) {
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
    preloadGlbs(rels, pool, GlbJoints::Humanoid, progress);
}

void PbrAssetBank::forgetSince(size_t count) {
    if (count >= order_.size()) return;
    for (size_t i = count; i < order_.size(); ++i) glbs_.erase(order_[i]);
    order_.resize(count);
    registered_ = std::min(registered_, count);
}

void PbrAssetBank::uploadNewTextures(PbrMaterialLibrary& lib) {
    struct Picture {
        const GlbImageData* image;
        std::string key;
        bool colour;
    };
    std::vector<Picture> pictures;
    std::unordered_set<std::string> seen;
    for (size_t k = registered_; k < order_.size(); ++k) {
        const UploadedGlb& model = glbs_.at(order_[k]);
        if (model.parts.empty()) continue;
        const std::vector<GlbImageData>& images = model.parts[0].images;
        const std::vector<uint8_t> isColour = colourPictures(model);
        for (size_t i = 0; i < images.size(); ++i) {
            std::string key = imageKey(order_[k], images, i);
            if (!lib.hasTexture(key) && seen.insert(key).second) pictures.push_back({&images[i], std::move(key), isColour[i] != 0});
        }
    }
    for (size_t first = 0; first < pictures.size(); first += PICTURES_AT_ONCE) {
        const size_t count = std::min(PICTURES_AT_ONCE, pictures.size() - first);
        std::vector<DecodedImage> pixels(count);
        inParallel(int(count), [&](int i) { pixels[size_t(i)] = decoded(*pictures[first + size_t(i)].image); });
        for (size_t i = 0; i < count; ++i)
            if (!pixels[i].rgba.empty()) lib.uploadTextureRgba(pictures[first + i].key, pixels[i].width, pixels[i].height, pixels[i].rgba.data(), pictures[first + i].colour, true);
    }
}

void PbrAssetBank::registerMaterials(PbrMaterialLibrary& lib) {
    uploadNewTextures(lib);
    for (size_t oi = registered_; oi < order_.size(); ++oi) {
        const std::string& path = order_[oi];
        UploadedGlb& g = glbs_.at(path);
        if (g.parts.empty()) continue;
        const std::vector<GlbImageData>& images = g.parts[0].images;
        const std::vector<uint8_t> isColour = colourPictures(g);
        std::vector<uint32_t> imgTexIds(images.size(), 0);
        for (size_t i = 0; i < images.size(); ++i) imgTexIds[i] = lib.uploadTextureFromMemory(imageKey(path, images, i), {}, isColour[i] != 0, true);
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

const UploadedGlb* PbrAssetBank::findOrLoad(const std::string& relPath, MeshPool& pool, PbrMaterialLibrary& lib) {
    if (const UploadedGlb* g = find(relPath)) return g;
    if (missing_.count(relPath) != 0) return nullptr;
    const UploadedGlb* g = preloadGlb(relPath, pool);
    if (!g) {
        missing_.insert(relPath);
        return nullptr;
    }
    pool.upload();
    registerMaterials(lib);
    return g;
}

void PbrAssetBank::addShape(const std::string& name, const MeshData& mesh, const std::string& dressedLike, const std::string& material, MeshPool& pool) {
    const UploadedGlb* model = find(dressedLike);
    if (!model || model->parts.empty() || glbs_.contains(name)) return;
    const auto dressed = std::find_if(model->parts.begin(), model->parts.end(), [&](const UploadedSubmesh& part) { return part.material.name == material; });
    UploadedSubmesh sub;
    sub.materialId = (dressed == model->parts.end() ? model->parts.front() : *dressed).materialId;
    sub.mesh = pool.add(mesh);
    UploadedGlb shape;
    shape.parts.push_back(std::move(sub));
    order_.push_back(name);
    glbs_.emplace(name, std::move(shape));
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
    if ((hideMask & BODY_SCALP) == 0 && hasHumanBody(a.species)) {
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
