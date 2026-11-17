#pragma once
#include <vector>

#include "engine/render/texgen.hpp"

namespace game {

enum TerrainLayer { T_GRASS = 0, T_FOREST, T_ROCK, T_SAND, T_SNOW, TERRAIN_LAYERS };
enum VegetationLayer { V_BARK = 0, V_NEEDLES, V_LEAVES, V_BIRCH, VEGETATION_LAYERS };
/**
 * Tileable character surface detail (bindings 12-14): albedo = multiplier x0.5 + roughness offset around
 * 0.5, normal, aux (ao, height). Pores tile in the body UVs, the rest triplanar in bind space.
 */
enum CharacterLayer { CM_PORES = 0, CM_CANVAS, CM_TWILL, CM_LEATHER, CM_BRUSHED, CM_HAMMERED, CM_PLATE, CM_RUBBER, CHARACTER_LAYERS };

/**
 * Photo-scanned city materials (opt-in: tools/fetch_textures.py -> scan_city_{albedo,normal,aux}.dds, no procedural
 * fallback). Same layout as the terrain arrays: albedo sRGB + roughness, normal xy (OpenGL +Y), aux = ao, height.
 */
enum CityLayer { C_BRICK = 0, C_COBBLE, C_PLASTER, C_SLATE, C_IRON, C_BRASS, C_WOOD, C_CONCRETE, CITY_LAYERS };
/** Layer names of the scan files (<set>_<name>.mmsc), in CityLayer order. */
inline constexpr const char* CITY_LAYER_NAMES[CITY_LAYERS] = {"brick", "cobble", "plaster", "slate", "iron", "brass", "wood", "concrete"};

/** Recipes + bake parameters for every layer, in layer order. Used by mm_texbake and the runtime fallback. */
std::vector<mm::MaterialSpec> terrainMaterialSpecs(uint32_t seed);
std::vector<mm::MaterialSpec> vegetationMaterialSpecs(uint32_t seed);
std::vector<mm::MaterialSpec> characterMaterialSpecs(uint32_t seed);

/** Runtime fallback: generates all layers in parallel (RGBA8, no compression) when no baked textures exist. */
std::vector<mm::MaterialPixels> buildTerrainMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
std::vector<mm::MaterialPixels> buildVegetationMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
std::vector<mm::MaterialPixels> buildCharacterMaterials(mm::JobSystem& jobs, int size, uint32_t seed);

}  // namespace game
