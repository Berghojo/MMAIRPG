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
 * SCANS: photo scans of the character layers (scan_character_*, tools/fetch_textures.py; pores stay procedural) are
 * baked as modulation layers like the recipes, so the palette keeps the colour. The single tuning knob for how
 * strongly they show (stylized look: mostly normal/roughness detail, little albedo):
 *   albedo, chroma, rough   bake time (mm_texbake --scans): albedo contrast, share of the scan's own hue, roughness contrast
 *   relief                  run time (Game): normal strength multiplier on the slot's relief depth
 * A scanned layer also brings its real tile size (scan_character_tiles.txt), which replaces the slot's recipe tile.
 */
struct CharacterScanTuning {
    float albedo, chroma, rough, relief;
};
inline constexpr CharacterScanTuning CHARACTER_SCAN{0.3f, 0.0f, 0.6f, 0.6f};
// CITY: steam city materials (materials_city.cpp, texture units 16-18). One layer order for the procedural bake and
// the photo scans (HIRES: tools/fetch_textures.py -> mm_texbake --scans -> scan_city_{albedo,normal,aux}.dds +
// scan_city_tiles.txt). Same layout as the terrain arrays: albedo sRGB + roughness, normal xy (OpenGL +Y), aux = ao, height.
enum CityLayer { C_BRICK = 0, C_COBBLE, C_IRON, C_BRASS, C_SLATE, C_GLASS, C_PLANKS, C_STONE, CITY_LAYERS };
/** Scan layer (manifest name, <set>_<name>.mmsc) per CityLayer; a layer without a scan file (glass) keeps its recipe.
 *  The manifest's "plaster" scan has no city layer yet and is not baked. */
inline constexpr const char* CITY_SCAN_NAMES[CITY_LAYERS] = {"brick", "cobble", "iron", "brass", "slate", "glass", "wood", "concrete"};
// SCANS: Undercity / raid works (DYNAMIC_FS types 5 and 6, texture units 19-21). Scans only: without
// scan_undercity_*.dds the shader keeps its procedural bricks, flags and plates. Same layout as the city set.
enum UndercityLayer { U_BRICK = 0, U_FLOOR, U_IRON, U_RUST, U_BRASS, U_GRATE, U_CONCRETE, UNDERCITY_LAYERS };
/** Scan layer name (manifest "layer", <set>_<name>.mmsc) per UndercityLayer. */
inline constexpr const char* UNDERCITY_SCAN_NAMES[UNDERCITY_LAYERS] = {"brick", "floor", "iron", "rust", "brass", "grate", "concrete"};

/** Recipes + bake parameters for every layer, in layer order. Used by mm_texbake and the runtime fallback. */
std::vector<mm::MaterialSpec> terrainMaterialSpecs(uint32_t seed);
std::vector<mm::MaterialSpec> vegetationMaterialSpecs(uint32_t seed);
std::vector<mm::MaterialSpec> characterMaterialSpecs(uint32_t seed);

/** Runtime fallback: generates all layers in parallel (RGBA8, no compression) when no baked textures exist. */
std::vector<mm::MaterialPixels> buildTerrainMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
std::vector<mm::MaterialPixels> buildVegetationMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
std::vector<mm::MaterialPixels> buildCharacterMaterials(mm::JobSystem& jobs, int size, uint32_t seed);
// CITY:
std::vector<mm::MaterialSpec> cityMaterialSpecs(uint32_t seed);
std::vector<mm::MaterialPixels> buildCityMaterials(mm::JobSystem& jobs, int size, uint32_t seed);

}  // namespace game
