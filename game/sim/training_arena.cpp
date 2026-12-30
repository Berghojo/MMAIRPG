#include "game/sim/training_arena.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float STURDY = 100000.0f, FRAIL = 1.0f;
constexpr float FEEBLE_BLOWS = 0.02f;
constexpr float ALLY_HEALTH = 400.0f, WOUNDED_SHARE = 0.5f;
constexpr float ALLY_ASIDE = 1.6f, ALLY_AHEAD = -0.8f;
constexpr float PAUSE_BETWEEN_ROUNDS = 0.9f;
constexpr float LONGEST_ROUND = 5.0f;
constexpr float NEVER_REGENERATE = 1000.0f;
constexpr float SWAY = 0.7f, SWAY_SPEED = 2.4f;
constexpr int ATTACKER = 3, FRAIL_IN_THE_LANE = 0;
constexpr int DIFFERENT_LEADS = 5;
constexpr float ATTACKER_LEAD = 0.09f;
constexpr float DEADLY_BLOW_AFTER = 1.5f;
constexpr int ALLY_SLOT = 1;
constexpr float DUMMY_AHEAD = 2.3f, DUMMY_FOR_HOOK = 9.0f, DUMMY_IN_FIELD = 5.5f, DUMMY_IN_REACH = 1.4f, OUT_OF_SIGHT = 70.0f;
}  // namespace

const std::array<TrainingArena::Mark, TrainingArena::TARGETS> TrainingArena::MARKS{{{2.3f, 0.0f, STURDY}, {2.6f, 1.3f, FRAIL}, {4.6f, -1.8f, STURDY}, {-1.3f, -0.5f, STURDY}, {5.6f, 0.5f, STURDY}, {7.4f, -1.2f, FRAIL}, {9.3f, 0.3f, STURDY}, {12.0f, -0.6f, STURDY}, {1.0f, -3.0f, STURDY}}};

Heightfield levelTrainingGround() {
    constexpr float HALF_SIZE = 80, HEIGHT = 12, BLEND = 20;
    Heightfield ground;
    ground.seed = 1337;
    ground.plateau.x0 = ground.plateau.z0 = -HALF_SIZE;
    ground.plateau.x1 = ground.plateau.z1 = HALF_SIZE;
    ground.plateau.height = HEIGHT;
    ground.plateau.blend = BLEND;
    return ground;
}

TrainingArena::TrainingArena(const Heightfield& ground, WorldSim::ColliderQuery colliders, ClassId cls, Sex sex, const TrainingPlace& place)
    : sim_(std::make_unique<WorldSim>(ground, 1, std::move(colliders))), at_(place.at), yaw_(place.yaw), targetCount_(place.lone ? 1 : TARGETS), lone_(place.lone) {
    sim_->setCriticalHits(false);
    sim_->enemyGroupsTarget = 0;
    sim_->spawnPlayer("Pruefling", at_, cls, sex);
    height_ = performer().anim.pos.y;
    for (size_t k = 0; k < targetCount_; ++k) targets_[k] = sim_->addExternal("Uebungsziel", at_, STURDY, FEEBLE_BLOWS);
    ally_ = sim_->addExternal("Verbuendeter", at_, ALLY_HEALTH, 1);
    for (size_t k = 0; k < targetCount_; ++k) sim_->find(targets_[k])->faction = Faction::Hostile;
    sim_->find(ally_)->slot = ALLY_SLOT;
    resetBodies();
}

Vec2 TrainingArena::onGround(float ahead, float aside) const {
    const Vec2 facing{std::sin(yaw_), std::cos(yaw_)}, right{-facing.y, facing.x};
    return at_ + facing * ahead + right * aside;
}

void TrainingArena::placeBody(int id, Vec2 at, float hp, float maxHp) {
    Actor& a = *sim_->find(id);
    a.anim.pos = {at.x, sim_->ground().height(at.x, at.y, height_), at.y};
    a.anim.velocity = {};
    a.anim.action = Action::None;
    a.anim.actionTime = 0;
    a.dashTime = 0;
    a.deadTime = 0;
    a.fx = {};
    a.hp = hp, a.maxHp = maxHp;
}

void TrainingArena::resetBodies() {
    const float further = ability().motion.mode == MotionMode::Grapple ? DUMMY_FOR_HOOK - DUMMY_AHEAD : 0.0f;
    for (size_t k = 0; k < targetCount_; ++k) {
        placeBody(targets_[k], onGround(MARKS[k].ahead + (MARKS[k].ahead > 0 ? further : 0.0f), MARKS[k].aside), int(k) == FRAIL_IN_THE_LANE && answers(TriggerEvent::MarkBurst) ? FRAIL : MARKS[k].hp, STURDY);
        sim_->find(targets_[k])->anim.yaw = yaw_ + (MARKS[k].ahead > 0 ? PI : 0.0f);
    }
    placeBody(ally_, onGround(ALLY_AHEAD, ALLY_ASIDE), ALLY_HEALTH * WOUNDED_SHARE, ALLY_HEALTH);
    sim_->find(ally_)->anim.yaw = yaw_;
    Actor& p = performer();
    placeBody(p.id, at_, p.maxHp, p.maxHp);
    p.anim.yaw = yaw_;
    p.anim.airborne = false;
    p.anim.weaponDrawn = 1;
    if (lone_) resetDummy();
    for (size_t k = 0; k < targetCount_; ++k) prepareConditions(sim_->find(targets_[k])->fx);
}

bool TrainingArena::answers(TriggerEvent event) const {
    const SkillDef& sk = ability();
    return std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [&](const AbilityTrigger& t) { return t.on == event; });
}

void TrainingArena::prepareConditions(SkillEffects& fx) {
    constexpr float LONG_ENOUGH = 8.0f;
    fx.notches = answers(TriggerEvent::Ruptured) ? NOTCHES_TO_RUPTURE - 1 : 0;
    fx.venom = answers(TriggerEvent::Collapsed) ? VENOM_COLLAPSE - 1 : answers(TriggerEvent::PoisonDeath) ? 1 : 0;
    fx.venomBy = performer().id, fx.venomSlot = slot_, fx.venomFrom = ability().id, fx.venomBuild = ability().build;
    fx.notchTime = fx.venomTime = LONG_ENOUGH;
    fx.venomTick = 1;
    const SkillDef& sk = ability();
    const bool vents = std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [](const AbilityTrigger& t) { return t.effect == TriggerEffect::Vent; });
    performer().fx.pressure = vents ? MAX_PRESSURE : 0;
    performer().fx.pressureTime = LONG_ENOUGH;
    if (answers(TriggerEvent::Severed)) fx.cuts = 1, fx.cutHarm = 1, fx.cutTime = LONG_ENOUGH, fx.cutBy = performer().id, fx.cutSlot = slot_, fx.cutFrom = sk.id, fx.cutBuild = sk.build;
    const bool scatters = std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [](const AbilityTrigger& t) { return t.effect == TriggerEffect::Scatter; });
    SkillEffects& own = performer().fx;
    own.petals = scatters || answers(TriggerEvent::PetalLost) ? MAX_PETALS : 0;
    own.petalTime = LONG_ENOUGH, own.petalSlot = slot_, own.petalFrom = sk.id, own.petalBuild = sk.build;
    performer().fx.gusts = (sk.gale > 0 || answers(TriggerEvent::Gale)) && (sk.gustDodge <= 0 || report_.casts % 2 == 0) ? MAX_GUSTS : 0;
    const bool bristles = std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [](const AbilityTrigger& t) { return t.effect == TriggerEffect::Bristle; });
    own.thorns = bristles || answers(TriggerEvent::ThornStruck) ? MAX_THORNS : 0;
    own.thornTime = LONG_ENOUGH, own.thornSlot = slot_;
    if (answers(TriggerEvent::Clashed) && targetCount_ > 2 && &fx == &sim_->find(targets_[2])->fx) fx.polarTime = LONG_ENOUGH, fx.polarBy = performer().id, fx.polarSlot = slot_, fx.polarRadius = LONG_ENOUGH, fx.polarDamage = 1;
    for (int k = 0; k < sk.triggerCount; ++k)
        if (sk.triggers[size_t(k)].effect == TriggerEffect::Spend) fillUp(own, sk.triggers[size_t(k)].resource);
    prepareMarksmanConditions(fx);
    if (answers(TriggerEvent::ThreadCut)) stretchThreadBefore(fx);
    if (answers(TriggerEvent::BurntOut) && report_.casts % 2 == 0) ripen(fx);
    prepareRemedyElements(fx);
}

/** Full gusts dodge the attacker, so every other round shows the gale unspent and the rounds between show what a hit sets off. */
bool TrainingArena::sparesFullGusts() { return ability().gustDodge > 0 && performer().fx.gusts >= MAX_GUSTS; }

void TrainingArena::fillUp(SkillEffects& own, Resource resource) {
    switch (resource) {
        case Resource::Pressure: own.pressure = MAX_PRESSURE; break;
        case Resource::Petals: own.petals = MAX_PETALS; break;
        case Resource::Gusts: own.gusts = MAX_GUSTS; break;
        case Resource::Thorns: own.thorns = MAX_THORNS; break;
    }
}

void TrainingArena::prepareMarksmanConditions(SkillEffects& fx) {
    constexpr float LONG_ENOUGH = 8.0f;
    const SkillDef& sk = ability();
    SkillEffects& own = performer().fx;
    const bool hunts = answers(TriggerEvent::PreyFull);
    own.preySteps = hunts ? MAX_PREY - 1 : 0;
    own.preyBody = hunts ? targets_[0] : 0;
    own.preyIdle = own.preyGap = 0, own.preyStray = -1, own.preyDue = false;
    if (answers(TriggerEvent::ToxinSpent)) {
        fx.toxinTime = LONG_ENOUGH, fx.toxinDoses = 1, fx.toxinStanding = 1, fx.toxinSpent = TOXIN_SPENT_METRES, fx.toxinPulse = LONG_ENOUGH;
        fx.toxinBy = performer().id, fx.toxinSlot = slot_, fx.toxinFrom = sk.id, fx.toxinBuild = sk.build;
    }
    if (answers(TriggerEvent::Quaked)) {
        fx.quakeTime = LONG_ENOUGH, fx.quakeDamage = 1, fx.quakeRadius = 3, fx.quakeSpentTime = 0;
        fx.quakeBy = performer().id, fx.quakeSlot = (slot_ + 1) % SKILL_SLOTS, fx.quakeFrom = sk.id, fx.quakeBuild = sk.build;
    }
}

void TrainingArena::stretchThreadBefore(SkillEffects& dummy) {
    constexpr float BEFORE_THE_DUMMY = 0.7f, COMES_FROM = 1.4f, HALF_WIDTH = 2.5f;
    constexpr float LONG_ENOUGH = 8.0f, BITE = 1.0f;
    if (&dummy != &sim_->find(targets_[0])->fx) return;
    const SkillDef& sk = ability();
    SkillEffects& own = performer().fx;
    own.threadCount = 2;
    for (int k = 0; k < own.threadCount; ++k) {
        const Vec2 at = onGround(DUMMY_AHEAD + BEFORE_THE_DUMMY, k == 0 ? -HALF_WIDTH : HALF_WIDTH);
        own.threads[size_t(k)] = {{at.x, sim_->ground().height(at.x, at.y, height_), at.y}, LONG_ENOUGH, BITE, ++own.threadSerial, k > 0, slot_, sk.id, sk.build};
    }
    dummy.threadSeen = onGround(DUMMY_AHEAD + COMES_FROM, 0);
    dummy.threadSeenValid = true;
}

void TrainingArena::ripen(SkillEffects& dummy) {
    constexpr float LONG_ENOUGH = 8.0f;
    Actor& victim = *sim_->find(targets_[0]);
    if (&dummy != &victim.fx) return;
    victim.hp = FRAIL;
    dummy.bleedTime = dummy.bleedTick = LONG_ENOUGH, dummy.bleed = 0, dummy.bleedFrom = ability().id, dummy.bleedBy = performer().id;
    dummy.kindle = 1, dummy.kindleBy = performer().id, dummy.kindleSlot = slot_, dummy.kindleFrom = ability().id, dummy.kindleBuild = ability().build;
    dummy.ripe = true;
}

bool TrainingArena::uses(TriggerEffect effect) const {
    const SkillDef& sk = ability();
    return std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [&](const AbilityTrigger& t) { return t.effect == effect; });
}

void TrainingArena::prepareRemedyElements(SkillEffects& target) {
    target.spore = {};
    constexpr int GALE_ROUND = 3, FLOODED_ROUND = 4, ROUNDS_OF_EACH = 5;
    const int turn = report_.casts % ROUNDS_OF_EACH;
    if (uses(TriggerEffect::Tide) && turn == FLOODED_ROUND)
        for (const int id : {performer().id, ally_}) {
            Actor& wounded = *sim_->find(id);
            wounded.fx.ebb = wounded.maxHp, wounded.fx.ebbFade = 0;
        }
    if (!answers(TriggerEvent::Zephyr) || turn != GALE_ROUND) return;
    SkillEffects& own = performer().fx;
    own.breezeLinks = BREEZE_LINKS - 1;
    own.breezeTime = 8.0f;
    for (int k = 0; k < own.breezeLinks; ++k) own.breezeSlot[size_t(k)] = (slot_ + 1 + k) % SKILL_SLOTS, own.breezePower[size_t(k)] = ability().breeze;
}

void TrainingArena::leadToMushrooms() {
    constexpr float SEEN_FIRST = 1.0f;
    if (!answers(TriggerEvent::MushroomEaten)) return;
    for (const AbilityZone& z : sim_->zones())
        if (z.kind == ZoneKind::Mushroom && z.time > SEEN_FIRST) {
            Actor& hungry = *sim_->find(ally_);
            hungry.anim.pos = z.pos;
            hungry.hp = hungry.maxHp * WOUNDED_SHARE;
            return;
        }
}

bool TrainingArena::spreading() const {
    return std::any_of(targets_.begin(), targets_.begin() + std::ptrdiff_t(targetCount_), [&](int id) { return sim_->find(id)->fx.spore.active(); });
}

void TrainingArena::resetDummy() {
    const bool friendly = ability().targeting == Targeting::SoftAlly;
    const Vec2 stage = onGround(answers(TriggerEvent::ZoneStrike) ? DUMMY_IN_FIELD : answers(TriggerEvent::Warded) ? DUMMY_IN_REACH : ability().motion.mode == MotionMode::Grapple ? DUMMY_FOR_HOOK : DUMMY_AHEAD, 0), away = onGround(0, OUT_OF_SIGHT);
    placeBody(targets_[0], friendly ? away : stage, answers(TriggerEvent::Kill) || answers(TriggerEvent::MarkBurst) || answers(TriggerEvent::PoisonDeath) ? FRAIL : STURDY, STURDY);
    placeBody(ally_, friendly ? stage : away, ALLY_HEALTH * WOUNDED_SHARE, ALLY_HEALTH);
    for (const int id : {targets_[0], ally_}) sim_->find(id)->anim.yaw = yaw_ + PI;
    Actor& p = performer();
    p.hp = p.maxHp * WOUNDED_SHARE;
}

void TrainingArena::start(int slot, const AbilityBuild& build) {
    slot_ = slot;
    EvolutionProgress evolution;
    evolution.builds[abilityLibrary().find(classDef(performer().cls).skills[size_t(slot)].id)->id] = build;
    sim_->adoptEvolution(evolution);
    sim_->clearField();
    report_ = {};
    beginRound();
}

void TrainingArena::beginRound() {
    Actor& p = performer();
    p.ability = {};
    p.ride = {};
    resetBodies();
    resetSkills(p);
    rest_ = roundTime_ = 0;
    report_.path.clear();
    untilCast_ = float(report_.casts % DIFFERENT_LEADS) * ATTACKER_LEAD;
    if (untilCast_ <= 0) cast();
}

void TrainingArena::cast() {
    Actor& p = performer();
    const Targeting targeting = ability().targeting;
    const int target = targeting == Targeting::SoftAlly ? ally_ : targeting == Targeting::SoftEnemy ? targets_[0] : 0;
    if (sim_->useSkill(p, slot_, target) && p.ability.active()) ++report_.casts;
}

void TrainingArena::watch() {
    const Actor& p = performer();
    const SkillDef& sk = ability();
    if (p.ability.active() && p.ability.slot == slot_) {
        report_.travelled = p.ability.travelled;
        report_.path.push_back(p.anim.pos);
    }
    for (int k = 0; k < sk.triggerCount; ++k) report_.triggered[size_t(k)] = std::max(report_.triggered[size_t(k)], int(p.triggered[size_t(slot_)][size_t(k)]));
    report_.mostProjectiles = std::max(report_.mostProjectiles, sim_->projectiles().size());
    report_.mostZones = std::max(report_.mostZones, sim_->zones().size());
    report_.mostEvents = std::max(report_.mostEvents, sim_->events().size());
    report_.shield = std::max({report_.shield, p.fx.shield, sim_->find(ally_)->fx.shield});
    for (const CombatEvent& e : sim_->events()) {
        if (e.attacker != p.id || (p.ride.hung > 0 && p.ability.active() && p.ability.slot != slot_)) continue;
        if (e.type == CombatEvent::Hit || e.type == CombatEvent::Kill) report_.damage += e.damage;
        if (e.type == CombatEvent::Heal) report_.healing += e.damage;
    }
}

void TrainingArena::bringStriker() {
    const Vec3 bearer = performer().anim.pos;
    const Vec2 near{bearer.x + std::sin(yaw_) * DUMMY_IN_REACH, bearer.z + std::cos(yaw_) * DUMMY_IN_REACH};
    Actor& striker = *sim_->find(targets_[lone_ ? 0 : ATTACKER]);
    striker.anim.pos = {near.x, sim_->ground().height(near.x, near.y, height_), near.y};
    striker.anim.yaw = yaw_ + PI;
    striker.dashTime = 0;
}

/** The armour answers to what its bearer does, so the performer fights on in it: blows, and a step aside every now and then. */
void TrainingArena::actInArmor(PlayerInput& in) {
    constexpr float DODGE_EVERY = 1.6f, DODGE_WINDOW = 0.05f;
    const float beat = std::fmod(roundTime_, DODGE_EVERY);
    in.target = targets_[0];
    const bool struck = answers(TriggerEvent::ArmorStruck), endures = struck && report_.casts % 2 == 0;
    in.attack = answers(TriggerEvent::ArmorHit) && !endures;
    if (struck && std::abs(beat - 0.5f * DODGE_EVERY) <= DODGE_WINDOW) bringStriker();
    if (endures || !answers(TriggerEvent::ArmorDodge) || beat > DODGE_WINDOW) return;
    in.dodge = true;
    in.move = Vec2{std::cos(yaw_), -std::sin(yaw_)} * (int(roundTime_ / DODGE_EVERY) % 2 ? 1.0f : -1.0f);
}

/** Nobody walks the dummies, so whoever is hurled is carried along here. */
void TrainingArena::carryHurled(float dt) {
    for (size_t k = 0; k < targetCount_; ++k) {
        Actor& o = *sim_->find(targets_[k]);
        if (o.fx.hurlTime <= 0 || o.dashTime <= 0) continue;
        const Vec2 at = Vec2{o.anim.pos.x, o.anim.pos.z} + o.dashDir * (o.dashSpeed * dt);
        o.anim.pos = {at.x, sim_->ground().height(at.x, at.y, height_), at.y};
    }
}

bool TrainingArena::awaitsRescue() {
    if (!answers(TriggerEvent::Saved)) return false;
    const auto graced = [&](int id) { return sim_->find(id)->fx.graceTime > 0; };
    const int endangered = graced(ally_) ? ally_ : performer().id;
    if (!graced(endangered)) return false;
    if (roundTime_ >= DEADLY_BLOW_AFTER) sim_->strikeDown(endangered);
    return true;
}

void TrainingArena::update(float dt) {
    if (untilCast_ > 0) {
        untilCast_ -= dt;
        if (untilCast_ <= 0) cast();
    }
    Actor& p = performer();
    constexpr float SECOND_PRESS_AFTER = 1.4f;
    const float waiting = p.prelude[size_t(slot_)];
    constexpr float SWAP_AFTER = 2.2f;
    const Actor* likeness = sim_->decoyOf(p, slot_);
    if (likeness && sim_->canSwap(p, slot_) && likeness->decoy.span - likeness->decoy.left > SWAP_AFTER) sim_->useSkill(p, slot_, 0);
    if (waiting > 0 && waiting < ability().prelude - SECOND_PRESS_AFTER && !p.ability.active()) cast();
    PlayerInput in;
    const Vec2 facing{std::sin(yaw_), std::cos(yaw_)};
    in.aim = facing;
    if (p.ability.active() && !p.ability.released && p.ability.held < ability().charge.seconds + (ability().beam > 0 ? 1.0f + ability().beamSeconds : 0.0f)) in.heldSkill = slot_, in.target = targets_[0];
    if (p.ability.active() && (p.ability.released || (ability().charge.spread >= 1 && ability().beam <= 0)) && !answers(TriggerEvent::RideEnd)) in.move = rotateOnGround(facing, SWAY * std::cos(SWAY_SPEED * p.ability.time));
    constexpr float COLLAPSE_AFTER = 4.6f;
    if (const AbilityZone* field = sim_->fieldToCollapse(p, slot_); field && field->time > COLLAPSE_AFTER) sim_->useSkill(p, slot_, 0);
    if (p.fx.sparkTime > 0 && !p.ability.active()) in.attack = true, in.target = targets_[0];
    in.aimRise = ability().anchors > 0 && report_.casts % 2 == 1 ? 0.45f : 0.0f;
    in.aimsDown = answers(TriggerEvent::BlastJump) && report_.casts % 2 == 1;
    if (ability().zone.solo > 0) in.heldSkill = report_.casts % 2 == 1 ? slot_ : -1;
    const auto dud = std::find_if(sim_->zones().begin(), sim_->zones().end(), [](const AbilityZone& z) { return z.kind == ZoneKind::Dud && z.time > 1.5f; });
    if (dud != sim_->zones().end() && !p.ability.active()) in.attack = true, in.aimPoint = {dud->pos.x, dud->pos.z};
    in.jump = !p.ability.active() && sim_->ropeInReach(p);
    if (p.ride.hung > 0 && !p.ability.active()) in.skill = 0, in.target = targets_[0];
    const bool heating = std::any_of(targets_.begin(), targets_.begin() + std::ptrdiff_t(targetCount_), [&](int id) { return sim_->find(id)->fx.heatTime > 0 || sim_->find(id)->fx.tetherTime > 0; });
    const float longest = answers(TriggerEvent::ArmorEnd) ? 2 * LONGEST_ROUND : LONGEST_ROUND;
    const bool showsArmor = p.fx.armorTime > 0 && !p.ability.active() && (answers(TriggerEvent::ArmorHit) || answers(TriggerEvent::ArmorDodge) || answers(TriggerEvent::ArmorBeat) || answers(TriggerEvent::ArmorEnd) || answers(TriggerEvent::ArmorStruck));
    if (showsArmor) actInArmor(in);
    for (Actor& a : sim_->actors()) a.regenDelay = NEVER_REGENERATE;
    if (!lone_ && !p.ability.active() && p.fx.petals > 0 && answers(TriggerEvent::PetalLost)) bringStriker();
    if (!lone_ && !sparesFullGusts()) sim_->externalAttack(targets_[ATTACKER]);
    else if ((answers(TriggerEvent::Warded) || answers(TriggerEvent::ArmorStruck)) && in.heldSkill < 0) sim_->externalAttack(targets_[0]);
    const bool endangered = awaitsRescue();
    leadToMushrooms();
    sim_->update(dt, in);
    carryHurled(dt);
    watch();
    roundTime_ += dt;
    const bool bleedsInSecret = sim_->find(targets_[0])->fx.cuts > 0;
    const bool busy = heating || bleedsInSecret || performer().fx.undertowTime > 0 || endangered || likeness || (showsArmor && (waitForZones_ || roundTime_ < longest)) || untilCast_ > 0 || performer().prelude[size_t(slot_)] > 0 || performer().ability.active() || performer().ride.active() || !sim_->projectiles().empty() || (std::any_of(sim_->zones().begin(), sim_->zones().end(), [](const AbilityZone& z) { return z.kind != ZoneKind::Wingman; }) && (waitForZones_ || roundTime_ < (answers(TriggerEvent::FieldCollapsed) ? 2 * LONGEST_ROUND : LONGEST_ROUND)));
    if (busy || spreading()) return;
    rest_ += dt;
    if (rest_ >= PAUSE_BETWEEN_ROUNDS) beginRound();
}

void TrainingArena::rehearse(int rounds, float seconds, float dt) {
    waitForZones_ = true;
    for (float t = 0; t < seconds && (report_.casts < rounds || rest_ <= 0 || untilCast_ > 0); t += dt) update(dt);
    waitForZones_ = false;
}

}  // namespace game
