#include "game/content/civil_clothing.hpp"

#include <algorithm>

namespace game {

bool ClothingLayerController::allows(int garment, const ClothingWearer& wearer) const {
    const ClothingDefinition* g = catalog_.garment(garment);
    if (!g) return false;
    if (!(g->species & 1 << int(wearer.species)) || !(g->sexes & 1 << int(wearer.sex))) return false;
    return !(g->beardClash && wearer.longBeard);
}

DressedClothing ClothingLayerController::resolve(const ClothingSelection& chosen, const ClothingWearer& wearer) const {
    DressedClothing dressed;
    for (int layer = 0; layer < CIVIL_LAYERS; ++layer) {
        const CivilGarment piece = chosen[size_t(layer)];
        const ClothingDefinition* g = catalog_.garment(piece.garment);
        if (g && int(g->layer) == layer && allows(piece.garment, wearer)) dressed.drawn[size_t(layer)] = piece;
    }
    uint16_t excludedLayers = 0;
    std::array<bool, CIVIL_LAYERS> excluded{};
    for (const CivilGarment& piece : dressed.drawn) {
        const ClothingDefinition* g = catalog_.garment(piece.garment);
        if (!g) continue;
        excludedLayers = uint16_t(excludedLayers | g->excludedLayers);
        for (const std::string& id : g->excludedIds)
            for (size_t other = 0; other < dressed.drawn.size(); ++other) {
                const ClothingDefinition* worn = catalog_.garment(dressed.drawn[other].garment);
                if (worn && worn->id == id) excluded[other] = true;
            }
    }
    for (size_t layer = 0; layer < dressed.drawn.size(); ++layer) {
        CivilGarment& piece = dressed.drawn[layer];
        if (excluded[layer] || excludedLayers & 1 << layer) piece = {};
        const ClothingDefinition* g = catalog_.garment(piece.garment);
        if (!g) continue;
        dressed.hiddenRegions = uint8_t(dressed.hiddenRegions | g->hides);
        dressed.flattensHair = dressed.flattensHair || g->flattensHair;
    }
    if (wearer.species == Species::Ratfolk) dressed.hiddenRegions = uint8_t(dressed.hiddenRegions & ~REGION_FEET);
    return dressed;
}

}
