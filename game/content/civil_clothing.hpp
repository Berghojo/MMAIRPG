#pragma once
#include <cstdint>

#include "game/content/civil_defs.hpp"

namespace game {

struct ClothingWearer {
    Species species = Species::Human;
    Sex sex = Sex::Female;
    bool longBeard = false;
};

struct DressedClothing {
    ClothingSelection drawn;
    uint8_t hiddenRegions = 0;
    bool flattensHair = false;
};

class ClothingLayerController {
public:
    explicit ClothingLayerController(const CivilCatalog& catalog) : catalog_(catalog) {}

    bool allows(int garment, const ClothingWearer& wearer) const;
    DressedClothing resolve(const ClothingSelection& chosen, const ClothingWearer& wearer) const;

private:
    const CivilCatalog& catalog_;
};

}
