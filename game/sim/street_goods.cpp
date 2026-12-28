#include "game/sim/street_goods.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

namespace game {
using namespace mm;

namespace {

constexpr float ONLY_A_TITAN = 1000.0f;
constexpr BreakableKind KINDS[] = {
    {"barrels", 2, 0.72f, 1.0f, FloorKind::Wood},
    {"crates", 2, 0.80f, 1.7f, FloorKind::Wood},
    {"bench", 2, 0.65f, 0.9f, FloorKind::Wood},
    {"cargo_crate_stack", 3, 1.05f, 1.9f, FloorKind::Wood},
    {"cargo_handcart", 3, 1.05f, 1.7f, FloorKind::Wood},
    {"tool_rack_workbench", 3, 1.00f, 2.2f, FloorKind::Wood},
    {"notice_board", 2, 0.95f, 2.8f, FloorKind::Wood},
    {"laundry_line_posts", 2, 1.60f, 2.5f, FloorKind::Wood},
    {"lobster_pot_pile", 2, 1.05f, 1.4f, FloorKind::Wood},
    {"flower_cart", 3, 1.00f, 2.6f, FloorKind::Wood},
    {"cafe_table_set", 2, 1.20f, 3.3f, FloorKind::Wood},
    {"milk_churn_cart", 3, 1.05f, 1.5f, FloorKind::Wood},
    {"filter_mask_stand", 2, 0.85f, 2.4f, FloorKind::Wood},
    {"newspaper_kiosk", 4, 1.10f, 3.7f, FloorKind::Wood},
    {"specimen_cabinet", 3, 0.85f, 2.7f, FloorKind::Wood},
    {"noodle_stall", 5, 1.90f, 4.0f, FloorKind::Wood},
    {"net_drying_rack", 3, 2.10f, 3.2f, FloorKind::Wood},
    {"market_stall_cluster", 5, 1.80f, 2.7f, FloorKind::Wood},
    {"stall", 4, 1.45f, 3.1f, FloorKind::Wood},
    {"scarecrow_haystack", 2, 1.00f, 2.2f, FloorKind::Wood},
    {"planter_baroque", 3, 0.80f, 1.7f, FloorKind::Stone},
    {"planter_botanical", 3, 0.87f, 2.3f, FloorKind::Stone},
    {"planter_iron", 3, 0.72f, 1.5f, FloorKind::Metal},
    {"planter_atoxic", 3, 0.94f, 1.7f, FloorKind::Metal},
    {"coal_heap_barrow", 3, 1.10f, 1.4f, FloorKind::Metal},
    {"crystal_sampler_station", 3, 0.95f, 2.0f, FloorKind::Metal},
    {"telescope_stand", 2, 0.80f, 2.5f, FloorKind::Metal},
    {"lamp_post", 4, 0.35f, 3.9f, FloorKind::Metal},
    {"aether_brazier", 4, 0.90f, 3.2f, FloorKind::Metal},
    {"steam_boiler_unit", 6, 1.40f, 5.9f, FloorKind::Metal},
    {"bush_wild", ONLY_A_TITAN, 1.50f, 1.1f, FloorKind::Wood},
    {"bush_coastal", ONLY_A_TITAN, 1.30f, 0.9f, FloorKind::Wood},
    {"hedge_trimmed", ONLY_A_TITAN, 1.80f, 1.3f, FloorKind::Wood},
    {"fungus_cluster", ONLY_A_TITAN, 1.20f, 1.7f, FloorKind::Wood},
    {"mushroom_giant", ONLY_A_TITAN, 2.40f, 5.4f, FloorKind::Wood},
    {"banner", ONLY_A_TITAN, 1.60f, 7.7f, FloorKind::Wood},
    {"cypress", ONLY_A_TITAN, 1.00f, 9.0f, FloorKind::Wood},
    {"conifer", ONLY_A_TITAN, 2.00f, 10.2f, FloorKind::Wood},
    {"tree_a", ONLY_A_TITAN, 2.40f, 6.2f, FloorKind::Wood},
    {"tree_b", ONLY_A_TITAN, 2.00f, 7.5f, FloorKind::Wood},
    {"tree_c", ONLY_A_TITAN, 2.40f, 6.2f, FloorKind::Wood},
    {"tree_autumn", ONLY_A_TITAN, 2.30f, 6.6f, FloorKind::Wood},
    {"tree_soot", ONLY_A_TITAN, 2.30f, 5.5f, FloorKind::Wood},
    {"hay_wagon", ONLY_A_TITAN, 2.60f, 4.4f, FloorKind::Wood},
    {"rural_cart_well", ONLY_A_TITAN, 2.60f, 3.6f, FloorKind::Wood},
    {"royal_carriage", ONLY_A_TITAN, 2.50f, 3.1f, FloorKind::Wood},
    {"park_pergola", ONLY_A_TITAN, 2.60f, 4.0f, FloorKind::Wood},
    {"overhead_garland", ONLY_A_TITAN, 2.60f, 6.1f, FloorKind::Wood},
    {"lantern_arch", ONLY_A_TITAN, 2.60f, 7.3f, FloorKind::Metal},
    {"square_candelabra", ONLY_A_TITAN, 1.10f, 5.2f, FloorKind::Metal},
    {"crystal_lantern", ONLY_A_TITAN, 1.50f, 3.8f, FloorKind::Metal},
    {"steam_grate_vent", ONLY_A_TITAN, 1.60f, 1.1f, FloorKind::Metal},
    {"dock_bollard_cluster", ONLY_A_TITAN, 1.60f, 1.3f, FloorKind::Metal},
    {"ladle_wagon", ONLY_A_TITAN, 2.60f, 3.2f, FloorKind::Metal},
    {"scrap_heap_shrine", ONLY_A_TITAN, 1.40f, 1.8f, FloorKind::Metal},
    {"water_pump_fountain", ONLY_A_TITAN, 1.80f, 3.0f, FloorKind::Stone},
    {"street_shrine", ONLY_A_TITAN, 1.30f, 5.1f, FloorKind::Stone},
    {"fountain", ONLY_A_TITAN, 2.60f, 4.1f, FloorKind::Stone},
};

constexpr const char* PROP_PREFIX = "prop_";
constexpr float CELL = 8.0f, WIDEST_GOOD = 2.6f;
constexpr float BLOW_PAUSE = 0.12f, FORGIVES_AFTER = 12.0f;
constexpr float REACHES_BELOW = 1.2f, REACHES_ABOVE = 1.6f, TOUCHING = 0.35f;
constexpr float FULL_TURN = 3.2f;
constexpr float TITAN_POWER = 2.0f * ONLY_A_TITAN, TITAN_RISE = 14.0f;
constexpr float SWING_WAIT = 0.22f, SWING_REACH = 2.2f, SWING_ANGLE = 1.0f;
constexpr float SHOT_REACH = 0.45f, SHOT_POWER = 1.0f, ABILITY_POWER = 2.0f, ULTIMATE_POWER = 4.0f, BLAST_POWER = 4.0f;
constexpr float UNKNOWN_BLAST_REACH = 3.0f, WAVE_POWER = 1.0f;

int cellOf(float metres) { return int(std::floor(metres / CELL)); }
int64_t keyOf(int x, int z) { return (int64_t(x) << 32) ^ int64_t(uint32_t(z)); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

bool reaches(const Blow& blow, const StreetGood& good) {
    if (blow.at.y < good.at.y - REACHES_BELOW - blow.rise || blow.at.y > good.at.y + good.height + REACHES_ABOVE + blow.rise) return false;
    const Vec2 to = flat(good.at) - flat(blow.at);
    const float distance = length(to);
    if (distance > blow.reach + good.radius) return false;
    if (blow.halfAngle >= FULL_TURN || distance < good.radius + TOUCHING) return true;
    const float seenHalf = std::asin(std::min(1.0f, good.radius / distance));
    const float off = std::acos(std::clamp(dot(to, blow.ahead) / distance, -1.0f, 1.0f));
    return off <= blow.halfAngle + seenHalf;
}

void readMark(const CombatEvent& e, const Actor& caster, std::vector<Blow>& out) {
    if (e.skill < 0 || e.skill >= SKILL_SLOTS || caster.cls >= ClassId::Count) return;
    const SkillDef& sk = abilityDef(classDef(caster.cls).skills[size_t(e.skill)].id, e.build);
    if (e.step >= sk.markers.size()) return;
    const AbilityCue cue = sk.markers[e.step].cue;
    const bool ahead = cue == AbilityCue::Strike || cue == AbilityCue::Hunt || cue == AbilityCue::Reap;
    if ((!ahead && cue != AbilityCue::Burst) || sk.radius <= 0) return;
    out.push_back({caster.anim.pos, headingOf(caster.anim.yaw), sk.radius, ahead ? sk.halfAngle : FULL_TURN, e.skill == SKILL_SLOTS - 1 ? ULTIMATE_POWER : ABILITY_POWER});
}

}  // namespace

const BreakableKind* breakableKind(const std::string& glb) {
    std::string_view name = glb;
    name.remove_prefix(name.find_last_of('/') + 1);
    if (!name.starts_with(PROP_PREFIX) || !name.ends_with(".glb")) return nullptr;
    name.remove_prefix(std::string_view(PROP_PREFIX).size());
    name.remove_suffix(4);
    const auto* found = std::find_if(std::begin(KINDS), std::end(KINDS), [&](const BreakableKind& k) { return name == k.name; });
    return found == std::end(KINDS) ? nullptr : found;
}

void StreetGoods::clear() {
    *this = {};
}

int StreetGoods::add(StreetGood good) {
    good.blowsLeft = good.toughness;
    const int index = int(goods_.size());
    cells_[keyOf(cellOf(good.at.x), cellOf(good.at.z))].push_back(index);
    goods_.push_back(good);
    return index;
}

void StreetGoods::addFrom(const AuthoredScene& scene) {
    for (size_t i = 0; i < scene.props.size(); ++i) {
        const AuthoredProp& prop = scene.props[i];
        if (prop.building >= 0 || !prop.visible) continue;
        const BreakableKind* kind = breakableKind(prop.glb);
        if (!kind) continue;
        StreetGood good;
        good.at = prop.pos;
        good.radius = kind->radius * std::max(prop.scale.x, prop.scale.z);
        good.height = kind->height * prop.scale.y;
        good.toughness = kind->toughness;
        good.matter = kind->matter;
        good.prop = int(i);
        add(good);
    }
}

void StreetGoods::strike(const Blow& blow) {
    const float around = blow.reach + WIDEST_GOOD;
    for (int z = cellOf(blow.at.z - around); z <= cellOf(blow.at.z + around); ++z)
        for (int x = cellOf(blow.at.x - around); x <= cellOf(blow.at.x + around); ++x) {
            const auto cell = cells_.find(keyOf(x, z));
            if (cell == cells_.end()) continue;
            for (const int index : cell->second) {
                StreetGood& good = goods_[size_t(index)];
                if (!good.whole() || good.sinceBlow < BLOW_PAUSE || !reaches(blow, good)) continue;
                const Vec2 to = flat(good.at) - flat(blow.at);
                const Vec2 away = length(to) > 0.05f ? normalize(to) : blow.ahead;
                if (good.blowsLeft == good.toughness) shaken_.push_back(index);
                good.sinceBlow = 0;
                good.blowsLeft -= blow.power;
                if (good.blowsLeft <= 0) smash(index, away);
                else hits_.push_back({index, away, false});
            }
        }
}

void StreetGoods::smash(int index, Vec2 away) {
    StreetGood& good = goods_[size_t(index)];
    if (!good.whole()) return;
    good.blowsLeft = good.work = 0;
    good.brokenFor = 0;
    broken_.push_back(index);
    hits_.push_back({index, away, true});
    ++revision_;
}

void StreetGoods::update(float dt) {
    for (const int index : broken_) goods_[size_t(index)].brokenFor += dt;
    for (const int index : shaken_) {
        StreetGood& good = goods_[size_t(index)];
        good.sinceBlow += dt;
        if (good.whole() && good.sinceBlow > FORGIVES_AFTER) good.blowsLeft = good.toughness;
    }
    std::erase_if(shaken_, [&](int index) { return !goods_[size_t(index)].whole() || goods_[size_t(index)].blowsLeft == goods_[size_t(index)].toughness; });
}

void StreetGoods::work(int index, float share) {
    StreetGood& good = goods_[size_t(index)];
    if (good.whole()) return;
    good.work += share;
    if (good.work >= 1) restore(index);
}

void StreetGoods::restore(int index) {
    StreetGood& good = goods_[size_t(index)];
    if (good.whole()) return;
    good.brokenFor = -1;
    good.work = 0;
    good.blowsLeft = good.toughness;
    good.sinceBlow = FORGIVES_AFTER;
    std::erase(broken_, index);
    mended_.push_back(index);
    ++revision_;
}

void StreetBlows::read(const WorldSim& world, float dt, std::vector<Blow>& out) {
    for (Swing& s : swings_) {
        s.wait -= dt;
        const Actor* attacker = s.wait <= 0 ? world.find(s.attacker) : nullptr;
        if (attacker && attacker->alive()) out.push_back({attacker->anim.pos, headingOf(attacker->anim.yaw), s.reach, s.halfAngle, 1.0f});
    }
    std::erase_if(swings_, [](const Swing& s) { return s.wait <= 0; });
    for (const CombatEvent& e : world.events()) {
        const Actor* attacker = world.find(e.attacker);
        switch (e.type) {
            case CombatEvent::Swing: {
                if (!attacker) break;
                Swing swing{e.attacker, SWING_WAIT, SWING_REACH, SWING_ANGLE};
                if (attacker->slot >= 0) {
                    const BasicAttack& attack = basicAttack(e.style);
                    const AttackStep& step = attack.step[std::min<size_t>(e.step, attack.step.size() - 1)];
                    if (attack.projectile && e.step == 0) break;
                    swing.wait = std::max(0.0f, animStrikeTime(attacker->anim)), swing.reach = step.range, swing.halfAngle = step.arc;
                }
                swings_.push_back(swing);
                break;
            }
            case CombatEvent::AbilityMark:
                if (attacker) readMark(e, *attacker, out);
                break;
            case CombatEvent::Blast: out.push_back({e.where, {0, 1}, e.skill >= 0 && e.damage > 0 ? e.damage : UNKNOWN_BLAST_REACH, FULL_TURN, BLAST_POWER}); break;
            case CombatEvent::EchoBlast: out.push_back({e.where, {0, 1}, UNKNOWN_BLAST_REACH, FULL_TURN, ABILITY_POWER}); break;
            case CombatEvent::Impact:
                if (e.target == 0) out.push_back({e.where, {0, 1}, SHOT_REACH, FULL_TURN, e.skill >= 0 ? ABILITY_POWER : SHOT_POWER});
                break;
            default: break;
        }
    }
    for (const WorldSim::Impact& hit : world.impacts()) out.push_back({{hit.at.x, world.floorAt(hit.at), hit.at.y}, {0, 1}, hit.radius, FULL_TURN, TITAN_POWER, TITAN_RISE});
    for (const Projectile& shot : world.projectiles())
        if (shot.blade()) out.push_back({shot.pos, shot.dir, shot.width, FULL_TURN, WAVE_POWER});
}

}  // namespace game
