#include "game/content/ally_looks.hpp"

#include <algorithm>

#include "engine/core/rng.hpp"

namespace game {

namespace {
constexpr int MOST_TRIES = 32;
constexpr uint8_t BUILD_SPREAD = 24;
constexpr float TRAVEL_DUST = 0.06f;

CivilianIdentity personOf(const AllyUnit& unit, MapId home, uint32_t seed) {
    const NPCAppearanceGenerator generator(civilCatalog());
    CivilianIdentity id;
    for (int k = 0; k < MOST_TRIES; ++k) {
        id = generator.identityFor(mm::hash2(seed, k, 0), home, unit.look.species);
        if (id.sex == unit.look.sex) break;
    }
    return id;
}

uint8_t near(uint8_t value, uint32_t roll) {
    const int spread = int(roll % (2u * BUILD_SPREAD + 1u)) - int(BUILD_SPREAD);
    return uint8_t(std::clamp(int(value) + spread, 0, 255));
}
}  // namespace

CivilianLook allyLook(const AllyUnit& unit, uint32_t seed) {
    const AllyAppearance& wanted = unit.look;
    const uint32_t person = wanted.fixed ? mm::hashString(unit.id) : seed;
    CivilianLook look;
    CivilianIdentity& id = look.identity;
    id = personOf(unit, allyCatalog().forces[size_t(unit.force)].map, person);
    id.weight = wanted.fixed ? wanted.girth : near(wanted.girth, mm::hash2(person, 1, 1));
    id.height = wanted.fixed ? wanted.height : near(wanted.height, mm::hash2(person, 1, 2));
    if (wanted.face) id.face = *wanted.face;
    if (wanted.hair) id.hair = *wanted.hair;
    if (wanted.beard) id.beard = *wanted.beard;
    if (wanted.head) id.head = *wanted.head;
    if (wanted.hairColour) id.hairColour = uint8_t(*wanted.hairColour);
    if (wanted.skin) id.skinColour = uint8_t(*wanted.skin);

    const CivilCatalog& catalog = civilCatalog();
    const FacialHairDefinition* beard = catalog.facialHair(id.beard);
    ClothingSelection chosen;
    for (const AllyWear& w : wanted.wear) chosen[size_t(catalog.clothing[size_t(w.garment)].layer)] = {int16_t(w.garment), 0};
    look.clothing = ClothingLayerController(catalog).resolve(chosen, {id.species, id.sex, beard && beard->longBeard});
    look.dirt = TRAVEL_DUST;
    return look;
}

std::array<AllyDye, CIVIL_LAYERS> allyDyes(const AllyUnit& unit, const CivilianLook& look) {
    std::array<AllyDye, CIVIL_LAYERS> dyes;
    for (size_t layer = 0; layer < dyes.size(); ++layer)
        for (const AllyWear& w : unit.look.wear)
            if (look.clothing.drawn[layer].garment == w.garment) dyes[layer] = {true, {w.primary, w.accent, w.strap}};
    return dyes;
}

}  // namespace game
