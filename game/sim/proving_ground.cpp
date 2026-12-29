#include "game/sim/proving_ground.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/enemy_defs.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float LEVEL_FIELD = 320.0f, FIELD_BLEND = 20.0f;
constexpr float ENDLESS_MINUTES = 600.0f;
constexpr float RIVAL_DISTANCE = 12.0f, RIVAL_SPACING = 2.4f;
constexpr float SEEN_AROUND = 9.0f, NEARBY = 30.0f;
constexpr int FLOOR_RINGS = 3, FLOOR_RAYS = 12;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

MapPlan emptyField(MapId id) {
    MapPlan plan;
    plan.id = id;
    constexpr Vec2 middle = ProvingGround::CENTRE;
    constexpr float half = ProvingGround::HALF_SIZE;
    plan.hf.plateau.x0 = middle.x - LEVEL_FIELD, plan.hf.plateau.z0 = middle.y - LEVEL_FIELD;
    plan.hf.plateau.x1 = middle.x + LEVEL_FIELD, plan.hf.plateau.z1 = middle.y + LEVEL_FIELD;
    plan.hf.plateau.height = ProvingGround::HEIGHT;
    plan.hf.plateau.blend = FIELD_BLEND;
    plan.bounds = {middle.x - half, middle.y - half, middle.x + half, middle.y + half};
    plan.spawn = middle;
    plan.spawnY = ProvingGround::HEIGHT;
    return plan;
}

bool warns(const Telegraph& t) { return !t.heal && !t.soak && t.from == Faction::Hostile; }

float coveredShare(const std::vector<Telegraph>& marks, Vec2 around) {
    int covered = 0;
    for (int ring = 1; ring <= FLOOR_RINGS; ++ring)
        for (int ray = 0; ray < FLOOR_RAYS; ++ray) {
            const Vec2 at = around + heading(2 * PI * float(ray) / float(FLOOR_RAYS)) * (SEEN_AROUND * float(ring) / float(FLOOR_RINGS));
            covered += std::any_of(marks.begin(), marks.end(), [&](const Telegraph& t) { return warns(t) && t.contains(at); }) ? 1 : 0;
        }
    return float(covered) / float(FLOOR_RINGS * FLOOR_RAYS);
}
}  // namespace

DistrictDef titanOnEmptyField(const DistrictDef& def, Vec2 middle) {
    DistrictDef out = def;
    out.heart = middle;
    out.airDrops.clear();
    out.structures.clear();
    for (DistrictPhaseDef& phase : out.phases) phase.minutes = {ENDLESS_MINUTES, ENDLESS_MINUTES}, phase.dressing.clear();
    BossRouteNode stop = def.colossus.route.nodes[size_t(def.colossus.route.start)];
    const Vec2 moved = middle - stop.field;
    stop.at = stop.at + moved;
    for (Vec2& part : stop.parts) part = part + moved;
    stop.field = middle;
    stop.structures.clear();
    stop.delays.clear();
    stop.objectives.clear();
    ColossalDef& titan = out.colossus;
    titan.route = {};
    titan.route.nodes = {stop};
    titan.influences.clear();
    titan.vessel.clear();
    titan.pressurePerMinute = titan.ritual.pressure = 0;
    return out;
}

ProvingGround::ProvingGround(MapId home, const ProvingHero& hero, uint32_t seed) : plan_(emptyField(home)) {
    if (const DistrictDef* def = districtCatalog().of(home)) catalog_.districts.push_back(titanOnEmptyField(*def, CENTRE));
    districts_ = std::make_unique<DistrictWorld>(catalog_, seed);
    sim_ = std::make_unique<WorldSim>(plan_.hf, seed, [](float, float, float, std::vector<Collider>&) {});
    sim_->setMap(&plan_);
    sim_->setEnemies(&enemyCatalog());
    sim_->setDistricts(districts_.get());
    sim_->enemyGroupsTarget = 0;
    sim_->spawnPlayer(hero.name, CENTRE, hero.cls, hero.sex);
    sim_->followServer(hero.evolution, hero.level, 0);
}

int WorldSim::callRivals(ClassId cls, int count) {
    if (actors_.empty()) return 0;
    const Actor hero = actors_[0];
    const Vec2 ahead = heading(hero.anim.yaw), aside{ahead.y, -ahead.x};
    for (int i = 0; i < count; ++i) {
        Actor rival;
        rival.id = nextId_++;
        rival.faction = Faction::Hostile;
        rival.rival = rival.bot = rival.engaged = true;
        rival.slot = i;
        rival.cls = ClassId((int(cls) + i) % int(ClassId::Count));
        rival.look = classLook(rival.cls, lookSex(hero.look));
        rival.name = classDef(rival.cls).name;
        rival.maxHp = rival.hp = classDef(rival.cls).maxHp;
        rival.damageMul = hero.damageMul;
        for (size_t slot = 0; slot < size_t(SKILL_SLOTS); ++slot) rival.evolution[slot] = rival.cls == hero.cls ? hero.evolution[slot] : AbilityBuild{};
        rival.boosts = rival.cls == hero.cls ? hero.boosts : StatBoosts{};
        const Vec2 at = flat(hero.anim.pos) + ahead * RIVAL_DISTANCE + aside * (RIVAL_SPACING * (float(i) - 0.5f * float(count - 1)));
        rival.anim.pos = {at.x, floorAt(at), at.y};
        rival.anim.yaw = hero.anim.yaw + PI;
        rival.home = at;
        rival.target = hero.id;
        actors_.push_back(rival);
    }
    return count;
}

int WorldSim::rivalsStanding() const {
    return int(std::count_if(actors_.begin(), actors_.end(), [](const Actor& a) { return a.rival && a.alive(); }));
}

void WorldSim::dismissRivals() {
    std::erase_if(actors_, [](const Actor& a) { return a.rival; });
}

void FightMeter::watch(const WorldSim& sim, float dt) {
    const Actor& hero = sim.actors()[0];
    const Vec2 here = flat(hero.anim.pos);
    seconds_ += dt;
    int attacking = 0;
    for (const Actor& a : sim.actors()) {
        if (a.faction != Faction::Hostile || !a.alive() || length(flat(a.anim.pos) - here) > NEARBY) continue;
        attacking += a.enemy.ability >= 0 || a.ability.active() ? 1 : 0;
    }
    for (const CombatEvent& e : sim.events()) {
        const Actor* by = e.type == CombatEvent::Telegraph || e.type == CombatEvent::Swing ? sim.find(e.attacker) : nullptr;
        attacks_ += by && by->faction == Faction::Hostile && by->enemy.mode != EnemyMode::Emerging ? 1 : 0;
    }
    const std::vector<Telegraph>& marks = sim.telegraphs();
    const float covered = coveredShare(marks, here);
    const bool endangered = std::any_of(marks.begin(), marks.end(), [&](const Telegraph& t) { return warns(t) && t.contains(here); });
    attackers_ += float(attacking) * dt;
    mostAttackers_ = std::max(mostAttackers_, attacking);
    danger_ += endangered ? dt : 0.0f;
    covered_ += covered * dt;
    calm_ += attacking == 0 && covered <= 0 ? dt : 0.0f;
}

}  // namespace game
