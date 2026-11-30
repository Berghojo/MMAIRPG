#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/core/vecmath.hpp"
#include "engine/render/glb_loader.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/items.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/party.hpp"

namespace game {

enum BodyRegionBits : uint32_t {
    BODY_SCALP = 1u << 0,
    BODY_TORSO = 1u << 1,
    BODY_UPPER_ARMS = 1u << 2,
    BODY_FOREARMS = 1u << 3,
    BODY_HANDS = 1u << 4,
    BODY_THIGHS = 1u << 5,
    BODY_SHINS = 1u << 6,
    BODY_FEET = 1u << 7,
};

struct CustomSubmesh {
    mm::MeshData mesh;
    mm::GlbMaterial material;
    std::vector<mm::GlbImageData> images;
    std::string assetKey;
    int equipSlot = -1;
    int rigidBone = -1;
    int stowBone = -1;
    mm::Mat4 local;
    mm::Mat4 stowLocal;
    uint8_t weaponHand = 0;
    uint32_t bodyRegionBit = 0;
};

struct CustomCharacterModel {
    std::vector<CustomSubmesh> skinnedParts;
    std::vector<CustomSubmesh> rigidParts;
    mm::Skeleton skel;
    std::vector<mm::Mat4> inverseBind;
    StowReach reach = StowReach::None;
    float heightScale = 1.0f;
};

struct CustomArmorSpec {
    ItemId item = ITEM_NONE;
    EquipSlot slot = EQ_HEAD;
    ClassId cls = ClassId::Schuetze;
    const char* slug = "";
    uint32_t hideBodyMask = 0;
};

const std::vector<CustomArmorSpec>& customArmorCatalog();
bool resolveArmorGlb(ItemId item, ClassId cls, Sex sex, std::string& outRelPath, uint32_t& outHideMask);
std::string resolveBodyGlb(const Appearance& a, Sex sex);
std::string resolveHairGlb(Hair hair, Sex sex);
std::string resolveWeaponGlb(int itemId);

CustomCharacterModel buildCustomCharacter(const Appearance& a, ClassId cls, Sex sex);
CustomCharacterModel buildCustomCharacter(Archetype arch);
bool loadCustomPropGlb(const std::string& relPath, std::vector<CustomSubmesh>& outParts);

}  // namespace game
