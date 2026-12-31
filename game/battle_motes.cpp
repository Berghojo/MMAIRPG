#include <algorithm>
#include <cmath>

#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {

constexpr size_t MOST_MOTES = 2200;
constexpr float CALM_SHARE = 0.4f;
constexpr float CHEST = 1.2f;
constexpr Vec3 STEAM{0.62f, 0.7f, 0.8f};

Vec3 rightOf(Vec3 forward) { return {forward.z, 0, -forward.x}; }
Vec3 whitened(Vec3 ink, float white) { return Vec3{ink.x * ink.x, ink.y * ink.y, ink.z * ink.z} * (1.0f - white) + Vec3{1, 1, 1} * white; }

/** How the particles of an element leave its circles. */
struct MoteWays {
    float outward, up, gravity, glints;
};
MoteWays waysOf(Element element) {
    switch (element) {
        case Element::Storm: return {3.2f, 1.6f, 0.0f, 0.04f};
        case Element::Fire: return {0.5f, 2.8f, -1.6f, 0.05f};
        case Element::Nature: return {0.8f, 1.1f, 0.5f, 0.08f};
        case Element::Shadow: return {0.4f, 1.7f, -0.9f, 0.04f};
        case Element::Steam: return {2.2f, 1.9f, -1.2f, 0.03f};
        case Element::Blood: return {1.4f, 0.8f, 5.5f, 0.0f};
        case Element::Radiant: return {0.35f, 1.5f, -0.7f, 0.1f};
        case Element::Tech: return {2.8f, 1.2f, 0.6f, 0.04f};
        case Element::Quake: return {2.4f, 2.6f, 7.0f, 0.02f};
        case Element::Holy: return {0.5f, 1.7f, -0.6f, 0.14f};
        case Element::Wind: return {3.0f, 1.2f, -0.6f, 0.02f};
        case Element::Water: return {1.6f, 1.4f, 4.5f, 0.0f};
        case Element::Frost: break;
    }
    return {0.9f, 0.7f, 1.8f, 0.12f};
}

}  // namespace

int Game::motesDue(float perSecond, float dt) {
    const float share = drama_.level() == DramaLevel::Full ? 1.0f : drama_.level() == DramaLevel::Calm ? CALM_SHARE : 0.0f;
    const float due = perSecond * share * dt;
    return int(due + float(fx_.range(0, 1)));
}

void Game::addMote(const Spark& mote) {
    if (sparks_.size() < MOST_MOTES) sparks_.push_back(mote);
}

void Game::scatterCircleMotes(const EffectShape& circle, float dt) {
    constexpr float PER_METRE = 24.0f, WIDEST = 5.0f, FADED = 0.85f;
    if (circle.age > FADED || circle.alpha < 0.2f || circle.size < 0.5f) return;
    const MoteWays ways = waysOf(Element(int(circle.span + 0.5f) % int(CLOSED_RIBBON)));
    const Vec3 lean = std::abs(circle.up.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, side = normalize(cross(circle.up, lean)), ahead = cross(side, circle.up);
    for (int k = motesDue(PER_METRE * std::min(circle.size, WIDEST), dt); k > 0; --k) {
        const float around = float(fx_.range(0, 2 * PI)), out = circle.size * float(fx_.range(0.92, 1.06));
        const Vec3 radial = side * std::sin(around) + ahead * std::cos(around);
        const bool glint = fx_.chance(ways.glints);
        addMote({circle.pos + radial * out, radial * (ways.outward * float(fx_.range(-0.3, 1.0))) + Vec3{0, ways.up * float(fx_.range(0.4, 1.3)), 0}, float(fx_.range(0.5, 1.2)), 0,
                 glint ? float(fx_.range(0.08, 0.16)) : float(fx_.range(0.012, 0.032)), whitened(circle.accent, 0.08f) * (glint ? 0.8f : 1.6f), true, ways.gravity, glint ? 0.0f : 0.05f, glint});
    }
}

void Game::scatterSlashMotes(const EffectShape& slash, float dt) {
    constexpr float PER_METRE = 170.0f, DRAWN = 0.5f;
    if (slash.age > DRAWN || slash.alpha < 0.2f) return;
    const Vec3 forward{std::sin(slash.yaw), 0, std::cos(slash.yaw)};
    const Vec3 across = rightOf(forward) * std::cos(slash.height) + Vec3{0, std::sin(slash.height), 0};
    for (int k = motesDue(PER_METRE * std::min(slash.size, 4.0f), dt); k > 0; --k) {
        const float angle = float(fx_.range(-0.5, 0.5)) * slash.span;
        const Vec3 out = forward * std::cos(angle) + across * std::sin(angle), along = across * std::cos(angle) - forward * std::sin(angle);
        const float turn = slash.span < 0 ? -1.0f : 1.0f;
        addMote({slash.pos + out * (slash.size * float(fx_.range(0.9, 1.03))), along * (turn * float(fx_.range(2.0, 6.5))) + out * float(fx_.range(0.5, 3.0)) + Vec3{0, float(fx_.range(0, 1.4)), 0},
                 float(fx_.range(0.22, 0.55)), 0, float(fx_.range(0.01, 0.026)), whitened(slash.accent, 0.1f) * 1.7f, true, 3.0f, 0.05f, false});
    }
}

void Game::scatterShapeMotes(float dt) {
    if (opts_.studio || showcase_ >= 0) return;
    for (const EffectShape& shape : renderer_->effects) {
        if (shape.kind == EffectKind::Orbit) scatterCircleMotes(shape, dt);
        else if (shape.kind == EffectKind::Slash) scatterSlashMotes(shape, dt);
    }
}

void Game::scatterWaveMotes(const Projectile& wave, float dt) {
    constexpr float STREAKS = 300.0f, GLINTS = 24.0f, WISPS = 40.0f, SETTLING = 1.6f;
    const Vec3 forward{wave.dir.x, 0, wave.dir.y};
    const Vec3 across = rightOf(forward) * std::cos(wave.tilt) + Vec3{0, std::sin(wave.tilt), 0};
    const Vec3 ink = heroInk(ClassId::Ronin);
    const auto onEdge = [&] {
        const float side = float(fx_.range(-1, 1)), along = wave.speed * dt * float(fx_.next());
        return wave.pos + across * (side * wave.width * 1.35f) - forward * (0.7f * wave.width * side * side + along);
    };
    for (int k = motesDue(STREAKS * wave.width, dt); k > 0; --k) {
        const Vec3 drift{float(fx_.range(-1, 1)), float(fx_.range(-0.4, 1.3)), float(fx_.range(-1, 1))};
        addMote({onEdge(), forward * (wave.speed * float(fx_.range(0.1, 0.45))) + drift * SETTLING, float(fx_.range(0.25, 0.6)), 0, float(fx_.range(0.012, 0.028)), whitened(ink, 0.08f) * 1.7f, true, 2.0f, 0.06f, false});
    }
    for (int k = motesDue(GLINTS * wave.width, dt); k > 0; --k)
        addMote({onEdge(), Vec3{float(fx_.range(-0.5, 0.5)), float(fx_.range(0.1, 0.9)), float(fx_.range(-0.5, 0.5))}, float(fx_.range(0.4, 0.95)), 0, float(fx_.range(0.08, 0.17)), whitened(ink, 0.15f) * 0.45f, true, -0.2f, 0.0f, true});
    for (int k = motesDue(WISPS * wave.width, dt); k > 0; --k)
        addMote({onEdge(), forward * 1.5f + Vec3{0, float(fx_.range(0.1, 0.7)), 0}, float(fx_.range(0.35, 0.7)), 0, float(fx_.range(0.1, 0.2)), STEAM, false, -0.3f});
}

void Game::scatterRemedyMotes(const AbilityZone& z, float dt) {
    constexpr float SPURTING = 16.0f, GLEAMING = 34.0f, BLOOD_FALLS = 7.0f;
    const Vec3 blood{0.5f, 0.01f, 0.015f}, gold{1.6f, 1.15f, 0.5f};
    const float reach = zoneReach(z);
    const bool bloody = z.kind == ZoneKind::Blood;
    for (int k = motesDue(bloody ? SPURTING : GLEAMING, dt); k > 0; --k) {
        const float angle = float(fx_.range(0, 2 * PI)), r = reach * std::sqrt(float(fx_.range(0, 0.95)));
        const Vec3 at = z.pos + Vec3{r * std::sin(angle), 0.1f, r * std::cos(angle)};
        if (bloody) addMote({at, {float(fx_.range(-0.6, 0.6)), float(fx_.range(1.4, 3.0)), float(fx_.range(-0.6, 0.6))}, float(fx_.range(0.4, 0.7)), 0, float(fx_.range(0.02, 0.045)), blood, false, BLOOD_FALLS, 0.03f, false});
        else addMote({at, {0, float(fx_.range(0.5, 1.4)), 0}, float(fx_.range(0.8, 1.6)), 0, float(fx_.range(0.012, 0.024)), gold, true, -0.2f, 0.05f, false});
    }
}

void Game::scatterZoneMotes(const AbilityZone& z, float dt) {
    if (opts_.studio || showcase_ >= 0) return;
    if (z.kind == ZoneKind::Blood || z.kind == ZoneKind::Sanctum) return scatterRemedyMotes(z, dt);
    const SkillDef& sk = abilityDef(z.ability, z.build);
    const ZoneDef& def = zoneDef(sk, z.part);
    const float reach = def.reachAt(z.time);
    const Vec3 mistTint{0.82f, 0.90f, 0.96f}, GRIT{0.22f, 0.19f, 0.16f};
    if (z.kind == ZoneKind::Vortex) {
        for (int k = motesDue(def.follows ? 24.0f : 70.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * float(fx_.range(0.32, 1.02));
            const Vec3 radial{std::sin(angle), 0.0f, std::cos(angle)}, tangent{radial.z, 0.0f, -radial.x};
            const Vec3 pos = z.pos + radial * r + Vec3{0, float(fx_.range(0.15, 1.15)), 0};
            const float pull = float(fx_.range(6.5, 11.5)), swirl = float(fx_.range(4.5, 8.5));
            const Vec3 vel = radial * (-pull) + tangent * swirl + Vec3{0, float(fx_.range(0.8, 2.4)), 0};
            addMote({pos, vel, float(fx_.range(0.24, 0.48)), 0, float(fx_.range(0.02, 0.05)), GRIT * float(fx_.range(0.6, 1.4)), false, -1.6f, 0.05f, false});
        }
        for (int k = motesDue(12.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * float(fx_.range(0.12, 0.55));
            const Vec3 radial{std::sin(angle), 0.0f, std::cos(angle)}, tangent{radial.z, 0.0f, -radial.x};
            const Vec3 pos = z.pos + radial * r + Vec3{0, float(fx_.range(0.2, 1.6)), 0};
            addMote({pos, tangent * float(fx_.range(3.5, 6.0)) + Vec3{0, float(fx_.range(2.2, 4.2)), 0}, float(fx_.range(0.4, 0.75)), 0, float(fx_.range(0.12, 0.24)), STEAM, false, -0.8f, 0.0f, false});
        }
        return;
    }
    if (z.kind == ZoneKind::Steam) {
        // Swirling perimeter pressure wisps
        for (int k = motesDue(42.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * float(fx_.range(0.72, 1.04));
            const Vec3 radial{std::sin(angle), 0.0f, std::cos(angle)}, tangent{radial.z, 0.0f, -radial.x};
            const Vec3 pos = z.pos + radial * r + Vec3{0, float(fx_.range(0.2, 1.4)), 0};
            addMote({pos, tangent * float(fx_.range(3.0, 5.5)) + radial * float(fx_.range(0.2, 1.2)) + Vec3{0, float(fx_.range(0.7, 1.8)), 0},
                     float(fx_.range(0.25, 0.55)), 0, float(fx_.range(0.014, 0.028)), mistTint * 1.15f, true, -0.8f, 0.07f, false});
        }
        return;
    }
    if (z.kind == ZoneKind::Miasma) {
        // Rising toxic emerald spores and caustic acid glints inside the venom cloud
        const Vec3 venomGlow{0.26f, 0.95f, 0.24f};
        for (int k = motesDue(52.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * std::sqrt(float(fx_.next()));
            const Vec3 radial{std::sin(angle), 0.0f, std::cos(angle)}, tangent{radial.z, 0.0f, -radial.x};
            const Vec3 pos = z.pos + radial * r + Vec3{0, float(fx_.range(0.1, 0.9)), 0};
            const bool glint = fx_.chance(0.22f);
            addMote({pos, tangent * float(fx_.range(0.8, 2.0)) + Vec3{0, float(fx_.range(0.8, 2.2)), 0}, float(fx_.range(0.45, 0.95)), 0,
                     glint ? float(fx_.range(0.07, 0.13)) : float(fx_.range(0.016, 0.034)), venomGlow * (glint ? 1.1f : 1.45f), true, -0.6f, glint ? 0.0f : 0.04f, glint});
        }
        return;
    }
    if (z.kind == ZoneKind::Wall) {
        const bool holy = classOfAbility(sk.look) == ClassId::Bollwerk;
        const Vec3 right{std::cos(z.yaw), 0.0f, -std::sin(z.yaw)};
        const Vec3 tint = holy ? Vec3{1.0f, 0.86f, 0.45f} : Vec3{0.58f, 0.88f, 1.0f};
        for (int k = motesDue(36.0f, dt); k > 0; --k) {
            const float along = float(fx_.range(-0.92, 0.92)) * reach;
            const Vec3 pos = z.pos + right * along + Vec3{float(fx_.range(-0.18, 0.18)), float(fx_.range(0.1, 1.8)), float(fx_.range(-0.18, 0.18))};
            const bool glint = fx_.chance(0.28f);
            addMote({pos, Vec3{float(fx_.range(-0.2, 0.2)), holy ? float(fx_.range(0.9, 2.0)) : float(fx_.range(-0.2, 0.6)), float(fx_.range(-0.2, 0.2))}, float(fx_.range(0.45, 0.9)), 0,
                     glint ? float(fx_.range(0.08, 0.14)) : float(fx_.range(0.014, 0.03)), tint * (glint ? 1.05f : 1.35f), true, holy ? -0.7f : 0.5f, glint ? 0.0f : 0.03f, glint});
        }
        return;
    }
    if (z.kind == ZoneKind::Fire || z.kind == ZoneKind::Rift) {
        const Vec3 ember{1.0f, 0.52f, 0.12f};
        for (int k = motesDue(z.kind == ZoneKind::Rift ? 48.0f : 26.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * std::sqrt(float(fx_.next()));
            const Vec3 pos = z.pos + Vec3{std::sin(angle) * r, float(fx_.range(0.08, 0.45)), std::cos(angle) * r};
            addMote({pos, Vec3{float(fx_.range(-0.5, 0.5)), float(fx_.range(1.6, 3.8)), float(fx_.range(-0.5, 0.5))}, float(fx_.range(0.35, 0.85)), 0,
                     float(fx_.range(0.012, 0.028)), ember * 1.6f, true, -1.2f, 0.04f, false});
        }
        return;
    }
    if (z.kind == ZoneKind::Coil) {
        const Vec3 volt{0.25f, 0.88f, 1.0f};
        for (int k = motesDue(42.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = float(fx_.range(0.15, 0.95));
            const Vec3 pos = z.pos + Vec3{std::sin(angle) * r, float(fx_.range(1.0, 1.85)), std::cos(angle) * r};
            addMote({pos, Vec3{std::sin(angle) * float(fx_.range(1.5, 4.2)), float(fx_.range(0.5, 2.2)), std::cos(angle) * float(fx_.range(1.5, 4.2))},
                     float(fx_.range(0.18, 0.42)), 0, float(fx_.range(0.012, 0.026)), volt * 1.7f, true, 1.4f, 0.05f, false});
        }
        return;
    }
    if (z.kind == ZoneKind::Ward && def.repels > 0) {
        const Vec3 volt{0.28f, 0.9f, 1.0f};
        for (int k = motesDue(34.0f, dt); k > 0; --k) {
            const float angle = float(fx_.range(0, 2 * PI)), r = reach * float(fx_.range(0.86, 1.02));
            const Vec3 pos = z.pos + Vec3{std::sin(angle) * r, float(fx_.range(0.2, 1.9)), std::cos(angle) * r};
            addMote({pos, Vec3{float(fx_.range(-0.6, 0.6)), float(fx_.range(0.6, 1.8)), float(fx_.range(-0.6, 0.6))},
                     float(fx_.range(0.25, 0.55)), 0, float(fx_.range(0.014, 0.028)), volt * 1.45f, true, -0.4f, 0.04f, false});
        }
    }
}

void Game::scatterBodyMotes(const Actor& hero, float dt) {
    constexpr float RUSHING = 260.0f, GATHERING = 190.0f, GATHER_SECONDS = 0.32f;
    if (!dramatic(hero) || !hero.alive()) return;
    const Vec3 ink = inkOf(hero), chest = hero.anim.pos + Vec3{0, CHEST * hero.anim.scale, 0};
    if (heroRush() > 0 && !hero.anim.diving) {
        const Vec3 way{hero.anim.velocity.x, 0, hero.anim.velocity.y};
        for (int k = motesDue(RUSHING, dt); k > 0; --k) {
            const Vec3 at = chest + Vec3{float(fx_.range(-0.4, 0.4)), float(fx_.range(-1.0, 0.7)), float(fx_.range(-0.4, 0.4))};
            addMote({at, way * float(fx_.range(0.1, 0.4)) + Vec3{0, float(fx_.range(0, 1.0)), 0}, float(fx_.range(0.25, 0.55)), 0, float(fx_.range(0.012, 0.026)), whitened(ink, 0.08f) * 1.7f, true, 0.0f, 0.07f, false});
        }
    }
    const SkillDef* ability = runningAbility(hero);
    if (!ability || hero.ability.time >= ability->impact) return;
    for (int k = motesDue(GATHERING, dt); k > 0; --k) {
        const float around = float(fx_.range(0, 2 * PI)), high = float(fx_.range(-0.9, 1.1)), far = float(fx_.range(1.2, 2.0));
        const Vec3 away{std::sin(around) * far, high, std::cos(around) * far};
        addMote({chest + away, away * (-1.0f / GATHER_SECONDS), GATHER_SECONDS, 0, float(fx_.range(0.012, 0.026)), whitened(ink, 0.08f) * 0.5f, true, 0.0f, 0.045f, false});
    }
}

void Game::breakElementOut(const Actor& hero, const Actor* victim, Vec3 at, float strength) {
    constexpr size_t MOST_BURSTS = 10;
    if (!drama_.drawsBrush() || elementBursts_.size() >= MOST_BURSTS) return;
    const bool aflame = victim && victim->fx.bleedTime > 0 && victim->fx.bleedBy == hero.id && abilityDef(victim->fx.bleedFrom).burns;
    const SkillDef* ability = runningAbility(hero);
    const Element own = ability ? abilityElement(*ability) : elementOf(hero.cls);
    elementBursts_.push_back({at, aflame ? Element::Fire : own, strength * (drama_.level() == DramaLevel::Full ? 1.0f : 0.6f), float(fx_.next()), 0});
}

void Game::addElementBursts(float dt) {
    for (ElementBurst& b : elementBursts_) b.age += dt;
    std::erase_if(elementBursts_, [](const ElementBurst& b) { return b.age >= ELEMENT_BURST_SECONDS; });
    for (const ElementBurst& b : elementBursts_) appendElementBurst(renderer_->effects, b.element, b.at, b.strength, b.seed, b.age);
}

void Game::addElementAura(const Actor& a, const SkillDef& ability) {
    constexpr float RISING = 0.15f, FADING = 0.25f;
    if (!drama_.drawsBrush()) return;
    const float time = a.ability.active() ? a.ability.time : a.anim.actionTime;
    const float strength = std::clamp(time / RISING, 0.0f, 1.0f) * std::clamp((ability.length - time) / FADING, 0.0f, 1.0f);
    if (strength > 0) appendElementAura(renderer_->effects, abilityElement(ability), circledBody(a), float(window_.time()), strength);
}

void Game::burstMotes(Vec3 where, Vec3 direction, Vec3 ink, float strength) {
    constexpr float STREAKS = 40.0f, GLINTS = 5.0f, FLASH_SECONDS = 0.13f;
    const auto scattered = [&](float spread) {
        return normalize(direction + Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.5, 1)), float(fx_.range(-1, 1))} * spread);
    };
    for (int k = motesDue(STREAKS * strength, 1.0f); k > 0; --k)
        addMote({where, scattered(0.75f) * float(fx_.range(4.0, 14.0)), float(fx_.range(0.2, 0.5)), 0, float(fx_.range(0.01, 0.026)), whitened(ink, k % 4 == 0 ? 0.6f : 0.05f) * 1.8f, true, 9.0f, 0.05f, false});
    for (int k = motesDue(GLINTS * strength, 1.0f); k > 0; --k)
        addMote({where + scattered(1.0f) * 0.25f, scattered(1.6f) * float(fx_.range(0.8, 2.6)), float(fx_.range(0.6, 1.3)), 0, float(fx_.range(0.08, 0.17)), whitened(ink, 0.12f) * 0.45f, true, -0.5f, 0.0f, true});
    if (motesDue(1.0f, 1.0f) > 0) addMote({where, {}, FLASH_SECONDS, 0, 0.9f + 0.7f * strength, whitened(ink, 0.6f) * 0.5f, true, 0.0f, 0.0f, true});
}

}  // namespace game
