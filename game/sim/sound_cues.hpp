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

/** The cast sound of a class skill (Grenade: the throw; its fuse and blast follow the telegraph). */
inline mm::Sfx skillSound(SkillEffect e) {
    switch (e) {
        case SkillEffect::Taunt: return mm::Sfx::SkTaunt;
        case SkillEffect::Guard: return mm::Sfx::SkGuard;
        case SkillEffect::Charge: return mm::Sfx::SkCharge;
        case SkillEffect::Vent: return mm::Sfx::SkVent;
        case SkillEffect::Heal: return mm::Sfx::SkHeal;
        case SkillEffect::HealArea: return mm::Sfx::SkHealArea;
        case SkillEffect::Shot: return mm::Sfx::SkShot;
        case SkillEffect::Leap: return mm::Sfx::SkLeap;
        case SkillEffect::Spin: return mm::Sfx::SkSpin;
        case SkillEffect::Bleed: return mm::Sfx::SkBleed;
        case SkillEffect::Empower: return mm::Sfx::SkEmpower;
        case SkillEffect::Grenade: return mm::Sfx::SkGrenadeThrow;
        case SkillEffect::BackJump: return mm::Sfx::SkBackJump;
        // slots 5-8 reuse the closest existing voice (a heavier or brighter variant comes from the effect's own hits)
        case SkillEffect::Pull: return mm::Sfx::SkShot;             // the harpoon leaves the shield
        case SkillEffect::Stun: return mm::Sfx::SkCharge;           // a slam / the lantern's clap
        case SkillEffect::Intercept: return mm::Sfx::SkLeap;
        case SkillEffect::Regen: return mm::Sfx::SkHeal;
        case SkillEffect::Revive: return mm::Sfx::SkHealArea;
        case SkillEffect::Consume: return mm::Sfx::SkBleed;
        case SkillEffect::Execute: return mm::Sfx::SkSpin;
        case SkillEffect::Barrage: return mm::Sfx::SkGrenadeThrow;  // the mortar's thump; the shells are Blast events
        case SkillEffect::ThreatDrop: return mm::Sfx::SkVent;       // the smoke pot hisses
    }
    return mm::Sfx::SkSpin;
}

/** Sound of a CombatEvent::Skill: the effect of slot `slot` of the caster's class; false for a bad slot. */
inline bool skillEventSound(ClassId cls, int slot, mm::Sfx& out) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    out = skillSound(classDef(cls).skills[size_t(slot)].effect);
    return true;
}

inline bool skillImpactSound(ClassId cls, int slot, mm::Sfx& out, float& gain) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    switch (classDef(cls).skills[size_t(slot)].effect) {
        case SkillEffect::Charge: out = mm::Sfx::ShieldBash, gain = 1.0f; return true;
        case SkillEffect::Leap: out = mm::Sfx::Land, gain = 1.0f; return true;
        case SkillEffect::BackJump: out = mm::Sfx::Land, gain = 0.8f; return true;
        case SkillEffect::Intercept: out = mm::Sfx::ShieldBash, gain = 0.7f; return true;
        default: return false;
    }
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
