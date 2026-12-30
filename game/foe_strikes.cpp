#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/content/clear_view.hpp"
#include "game/game.hpp"
#include "game/sim/skill_anim.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float FOE_METRES = 55.0f, CHEST = 1.1f, GATHER_REACH = 0.9f;
constexpr float FOE_FLASH_METRES = 7.0f, FOE_FLASH_LIFE = 0.28f, FOE_FLASH_FORCE = 1.6f;
constexpr float STROKE_SECONDS = 0.38f, OWN_REACH = 1.4f;
constexpr size_t MOST_FOE_SHAPES = 420, MOST_LANDED = 16, MOST_PASSING = 90, MOST_FOE_SPARKS = 900;

const char* strikeName(StrikeArea::Form form) { return FOE_STRIKES[form == StrikeArea::Ring ? 1 : form == StrikeArea::Beam ? 2 : 0]; }
bool strikesOnce(const Telegraph& t) { return t.from == Faction::Hostile && !t.heal && t.attack < 0 && t.segment < 0 && t.tick <= 0 && !t.arrival; }

const StrikeLook* lookFor(const TitanLook& look, const EnemyDef& def, int ability, StrikeArea::Form form) {
    const StrikeLook* own = ability >= 0 && size_t(ability) < def.abilities.size() ? look.find(def.abilities[size_t(ability)].id) : nullptr;
    return own ? own : look.find(strikeName(form));
}

/** An attack without a warning on the floor still happens somewhere: a blow in front of the body, everything else around it. */
StrikeArea areaAround(const Actor& foe, const EnemyAbility& ability) {
    StrikeArea area;
    area.centre = {foe.anim.pos.x, foe.anim.pos.z}, area.yaw = foe.anim.yaw;
    if (ability.kind != EnemyAbilityKind::Strike) {
        area.radius = OWN_REACH * foe.anim.scale;
        return area;
    }
    area.form = StrikeArea::Beam, area.fans = true;
    area.inner = 0.5f * foe.anim.scale, area.radius = ability.radius;
    area.width = std::max(1.0f, std::tan(std::min(ability.halfAngle, 1.0f)) * ability.radius);
    return area;
}
}

void Game::loadFoeLooks() {
    std::vector<std::string> problems;
    for (const EnemyFaction& faction : enemyCatalog().factions) foeStage_.looks.push_back(loadFoeLook(resolveAssetDir("effects/enemies"), faction.id, problems));
    for (const std::string& problem : problems) std::printf("Gegnereffekt: %s\n", problem.c_str());
}

void Game::landFoeStrike(const StrikeArea& area) {
    const TitanLook& look = foeStage_.looks[size_t(area.attack)];
    const StrikeLook* strike = lookFor(look, enemyCatalog().enemies[size_t(area.caster)], area.ability, area.form);
    if (!strike || foeStage_.landed.size() >= MOST_LANDED) return;
    FoeStage::Landed& landed = foeStage_.landed.emplace_back();
    landed.faction = size_t(area.attack), landed.look = strike, landed.area = area;
    for (const EffectLayer& layer : strike->impact) layOut(layer, area, landed.spots.emplace_back());
    if (drama_.level() != DramaLevel::Off) scatterStrikeSparks(strike->sparks, look, area);
    if (area.form != StrikeArea::Disc) return;
    flashLights_.push_back({{area.centre.x, sim_->floorAt(area.centre) + 1.0f, area.centre.y}, FOE_FLASH_METRES, look.ember * FOE_FLASH_FORCE, 0, FOE_FLASH_LIFE});
}

void Game::showFoeGathering(const StrikeLook& strike, const TitanLook& look, const Actor& foe, float share) {
    StrikeArea here;
    here.radius = GATHER_REACH * foe.anim.scale;
    const auto known = foeStage_.casters.find(foe.id);
    const Vec3 at = known != foeStage_.casters.end() && !known->second.hands.empty() ? known->second.hands.leadingHand() : foe.anim.pos + Vec3{0, CHEST * foe.anim.scale, 0};
    here.centre = {at.x, at.z};
    LayerMoment now;
    now.seed = float(foe.id % 17) * 0.13f;
    for (const EffectLayer& layer : strike.gather) {
        const int items = itemsOf(layer, here);
        foeStage_.spots.clear();
        for (int k = 0; k < items; ++k) {
            foeStage_.spots.push_back(spotOf(layer, here, k, items));
            foeStage_.spots.back().at.y = at.y;
        }
        now.age = share;
        appendLayer(layer, look, foeStage_.spots.data(), items, here.radius, now, renderer_->effects);
    }
}

void Game::watchFoeHands(const Actor& foe) {
    if (!foe.alive() || foe.anim.action != Action::Skill || length(foe.anim.pos - camera_.eye) > FOE_METRES) return;
    const std::optional<Vec3> left = enemyView_.jointDrawnLast(foe, "hand_l"), right = enemyView_.jointDrawnLast(foe, "hand_r");
    if (left && right) foeStage_.casters[foe.id].hands.note(foe.anim.time, foe.anim.pos + Vec3{0, CHEST * foe.anim.scale, 0}, {*left, *right});
}

void Game::releaseFoeAbility(const Actor& foe, const EnemyDef& def, const EnemyAbility& ability) {
    const TitanLook& look = foeStage_.looks[size_t(def.faction)];
    const FoeStage::Caster& caster = foeStage_.casters[foe.id];
    if (swingsWeapon(ability.kind) && foeStage_.passing.size() < MOST_PASSING)
        if (const std::optional<EffectShape> stroke = caster.hands.stroke(look.main, look.ember)) foeStage_.passing.push_back({*stroke, {}, STROKE_SECONDS});
    if (warnsOnFloor(ability.kind)) return;
    StrikeArea area = areaAround(foe, ability);
    area.attack = def.faction, area.caster = foe.enemy.def, area.ability = caster.ability;
    if (look.find(ability.id)) landFoeStrike(area);
}

void Game::showCaster(const Actor& foe, const EnemyDef& def, float dt) {
    constexpr float DUST_PER_SECOND = 22.0f, RUSHING = 5.0f;
    FoeStage::Caster& caster = foeStage_.casters[foe.id];
    const Vec3 velocity = (foe.anim.pos - caster.feet) / std::max(dt, 1e-4f);
    const bool fresh = caster.kind != foe.enemy.def;
    caster.feet = foe.anim.pos, caster.kind = foe.enemy.def;
    const int running = foe.enemy.ability;
    if (running < 0 || fresh) {
        caster.ability = running, caster.released = running >= 0 && foe.enemy.released;
        return;
    }
    const EnemyAbility& ability = def.abilities[size_t(running)];
    if (caster.ability != running) caster.ability = running, caster.released = false;
    if (!foe.enemy.released) {
        caster.released = false;
        const TitanLook& look = foeStage_.looks[size_t(def.faction)];
        const StrikeLook* strike = lookFor(look, def, running, StrikeArea::Disc);
        const float share = foe.anim.actionTime / std::max(skillAnimTiming(ability.anim).release, 0.01f);
        if (strike) showFoeGathering(*strike, look, foe, std::clamp(share, 0.0f, 0.999f));
        return;
    }
    if (!caster.released) {
        caster.released = true;
        releaseFoeAbility(foe, def, ability);
    }
    if (!rushes(ability.kind) || length(velocity) < RUSHING || length(velocity) > 60.0f) return;
    for (caster.dust += dt * DUST_PER_SECOND; caster.dust >= 1 && foeStage_.passing.size() < MOST_PASSING; caster.dust -= 1)
        appendRushDust(foe.anim.pos, velocity, foe.anim.scale, foe.anim.time + caster.dust, foeStage_.passing);
    caster.dust = std::min(caster.dust, 1.0f);
}

MissileLook Game::missileLookOf(int prop, int faction) const {
    const TitanLook& look = foeStage_.looks[size_t(faction)];
    return {look.element, look.main, look.ember, enemyCatalog().props[size_t(prop)].light > 0};
}

void Game::showFoeMissiles(float dt) {
    constexpr int SPARKS = 9;
    foeStage_.missiles.clear();
    const auto seen = [&](Vec3 at) { return length(at - camera_.eye) < FOE_METRES; };
    const auto factionOf = [&](int owner) {
        const auto known = foeStage_.casters.find(owner);
        return known != foeStage_.casters.end() && known->second.kind >= 0 ? enemyCatalog().enemies[size_t(known->second.kind)].faction : 0;
    };
    for (const Projectile& p : sim_->projectiles()) {
        if (p.missile < 0 || p.from != Faction::Hostile) continue;
        FlyingMissile missile{p.owner, p.missile, p.pos, Vec3{p.dir.x, p.climb, p.dir.y} * p.speed, 0};
        const Actor* thrower = sim_->find(p.owner);
        missile.flown = thrower ? length(p.pos - thrower->anim.pos) : 1.0f;
        foeStage_.missiles.push_back(missile);
        if (seen(p.pos)) appendMissileTail(missile, missileLookOf(p.missile, factionOf(p.owner)), renderer_->effects);
    }
    for (const FlyingMissile& missile : foeStage_.missileWatch.struck(foeStage_.missiles, dt)) {
        if (!seen(missile.at) || foeStage_.passing.size() >= MOST_PASSING) continue;
        const MissileLook look = missileLookOf(missile.kind, factionOf(missile.owner));
        appendMissileBurst(missile, look, foeStage_.passing);
        if (drama_.level() == DramaLevel::Off) continue;
        for (int k = 0; k < SPARKS && sparks_.size() < MOST_FOE_SPARKS; ++k) {
            const Vec3 out{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)), float(fx_.range(-1, 1))};
            sparks_.push_back({missile.at, out * float(fx_.range(2.5, 6.0)), float(fx_.range(0.25, 0.55)), 0, 0.045f, look.glows ? look.light * 0.4f : Vec3{1.2f, 0.7f, 0.3f}, true, 8.0f, 0.05f});
        }
    }
    for (const Telegraph& t : sim_->telegraphs()) {
        const float since = t.time - (t.windup - t.flight);
        if (t.missile < 0 || t.flight <= 0 || since < 0 || t.from != Faction::Hostile) continue;
        constexpr float STEP = 0.03f;
        const Vec3 landing{t.center.x, t.launch.y - t.drop, t.center.y};
        const float share = std::min(1.0f, since / t.flight), past = std::max(0.0f, share - STEP / t.flight);
        FlyingMissile bomb{t.owner, t.missile, lobPoint(t.launch, landing, share), {}, 0};
        if (!seen(bomb.at) || share <= past) continue;
        bomb.velocity = (bomb.at - lobPoint(t.launch, landing, past)) / ((share - past) * t.flight);
        bomb.flown = length(bomb.at - t.launch);
        appendMissileTail(bomb, missileLookOf(t.missile, factionOf(t.owner)), renderer_->effects);
    }
}

void Game::showFoeStrikes(float dt) {
    if (foeStage_.looks.empty()) loadFoeLooks();
    foeStage_.areas.clear();
    const size_t before = renderer_->effects.size();
    const auto crowded = [&] { return renderer_->effects.size() - before > MOST_FOE_SHAPES; };
    for (const Actor& foe : sim_->actors()) {
        const EnemyDef* def = foe.alive() && !foe.enemy.hidden() ? sim_->enemyDef(foe) : nullptr;
        if (def && !crowded() && length(foe.anim.pos - camera_.eye) < FOE_METRES) showCaster(foe, *def, dt);
    }
    std::erase_if(foeStage_.casters, [&](const auto& entry) { return !sim_->find(entry.first); });
    for (const Telegraph& t : sim_->telegraphs()) {
        const Actor* foe = strikesOnce(t) ? sim_->find(t.owner) : nullptr;
        const EnemyDef* def = foe ? sim_->enemyDef(*foe) : nullptr;
        if (!def || length(foe->anim.pos - camera_.eye) > FOE_METRES) continue;
        StrikeArea area = strikeAreaOf(t);
        area.attack = def->faction, area.echo = foe->id, area.caster = foe->enemy.def, area.ability = t.ability;
        area.fans = area.form == StrikeArea::Beam;
        foeStage_.areas.push_back(area);
    }
    for (const StrikeArea& area : foeStage_.watch.landed(foeStage_.areas)) landFoeStrike(area);
    for (FoeStage::Landed& landed : foeStage_.landed) {
        landed.age += dt;
        LayerMoment now;
        now.age = landed.age, now.seed = strikeSeed(landed.area);
        for (size_t k = 0; k < landed.look->impact.size() && !crowded(); ++k)
            appendLayer(landed.look->impact[k], foeStage_.looks[landed.faction], landed.spots[k].data(), int(landed.spots[k].size()), unitOf(landed.look->impact[k], landed.area), now, renderer_->effects);
    }
    showFoeMissiles(dt);
    advancePassing(foeStage_.passing, dt);
    for (const PassingShape& passing : foeStage_.passing) renderer_->effects.push_back(shownNow(passing));
    if (clearView_)
        for (size_t i = before; i < renderer_->effects.size(); ++i) {
            EffectShape& shape = renderer_->effects[i];
            shape.alpha *= (shape.kind == EffectKind::Smoke ? FOE_SMOKE_SHARE : FOE_EFFECT_SHARE) * effectShareBefore(shape.pos, camera_.eye, sim_->player().anim.pos);
        }
    std::erase_if(foeStage_.landed, [](const FoeStage::Landed& landed) { return landed.age > lastingSeconds(landed.look->impact); });
}

}
