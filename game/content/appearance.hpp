#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

/**
 * Everything that defines how a character looks: species, shape sliders, colours, outfit pieces and
 * prosthetics. Compact (fits in ~80 bytes encoded) and deterministic, so it can be saved, sent over the
 * network and turned into the same sculpted model on every machine (see buildCharacter()).
 */

/** Material slots of a character; each slot is one mesh per LOD with one material. */
enum CharSlot { SKIN = 0, CLOTH, CLOTH2, LEATHER, METAL, TRIM, EYES, GLOW, HAIR, FLESH, LIPS, LASH, SLOT_COUNT };

enum class Species : uint8_t { Human, Automaton, Ratfolk, Elf, Dwarf, Count };
/** How much taller than townsfolk of the same build heroes stand; they still fit through a door of 2.35 m. */
constexpr float HERO_GROWTH = 1.12f;
/** Species with human skin and hair. All species stand on the same body mesh and share its clothes. */
constexpr bool hasHumanBody(Species s) { return s == Species::Human || s == Species::Elf || s == Species::Dwarf; }
constexpr uint8_t HUMAN_BODIED = 1 << int(Species::Human) | 1 << int(Species::Elf) | 1 << int(Species::Dwarf);

/** How a species departs from the human figure: stature, girth across the body, size of the head, length of the torso, thickness of the limbs, size of the feet, length of the arms, size of the hands, depth of the trunk, fullness of the waist, length of the feet. */
struct SpeciesFigure {
    float stature = 1, girth = 1, head = 1, torso = 1, limbs = 1, feet = 1, arms = 1, hands = 1, depth = 1, waist = 1, footLength = 1;
};
constexpr SpeciesFigure speciesFigure(Species s) {
    switch (s) {
        case Species::Elf: return {1.12f, 0.86f, 0.93f, 1.0f, 0.95f, 0.95f, 1.03f, 0.95f, 1.0f};
        case Species::Dwarf: return {0.84f, 1.62f, 1.44f, 1.45f, 1.30f, 1.18f, 1.27f, 1.42f, 1.02f, 1.24f, 0.62f};
        case Species::Ratfolk: return {1.02f, 0.94f, 1.15f, 1.0f, 1.0f, 1.28f};
        case Species::Automaton: return {1.09f, 0.94f, 1.22f};
        default: return {1.07f, 0.98f, 0.96f};
    }
}

constexpr float STRONG_FEET = 1.14f;
/** How much wider and longer the feet of a species are than those of the unshaped base body. */
struct FootSize {
    float across = 1, along = 1;
};
constexpr FootSize footSizeOf(Species s) {
    const SpeciesFigure figure = speciesFigure(s);
    return {figure.feet * STRONG_FEET, figure.feet * STRONG_FEET * figure.footLength};
}

/** Shape sliders, stored 0..255 with 128 = average. */
enum Slider : uint8_t {
    // body
    SL_HEIGHT, SL_BUILD, SL_MUSCLE, SL_WEIGHT, SL_SHOULDERS, SL_CHEST, SL_WAIST, SL_HIPS, SL_ARMS, SL_LEGS, SL_NECK, SL_HEAD,
    // head and face
    SL_FACE_WIDTH, SL_FACE_LENGTH, SL_FOREHEAD, SL_JAW, SL_CHIN_LENGTH, SL_CHIN_JUT, SL_CHEEKBONES, SL_CHEEKS, SL_BROW_HEIGHT, SL_BROW_DEPTH,
    // eyes
    SL_EYE_SIZE, SL_EYE_SPACING, SL_EYE_HEIGHT, SL_EYE_DEPTH, SL_EYE_TILT, SL_EYE_OPEN,
    // nose, mouth, ears
    SL_NOSE_LENGTH, SL_NOSE_WIDTH, SL_NOSE_BRIDGE, SL_NOSE_TIP, SL_MOUTH_WIDTH, SL_MOUTH_HEIGHT, SL_LIP_UPPER, SL_LIP_LOWER, SL_EAR_SIZE,
    SL_EAR_POINT, SL_AGE,
    // species features
    SL_MUZZLE, SL_TAIL, SL_WHISKERS, SL_PLATING, SL_STACKS,
    // appended later (older saves keep the average): brows, lashes/eyeliner, automaton face mask
    SL_BROWS, SL_LASHES, SL_FACEPLATE,
    SL_JAW_TAPER, SL_BROW_LEVEL, SL_UPPER_LIP_HEIGHT, SL_JOWL_SLIM, SL_BROW_SOFTNESS, SL_EYE_SHADOW,
    SL_COUNT
};
constexpr Slider SL_FIRST_FACE_CORRECTIVE = SL_JAW_TAPER;
enum SliderGroup : uint8_t { G_BODY, G_HEAD, G_EYES, G_FEATURES, G_SPECIES, G_COUNT };

struct SliderInfo {
    const char* name;  // German, upper case (pixel font)
    SliderGroup group;
    uint8_t species;   // bit mask of Species the slider applies to
};
const SliderInfo& sliderInfo(Slider s);
const char* sliderGroupName(SliderGroup g);
const char* speciesName(Species s);

/** Colour choices; each indexes a palette (see paletteSize/paletteColour). */
constexpr int ICE_BLUE_EYES = 11, VIOLET_EYES = 12, EMERALD_EYES = 13, TURQUOISE_EYES = 14, GOLDEN_EYES = 15;
enum ColourSlot : uint8_t { C_SKIN, C_EYES, C_HAIR, C_CLOTH, C_CLOTH2, C_LEATHER, C_METAL, C_TRIM, C_GLOW, C_LIPS, C_COUNT };
const char* colourSlotName(ColourSlot c, Species s);
int paletteSize(ColourSlot c, Species s);
/** sRGB colour of a palette entry (for UI swatches). */
mm::Vec3 paletteColour(ColourSlot c, Species s, int index);

enum class Hair : uint8_t { Bald, Cropped, SweptBack, Mohawk, Long, Braid, Topknot, Bun, Ponytail, Undercut, SidePart, Curls, Choppy, Bob, Tied, Count };
enum class FacialHair : uint8_t { None, MuttonChops, FullBeard, Goatee, Moustache, Stubble, ShortBeard, GroomedBeard, BraidedBeard, Count };

// Sculpt pieces: what an equipment item looks like (items.hpp maps item ids to a piece + variant).
enum class Headwear : uint8_t { None, Goggles, TopHat, Bowler, FlatCap, Hood, Respirator, IronHelm, DomeHelm, WideHat, GunnerHat, Circlet, PlagueMask, HalfMask, Count };
enum class Torso : uint8_t { None, Shirt, Waistcoat, Greatcoat, Jacket, Apron, Plated, Robe, Rags, Corset, FieldCoat, LeatherArmour, Duster, Count };
enum class Legwear : uint8_t { None, Trousers, Breeches, Skirt, Leggings, Greaves, Count };
enum class Footwear : uint8_t { None, Boots, WorkBoots, HighBoots, Count };
enum class Handwear : uint8_t { None, Gloves, Gauntlets, Count };
enum class Shoulders : uint8_t { None, Pauldron, Pauldrons, Mantle, Coils, Count };
enum class Back : uint8_t { None, Boiler, Satchel, Quiver, AetherPack, Thruster, Count };
enum class Weapon : uint8_t { None, Sabre, Cleaver, Hammer, LanternStaff, Rifle, GreatKatana, Count };
enum class Offhand : uint8_t { None, RiotShield, Cleaver, TowerShield, Count };

/**
 * Steam prostheses. Model 0 is the natural part ("KEINE"; for automatons: the standard chassis part).
 * Gesicht merges the former eye and jaw slots; Zusatzglied is an extra limb mounted on the spine.
 */
enum ProstheticSlot : uint8_t { P_ARM_L, P_ARM_R, P_LEG_L, P_LEG_R, P_FACE, P_EXTRA, P_COUNT };
enum FaceModel : uint8_t { FACE_NONE, FACE_MONOCLE, FACE_OCULARS, FACE_RESPIRATOR, FACE_IRON_JAW, FACE_COUNT };
enum ExtraLimb : uint8_t { EXTRA_NONE, EXTRA_CLAW, EXTRA_TAIL, EXTRA_MANIPULATOR, EXTRA_COUNT };
const char* prostheticSlotName(ProstheticSlot s);
int prostheticModels(ProstheticSlot s);  // including model 0

/** Look options (not equipment) for the editor: name of option `i` of a category. */
enum class StyleCategory : uint8_t { Hair, FacialHair, Count };
const char* styleCategoryName(StyleCategory c);
int styleOptions(StyleCategory c);
const char* styleOptionName(StyleCategory c, int option);

/** Equipment slots: six armour slots (gear with stats, layered over the body) and the two weapon slots. */
enum EquipSlot : uint8_t { EQ_HEAD, EQ_SHOULDERS, EQ_TOP, EQ_TROUSERS, EQ_SHOES, EQ_BACKPACK, EQ_WEAPON, EQ_OFFHAND, EQ_COUNT };
constexpr int EQ_ARMOUR_SLOTS = 6;
/** Colour channels of one equipped armour piece (items.hpp pieceChannels: the material slots they recolour). */
constexpr int PIECE_COLOURS = 4;
const char* equipSlotName(EquipSlot s);

/** Editor groups: Aussehen (body, face, hair), Ausruestung (the slots), Prothesen. */
enum class EditorGroup : uint8_t { Look, Equipment, Prosthetics, Count };
const char* editorGroupName(EditorGroup g);

struct Appearance {
    Species species = Species::Human;
    std::array<uint8_t, SL_COUNT> sliders;
    std::array<uint8_t, C_COUNT> colours{};
    std::array<uint8_t, size_t(StyleCategory::Count)> styles{};
    std::array<uint8_t, EQ_COUNT> equipment{};  // item id per slot (items.hpp), 0 = empty: the body is naked by default
    std::array<uint8_t, P_COUNT> prosthetics{};
    /** Per armour piece (EQ_HEAD..EQ_BACKPACK) and channel: 0 = the wearer's colour of that material (`colours`),
     * k = entry k - 1 of the material's palette. Recolours only that piece; the meshes are shared. */
    std::array<std::array<uint8_t, PIECE_COLOURS>, EQ_ARMOUR_SLOTS> pieceColours{};
    /** Look of a world boss relic shown on top of the item in each slot (relic_looks.hpp RelicLook), 0 = none. */
    std::array<uint8_t, EQ_COUNT> relics{};

    uint8_t face = 0;
    uint8_t hairStyle = 0;
    uint8_t beardStyle = 0;
    uint8_t mechanicalHead = 0;
    uint8_t beardColour = 0;

    static constexpr uint8_t VERSION = 5, VERSION_WITH_RELICS = 4, VERSION_WITHOUT_RELICS = 3;
    static constexpr size_t EXTRA_BYTES = 5;
    std::array<uint8_t, EXTRA_BYTES> extras() const { return {face, hairStyle, beardStyle, mechanicalHead, beardColour}; }

    Appearance() { sliders.fill(128); }

    float s(Slider k) const { return float(sliders[k]) / 255.0f; }               // 0..1
    float c(Slider k) const { return (float(sliders[k]) - 128.0f) / 127.0f; }    // -1..1 around the average
    void set(Slider k, float v01);
    int style(StyleCategory k) const { return styles[size_t(k)]; }
    Hair hair() const { return Hair(styles[0]); }
    FacialHair facialHair() const { return FacialHair(styles[1]); }
    int beardColourIndex() const { return beardColour ? beardColour - 1 : colours[C_HAIR]; }
    int item(EquipSlot s) const { return equipment[s]; }
    /** Sculpt pieces of the equipped weapons (Weapon::None / Offhand::None when the slot is empty). */
    Weapon weapon() const;
    Offhand offhand() const;
    int prosthetic(ProstheticSlot p) const { return prosthetics[p]; }
    /** Editor "Alles ablegen": every equipment slot emptied (the look and prostheses stay). */
    void unequipAll() { equipment.fill(0); }
    void takeOffHeadwear() {
        equipment[EQ_HEAD] = 0;
        pieceColours[EQ_HEAD].fill(0);
        relics[EQ_HEAD] = 0;
    }

    /** Body height multiplier for the animation rig (species base x height slider). */
    float heightScale() const;
    /** Heroes stand taller than townsfolk of the same build. */
    float heroicScale() const;
    /** Clamps every field into its valid range (after decoding or editing). */
    void sanitize();

    std::vector<uint8_t> encode() const;
    static bool decode(const std::vector<uint8_t>& bytes, Appearance& out);
    std::string toHex() const;
    static bool fromHex(const std::string& hex, Appearance& out);
    /** Stable 64-bit hash of the shape (cache key for built models, sculpt seed): the encoded form without the piece
     * colours, which are per instance. */
    uint64_t hash() const;
    bool operator==(const Appearance& o) const { return encode() == o.encode(); }
};

/** Randomised but plausible, always dressed appearance (editor "random", crowds). Deterministic in `seed`. */
Appearance randomAppearance(Species s, uint32_t seed);
/** Editor starting points per species. */
int presetCount(Species s);
Appearance presetAppearance(Species s, int index);
const char* presetName(Species s, int index);
/** The naked default of a species (no equipment, no prostheses; human skin carries painted underwear).
 * `feminine` picks the build slider's end. */
Appearance nakedAppearance(Species s, bool feminine);
/** A look from the command line: an encoded hex record, or a naked default by name
 * ("mensch-w", "mensch-m", "ratte", "automat"). */
/** The body, head and natural colours of `wearer` in the clothes, weapons and dye of `outfit`. */
Appearance dressedAs(const Appearance& wearer, const Appearance& outfit);
bool parseLook(const std::string& text, Appearance& out);

/** Linear-space material of one slot. `type` selects the procedural shading in the dynamic shader. */
struct SlotMaterial {
    mm::Vec3 albedo;
    float rough = 0.6f, metal = 0, emissive = 0;
    int type = 0;
    /** MakeHuman skin: layer of the skin detail texture (0 female, 1 male), eyebrows painted into it. */
    int detailLayer = -1;
    bool hideTop = false, hideShorts = false;
    float muscleRelief = 0;
    float brows = 0;
    mm::Vec3 browColour;
    float lips = 0;  // lipstick opacity (0: natural lips of the detail texture)
    mm::Vec3 lipColour;
    /**
     * Surface relief: game::CharacterLayer (< 0 none), sampled triplanar in bind space with `reliefScale`
     * tiles per metre; skin with a detailLayer tiles the pores in its UVs (`reliefScale` per UV unit).
     */
    int relief = -1;
    float reliefScale = 20;
    float reliefDepth = 1;  // normal strength
    /** Piece colours (Appearance::pieceColours): linear albedo of this slot on armour piece e (vertex tag e + 1) when
     * bit e of pieceMask is set; the renderer's DynamicInstance::pieceColours. */
    std::array<mm::Vec3, EQ_ARMOUR_SLOTS> piece{};
    uint8_t pieceMask = 0;
};
std::array<SlotMaterial, SLOT_COUNT> slotMaterials(const Appearance& a);
bool feminineSkin(const Appearance& a);
/** Linear albedo the piece in armour slot `e` gives material slot `slot` (its own colour channel), or false when the
 * piece keeps the wearer's colour there (`out` untouched). */
/** Linear colour of a weapon or ornament part if a relic brings its own. */
bool partAlbedo(const Appearance& a, uint8_t hand, CharSlot slot, mm::Vec3& out);
bool pieceAlbedo(const Appearance& a, EquipSlot e, CharSlot slot, mm::Vec3& out);

// ---- prosthetics as gameplay: stats limited by the steam pressure the body can carry

struct ProstheticInfo {
    const char* name;    // German, upper case
    const char* effect;  // short effect description for the editor
    int pressure;        // capacity used
};
const ProstheticInfo& prostheticInfo(ProstheticSlot s, int model);

struct AugmentStats {
    float damage = 1, attackSpeed = 1, moveSpeed = 1, staminaRegen = 1, dodgeCost = 1, damageTaken = 1;
    float maxHp = 0, maxStamina = 0, crit = 0;  // additive
    int pressure = 0, capacity = 10;
    /** Sum of the equipment's armour; the damage path multiplies hits by armorFactor(armor) (items.hpp),
     * separately from `damageTaken` (prosthetics), so the two never count twice. */
    int armor = 0;
    bool overloaded() const { return pressure > capacity; }
};
/** Species traits + every installed prosthetic + the equipped items (equipmentStats); overload halves stamina
 * regeneration. */
AugmentStats augmentStats(const Appearance& a);

}  // namespace game
