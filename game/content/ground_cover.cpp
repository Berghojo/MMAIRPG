#include "game/content/ground_cover.hpp"

#include <algorithm>

namespace game {

using namespace mm;

namespace {

constexpr float LOOK_ABOVE = 1.6f, LOOK_BELOW = 0.2f;
constexpr float COVERED_FROM = 0.05f;

PlantLook lawn() {
    PlantLook p;
    p.density = 0.95f, p.height = 0.26f, p.width = 1.25f, p.patchiness = 0.75f;
    p.root = {0.060f, 0.105f, 0.022f}, p.tip = {0.150f, 0.245f, 0.050f};
    p.dry = {0.270f, 0.235f, 0.090f}, p.dryShare = 0.10f;
    p.bloom = {0.80f, 0.74f, 0.52f}, p.bloomShare = 0.035f;
    return p;
}

PlantLook field() {
    PlantLook p;
    p.density = 0.95f, p.height = 0.62f, p.width = 1.35f, p.patchiness = 0.25f;
    p.root = {0.215f, 0.168f, 0.046f}, p.tip = {0.420f, 0.310f, 0.090f}, p.rowDistance = 0.48f;
    p.dry = {0.500f, 0.400f, 0.160f}, p.dryShare = 0.35f;
    p.bloom = {0.55f, 0.06f, 0.03f}, p.bloomShare = 0.012f;
    return p;
}

PlantLook scrub() {
    PlantLook p;
    p.density = 0.26f, p.height = 0.24f, p.width = 1.3f, p.patchiness = 0.9f;
    p.root = {0.100f, 0.085f, 0.035f}, p.tip = {0.220f, 0.215f, 0.075f};
    p.dry = {0.330f, 0.245f, 0.110f}, p.dryShare = 0.55f;
    p.bloom = {0.62f, 0.42f, 0.10f}, p.bloomShare = 0.02f;
    return p;
}

PlantLook gravel() {
    PlantLook p = scrub();
    p.density = 0.09f, p.height = 0.19f, p.bloomShare = 0.0f;
    return p;
}

PlantLook glow() {
    PlantLook p;
    p.density = 0.17f, p.height = 0.23f, p.width = 1.5f, p.patchiness = 0.95f;
    p.root = {0.020f, 0.045f, 0.050f}, p.tip = {0.040f, 0.190f, 0.180f}, p.glow = 0.55f;
    p.dry = {0.065f, 0.075f, 0.085f}, p.dryShare = 0.35f;
    p.bloom = {0.10f, 0.62f, 0.55f}, p.bloomShare = 0.10f;
    return p;
}

bool isCavern(MapId map) { return map == MapId::Atoxic || map == MapId::DieTiefe; }

}  // namespace

GroundPlant plantOn(const std::string& groundMaterial, MapId map) {
    const bool cavern = isCavern(map);
    if (groundMaterial == "grass") return cavern ? GroundPlant::Glow : GroundPlant::Lawn;
    if (groundMaterial == "field") return GroundPlant::Field;
    if (groundMaterial == "dirt") return cavern ? GroundPlant::Glow : GroundPlant::Scrub;
    if (groundMaterial == "ballast") return cavern ? GroundPlant::Glow : GroundPlant::Gravel;
    if (groundMaterial == "rock_dark" && cavern) return GroundPlant::Glow;
    return GroundPlant::None;
}

std::vector<PlantLook> plantLooks() { return {PlantLook{}, lawn(), field(), scrub(), gravel(), glow()}; }

GroundCover::GroundCover(std::shared_ptr<const TerrainGrid> terrain, const std::vector<std::string>& materials, const MeshCollisionBvh& collision,
                         const WaterMap& water, MapId map)
    : terrain_(std::move(terrain)), collision_(collision), water_(water) {
    for (const std::string& name : materials) plants_.push_back(plantOn(name, map));
}

PlantSpot GroundCover::at(float x, float z) const {
    PlantSpot spot;
    const TerrainLayer* layer = terrain_ ? terrain_->layerAt(x, z) : nullptr;
    if (!layer) return spot;
    const int i = std::clamp(int((x - layer->x0) / layer->cell), 0, layer->cols - 2), j = std::clamp(int((z - layer->z0) / layer->cell), 0, layer->rows - 2);
    const uint8_t material = layer->material(i, j);
    if (material >= plants_.size() || plants_[material] == GroundPlant::None) return spot;
    spot.height = layer->height(x, z);
    if (water_.covers({x, z}, spot.height)) return spot;
    float distance = 0.0f;
    const bool struck = collision_.raycast({x, spot.height + LOOK_ABOVE, z}, {0, -1, 0}, LOOK_ABOVE + LOOK_BELOW, distance);
    if (struck && LOOK_ABOVE - distance > COVERED_FROM) return spot;
    spot.plant = float(plants_[material]);
    return spot;
}

}  // namespace game
