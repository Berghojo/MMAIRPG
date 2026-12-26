#include "game/sim/ground_marks.hpp"

#include <algorithm>
#include <optional>

#include "game/sim/objective_guide.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SHADE_RADIUS = 1.0f, SHADE_SPREAD_PER_METRE = 0.08f;
constexpr float SHADE_STRENGTH = 0.95f, SHADE_FADE_PER_METRE = 0.06f, FAINTEST_SHADE = 0.7f;
constexpr float RISE_TO_FULL_SHADE = 0.3f;
constexpr float TITAN_SHADE_STRENGTH = 0.65f;
constexpr float TARGET_RADIUS = 0.75f;
constexpr float PART_RADIUS_PER_SCALE = 0.5f, BESIDE_PART = 0.9f;

Vec3 groundBelow(const Actor& a) {
    return a.enemy.lift > 0 ? a.enemy.footing : a.anim.pos;
}

void appendTitanShade(const WorldSim& sim, std::vector<GroundMark>& marks) {
    const DistrictDef* district = sim.district();
    const ColossalFight& fight = sim.colossus();
    if (!district || !fight.body || !district->colossus.legs.glides) return;
    const float presence = 1.0f - std::clamp(fight.faded, 0.0f, 1.0f);
    if (presence <= 0) return;
    marks.push_back({GroundMark::Shade, {fight.at.x, fight.footing, fight.at.y}, district->colossus.girth, TITAN_SHADE_STRENGTH * presence});
}

void appendTitanTargets(const WorldSim& sim, std::vector<GroundMark>& marks) {
    const DistrictDef* district = sim.district();
    if (!district) return;
    for (size_t i = 0; i < sim.colossus().parts.size(); ++i) {
        const Actor* part = sim.find(sim.colossus().parts[i]);
        if (part && titanPartAttackable(sim, i)) marks.push_back({GroundMark::Target, part->anim.pos, PART_RADIUS_PER_SCALE * part->anim.scale + BESIDE_PART});
    }
    const Vec3 hero = sim.player().anim.pos;
    if (const std::optional<Vec3> foot = attackableTitanFoot(sim, {hero.x, hero.z}))
        marks.push_back({GroundMark::Target, {foot->x, sim.floorAt({foot->x, foot->z}), foot->z}, district->colossus.legs.foot});
}
}

GroundMark hoverShade(Vec3 ground, float bodyScale, float height) {
    const float strength = std::max(FAINTEST_SHADE, SHADE_STRENGTH - SHADE_FADE_PER_METRE * height) * std::min(1.0f, height / RISE_TO_FULL_SHADE);
    return {GroundMark::Shade, ground, bodyScale * (SHADE_RADIUS + SHADE_SPREAD_PER_METRE * height), strength};
}

void appendFlightShades(const WorldSim& sim, std::vector<GroundMark>& marks) {
    for (const Actor& a : sim.actors())
        if (a.enemy.active() && a.alive() && !a.enemy.hidden() && a.enemy.lift > 0) marks.push_back(hoverShade(a.enemy.footing, a.anim.scale, a.enemy.lift));
    appendTitanShade(sim, marks);
}

void appendTargetRings(const WorldSim& sim, const Actor* focus, std::vector<GroundMark>& marks) {
    if (focus && focus->alive() && focus->colossal == NOT_COLOSSAL) marks.push_back({GroundMark::Target, groundBelow(*focus), TARGET_RADIUS * focus->anim.scale});
    appendTitanTargets(sim, marks);
}

}
