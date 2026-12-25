#include "game/content/custom_character.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <mutex>
#include <unordered_map>

#include "game/content/asset_paths.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {

const char* classFolder(ClassId c) {
    switch (c) {
        case ClassId::Bollwerk: return "bollwerk";
        case ClassId::Feldscher: return "feldscher";
        case ClassId::Klinge: return "klinge";
        case ClassId::Schuetze: return "schuetze";
        default: return "schuetze";
    }
}

const char* slotFolder(EquipSlot s) {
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

const GlbAsset* cachedGlb(const std::string& relPath) {
    if (relPath.empty()) return nullptr;
    static std::mutex mu;
    static std::unordered_map<std::string, GlbAsset> cache;
    std::lock_guard<std::mutex> lk(mu);
    auto it = cache.find(relPath);
    if (it != cache.end()) return &it->second;
    const std::string full = resolveAssetPath(relPath);
    if (full.empty()) return nullptr;
    GlbAsset asset;
    if (!loadGlbAsset(full, asset)) return nullptr;
    auto [ins, ok] = cache.emplace(relPath, std::move(asset));
    return &ins->second;
}

void remapSkinToCanonical(const GlbAsset& asset, int skinIdx, MeshData& mesh, const Skeleton& canonical) {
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

void appendGlbToSkinned(const std::string& relPath, const GlbAsset& asset, int equipSlot, uint32_t hideMaskFilter, bool filterByRegion,
                        const Skeleton& canonical, std::vector<CustomSubmesh>& out) {
    for (size_t i = 0; i < asset.primitives.size(); ++i) {
        const GlbPrimitive& gp = asset.primitives[i];
        if (filterByRegion && gp.bodyRegionBit != 0 && (hideMaskFilter & gp.bodyRegionBit) != 0) continue;
        CustomSubmesh sub;
        sub.mesh = gp.mesh;
        remapSkinToCanonical(asset, gp.skinIndex, sub.mesh, canonical);
        if (gp.materialIndex >= 0 && size_t(gp.materialIndex) < asset.materials.size())
            sub.material = asset.materials[size_t(gp.materialIndex)];
        else
            sub.material.baseColor = gp.baseColor;
        sub.images = asset.images;
        sub.assetKey = relPath;
        sub.equipSlot = equipSlot;
        sub.bodyRegionBit = gp.bodyRegionBit;
        out.push_back(std::move(sub));
    }
}

StowReach weaponStowOf(int itemId, Mat4& outHand, Mat4& outStow, int& outStowBone) {
    const HumanoidRig& r = humanoidRig();
    outHand = Mat4{};
    if (itemId == IT_RIFLE) {
        outStowBone = r.chest;
        outStow = Mat4::translate({-0.14f, 0.08f, -0.17f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, 0.65f)) *
                  Mat4::rotate(Quat::axisAngle({0, 1, 0}, 3.14159f));
        return StowReach::Back;
    }
    if (itemId == IT_HAMMER || itemId == IT_LANTERN_STAFF || itemId == IT_GREAT_KATANA) {
        outStowBone = r.chest;
        outStow = Mat4::translate({-0.12f, 0.06f, -0.18f}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, 0.55f));
        return StowReach::Back;
    }
    outStowBone = r.pelvis;
    outStow = Mat4::translate({0.18f, -0.02f, -0.06f}) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, 1.35f));
    return StowReach::Hip;
}

}  // namespace

const std::vector<CustomArmorSpec>& customArmorCatalog() {
    static const std::vector<CustomArmorSpec> catalog = {
        {IT_GUNNER_HAT, EQ_HEAD, ClassId::Schuetze, "gunner_hat", BODY_SCALP},
        {IT_MASKED_GUNNER_HAT, EQ_HEAD, ClassId::Schuetze, "masked_gunner_hat", BODY_SCALP},
        {IT_WIDE_HAT, EQ_HEAD, ClassId::Schuetze, "wide_hat", BODY_SCALP},
        {IT_CRESTED_PAULDRONS, EQ_SHOULDERS, ClassId::Schuetze, "crested_pauldrons", 0},
        {IT_PAULDRON, EQ_SHOULDERS, ClassId::Schuetze, "pauldron", 0},
        {IT_GUNNER_JACKET, EQ_TOP, ClassId::Schuetze, "gunner_jacket", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_GUNNER_BODICE, EQ_TOP, ClassId::Schuetze, "gunner_bodice", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_DUSTER, EQ_TOP, ClassId::Schuetze, "duster", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_SHORT_DUSTER, EQ_TOP, ClassId::Schuetze, "short_duster", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_ARMOURED_DUSTER, EQ_TOP, ClassId::Schuetze, "armoured_duster", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_OUTLAW_TRENCH, EQ_TOP, ClassId::Schuetze, "outlaw_trench", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_PLATED_TROUSERS, EQ_TROUSERS, ClassId::Schuetze, "plated_trousers", BODY_THIGHS | BODY_SHINS},
        {IT_GARTER_GREAVES, EQ_TROUSERS, ClassId::Schuetze, "garter_greaves", 0},
        {IT_LEATHER_TROUSERS, EQ_TROUSERS, ClassId::Schuetze, "leather_trousers", BODY_THIGHS | BODY_SHINS},
        {IT_GUNNER_BOOTS, EQ_SHOES, ClassId::Schuetze, "gunner_boots", BODY_SHINS | BODY_FEET},
        {IT_PLATED_THIGH_BOOTS, EQ_SHOES, ClassId::Schuetze, "plated_thigh_boots", BODY_SHINS | BODY_FEET},
        {IT_QUIVER, EQ_BACKPACK, ClassId::Schuetze, "quiver", 0},

        {IT_DOME_HELM, EQ_HEAD, ClassId::Bollwerk, "dome_helm", BODY_SCALP},
        {IT_JUGGERNAUT_HELM, EQ_HEAD, ClassId::Bollwerk, "juggernaut_helm", BODY_SCALP},
        {IT_VALKYRIE_CIRCLET, EQ_HEAD, ClassId::Bollwerk, "valkyrie_circlet", 0},
        {IT_IRON_HELM, EQ_HEAD, ClassId::Bollwerk, "iron_helm", BODY_SCALP},
        {IT_WINGED_PAULDRONS, EQ_SHOULDERS, ClassId::Bollwerk, "winged_pauldrons", 0},
        {IT_VALKYRIE_PAULDRONS, EQ_SHOULDERS, ClassId::Bollwerk, "valkyrie_pauldrons", 0},
        {IT_PAULDRONS, EQ_SHOULDERS, ClassId::Bollwerk, "pauldrons", 0},
        {IT_PLATED_HORN, EQ_TOP, ClassId::Bollwerk, "plated_horn", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_DREADNOUGHT_PLATE, EQ_TOP, ClassId::Bollwerk, "dreadnought_plate", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_PLATE_BUSTIER, EQ_TOP, ClassId::Bollwerk, "plate_bustier", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_PLATED, EQ_TOP, ClassId::Bollwerk, "plated", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_GREAVES, EQ_TROUSERS, ClassId::Bollwerk, "greaves", BODY_THIGHS | BODY_SHINS},
        {IT_DREADNOUGHT_GREAVES, EQ_TROUSERS, ClassId::Bollwerk, "dreadnought_greaves", BODY_THIGHS | BODY_SHINS},
        {IT_VALKYRIE_CUISSES, EQ_TROUSERS, ClassId::Bollwerk, "valkyrie_cuisses", 0},
        {IT_PLATE_BOOTS, EQ_SHOES, ClassId::Bollwerk, "plate_boots", BODY_SHINS | BODY_FEET},
        {IT_PISTON_SABATONS, EQ_SHOES, ClassId::Bollwerk, "piston_sabatons", BODY_SHINS | BODY_FEET},
        {IT_PLATED_THIGH_BOOTS, EQ_SHOES, ClassId::Bollwerk, "plated_thigh_boots", BODY_SHINS | BODY_FEET},
        {IT_BOILER, EQ_BACKPACK, ClassId::Bollwerk, "boiler", 0},

        {IT_GOGGLES, EQ_HEAD, ClassId::Feldscher, "goggles", 0},
        {IT_PLAGUE_MASK, EQ_HEAD, ClassId::Feldscher, "plague_mask", BODY_SCALP},
        {IT_TOP_HAT, EQ_HEAD, ClassId::Feldscher, "top_hat", BODY_SCALP},
        {IT_ROUNDED_PAULDRONS, EQ_SHOULDERS, ClassId::Feldscher, "rounded_pauldrons", 0},
        {IT_AETHER_COILS, EQ_SHOULDERS, ClassId::Feldscher, "aether_coils", 0},
        {IT_FIELD_COAT, EQ_TOP, ClassId::Feldscher, "field_coat", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_SHORT_FIELD_COAT, EQ_TOP, ClassId::Feldscher, "short_field_coat", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_APOTHECARY_CORSET, EQ_TOP, ClassId::Feldscher, "apothecary_corset", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_PLATED_TROUSERS, EQ_TROUSERS, ClassId::Feldscher, "plated_trousers", BODY_THIGHS | BODY_SHINS},
        {IT_GARTER_GREAVES, EQ_TROUSERS, ClassId::Feldscher, "garter_greaves", 0},
        {IT_SPLINT_BOOTS, EQ_SHOES, ClassId::Feldscher, "splint_boots", BODY_SHINS | BODY_FEET},
        {IT_PLATED_THIGH_BOOTS, EQ_SHOES, ClassId::Feldscher, "plated_thigh_boots", BODY_SHINS | BODY_FEET},
        {IT_AETHER_PACK, EQ_BACKPACK, ClassId::Feldscher, "aether_pack", 0},
        {IT_SATCHEL, EQ_BACKPACK, ClassId::Feldscher, "satchel", 0},

        {IT_ASSASSIN_HOOD, EQ_HEAD, ClassId::Klinge, "assassin_hood", BODY_SCALP},
        {IT_HOOD, EQ_HEAD, ClassId::Klinge, "hood", BODY_SCALP},
        {IT_BLADE_PAULDRONS, EQ_SHOULDERS, ClassId::Klinge, "blade_pauldrons", 0},
        {IT_CRESTED_PAULDRONS, EQ_SHOULDERS, ClassId::Klinge, "crested_pauldrons", 0},
        {IT_ASYM_PAULDRONS, EQ_SHOULDERS, ClassId::Klinge, "asym_pauldrons", 0},
        {IT_LEATHER_ARMOUR, EQ_TOP, ClassId::Klinge, "leather_armour", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_LEATHER_BUSTIER, EQ_TOP, ClassId::Klinge, "leather_bustier", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_SHADOW_HARNESS, EQ_TOP, ClassId::Klinge, "shadow_harness", BODY_TORSO | BODY_UPPER_ARMS | BODY_FOREARMS | BODY_HANDS},
        {IT_PLATED_TROUSERS, EQ_TROUSERS, ClassId::Klinge, "plated_trousers", BODY_THIGHS | BODY_SHINS},
        {IT_GARTER_GREAVES, EQ_TROUSERS, ClassId::Klinge, "garter_greaves", 0},
        {IT_LEATHER_LEGGINGS, EQ_TROUSERS, ClassId::Klinge, "leather_leggings", BODY_THIGHS | BODY_SHINS},
        {IT_SPLINT_BOOTS, EQ_SHOES, ClassId::Klinge, "splint_boots", BODY_SHINS | BODY_FEET},
        {IT_PLATED_THIGH_BOOTS, EQ_SHOES, ClassId::Klinge, "plated_thigh_boots", BODY_SHINS | BODY_FEET},
        {IT_CORSAIR_BOOTS, EQ_SHOES, ClassId::Klinge, "corsair_boots", BODY_SHINS | BODY_FEET},
        {IT_STEAM_THRUSTER, EQ_BACKPACK, ClassId::Klinge, "steam_thruster", 0},
    };
    return catalog;
}

const std::vector<CustomGarmentSpec>& customGarmentCatalog() {
    constexpr uint32_t BOLLWERK = 1u << int(ClassId::Bollwerk), FELDSCHER = 1u << int(ClassId::Feldscher);
    constexpr uint32_t KLINGE = 1u << int(ClassId::Klinge), SCHUETZE = 1u << int(ClassId::Schuetze);
    static const std::vector<CustomGarmentSpec> catalog = {
        {IT_GUNNER_JACKET, SCHUETZE, "duster", false},
        {IT_DUSTER, SCHUETZE, "duster", false},
        {IT_FIELD_COAT, FELDSCHER, "field_coat", false},
        {IT_LEATHER_ARMOUR, KLINGE, "leathers", false},
        {IT_PLATED_HORN, BOLLWERK, "undersuit", true},
        {IT_PLATED, BOLLWERK, "undersuit", true},
        {IT_DREADNOUGHT_PLATE, BOLLWERK, "undersuit", true},

        {IT_SHIRT, 0, "shirt", false},
        {IT_RAGS, 0, "rags", false},
        {IT_WAISTCOAT, 0, "waistcoat", false},
        {IT_WAISTCOAT_SCARF, 0, "waistcoat", false},
        {IT_STREET_JACKET, 0, "street_jacket", false},
        {IT_JACKET, 0, "street_jacket", false},
        {IT_GREATCOAT, 0, "greatcoat", false},
        {IT_ROBE, 0, "greatcoat", false},
        {IT_APRON, 0, "work_apron", false},
        {IT_WORK_APRON, 0, "work_apron", false},
        {IT_CORSET, 0, "corset", false},
        {IT_TROUSERS, 0, "trousers", false},
        {IT_LEGGINGS, 0, "trousers", false},
        {IT_BREECHES, 0, "breeches", false},
        {IT_SKIRT, 0, "skirt", false},
    };
    return catalog;
}

bool resolveGarmentGlb(ItemId item, ClassId cls, Sex sex, std::string& outRelPath, bool& outUnderArmour) {
    outRelPath.clear();
    outUnderArmour = false;
    if (item == ITEM_NONE) return false;
    for (const CustomGarmentSpec& spec : customGarmentCatalog()) {
        if (spec.item != item || (spec.classMask != 0 && (spec.classMask & (1u << int(cls))) == 0)) continue;
        std::string candidate = std::string("models/outfits/") + spec.slug + (sex == Sex::Female ? "_f.glb" : "_m.glb");
        if (resolveAssetPath(candidate).empty()) continue;
        outRelPath = std::move(candidate);
        outUnderArmour = spec.underArmour;
        return true;
    }
    return false;
}

std::vector<EquipmentGlb> resolveEquipmentGlbs(ItemId item, ClassId cls, Sex sex) {
    std::vector<EquipmentGlb> out;
    std::string rel;
    bool under = false;
    if (resolveGarmentGlb(item, cls, sex, rel, under)) {
        out.push_back({rel, 0});
        if (!under) return out;
    }
    uint32_t hide = 0;
    if (resolveArmorGlb(item, cls, sex, rel, hide)) out.push_back({rel, hide});
    return out;
}

std::vector<std::string> customGarmentGlbPaths() {
    std::vector<std::string> out;
    for (const CustomGarmentSpec& spec : customGarmentCatalog())
        for (const char* sx : {"_m.glb", "_f.glb"}) {
            std::string p = std::string("models/outfits/") + spec.slug + sx;
            if (std::find(out.begin(), out.end(), p) == out.end()) out.push_back(std::move(p));
        }
    return out;
}

bool resolveArmorGlb(ItemId item, ClassId cls, Sex sex, std::string& outRelPath, uint32_t& outHideMask) {
    outRelPath.clear();
    outHideMask = 0;
    if (item == ITEM_NONE) return false;
    const char* sexTag = sex == Sex::Female ? "f" : "m";
    for (const CustomArmorSpec& spec : customArmorCatalog()) {
        if (spec.item == item && spec.cls == cls) {
            std::string candidate = std::string("models/armor/") + classFolder(cls) + "/" + slotFolder(spec.slot) + "/" + spec.slug + "_" + sexTag + ".glb";
            if (!resolveAssetPath(candidate).empty()) {
                outRelPath = std::move(candidate);
                outHideMask = spec.hideBodyMask;
                return true;
            }
        }
    }
    const ItemInfo& info = itemInfo(item);
    if (info.slot < EQ_ARMOUR_SLOTS && (info.classes & (1 << int(cls)))) {
        for (const CustomArmorSpec& spec : customArmorCatalog()) {
            if (spec.cls == cls && spec.slot == info.slot) {
                std::string candidate = std::string("models/armor/") + classFolder(cls) + "/" + slotFolder(spec.slot) + "/" + spec.slug + "_" + sexTag + ".glb";
                if (!resolveAssetPath(candidate).empty()) {
                    outRelPath = std::move(candidate);
                    outHideMask = spec.hideBodyMask;
                    return true;
                }
            }
        }
    }
    return false;
}

std::string resolveBodyGlb(const Appearance& a, Sex sex) {
    if (a.species == Species::Automaton) {
        const std::string p = "models/bodies/automaton.glb";
        if (!resolveAssetPath(p).empty()) return p;
    }
    if (a.species == Species::Ratfolk) {
        const std::string p = "models/bodies/ratfolk.glb";
        if (!resolveAssetPath(p).empty()) return p;
    }
    return sex == Sex::Female ? "models/bodies/human_f.glb" : "models/bodies/human_m.glb";
}

std::string resolveHairGlb(Hair hair, Sex sex) {
    if (hair == Hair::Bald) return {};
    const char* name = "cropped";
    switch (hair) {
        case Hair::Cropped: name = "cropped"; break;
        case Hair::SweptBack: name = "swept_back"; break;
        case Hair::Mohawk: name = "mohawk"; break;
        case Hair::Long: name = "long"; break;
        case Hair::Braid: name = "braid"; break;
        case Hair::Topknot: name = "topknot"; break;
        case Hair::Bun: name = "bun"; break;
        case Hair::Ponytail: name = "ponytail"; break;
        case Hair::Undercut: name = "undercut"; break;
        case Hair::SidePart: name = "side_part"; break;
        case Hair::Curls: name = "curls"; break;
        default: break;
    }
    const std::string gendered = std::string("models/hair/") + name + (sex == Sex::Female ? "_f.glb" : "_m.glb");
    if (!resolveAssetPath(gendered).empty()) return gendered;
    const std::string shared = std::string("models/hair/") + name + ".glb";
    if (!resolveAssetPath(shared).empty()) return shared;
    return sex == Sex::Female ? "models/hair/ponytail.glb" : "models/hair/cropped.glb";
}

std::string resolveWeaponGlb(int itemId) {
    switch (itemId) {
        case IT_SABRE: return "models/weapons/sabre.glb";
        case IT_CLEAVER:
        case IT_OFF_CLEAVER: return "models/weapons/cleaver.glb";
        case IT_HAMMER: return "models/weapons/hammer.glb";
        case IT_LANTERN_STAFF: return "models/weapons/lantern_staff.glb";
        case IT_RIFLE: return "models/weapons/rifle.glb";
        case IT_RIOT_SHIELD:
        case IT_TOWER_SHIELD: return "models/weapons/tower_shield.glb";
        default: return {};
    }
}

CustomCharacterModel buildCustomCharacter(const Appearance& a, ClassId cls, Sex sex) {
    CustomCharacterModel out;
    out.skel = extendedHumanoidSkeleton();
    const std::vector<Mat4> bindPose = [] {
        std::vector<Mat4> w;
        Pose p = characterBindRotations();
        p.rotation.resize(extendedHumanoidSkeleton().size());
        computeWorld(extendedHumanoidSkeleton(), p, Mat4{}, w);
        return w;
    }();
    out.inverseBind.reserve(bindPose.size());
    for (const Mat4& b : bindPose) out.inverseBind.push_back(b.inverse());
    out.heightScale = a.heightScale();

    uint32_t hideMask = 0;
    struct EquipResolved {
        int slot;
        std::string path;
        const GlbAsset* asset;
    };
    std::vector<EquipResolved> pieces;
    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s) {
        const ItemId id = ItemId(a.equipment[size_t(s)]);
        if (id == ITEM_NONE) continue;
        for (const EquipmentGlb& eg : resolveEquipmentGlbs(id, cls, sex)) {
            if (const GlbAsset* asset = cachedGlb(eg.relPath)) {
                hideMask |= eg.hideBodyMask;
                for (const GlbMaterial& m : asset->materials) hideMask |= m.hideBodyMask;
                pieces.push_back({s, eg.relPath, asset});
            }
        }
    }

    const std::string bodyPath = resolveBodyGlb(a, sex);
    if (const GlbAsset* body = cachedGlb(bodyPath)) {
        appendGlbToSkinned(bodyPath, *body, -1, hideMask, true, out.skel, out.skinnedParts);
    }

    for (const EquipResolved& ep : pieces) {
        appendGlbToSkinned(ep.path, *ep.asset, ep.slot, 0, false, out.skel, out.skinnedParts);
    }

    if ((hideMask & BODY_SCALP) == 0 && hasHumanBody(a.species)) {
        const std::string hairPath = resolveHairGlb(a.hair(), sex);
        if (const GlbAsset* hairAsset = cachedGlb(hairPath)) {
            appendGlbToSkinned(hairPath, *hairAsset, -1, 0, false, out.skel, out.skinnedParts);
        }
    }

    const HumanoidRig& rig = humanoidRig();
    auto attachRigid = [&](int itemId, int handBone, uint8_t handFlag) {
        const std::string wPath = resolveWeaponGlb(itemId);
        const GlbAsset* asset = cachedGlb(wPath);
        if (!asset) return;
        Mat4 handLocal{}, stowLocal{};
        int stowBone = -1;
        const StowReach reach = weaponStowOf(itemId, handLocal, stowLocal, stowBone);
        if (handFlag == 1) out.reach = reach;
        for (const GlbPrimitive& gp : asset->primitives) {
            CustomSubmesh sub;
            sub.mesh = gp.mesh;
            if (gp.materialIndex >= 0 && size_t(gp.materialIndex) < asset->materials.size())
                sub.material = asset->materials[size_t(gp.materialIndex)];
            else
                sub.material.baseColor = gp.baseColor;
            sub.images = asset->images;
            sub.assetKey = wPath;
            sub.rigidBone = handBone;
            sub.stowBone = handFlag == 1 ? stowBone : -1;
            sub.local = handLocal;
            sub.stowLocal = stowLocal;
            sub.weaponHand = handFlag;
            out.rigidParts.push_back(std::move(sub));
        }
    };
    if (a.equipment[EQ_WEAPON] != ITEM_NONE) attachRigid(a.equipment[EQ_WEAPON], rig.hand[1], 1);
    if (a.equipment[EQ_OFFHAND] != ITEM_NONE) attachRigid(a.equipment[EQ_OFFHAND], rig.hand[0], 2);

    return out;
}

CustomCharacterModel buildCustomCharacter(Archetype arch) {
    const Appearance a = archetypeAppearance(arch);
    ClassId cls = ClassId::Schuetze;
    Sex sex = Sex::Male;
    switch (arch) {
        case Archetype::Hero: cls = ClassId::Schuetze; sex = Sex::Male; break;
        case Archetype::Gunslinger: cls = ClassId::Schuetze; sex = Sex::Female; break;
        case Archetype::Vanguard: cls = ClassId::Bollwerk; sex = Sex::Male; break;
        case Archetype::Shieldmaiden: cls = ClassId::Bollwerk; sex = Sex::Female; break;
        case Archetype::Mender: cls = ClassId::Feldscher; sex = Sex::Female; break;
        case Archetype::Surgeon: cls = ClassId::Feldscher; sex = Sex::Male; break;
        case Archetype::Striker: cls = ClassId::Klinge; sex = Sex::Female; break;
        case Archetype::Reaver: cls = ClassId::Klinge; sex = Sex::Male; break;
        case Archetype::Wanderer: cls = ClassId::Ronin; sex = Sex::Male; break;
        case Archetype::Duellist: cls = ClassId::Ronin; sex = Sex::Female; break;
        case Archetype::Boss: cls = ClassId::Klinge; sex = Sex::Female; break;
        default: cls = ClassId::Klinge; sex = Sex::Male; break;
    }
    return buildCustomCharacter(a, cls, sex);
}

bool loadCustomPropGlb(const std::string& relPath, std::vector<CustomSubmesh>& outParts) {
    outParts.clear();
    const GlbAsset* asset = cachedGlb(relPath);
    if (!asset) return false;
    for (const GlbPrimitive& gp : asset->primitives) {
        CustomSubmesh sub;
        sub.mesh = gp.mesh;
        if (gp.materialIndex >= 0 && size_t(gp.materialIndex) < asset->materials.size())
            sub.material = asset->materials[size_t(gp.materialIndex)];
        else
            sub.material.baseColor = gp.baseColor;
        sub.images = asset->images;
        sub.assetKey = relPath;
        outParts.push_back(std::move(sub));
    }
    return !outParts.empty();
}

}  // namespace game
