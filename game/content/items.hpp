#pragma once
// Equipment items: a data table (id, slot, German name, look, material/tint, armour, stat modifiers,
// species/class restrictions). Characters store one item id per EquipSlot in Appearance::equipment.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "game/content/appearance.hpp"
#include "game/sim/classes.hpp"

namespace game {

/**
 * Stable item ids: the encoded character record stores them, so entries are only ever appended
 * (never reordered or reused). ITEM_NONE (0) is the empty slot.
 */
enum ItemId : uint8_t {
    ITEM_NONE,
    // Kopf
    IT_GOGGLES, IT_TOP_HAT, IT_BOWLER, IT_FLAT_CAP, IT_HOOD, IT_GAS_MASK, IT_IRON_HELM,
    // Schultern
    IT_PAULDRON, IT_PAULDRONS, IT_MANTLE,
    // Oberteil
    IT_SHIRT, IT_WAISTCOAT, IT_GREATCOAT, IT_JACKET, IT_APRON, IT_PLATED, IT_ROBE, IT_RAGS, IT_CORSET,
    IT_WORK_APRON, IT_CORSET_GLOVES, IT_STREET_JACKET, IT_WAISTCOAT_SCARF, IT_JACKET_GAUNTLETS,
    // Hose
    IT_TROUSERS, IT_BREECHES, IT_SKIRT, IT_LEGGINGS, IT_GREAVES,
    // Schuhe
    IT_BOOTS, IT_WORK_BOOTS, IT_HIGH_BOOTS,
    // Rucksack
    IT_BOILER, IT_SATCHEL,
    // Waffe, Nebenhand
    IT_SABRE, IT_CLEAVER, IT_HAMMER, IT_LANTERN_STAFF, IT_RIOT_SHIELD, IT_OFF_CLEAVER,
    IT_RIFLE,  // Waffe (appended: ids are stable)
    IT_DOME_HELM, IT_WIDE_HAT,
    IT_PLATED_HORN, IT_FIELD_COAT, IT_LEATHER_ARMOUR, IT_DUSTER,  // Oberteil
    IT_LEATHER_TROUSERS, IT_LEATHER_LEGGINGS,           // Hose
    IT_TOWER_SHIELD,                                    // Nebenhand
    IT_BUCKLE_BOOTS, IT_SPLINT_BOOTS, IT_PLATE_BOOTS,   // Schuhe
    IT_SHORT_DUSTER, IT_PLATE_BUSTIER, IT_SHORT_FIELD_COAT, IT_LEATHER_BUSTIER,  // Oberteil: the women's class looks
    IT_ASYM_PAULDRONS,                                                       // Schultern
    IT_PLATED_THIGH_BOOTS,                                                   // Schuhe: armoured thigh boots over bare thighs
    IT_ARMOURED_DUSTER,                                                      // Oberteil: the Schuetze's studded duster
    IT_ROUNDED_PAULDRONS,
    IT_GUNNER_HAT, IT_MASKED_GUNNER_HAT, IT_CRESTED_PAULDRONS, IT_GUNNER_JACKET, IT_GUNNER_BODICE,
    IT_PLATED_TROUSERS, IT_GARTER_GREAVES, IT_GUNNER_BOOTS, IT_QUIVER,
    IT_ASSASSIN_HOOD, IT_VALKYRIE_CIRCLET, IT_PLAGUE_MASK, IT_JUGGERNAUT_HELM,
    IT_BLADE_PAULDRONS, IT_WINGED_PAULDRONS, IT_VALKYRIE_PAULDRONS, IT_AETHER_COILS,
    IT_OUTLAW_TRENCH, IT_DREADNOUGHT_PLATE, IT_APOTHECARY_CORSET, IT_SHADOW_HARNESS,
    IT_VALKYRIE_CUISSES, IT_DREADNOUGHT_GREAVES,
    IT_PISTON_SABATONS, IT_CORSAIR_BOOTS,
    IT_AETHER_PACK, IT_STEAM_THRUSTER,
    IT_MARKSMAN_COAT, IT_MARKSMAN_TROUSERS, IT_MARKSMAN_BOOTS, IT_MARKSMAN_PAULDRONS,
    IT_BULWARK_COAT, IT_BULWARK_TROUSERS, IT_BULWARK_BOOTS, IT_BULWARK_PAULDRONS,
    IT_MEDIC_COAT, IT_MEDIC_TROUSERS, IT_MEDIC_BOOTS, IT_MEDIC_PAULDRONS,
    IT_SHADE_COAT, IT_SHADE_TROUSERS, IT_SHADE_BOOTS, IT_SHADE_PAULDRONS,
    IT_COPPER_MARKSMAN_COAT, IT_COPPER_MARKSMAN_TROUSERS, IT_COPPER_MARKSMAN_BOOTS, IT_COPPER_MARKSMAN_PAULDRONS,
    IT_COPPER_BULWARK_COAT, IT_COPPER_BULWARK_TROUSERS, IT_COPPER_BULWARK_BOOTS, IT_COPPER_BULWARK_PAULDRONS,
    IT_COPPER_MEDIC_COAT, IT_COPPER_MEDIC_TROUSERS, IT_COPPER_MEDIC_BOOTS, IT_COPPER_MEDIC_PAULDRONS,
    IT_COPPER_SHADE_COAT, IT_COPPER_SHADE_TROUSERS, IT_COPPER_SHADE_BOOTS, IT_COPPER_SHADE_PAULDRONS,
    IT_ROYAL_MARKSMAN_COAT, IT_ROYAL_MARKSMAN_TROUSERS, IT_ROYAL_MARKSMAN_BOOTS, IT_ROYAL_MARKSMAN_PAULDRONS,
    IT_ROYAL_BULWARK_COAT, IT_ROYAL_BULWARK_TROUSERS, IT_ROYAL_BULWARK_BOOTS, IT_ROYAL_BULWARK_PAULDRONS,
    IT_ROYAL_MEDIC_COAT, IT_ROYAL_MEDIC_TROUSERS, IT_ROYAL_MEDIC_BOOTS, IT_ROYAL_MEDIC_PAULDRONS,
    IT_ROYAL_SHADE_COAT, IT_ROYAL_SHADE_TROUSERS, IT_ROYAL_SHADE_BOOTS, IT_ROYAL_SHADE_PAULDRONS,
    IT_NIGHT_MARKSMAN_COAT, IT_NIGHT_MARKSMAN_TROUSERS, IT_NIGHT_MARKSMAN_BOOTS, IT_NIGHT_MARKSMAN_PAULDRONS,
    IT_NIGHT_BULWARK_COAT, IT_NIGHT_BULWARK_TROUSERS, IT_NIGHT_BULWARK_BOOTS, IT_NIGHT_BULWARK_PAULDRONS,
    IT_NIGHT_MEDIC_COAT, IT_NIGHT_MEDIC_TROUSERS, IT_NIGHT_MEDIC_BOOTS, IT_NIGHT_MEDIC_PAULDRONS,
    IT_NIGHT_SHADE_COAT, IT_NIGHT_SHADE_TROUSERS, IT_NIGHT_SHADE_BOOTS, IT_NIGHT_SHADE_PAULDRONS,
    IT_GREAT_KATANA,
    IT_SICKLE_COAT, IT_SICKLE_TROUSERS, IT_SICKLE_BOOTS, IT_SICKLE_PAULDRONS, IT_SICKLE_HELM,
    IT_RUBY_MARKSMAN_COAT, IT_RUBY_MARKSMAN_TROUSERS, IT_RUBY_MARKSMAN_BOOTS, IT_RUBY_MARKSMAN_PAULDRONS,
    IT_RUBY_BULWARK_COAT, IT_RUBY_BULWARK_TROUSERS, IT_RUBY_BULWARK_BOOTS, IT_RUBY_BULWARK_PAULDRONS,
    IT_RUBY_MEDIC_COAT, IT_RUBY_MEDIC_TROUSERS, IT_RUBY_MEDIC_BOOTS, IT_RUBY_MEDIC_PAULDRONS,
    IT_RUBY_SHADE_COAT, IT_RUBY_SHADE_TROUSERS, IT_RUBY_SHADE_BOOTS, IT_RUBY_SHADE_PAULDRONS,
    IT_RUBY_RONIN_COAT, IT_RUBY_RONIN_TROUSERS, IT_RUBY_RONIN_BOOTS, IT_RUBY_RONIN_PAULDRONS,
    IT_HALF_MASK,
    IT_HEART_MARKSMAN_COAT, IT_HEART_MARKSMAN_TROUSERS, IT_HEART_MARKSMAN_BOOTS, IT_HEART_MARKSMAN_PAULDRONS,
    IT_HEART_BULWARK_COAT, IT_HEART_BULWARK_TROUSERS, IT_HEART_BULWARK_BOOTS, IT_HEART_BULWARK_PAULDRONS,
    IT_HEART_MEDIC_COAT, IT_HEART_MEDIC_TROUSERS, IT_HEART_MEDIC_BOOTS, IT_HEART_MEDIC_PAULDRONS,
    IT_HEART_SHADE_COAT, IT_HEART_SHADE_TROUSERS, IT_HEART_SHADE_BOOTS, IT_HEART_SHADE_PAULDRONS,
    IT_HEART_RONIN_COAT, IT_HEART_RONIN_TROUSERS, IT_HEART_RONIN_BOOTS, IT_HEART_RONIN_PAULDRONS,
    ITEM_COUNT
};

/** Oberteil variant bits: gloves are part of a top (Handwear is no slot), the scarf is a neck variant; the rest are
 * the accessories a top carries: armband with a red cross (left arm), sash with trailing ends, bandolier harness,
 * medical kit at the right hip, signal horn at the right hip; modelled pieces (armour_light.cpp): segmented forearm
 * lames instead of the gauntlets' vambraces, buckled straps crossing the chest, one shoulder plate on the right
 * and brass cuffs at the wrists; (armour_hips.cpp) lamed tassets from the belt, a leather cuirass with a sternum gauge,
 * flap pockets on a long coat, and a short cape over it. */
enum TopVariant : uint32_t {
    TV_GLOVES = 1, TV_GAUNTLETS = 2, TV_SCARF = 4, TV_ARMBAND = 8, TV_SASH = 16, TV_HARNESS = 32, TV_MEDKIT = 64, TV_HORN = 128,
    TV_BRACERS = 256, TV_STRAPS = 512, TV_SHOULDER = 1024, TV_CUFFS = 2048,
    TV_TASSETS = 4096, TV_CUIRASS = 8192, TV_POCKETS = 16384, TV_CAPE = 32768,
    TV_SHORT = 1u << 16, TV_BARE_MIDRIFF = 1u << 17, TV_SLEEVELESS = 1u << 18, TV_STUDS = 1u << 19,
    TV_BACK_VENT = 1u << 20, TV_TABARD = 1u << 21, TV_CROSS_HARNESS = 1u << 22, TV_PLUNGE = 1u << 23
};
/** TV_BACK_VENT: a long coat open up the back to the belt (the trousers show between the tails); TV_TABARD: a cloth
 * strip (CLOTH2) hanging from the belt at the front; TV_CROSS_HARNESS: two leather straps crossing over the chest
 * and the back instead of the single bandolier. */
/** TV_STUDS: brass studs round a long coat's hem (concept art). The women's class looks: TV_SHORT cuts a long coat at mid-thigh; TV_BARE_MIDRIFF trades the garment's front between
 * the belt and the bust for a cropped bustier (leather, or a plate bustier on plated tops); TV_SLEEVELESS leaves the
 * shoulders and upper arms bare (gloves, bracers and gauntlets stay). */
constexpr uint32_t TV_REVEALING = TV_BARE_MIDRIFF | TV_SLEEVELESS;
/** Schultern variant: one big plate on the left (shield / off-hand side), a small one on the right. */
enum ShoulderVariant : uint32_t { SV_ASYMMETRIC = 1, SV_ROUNDED = 2, SV_CRESTED = 4, SV_WINGED = 8 };
enum HeadVariant : uint32_t { HV_FACE_MASK = 1, HV_CRESTED = 2, HV_CRESCENT = 4 };
/** Hose variant: the same cut in leather (the LEATHER colour slot instead of CLOTH2), so a cloth accent stays free;
 * modelled knee cops with a brass gear boss, and segmented shin lames (armour_light.cpp); buckled thigh straps with
 * pouches (armour_hips.cpp). */
enum LegVariant : uint16_t { LV_LEATHER = 1, LV_KNEES = 2, LV_SHINS = 4, LV_THIGHS = 8, LV_GARTERS = 16 };
/** Schuhe variant (armour_gear.cpp): a tall shaft with buckled straps, a keeled shin plate strapped to it, a plated
 * instep (sabaton) and a riveted toe cap. Every boot gets a modelled sole and welt. */
enum FootVariant : uint16_t { FV_BUCKLES = 1, FV_SHIN = 2, FV_SABATON = 4, FV_TOECAP = 8, FV_KNEE = 16 };

/** Stat modifiers of an item; multipliers multiply, the rest adds (same meaning as AugmentStats). */
struct ItemStats {
    int armor = 0;
    float maxHp = 0, maxStamina = 0, crit = 0;
    float damage = 1, attackSpeed = 1, moveSpeed = 1, staminaRegen = 1;
    int capacity = 0;  // steam pressure capacity (the boiler pack carries the former boiler heart)
};

struct ItemInfo {
    uint8_t id;
    EquipSlot slot;
    const char* name;  // German, upper case (pixel font)
    /** Sculpt piece of the slot's enum (Headwear, Shoulders, Torso, Legwear, Footwear, Back, Weapon, Offhand). */
    uint8_t piece;
    uint32_t variant;  // Oberteil: TopVariant bits, Schultern: ShoulderVariant, Hose: LegVariant bits, Schuhe: FootVariant bits
    uint8_t material;  // CharSlot of the main surface (CLOTH, CLOTH2, LEATHER, METAL)
    int8_t tint;       // palette index the material's colour slot gets on equip(); -1 keeps the wearer's colour
    ItemStats stats;
    uint8_t species;   // bit mask of Species that can wear it
    uint8_t classes;   // bit mask of character classes (all until the class system assigns them)
};

int itemCount();
/** Item `id`; ids out of range give the empty item. */
const ItemInfo& itemInfo(int id);
/** The item in a character's slot (the empty item when nothing is equipped). */
inline const ItemInfo& equippedItem(const Appearance& a, EquipSlot s) { return itemInfo(a.item(s)); }
bool canEquip(Species sp, int id, EquipSlot s);
bool canEquipForClass(Species sp, ClassId cls, int id, EquipSlot s);
std::vector<int> itemsForSlot(EquipSlot s, Species sp);
std::vector<int> itemsForSlot(EquipSlot s, Species sp, ClassId cls);
/** Puts an item into its slot and applies its tint; returns false (and changes nothing) if it does not fit. */
bool equip(Appearance& a, int id);
/** Short effect text for the editor, e.g. "RUESTUNG 8, TEMPO -2 %". */
std::string itemEffect(const ItemInfo& it);
/** Summed stats of every equipped item. */
ItemStats equipmentStats(const Appearance& a);
/** Damage multiplier of an armour value: 100 / (100 + armour), so 10 armour takes ~9 % off a hit. */
inline float armorFactor(float armor) { return 100.0f / (100.0f + std::max(armor, 0.0f)); }

/** The material slots an item's PIECE_COLOURS colour channels recolour: its own material, then the brass trim, the
 * accent cloth and whichever of leather / metal is left (CLOTH under a leather or metal piece keeps the wearer's). */
std::array<CharSlot, PIECE_COLOURS> pieceChannels(int item);
/** The colour slot (palette) of a material slot: CLOTH2, LEATHER, METAL, TRIM, else CLOTH. */
ColourSlot colourOf(int slot);

/** Item of a sculpt piece + variant in a slot (ITEM_NONE for piece 0); -1 if no item has that look. */
int findItem(EquipSlot s, int piece, int variant);

}  // namespace game
