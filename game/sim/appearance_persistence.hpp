#pragma once
#include <string>

#include "game/content/appearance.hpp"

namespace game {

struct CivilCatalog;

struct SavedAppearance {
    std::string species;
    std::string face, hair, beard, head;
    int legacyHair = 0, legacyBeard = 0;
    int skinColour = 0, eyeColour = 0, hairColour = 0, beardColour = 0, glowColour = 0;
    bool operator==(const SavedAppearance&) const = default;
};

struct CharacterAppearancePersistence {
    static SavedAppearance capture(const Appearance& look, const CivilCatalog& catalog, const SavedAppearance& previous = {});
    static void apply(const SavedAppearance& saved, Appearance& look, const CivilCatalog& catalog);
};

Appearance speciesBase(const Appearance& classBase, Species species);
Appearance heroBase(const Appearance& classBase, const SavedAppearance* style, const CivilCatalog& catalog);
Appearance beardlessWomen(Appearance look);
Appearance meshShape(Appearance look);

}
