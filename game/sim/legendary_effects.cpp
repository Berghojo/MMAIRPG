#include <algorithm>
#include <cmath>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float GAIN_PAUSE = 0.15f;
constexpr float FASTEST_WALK = 16.0f;
constexpr float CRITICAL_BLOW = 1.5f;
constexpr float DECOY_BLOWS = 0;
constexpr float ILLUSION_DELAY = 0.28f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

/** Blows and heals often land on many at once: all of them together count as one moment. */
bool comesInBunches(ChargeSource source) { return source == ChargeSource::Hit || source == ChargeSource::Heal || source == ChargeSource::Hurt; }
}  // namespace

float gearStat(const Actor& a, GearStat stat) { return a.gear.stats[size_t(stat)]; }

const ChargedEffect* chargedEffect(const Actor& a, int meter) {
    const GearMark mark = a.gear.meters[size_t(meter)].mark;
    if (!mark) return nullptr;
    const LegendaryCatalog& catalog = legendaryCatalog();
    return meter == WEAPON_METER ? &catalog.set(mark.collection(), a.cls).trait : &catalog.collections[size_t(mark.collection())].passive;
}

/** Puts the worn equipment into the figure: stats, set effects and the marks its abilities carry. */
void WorldSim::adoptEquipment() {
    if (actors_.empty()) return;
    Actor& p = actors_[0];
    const auto worn = equipment_.worn(p.cls);
    const ActiveSets sets = SetBonusController::of(worn);
    const EquipmentInstance& weapon = worn[size_t(GearSlot::Weapon)];
    GearState next;
    next.stats = EquipmentStatAggregator::of(worn);
    next.spectacle = sets.spectacle;
    if (weapon) next.meters[WEAPON_METER].mark = GearMark::of(legendaryCatalog().items[size_t(weapon.item)].collection, weapon.level);
    for (size_t k = 0; k < sets.passives.size(); ++k) next.meters[k + 1].mark = sets.passives[k];
    for (GearMeter& meter : next.meters)
        for (const GearMeter& before : p.gear.meters)
            if (meter.mark && before.mark && meter.mark.collection() == before.mark.collection() && (&meter == &next.meters[0]) == (&before == &p.gear.meters[0])) meter.charge = before.charge;
    p.gear = next;
    const float health = p.maxHp > 0 ? p.hp / p.maxHp : 1.0f;
    p.maxHp = classDef(p.cls).maxHp + gearStat(p, GearStat::Health);
    if (p.alive()) p.hp = std::max(1.0f, p.maxHp * std::min(health, 1.0f));
    p.maxEnergy = MAX_ENERGY + gearStat(p, GearStat::Energy);
    p.energy = std::min(p.energy, p.maxEnergy);
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        const AbilityId ability = classDef(p.cls).skills[size_t(slot)].id;
        const bool changed = sets.bonus && legendaryCatalog().set(sets.bonus.collection(), p.cls).bonus.ability == ability;
        p.evolution[size_t(slot)].set = changed ? sets.bonus : GearMark{};
    }
    showCharge(p);
}

EquipmentAnswer WorldSim::requestEquipment(const EquipmentRequest& request) {
    if (actors_.empty()) return EquipmentAnswer::Busy;
    if (actors_[0].ability.active()) return EquipmentAnswer::Busy;
    const EquipmentAnswer answer = equipment_.apply(request, progress_.level, progress_.coins);
    if (answer == EquipmentAnswer::Granted) adoptEquipment();
    return answer;
}

void WorldSim::restoreEquipment(const EquipmentState& state) {
    equipment_.adopt(state);
    adoptEquipment();
}

/** While the weapon is charged every ability already carries its trait, so that aiming aids and tooltips show it. */
void WorldSim::showCharge(Actor& a) {
    const ChargedEffect* trait = chargedEffect(a, WEAPON_METER);
    const GearMeter& meter = a.gear.meters[WEAPON_METER];
    const bool ready = trait && !trait->pulse && meter.charge >= FULL_CHARGE;
    for (AbilityBuild& build : a.evolution) build.weapon = ready ? meter.mark : GearMark{};
}

void WorldSim::spendCharge(Actor& a) {
    if (!a.evolution[0].weapon) return;
    a.gear.meters[WEAPON_METER].charge = 0;
    showCharge(a);
}

void WorldSim::chargeGear(Actor& a, ChargeSource source, float amount, Vec3 where, int subject) {
    if (!a.gear.any() || secondary_ > 0 || (predicting_ && source != ChargeSource::Cast)) return;
    for (int m = 0; m < GEAR_METERS; ++m) {
        const ChargedEffect* effect = chargedEffect(a, m);
        if (!effect || effect->gain[size_t(source)] <= 0 || a.hp > effect->below * a.maxHp) continue;
        GearMeter& meter = a.gear.meters[size_t(m)];
        float& pause = meter.pause[size_t(source)];
        if (comesInBunches(source)) {
            if (pause > 0) continue;
            pause = GAIN_PAUSE;
        }
        meter.charge = std::min(FULL_CHARGE, meter.charge + effect->gain[size_t(source)] * amount);
        if (meter.charge < FULL_CHARGE || !effect->pulse || predicting_) continue;
        meter.charge = 0;
        discharge(a, *effect, meter.mark, where, subject);
    }
    showCharge(a);
}

void WorldSim::discharge(Actor& a, const ChargedEffect& effect, GearMark mark, Vec3 where, int subject) {
    AbilityBuild build;
    build.weapon = mark;
    const Actor* struck = subject && subject != a.id ? find(subject) : nullptr;
    const Vec2 facing = headingOf(a.anim.yaw);
    const Vec2 direction = struck ? unitOr(flat(struck->anim.pos) - flat(a.anim.pos), facing) : facing;
    const SkillDef& def = abilityDef(effect.ability, build);
    a.triggered[GEAR_SLOT] = {};
    raise(a, TriggerEvent::Start, {def, GEAR_SLOT, struck ? where : a.anim.pos, direction, struck ? struck->id : 0, 0, 1});
}

void WorldSim::tickGear(Actor& a, float dt) {
    if (!a.gear.any()) return;
    for (GearMeter& meter : a.gear.meters)
        for (float& pause : meter.pause) pause = std::max(0.0f, pause - dt);
    const Vec2 now = flat(a.anim.pos);
    const float metres = a.gear.walked ? length(now - a.gear.stood) : 0.0f;
    a.gear.stood = now;
    a.gear.walked = true;
    if (metres > 0 && metres < FASTEST_WALK * dt) chargeGear(a, ChargeSource::Travel, metres, a.anim.pos, 0);
    chargeGear(a, ChargeSource::Time, dt, a.anim.pos, 0);
}

float WorldSim::criticalBlow(const Actor& attacker) {
    const float chance = gearStat(attacker, GearStat::Crit);
    return chance > 0 && rng_.chance(double(chance)) ? CRITICAL_BLOW : 1.0f;
}

/** Later effects of gear do not hold their wearer in place: they wait in the world instead of in the animation. */
void WorldSim::postpone(const Actor& owner, const EvolvedMoment& m, int trigger, float delay) {
    PostponedEffect p{owner.id, m.def.id, m.def.build, m.slot, trigger, m.where, m.direction, m.subject, m.generation, m.share, time_ + delay};
    postponed_.push_back(p);
}

void WorldSim::updatePostponed() {
    std::vector<PostponedEffect> due;
    for (const PostponedEffect& p : postponed_)
        if (p.due <= time_) due.push_back(p);
    std::erase_if(postponed_, [&](const PostponedEffect& p) { return p.due <= time_; });
    for (const PostponedEffect& p : due) {
        Actor* owner = find(p.owner);
        if (!owner || !owner->alive()) continue;
        const SecondaryScope scope(secondary_);
        performTrigger(*owner, {abilityDef(p.ability, p.build), p.slot, p.where, p.direction, p.subject, p.generation, p.share}, p.trigger, true);
    }
}

void WorldSim::cleanse(Actor& o) {
    o.fx.curse = {};
    o.fx.slow = o.fx.slowTime = 0;
    o.fx.bleedTime = 0;
    o.fx.stall = o.fx.stallTime = 0;
}

/** Decoys are bodies: they are born and removed between two ticks, when nobody holds a reference to an actor. */
void WorldSim::updateDecoys() {
    for (size_t i = 0; i < zones_.size(); ++i) {
        if (zones_[i].kind != ZoneKind::Decoy || zones_[i].body != 0) continue;
        const ZoneDef& def = zoneDef(abilityDef(zones_[i].ability, zones_[i].build), zones_[i].part);
        const int body = addExternal("Koeder", flat(zones_[i].pos), def.health, DECOY_BLOWS);
        Actor& decoy = *find(body);
        decoy.anim.pos = zones_[i].pos;
        decoy.instance = zones_[i].instance;
        zones_[i].body = body;
        decoys_.push_back(body);
    }
    std::erase_if(decoys_, [&](int body) {
        const bool stands = std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) { return z.body == body; });
        const Actor* decoy = find(body);
        if (stands && decoy && decoy->alive()) return false;
        std::erase_if(zones_, [&](const AbilityZone& z) { return z.body == body; });
        removeActor(body);
        return true;
    });
}

void WorldSim::lureOnto(const AbilityZone& z, float radius, float seconds) {
    Actor* decoy = z.body ? find(z.body) : nullptr;
    if (!decoy || !decoy->alive()) return;
    for (Actor& o : actors_)
        if (o.faction == Faction::Hostile && o.reachable() && o.kind != EnemyKind::Boss && o.colossal == NOT_COLOSSAL && o.instance == z.instance && length(flat(o.anim.pos) - flat(z.pos)) <= radius)
            tauntOnto(*decoy, o, seconds);
}

/** The first basic attack that lands while an illusion stands by is struck a second time by it, then it is gone. */
void WorldSim::repeatBasicAttack(Actor& a, Actor& victim, float amount) {
    const auto illusion = std::find_if(zones_.begin(), zones_.end(), [&](const AbilityZone& z) { return z.owner == a.id && z.kind == ZoneKind::Illusion && (z.mark == 0 || z.mark == a.swingId); });
    if (illusion == zones_.end()) return;
    const ZoneDef& def = zoneDef(abilityDef(illusion->ability, illusion->build), illusion->part);
    if (illusion->mark == 0) illusion->time = std::max(illusion->time, def.life - ILLUSION_DELAY);
    illusion->mark = a.swingId;
    mirrored_.push_back({a.id, victim.id, amount * std::min(def.damage, 1.0f), illusion->pos, time_ + ILLUSION_DELAY, illusion->slot});
}

void WorldSim::updateMirrored() {
    std::vector<MirroredBlow> due;
    for (const MirroredBlow& b : mirrored_)
        if (b.due <= time_) due.push_back(b);
    std::erase_if(mirrored_, [&](const MirroredBlow& b) { return b.due <= time_; });
    const SecondaryScope scope(secondary_);
    for (const MirroredBlow& b : due) {
        Actor* victim = find(b.victim);
        if (!victim || !victim->alive()) continue;
        events_.push_back({CombatEvent::ZoneTick, b.owner, b.victim, b.damage, victim->anim.pos + Vec3{0, 1.1f, 0}, b.slot});
        damageFrom(b.owner, b.from, *victim, b.damage, 1.0f, false);
    }
}

}
