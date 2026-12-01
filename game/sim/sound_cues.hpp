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

/** The cast sound of a class skill, by its motion (a throw's fuse and blast follow its telegraph). */
inline mm::Sfx skillSound(SkillAnim a) {
    switch (a) {
        case SkillAnim::ShieldRam: return mm::Sfx::SkCharge;
        case SkillAnim::AnchorHaul: return mm::Sfx::SkShot;
        case SkillAnim::VentSlam: return mm::Sfx::SkVent;
        case SkillAnim::ShieldEdgeChop: return mm::Sfx::SkLeap;
        case SkillAnim::IronRescue: return mm::Sfx::SkGuard;
        case SkillAnim::TinctureFlick: return mm::Sfx::SkHeal;
        case SkillAnim::MistPlant: return mm::Sfx::SkHealArea;
        case SkillAnim::VialThrow: return mm::Sfx::SkGrenadeThrow;
        case SkillAnim::LanternFlash: return mm::Sfx::SkTaunt;
        case SkillAnim::ValveBurst: return mm::Sfx::SkHealArea;
        case SkillAnim::HookLeap: return mm::Sfx::SkLeap;
        case SkillAnim::SpinCleave: return mm::Sfx::SkSpin;
        case SkillAnim::AxeThrow: return mm::Sfx::SkShot;
        case SkillAnim::BloodLetting: return mm::Sfx::SkBleed;
        case SkillAnim::ButcherChop: return mm::Sfx::SkEmpower;
        case SkillAnim::ScopeShot: return mm::Sfx::SkShot;
        case SkillAnim::HipFan: return mm::Sfx::SkShot;
        case SkillAnim::GrenadeLob: return mm::Sfx::SkGrenadeThrow;
        case SkillAnim::RecoilJump: return mm::Sfx::SkBackJump;
        case SkillAnim::SlugBlast: return mm::Sfx::SkCharge;
        default: return mm::Sfx::SkSpin;
    }
}

/** Sound of a CombatEvent::Skill: the skill in slot `slot` of the caster's class; false for a bad slot. */
inline bool skillEventSound(ClassId cls, int slot, mm::Sfx& out) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    out = skillSound(classDef(cls).skills[size_t(slot)].anim);
    return true;
}

/** Sound when a movement skill arrives (the shield slams, the blades land). */
inline bool skillImpactSound(ClassId cls, int slot, mm::Sfx& out, float& gain) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    const SkillDef& sk = classDef(cls).skills[size_t(slot)];
    if (sk.effect == SkillEffect::BackJump) {
        out = mm::Sfx::Land, gain = 0.8f;
        return true;
    }
    if (sk.effect != SkillEffect::Dash) return false;
    out = cls == ClassId::Bollwerk ? mm::Sfx::ShieldBash : mm::Sfx::Land;
    gain = sk.radius > 0 ? 1.0f : 0.7f;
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
