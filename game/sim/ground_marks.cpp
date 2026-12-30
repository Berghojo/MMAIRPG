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

constexpr float BOUNDARY_SEEN_FROM = 70.0f, FAINT_BOUNDARY = 0.35f, STRAIN_METRES = 8.0f;

const EnemyDef* fightingBoss(const WorldSim& sim, const Actor& a) {
    const EnemyDef* def = sim.enemyDef(a);
    const bool fights = def && def->rank == EnemyRank::Boss && a.alive() && !a.enemy.event && (a.enemy.mode == EnemyMode::Alert || a.enemy.mode == EnemyMode::Fight);
    return fights ? def : nullptr;
}

float metresFromHome(const WorldSim& sim, const Actor& boss) {
    const Vec3 hero = sim.player().anim.pos;
    return length(Vec2{hero.x, hero.z} - boss.home);
}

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

void appendBossBoundaries(const WorldSim& sim, std::vector<GroundMark>& marks) {
    for (const Actor& a : sim.actors()) {
        const EnemyDef* def = fightingBoss(sim, a);
        if (!def || metresFromHome(sim, a) > BOUNDARY_SEEN_FROM) continue;
        const float nearness = std::clamp(metresFromHome(sim, a) / def->leash, 0.0f, 1.0f);
        marks.push_back({GroundMark::Boundary, {a.home.x, sim.floorAt(a.home), a.home.y}, def->leash, FAINT_BOUNDARY + (1.0f - FAINT_BOUNDARY) * nearness * nearness});
    }
}

float boundaryStrain(const WorldSim& sim) {
    float strain = 0;
    for (const Actor& a : sim.actors())
        if (const EnemyDef* def = fightingBoss(sim, a); def && metresFromHome(sim, a) < BOUNDARY_SEEN_FROM)
            strain = std::max(strain, std::clamp((metresFromHome(sim, a) - def->leash + STRAIN_METRES) / STRAIN_METRES, 0.0f, 1.0f));
    return strain;
}

void appendTargetRings(const WorldSim& sim, const Actor* focus, std::vector<GroundMark>& marks) {
    if (focus && focus->alive() && focus->colossal == NOT_COLOSSAL) marks.push_back({GroundMark::Target, groundBelow(*focus), TARGET_RADIUS * focus->anim.scale});
    appendTitanTargets(sim, marks);
}

int foesAround(const WorldSim& sim, float metres) {
    const Vec3 hero = sim.player().anim.pos;
    return int(std::count_if(sim.actors().begin(), sim.actors().end(), [&](const Actor& a) {
        return a.faction == Faction::Hostile && a.alive() && a.colossal == NOT_COLOSSAL && !a.enemy.hidden() && length(Vec2{a.anim.pos.x - hero.x, a.anim.pos.z - hero.z}) < metres;
    }));
}

void appendOwnRing(const WorldSim& sim, std::vector<GroundMark>& marks) {
    constexpr float FOES_NEAR = 16.0f, RING_RADIUS = 0.62f, RING_STRENGTH = 0.9f;
    const Actor& hero = sim.player();
    if (!hero.alive() || foesAround(sim, FOES_NEAR) == 0) return;
    marks.push_back({GroundMark::Own, {hero.anim.pos.x, sim.floorAt(Vec2{hero.anim.pos.x, hero.anim.pos.z}), hero.anim.pos.z}, RING_RADIUS * hero.anim.scale, RING_STRENGTH});
}

}
