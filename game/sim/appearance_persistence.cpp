#include "game/sim/appearance_persistence.hpp"

#include <algorithm>

#include "game/content/civil_defs.hpp"

namespace game {
namespace {

template <typename Definition>
std::string idToKeep(const Definition* chosen, const std::string& previous, int previousIndex, bool sameSpecies) {
    if (chosen) return chosen->id;
    return sameSpecies && previousIndex < 0 ? previous : std::string();
}

uint8_t byteOf(int value) { return uint8_t(std::clamp(value, 0, 255)); }

}

SavedAppearance CharacterAppearancePersistence::capture(const Appearance& look, const CivilCatalog& catalog, const SavedAppearance& previous) {
    SavedAppearance saved;
    saved.species = speciesId(look.species);
    const bool same = saved.species == previous.species;
    saved.face = idToKeep(catalog.face(look.face - 1), previous.face, catalog.faceIndex(previous.face), same);
    saved.hair = idToKeep(catalog.hairstyle(look.hairStyle - 1), previous.hair, catalog.hairIndex(previous.hair), same);
    saved.beard = idToKeep(catalog.facialHair(look.beardStyle - 1), previous.beard, catalog.beardIndex(previous.beard), same);
    saved.head = idToKeep(catalog.mechanicalHead(look.mechanicalHead - 1), previous.head, catalog.headIndex(previous.head), same);
    saved.legacyHair = look.style(StyleCategory::Hair);
    saved.legacyBeard = look.style(StyleCategory::FacialHair);
    saved.skinColour = look.colours[C_SKIN];
    saved.eyeColour = look.colours[C_EYES];
    saved.hairColour = look.colours[C_HAIR];
    saved.beardColour = look.beardColour;
    saved.glowColour = look.colours[C_GLOW];
    return saved;
}

void CharacterAppearancePersistence::apply(const SavedAppearance& saved, Appearance& look, const CivilCatalog& catalog) {
    Species species = look.species;
    if (!parseSpeciesId(saved.species, species)) return;
    look.species = species;
    look.styles[size_t(StyleCategory::Hair)] = byteOf(saved.legacyHair);
    look.styles[size_t(StyleCategory::FacialHair)] = byteOf(saved.legacyBeard);
    look.face = byteOf(catalog.faceIndex(saved.face) + 1);
    look.hairStyle = byteOf(catalog.hairIndex(saved.hair) + 1);
    look.beardStyle = byteOf(catalog.beardIndex(saved.beard) + 1);
    look.mechanicalHead = byteOf(catalog.headIndex(saved.head) + 1);
    look.colours[C_SKIN] = byteOf(saved.skinColour);
    look.colours[C_EYES] = byteOf(saved.eyeColour);
    look.colours[C_HAIR] = byteOf(saved.hairColour);
    look.beardColour = byteOf(saved.beardColour);
    look.colours[C_GLOW] = byteOf(saved.glowColour);
    look.sanitize();
}

Appearance speciesBase(const Appearance& classBase, Species species) {
    if (species == classBase.species) return classBase;
    return dressedAs(nakedAppearance(species, feminineSkin(classBase)), classBase);
}

Appearance heroBase(const Appearance& classBase, const SavedAppearance* style, const CivilCatalog& catalog) {
    if (!style) return classBase;
    Species species = classBase.species;
    parseSpeciesId(style->species, species);
    Appearance look = speciesBase(classBase, species);
    CharacterAppearancePersistence::apply(*style, look, catalog);
    return look;
}

Appearance beardlessWomen(Appearance look) {
    if (!feminineSkin(look)) return look;
    look.beardStyle = 0;
    look.styles[size_t(StyleCategory::FacialHair)] = uint8_t(FacialHair::None);
    return look;
}

Appearance meshShape(Appearance look) {
    look.colours.fill(0);
    for (auto& piece : look.pieceColours) piece.fill(0);
    look.beardColour = 0;
    return look;
}

}
