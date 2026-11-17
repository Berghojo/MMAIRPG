#pragma once
// Which procedural sound a gameplay event makes (pure mapping + a telegraph start/end watcher), kept out
// of game.cpp so it can be tested without a window or an audio device.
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
    }
    return mm::Sfx::SkSpin;
}

/** Sound of a CombatEvent::Skill: the effect of slot `slot` of the caster's class; false for a bad slot. */
inline bool skillEventSound(ClassId cls, int slot, mm::Sfx& out) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    out = skillSound(classDef(cls).skills[size_t(slot)].effect);
    return true;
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
            Item it{t.owner, t.center, t.shape, t.from, t.heal, 0, true};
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
