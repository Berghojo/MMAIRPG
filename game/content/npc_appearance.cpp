#include "game/content/npc_appearance.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "engine/core/rng.hpp"
#include "game/sim/npc.hpp"

namespace game {
namespace {

static_assert(CIVIL_ROLES == int(NpcRole::Count));

enum class Salt : int32_t {
    Species = 1, Sex, Height, Weight, Muscle, Age, Skin, Eyes, Glow, Hair, HairColour, Beard, BeardStyle, Head,
    Profession, Garment, Variant, Kit, RuleChance, RuleItem, PresetDirt, PhaseDirt, Rain, Night, Face
};

constexpr uint8_t HUMAN_SKIN_TONES = 10;
constexpr uint8_t NATURAL_EYES = 6;
constexpr uint8_t NATURAL_HAIR[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 15, 21};
constexpr uint8_t OLD_HAIR[] = {9, 10, 11, 16, 17};
constexpr float GREY_FROM_AGE = 0.7f;
constexpr float SLIDER_LOW = 0.25f, SLIDER_HIGH = 0.75f;
constexpr float AGE_LOW = 0.15f, AGE_HIGH = 0.9f;

uint32_t roll(uint32_t seed, Salt salt, int detail = 0) { return mm::hash2(seed, int32_t(salt), detail); }
float unit(uint32_t h) { return float(mm::hashToFloat(h)); }

template <typename Container, typename Weight>
int weighted(const Container& all, Weight weightOf, uint32_t h) {
    float total = 0;
    for (const auto& entry : all) total += weightOf(entry);
    float left = unit(h) * total;
    for (size_t i = 0; i < all.size(); ++i) {
        left -= weightOf(all[i]);
        if (left < 0 && weightOf(all[i]) > 0) return int(i);
    }
    for (size_t i = all.size(); i > 0; --i)
        if (weightOf(all[i - 1]) > 0) return int(i - 1);
    return -1;
}

template <typename Container, typename Fits>
int pickFitting(const Container& all, Fits fits, uint32_t h) {
    std::vector<int> fitting;
    for (size_t i = 0; i < all.size(); ++i)
        if (fits(all[i])) fitting.push_back(int(i));
    return fitting.empty() ? -1 : fitting[h % fitting.size()];
}

uint8_t slider(uint32_t h, float low = SLIDER_LOW, float high = SLIDER_HIGH) {
    return uint8_t(std::lround((low + (high - low) * unit(h)) * 255.0f));
}

float within(FloatRange range, uint32_t h) { return range.min + (range.max - range.min) * unit(h); }

constexpr uint8_t HEAD_FINISHES[] = {3, 5, 4, 3, 6};
constexpr uint8_t IVORY_FINISH = 8;

uint8_t headFinish(const MechanicalHeadDefinition& head, uint8_t plating) {
    return head.id == "auto_porcelain" ? IVORY_FINISH : HEAD_FINISHES[plating % std::size(HEAD_FINISHES)];
}

ClothingWearer wearerOf(const CivilianIdentity& identity, const CivilCatalog& catalog) {
    const FacialHairDefinition* beard = catalog.facialHair(identity.beard);
    return {identity.species, identity.sex, beard && beard->longBeard};
}

}

int NPCAppearanceGenerator::professionFor(uint32_t seed, MapId district, NpcRole role) const {
    std::vector<int> options = catalog_.districts[size_t(district)].roles[size_t(role)];
    if (options.empty())
        for (size_t p = 0; p < catalog_.presets.size(); ++p)
            if (catalog_.presets[p].district == district) options.push_back(int(p));
    return options.empty() ? -1 : options[roll(seed, Salt::Profession, int(role)) % options.size()];
}

void NPCAppearanceGenerator::rollStyles(CivilianIdentity& id, uint32_t seed) const {
    const auto ofSpecies = [&](const auto& d) { return (d.species & 1 << int(id.species)) != 0; };
    id.face = pickFitting(catalog_.faces, [&](const FaceDefinition& f) { return f.species == id.species && f.sex == id.sex; },
                          roll(seed, Salt::Face));
    id.hair = pickFitting(catalog_.hair, ofSpecies, roll(seed, Salt::Hair));
    const bool bearded = id.sex == Sex::Male && unit(roll(seed, Salt::Beard)) < catalog_.beardChance[size_t(id.species)];
    id.beard = bearded ? pickFitting(catalog_.beards, ofSpecies, roll(seed, Salt::BeardStyle)) : -1;
    id.head = pickFitting(catalog_.heads, ofSpecies, roll(seed, Salt::Head));
}

CivilianIdentity NPCAppearanceGenerator::identityFor(uint32_t seed, MapId district, std::optional<Species> species) const {
    CivilianIdentity id;
    const auto& mix = catalog_.districts[size_t(district)].species;
    id.species = species.value_or(Species(std::max(weighted(mix, [](float w) { return w; }, roll(seed, Salt::Species)), 0)));
    id.sex = roll(seed, Salt::Sex) % 2 ? Sex::Male : Sex::Female;
    id.height = slider(roll(seed, Salt::Height));
    id.weight = slider(roll(seed, Salt::Weight));
    id.muscle = slider(roll(seed, Salt::Muscle));
    id.age = slider(roll(seed, Salt::Age), AGE_LOW, AGE_HIGH);
    const uint32_t skins = hasHumanBody(id.species) ? HUMAN_SKIN_TONES : uint32_t(paletteSize(C_SKIN, id.species));
    id.skinColour = uint8_t(roll(seed, Salt::Skin) % skins);
    const bool humanEyes = id.species == Species::Human || id.species == Species::Dwarf;
    id.eyeColour = uint8_t(roll(seed, Salt::Eyes) % (humanEyes ? NATURAL_EYES : uint32_t(paletteSize(C_EYES, id.species))));
    id.glowColour = uint8_t(roll(seed, Salt::Glow) % uint32_t(paletteSize(C_GLOW, id.species)));
    const bool greying = unit(roll(seed, Salt::Age)) > GREY_FROM_AGE;
    const uint32_t colourRoll = roll(seed, Salt::HairColour);
    id.hairColour = greying ? OLD_HAIR[colourRoll % std::size(OLD_HAIR)] : NATURAL_HAIR[colourRoll % std::size(NATURAL_HAIR)];
    rollStyles(id, seed);
    return id;
}

CivilianIdentity NPCAppearanceGenerator::authored(const CharacterAppearanceDefinition& named) const {
    const uint32_t seed = mm::hashString(named.id);
    CivilianIdentity id = identityFor(seed, named.district);
    id.species = named.species;
    id.sex = named.sex;
    rollStyles(id, seed);
    id.skinColour = uint8_t(named.skin.value_or(id.skinColour % paletteSize(C_SKIN, id.species)));
    id.eyeColour = uint8_t(named.eyes.value_or(id.eyeColour % paletteSize(C_EYES, id.species)));
    id.glowColour = uint8_t(named.glow.value_or(id.glowColour));
    id.hairColour = uint8_t(named.hairColour.value_or(id.hairColour));
    id.beardColour = uint8_t(named.beardColour ? *named.beardColour + 1 : 0);
    id.face = named.face.value_or(id.face);
    id.hair = named.hair.value_or(id.hair);
    id.beard = named.beard.value_or(-1);
    id.head = named.head.value_or(id.head);
    return id;
}

CivilGarment NPCAppearanceGenerator::pickGarment(const std::vector<GarmentOption>& options, const ClothingWearer& wearer,
                                                 const OutfitPreset& preset, uint32_t h, bool& decided) const {
    const int picked = weighted(
        options, [&](const GarmentOption& o) { return o.garment < 0 || clothing_.allows(o.garment, wearer) ? o.weight : 0.0f; }, h);
    decided = picked >= 0;
    if (!decided || options[size_t(picked)].garment < 0) return {};
    const int garment = options[size_t(picked)].garment;
    const std::vector<GarmentVariant>& variants = catalog_.clothing[size_t(garment)].variants;
    std::vector<int> fitting;
    for (size_t v = 0; v < variants.size(); ++v)
        if (std::find(preset.colours.begin(), preset.colours.end(), variants[v].id) != preset.colours.end()) fitting.push_back(int(v));
    const uint32_t colour = mm::hashCombine(h, int32_t(Salt::Variant));
    const int variant = fitting.empty() ? int(colour % variants.size()) : fitting[colour % fitting.size()];
    return {int16_t(garment), uint8_t(variant)};
}

void NPCAppearanceGenerator::applyRules(const std::vector<OutfitRule>& rules, const ClothingWearer& wearer, const OutfitPreset& preset,
                                        uint32_t seed, ClothingSelection& chosen) const {
    for (const OutfitRule& rule : rules) {
        CivilGarment& slot = chosen[size_t(rule.layer)];
        if (rule.onlyIfEmpty && slot.worn()) continue;
        if (unit(roll(seed, Salt::RuleChance, int(rule.layer))) >= rule.chance) continue;
        bool decided = false;
        const CivilGarment piece = pickGarment(rule.options, wearer, preset, roll(seed, Salt::RuleItem, int(rule.layer)), decided);
        if (decided) slot = piece;
    }
}

CivilianLook NPCAppearanceGenerator::generate(const NpcAppearanceRequest& request) const {
    CivilianLook look;
    const int namedIndex = request.named.empty() ? -1 : catalog_.namedIndex(request.named);
    const CharacterAppearanceDefinition* named = namedIndex < 0 ? nullptr : &catalog_.named[size_t(namedIndex)];
    const uint32_t seed = named ? mm::hashString(named->id) : request.seed;
    look.identity = named ? authored(*named) : identityFor(seed, request.district, request.species);
    look.preset = named ? named->preset : request.preset >= 0 ? request.preset : professionFor(seed, request.district, request.role);
    const OutfitPreset* preset = catalog_.preset(look.preset);
    if (!preset) return look;

    const ClothingWearer wearer = wearerOf(look.identity, catalog_);
    ClothingSelection chosen;
    for (int layer = 0; layer < CIVIL_LAYERS; ++layer) {
        bool decided = false;
        chosen[size_t(layer)] = pickGarment(preset->layers[size_t(layer)], wearer, *preset,
                                            roll(seed, Salt::Garment, look.preset * CIVIL_LAYERS + layer), decided);
        if (named && named->garments[size_t(layer)]) chosen[size_t(layer)] = *named->garments[size_t(layer)];
    }
    if (request.environment.rain) applyRules(catalog_.rain, wearer, *preset, mm::hashCombine(seed, int32_t(Salt::Rain)), chosen);
    if (request.environment.night) applyRules(catalog_.night, wearer, *preset, mm::hashCombine(seed, int32_t(Salt::Night)), chosen);

    const PhaseDefinition& phase = catalog_.phases[size_t(request.phase)];
    const uint32_t phaseSeed = mm::hash2(seed, int32_t(Salt::Kit), int32_t(request.phase));
    const int kit = weighted(phase.kits, [](const OutfitKit& k) { return k.weight; }, phaseSeed);
    if (kit >= 0) applyRules(phase.kits[size_t(kit)].rules, wearer, *preset, phaseSeed, chosen);

    look.clothing = clothing_.resolve(chosen, wearer);
    look.dirt = std::clamp(within(preset->dirt, roll(seed, Salt::PresetDirt)) + within(phase.dirt, roll(seed, Salt::PhaseDirt)), 0.0f, 1.0f);
    return look;
}

Appearance civilianAppearance(const CivilianLook& look, const CivilCatalog& catalog) {
    const CivilianIdentity& id = look.identity;
    Appearance a = nakedAppearance(id.species, id.sex == Sex::Female);
    a.sliders[SL_HEIGHT] = id.height;
    a.sliders[SL_WEIGHT] = id.weight;
    a.sliders[SL_MUSCLE] = id.muscle;
    a.sliders[SL_AGE] = id.age;
    a.colours[C_SKIN] = id.skinColour;
    a.colours[C_EYES] = id.eyeColour;
    a.colours[C_GLOW] = id.glowColour;
    a.colours[C_HAIR] = id.hairColour;
    const HairstyleDefinition* hair = catalog.hairstyle(id.hair);
    const FacialHairDefinition* beard = catalog.facialHair(id.beard);
    a.styles[size_t(StyleCategory::Hair)] = uint8_t(hair ? hair->fallback : Hair::Bald);
    a.styles[size_t(StyleCategory::FacialHair)] = uint8_t(beard ? beard->fallback : FacialHair::None);
    a.face = uint8_t(catalog.face(id.face) ? id.face + 1 : 0);
    a.hairStyle = uint8_t(hair ? id.hair + 1 : 0);
    a.beardStyle = uint8_t(beard ? id.beard + 1 : 0);
    const MechanicalHeadDefinition* head = catalog.mechanicalHead(id.head);
    a.mechanicalHead = uint8_t(head ? id.head + 1 : 0);
    if (head) a.colours[C_METAL] = headFinish(*head, id.skinColour);
    a.beardColour = id.beardColour;
    a.sanitize();
    return a;
}

}
