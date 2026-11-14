#pragma once
#include <cstdint>

#include "engine/world/tiles.hpp"

namespace game {

/** Tile ids (registration order = wire format; append only!). */
struct TileIds {
    uint8_t VOID, GRASS, TALL_GRASS, FLOWERS, DIRT, SAND, WATER, DEEP_WATER, TREE, PINE, ROCK_FLOOR, ROCK_WALL, CRYSTAL,
        LAVA, STONE_FLOOR, STONE_WALL, WALL_TORCH, TORCH, BONES;
};

TileIds registerTiles(mm::TileRegistry& reg);

}  // namespace game
