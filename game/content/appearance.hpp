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

enum class Species : uint8_t { Human, Automaton, Ratfolk, Count };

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
    SL_COUNT
};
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
enum ColourSlot : uint8_t { C_SKIN, C_EYES, C_HAIR, C_CLOTH, C_CLOTH2, C_LEATHER, C_METAL, C_TRIM, C_GLOW, C_LIPS, C_COUNT };
const char* colourSlotName(ColourSlot c, Species s);
int paletteSize(ColourSlot c, Species s);
/** sRGB colour of a palette entry (for UI swatches). */
mm::Vec3 paletteColour(ColourSlot c, Species s, int index);

enum class Hair : uint8_t { Bald, Cropped, SweptBack, Mohawk, Long, Braid, Topknot, Bun, Count };
enum class FacialHair : uint8_t { None, MuttonChops, FullBeard, Goatee, Moustache, Count };
enum class Headwear : uint8_t { None, Goggles, TopHat, Bowler, FlatCap, Hood, Respirator, IronHelm, Count };
enum class Torso : uint8_t { None, Shirt, Waistcoat, Greatcoat, Jacket, Apron, Plated, Robe, Rags, Corset, Count };
enum class Legwear : uint8_t { None, Trousers, Breeches, Skirt, Leggings, Count };
enum class Footwear : uint8_t { None, Boots, WorkBoots, HighBoots, Count };
enum class Handwear : uint8_t { None, Gloves, Gauntlets, Count };
enum class Shoulders : uint8_t { None, Pauldron, Pauldrons, Mantle, Count };
enum class Back : uint8_t { None, Boiler, Scarf, Count };
enum class Weapon : uint8_t { None, Sabre, Cleaver, Hammer, LanternStaff, Count };
enum class Offhand : uint8_t { None, RiotShield, Cleaver, Count };

/** Prosthetic slots. Model 0 is the natural part (for automatons: the standard chassis part). */
enum ProstheticSlot : uint8_t { P_ARM_L, P_ARM_R, P_LEG_L, P_LEG_R, P_EYES, P_JAW, P_SPINE, P_CORE, P_COUNT };
const char* prostheticSlotName(ProstheticSlot s);
int prostheticModels(ProstheticSlot s);  // including model 0

/** Outfit/style option lists for the editor: name of option `i` of a category. */
enum class StyleCategory : uint8_t { Hair, FacialHair, Headwear, Torso, Legwear, Footwear, Handwear, Shoulders, Back, Weapon, Offhand, Count };
const char* styleCategoryName(StyleCategory c);
int styleOptions(StyleCategory c);
const char* styleOptionName(StyleCategory c, int option);

struct Appearance {
    Species species = Species::Human;
    std::array<uint8_t, SL_COUNT> sliders;
    std::array<uint8_t, C_COUNT> colours{};
    std::array<uint8_t, size_t(StyleCategory::Count)> styles{};
    std::array<uint8_t, P_COUNT> prosthetics{};

    Appearance() { sliders.fill(128); }

    float s(Slider k) const { return float(sliders[k]) / 255.0f; }               // 0..1
    float c(Slider k) const { return (float(sliders[k]) - 128.0f) / 127.0f; }    // -1..1 around the average
    void set(Slider k, float v01);
    int style(StyleCategory k) const { return styles[size_t(k)]; }
    Hair hair() const { return Hair(styles[0]); }
    FacialHair facialHair() const { return FacialHair(styles[1]); }
    Headwear headwear() const { return Headwear(styles[2]); }
    Torso torso() const { return Torso(styles[3]); }
    Legwear legs() const { return Legwear(styles[4]); }
    Footwear feet() const { return Footwear(styles[5]); }
    Handwear hands() const { return Handwear(styles[6]); }
    Shoulders shoulders() const { return Shoulders(styles[7]); }
    Back back() const { return Back(styles[8]); }
    Weapon weapon() const { return Weapon(styles[9]); }
    Offhand offhand() const { return Offhand(styles[10]); }
    int prosthetic(ProstheticSlot p) const { return prosthetics[p]; }

    /** Body height multiplier for the animation rig (species base x height slider). */
    float heightScale() const;
    /** Clamps every field into its valid range (after decoding or editing). */
    void sanitize();

    std::vector<uint8_t> encode() const;
    static bool decode(const std::vector<uint8_t>& bytes, Appearance& out);
    std::string toHex() const;
    static bool fromHex(const std::string& hex, Appearance& out);
    /** Stable 64-bit hash of the encoded form (cache key for built models). */
    uint64_t hash() const;
    bool operator==(const Appearance& o) const { return encode() == o.encode(); }
};

/** Randomised but plausible appearance (editor "random", crowds). Deterministic in `seed`. */
Appearance randomAppearance(Species s, uint32_t seed);
/** Editor starting points per species. */
int presetCount(Species s);
Appearance presetAppearance(Species s, int index);
const char* presetName(Species s, int index);

/** Linear-space material of one slot. `type` selects the procedural shading in the dynamic shader. */
struct SlotMaterial {
    mm::Vec3 albedo;
    float rough = 0.6f, metal = 0, emissive = 0;
    int type = 0;
    /** MakeHuman skin: layer of the skin detail texture (0 female, 1 male), eyebrows painted into it. */
    int detailLayer = -1;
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
};
std::array<SlotMaterial, SLOT_COUNT> slotMaterials(const Appearance& a);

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
    bool overloaded() const { return pressure > capacity; }
};
/** Species traits + every installed prosthetic; overload halves stamina regeneration. */
AugmentStats augmentStats(const Appearance& a);

}  // namespace game
