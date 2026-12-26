#include <algorithm>
#include <cmath>

#include "game/content/ability_effects.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float CHEST_HEIGHT = 1.2f;

const SkillDef* abilityOfMark(const Actor& hero, const CombatEvent& e) {
    if (e.skill < 0 || e.skill >= SKILL_SLOTS) return nullptr;
    return &abilityDef(classDef(hero.cls).skills[size_t(e.skill)].id, e.build);
}
}  // namespace

void Game::gatherStrength(const Actor& hero, const SkillDef& ability, const Anticipation& coming, float dt) {
    constexpr float MOTES_PER_SECOND = 90.0f, NEAREST = 1.6f, FARTHEST = 3.2f, MOTE_SECONDS = 0.28f, MOTE_SIZE = 0.05f;
    const Vec3 chest = hero.anim.pos + Vec3{0, CHEST_HEIGHT * hero.anim.scale, 0};
    const Vec3 ember = AbilityVisualController::palette(ability).ember;
    motesDue_ += MOTES_PER_SECOND * coming.gathered * dt;
    for (; motesDue_ >= 1.0f; motesDue_ -= 1.0f) {
        const float angle = float(fx_.range(0, 2 * PI));
        const Vec3 out = Vec3{std::cos(angle), float(fx_.range(-0.3, 0.9)), std::sin(angle)} * float(fx_.range(NEAREST, FARTHEST));
        sparks_.push_back({chest + out, out * (-1.0f / MOTE_SECONDS), MOTE_SECONDS, 0, MOTE_SIZE, ember, true, 0.0f});
    }
}

void Game::updateImpactShow(float dt) {
    impactShow_.update(dt);
    const WorldSim& shown = shownSim();
    const Actor& hero = shown.player();
    const bool plays = dramatic(hero) && drama_.level() != DramaLevel::Off;
    const SkillDef* ability = plays ? runningAbility(hero) : nullptr;
    const Anticipation coming = ability ? anticipationOf(*ability, hero.ability.time) : Anticipation{};
    if (coming.active()) {
        impactShow_.anticipate(coming);
        gatherStrength(hero, *ability, coming, dt);
    }
    soundOfGathering(ability, coming);
    if (plays) landWeightyBlows(hero);
    watchStillness(hero, plays);
    const float silence = impactShow_.quiet() ? 1.0f : sheatheHeard_ ? 0.0f : 0.55f * stillness_;
    if (silence != silenceAsked_) mixer_.setSilence(silence);
    silenceAsked_ = silence;
}

/** The hero's own standstill: the picture pales, the world falls quiet, and the blade clicks home just before all breaks. */
void Game::watchStillness(const Actor& hero, bool plays) {
    constexpr float PALES_IN = 0.12f, CLICK_BEFORE = 0.25f, CALM_SHARE = 0.5f;
    const std::vector<AbilityZone>& zones = shownSim().zones();
    const auto own = std::find_if(zones.begin(), zones.end(), [&](const AbilityZone& z) { return z.kind == ZoneKind::Stillness && z.owner == hero.id && !z.blasted; });
    if (!plays || own == zones.end()) {
        stillness_ = 0, sheatheHeard_ = false;
        return;
    }
    stillness_ = std::min(1.0f, own->time / PALES_IN) * (drama_.level() == DramaLevel::Full ? 1.0f : CALM_SHARE);
    if (sheatheHeard_ || own->time < zoneDef(abilityDef(own->ability, own->build), own->part).fuse - CLICK_BEFORE) return;
    sheatheHeard_ = true;
    playInterface(Sfx::IceSheathe, 1.0f);
}

void Game::soundOfGathering(const SkillDef* ability, const Anticipation& coming) {
    constexpr float GATHERING_SECONDS = 0.5f, GATHERING_GAIN = 0.8f;
    if (!coming.active()) {
        gatheringHeard_ = false;
        return;
    }
    const float untilQuiet = coming.secondsLeft - blowStyle(weightiestBlow(*ability)->weight).quiet;
    if (gatheringHeard_ || untilQuiet > GATHERING_SECONDS) return;
    gatheringHeard_ = true;
    playInterface(Sfx::BlowGather, GATHERING_GAIN);
}

void Game::landWeightyBlows(const Actor& hero) {
    ImpactWeight weight = ImpactWeight::Quick;
    const std::vector<int>& metOnTheWay = hero.ability.brushed;
    Vec3 at = hero.anim.pos;
    bool struck = !metOnTheWay.empty();
    for (const CombatEvent& e : shownSim().events()) {
        if (e.attacker != hero.id) continue;
        if (e.type == CombatEvent::Hit || e.type == CombatEvent::Kill) struck = true, at = e.where;
        const SkillDef* ability = e.type == CombatEvent::AbilityMark ? abilityOfMark(hero, e) : nullptr;
        if (!ability || e.step >= ability->markerCount) continue;
        const AbilityMarker& m = ability->markers[size_t(e.step)];
        if (!m.recast) weight = std::max(weight, m.weight);
    }
    if (!struck || weight == ImpactWeight::Quick) return;
    const float freeze = blowStyle(weight).freeze;
    impactShow_.land(weight);
    drama_.strike(DramaCue::Finisher, at, heroInk(hero.cls));
    hitStop(hero.id, freeze);
    for (const CombatEvent& e : shownSim().events())
        if (e.attacker == hero.id && (e.type == CombatEvent::Hit || e.type == CombatEvent::Kill)) hitStop(e.target, freeze);
    for (const int met : metOnTheWay) hitStop(met, freeze);
    PlayParams p;
    p.priority = 6;
    p.duck = 0.8f;
    p.maxDist = 60;
    mixer_.play(int(weight == ImpactWeight::Ultimate ? Sfx::BlowUltimate : Sfx::BlowFinisher), at, p);
}

BlowPicture Game::blowPicture() const {
    BlowPicture picture;
    const Actor& hero = shownSim().player();
    picture.darkness = impactShow_.darkness();
    if (opts_.heldDrama == HeldDrama::Gather) picture.darkness = blowStyle(ImpactWeight::Ultimate).darkness;
    picture.at = hero.anim.pos + Vec3{0, CHEST_HEIGHT * hero.anim.scale, 0};
    return picture;
}

}  // namespace game
