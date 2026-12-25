#pragma once
// Which procedural sound a gameplay event makes (pure mapping + a telegraph start/end watcher), kept out
// of game.cpp so it can be tested without a window or an audio device.
#include <algorithm>
#include <cstdint>
#include <vector>

#include "engine/audio/sounds.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** Sound of a CombatEvent::Skill: the ability in slot `slot` of the caster's class; false for a bad slot. */
inline bool skillEventSound(ClassId cls, int slot, mm::Sfx& out) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    out = classDef(cls).skills[size_t(slot)].castSound;
    return true;
}

/** Sound of an evolved effect (CombatEvent::Evolved): only those that strike or heal are heard. */
inline bool evolvedSound(const SkillDef& def, int trigger, mm::Sfx& out, float& gain) {
    if (trigger < 0 || trigger >= def.triggerCount) return false;
    const AbilityTrigger& t = def.triggers[size_t(trigger)];
    gain = 0.5f;
    switch (t.effect) {
        case TriggerEffect::Burst: out = mm::Sfx::GrenadeBlast, gain = 0.3f; return true;
        case TriggerEffect::Chain: out = mm::Sfx::SparkHeal; return true;
        case TriggerEffect::Volley: out = mm::Sfx::RifleShot; return true;
        case TriggerEffect::Zone: out = def.zones[size_t(t.zone)].kind == ZoneKind::Trail ? mm::Sfx::SparkHeal : def.impactSound; gain = 0.35f;
            return def.zones[size_t(t.zone)].kind != ZoneKind::Trail;
        default: return false;
    }
}

/** Sound of an ability marker (CombatEvent::AbilityMark): footfalls stay quiet, the effect speaks up, and of several
 *  effects in the same moment only the first is heard. */
inline bool abilityMarkSound(const SkillDef& def, int marker, mm::Sfx& out, float& gain) {
    constexpr float FOOTFALL_GAIN = 0.35f, REPEAT_GAIN = 0.7f;
    if (marker < 0 || marker >= def.markerCount) return false;
    const AbilityMarker& m = def.markers[size_t(marker)];
    if (m.cue == AbilityCue::Evolve) return evolvedSound(def, m.trigger, out, gain);
    if (m.cue == AbilityCue::Guard || m.cue == AbilityCue::Blink) return false;
    if (m.cue == AbilityCue::Step) {
        out = mm::Sfx::Land, gain = FOOTFALL_GAIN;
        return m.vfx != AbilityVfx::GroundRune;
    }
    for (int k = 0; k < marker; ++k)
        if (def.markers[size_t(k)].cue != AbilityCue::Step && def.markers[size_t(k)].cue != AbilityCue::Guard && def.markers[size_t(k)].time == m.time) return false;
    out = def.impactSound;
    gain = m.time <= def.firstEffect() ? 1.0f : REPEAT_GAIN;
    return true;
}

/** What a basic-attack swing sounds like (CombatEvent::Swing style + step). */
struct SwingCue {
    mm::Sfx sfx = mm::Sfx::Swing1;
    float side = 0;  // -1 left, +1 right of the attacker (Klinge's alternating cleavers), 0 centred
    float gain = 0.8f, pitch = 1;
    bool silent = false;
};
inline SwingCue swingCue(AttackStyle style, int step) {
    SwingCue c;
    switch (style) {
        case AttackStyle::SabreShield:  // step 2 is the shield bash: a heavier, lower shove (the impact is on the hit)
            c.sfx = step == 2 ? mm::Sfx::SwingCleaver : mm::Sfx::SwingSabre;
            if (step == 2) c.pitch = 0.8f, c.gain = 0.7f;
            break;
        case AttackStyle::LanternStaff: c.sfx = mm::Sfx::SwingStaff, c.gain = 0.75f; break;
        case AttackStyle::DualCleaver:
            if (step >= 3) c.sfx = mm::Sfx::CleaverFinisher, c.gain = 0.85f;
            else c.sfx = mm::Sfx::SwingCleaver, c.side = step == 1 ? 1.0f : -1.0f;  // alternating hands
            break;
        case AttackStyle::GreatKatana: c.sfx = step == 2 ? mm::Sfx::CleaverFinisher : mm::Sfx::SwingSabre, c.pitch = 0.82f, c.gain = 0.85f; break;
        case AttackStyle::Rifle:  // step 1 = the vent pause (the shot itself is CombatEvent::Shot)
            c.sfx = mm::Sfx::RifleVent, c.gain = 0.55f, c.silent = step != 1;
            break;
        case AttackStyle::Sword: c.sfx = mm::Sfx(int(mm::Sfx::Swing1) + std::clamp(step, 0, 2)); break;
    }
    return c;
}

/** Extra or replacing hit sound of a melee basic attack, from the attacker's current step. */
enum class HitCue { Material, ShieldBash, MaterialPlusSecondChop };
inline HitCue hitCue(AttackStyle style, int step) {
    if (style == AttackStyle::SabreShield && step == 2) return HitCue::ShieldBash;
    if (style == AttackStyle::DualCleaver && step >= 3) return HitCue::MaterialPlusSecondChop;
    return HitCue::Material;
}

/**
 * Follows the sim's telegraph list from frame to frame and reports starts and ends (the sim keeps no ids:
 * a telegraph is matched by owner, shape and centre, which never change while it winds up). Used for the
 * grenade's fuse loop + blast and the release of enemy area attacks.
 */
class TelegraphWatch {
public:
    struct Item {
        int owner = 0;
        mm::Vec2 center;
        Telegraph::Shape shape = Telegraph::Circle;
        Faction from = Faction::Hostile;
        bool heal = false;
        bool ticking = false;  // a lasting zone (heal mist, barrage): no fuse and no blast of its own
        uint32_t voice = 0;  // what onStart returned (e.g. a fuse loop to stop)
        bool seen = false;
    };
    /** onStart(const Telegraph&) -> uint32_t voice; onEnd(const Item&). */
    template <class OnStart, class OnEnd>
    void update(const std::vector<Telegraph>& now, OnStart&& onStart, OnEnd&& onEnd) {
        for (Item& it : items_) it.seen = false;
        for (const Telegraph& t : now) {
            Item* match = nullptr;
            for (Item& it : items_)
                if (!it.seen && it.owner == t.owner && it.shape == t.shape && it.center.x == t.center.x && it.center.y == t.center.y) {
                    match = &it;
                    break;
                }
            if (match) {
                match->seen = true;
                continue;
            }
            Item it{t.owner, t.center, t.shape, t.from, t.heal, t.tick > 0, 0, true};
            it.voice = onStart(t);
            items_.push_back(it);
        }
        for (size_t i = 0; i < items_.size();) {
            if (items_[i].seen) {
                ++i;
                continue;
            }
            onEnd(items_[i]);
            items_[i] = items_.back();
            items_.pop_back();
        }
    }
    size_t size() const { return items_.size(); }

private:
    std::vector<Item> items_;
};

}  // namespace game
