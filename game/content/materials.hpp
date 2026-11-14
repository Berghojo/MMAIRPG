#pragma once
#include <vector>

#include "engine/render/texgen.hpp"

namespace game {

enum TerrainLayer { T_GRASS = 0, T_FOREST, T_ROCK, T_SAND, T_SNOW, TERRAIN_LAYERS };
enum VegetationLayer { V_BARK = 0, V_NEEDLES, V_LEAVES, V_BIRCH, VEGETATION_LAYERS };

/** Generates all procedural PBR layers in parallel. */
std::vector<mm::MaterialPixels> buildTerrainMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
std::vector<mm::MaterialPixels> buildVegetationMaterials(mm::JobSystem& jobs, int size, uint32_t seed);

}  // namespace game
