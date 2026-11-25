#pragma once
#include <vector>

#include "game/content/buildings.hpp"

namespace game {

struct InteriorPlacement {
    Piece piece = Piece::Box;
    mm::Vec3 pos;
    float yaw = 0;
    mm::Vec3 scale{1, 1, 1};
    int layer = -1;
    float seed = 0;
};

bool buildingIsHollow(const CityPlan& plan, int index);

std::vector<InteriorPlacement> interiorPlacements(const CityPlan& plan, int index);

void addInteriorPieces(std::vector<KitPiece>& kit);

}
