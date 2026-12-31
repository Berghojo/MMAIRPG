#pragma once
// Which procedural sound a gameplay event makes (pure mapping + a telegraph start/end watcher), kept out
// of game.cpp so it can be tested without a window or an audio device.
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/sounds.hpp"
#include "game/sim/hero_voice.hpp"
#include "game/sim/titan_speech.hpp"
#include "game/content/appearance.hpp"
#include "game/content/body_material.hpp"
#include "game/content/element_effects.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/floor_kind.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** Sound of a CombatEvent::Skill: the ability in slot `slot` of the caster's class; false for a bad slot. */
inline bool skillEventSound(ClassId cls, int slot, mm::Sfx& out) {
    if (slot < 0 || slot >= SKILL_SLOTS || cls >= ClassId::Count) return false;
    out = classDef(cls).skills[size_t(slot)].castSound;
    return true;
}

/** What an evolved blast is made of: the paths of Ronin, Bollwerk, Feldscher and Klinge, for everyone else the element of the class. */
enum class BlastNature : uint8_t { Plain, Steam, Fire, Frost, Storm, Nature, Shadow, Quake, Holy, Blood, Radiant, Tech, Wind, Water };
inline BlastNature natureOf(mm::Element element) {
    switch (element) {
        case mm::Element::Storm: return BlastNature::Storm;
        case mm::Element::Fire: return BlastNature::Fire;
        case mm::Element::Nature: return BlastNature::Nature;
        case mm::Element::Shadow: return BlastNature::Shadow;
        case mm::Element::Frost: return BlastNature::Frost;
        case mm::Element::Steam: return BlastNature::Steam;
        case mm::Element::Blood: return BlastNature::Blood;
        case mm::Element::Radiant: return BlastNature::Radiant;
        case mm::Element::Tech: return BlastNature::Tech;
        case mm::Element::Quake: return BlastNature::Quake;
        case mm::Element::Holy: return BlastNature::Holy;
        case mm::Element::Wind: return BlastNature::Wind;
        case mm::Element::Water: return BlastNature::Water;
    }
    return BlastNature::Plain;
}
inline BlastNature blastNature(const SkillDef& def, const AbilityTrigger& t) {
    constexpr BlastNature PATHS[] = {BlastNature::Steam, BlastNature::Fire, BlastNature::Frost};
    constexpr BlastNature REMEDIES[] = {BlastNature::Blood, BlastNature::Radiant, BlastNature::Tech};
    const ClassId cls = classOfAbility(def.look);
    if (t.source >= FIRST_DIRECTIONS) return natureOf(elementalPath(cls, t.source));
    if (cls == ClassId::Bollwerk && t.source == 0) return BlastNature::Quake;
    if (cls == ClassId::Bollwerk && t.source == 2) return BlastNature::Holy;
    constexpr BlastNature KLINGE_PATHS[] = {BlastNature::Storm, BlastNature::Nature, BlastNature::Steam};
    if (cls == ClassId::Klinge && t.source >= 0 && t.source < int(std::size(KLINGE_PATHS))) return KLINGE_PATHS[t.source];
    if (cls == ClassId::Ronin) return t.source >= 0 && t.source < int(std::size(PATHS)) ? PATHS[t.source] : BlastNature::Plain;
    constexpr BlastNature WAYS[] = {BlastNature::Storm, BlastNature::Plain, BlastNature::Plain};
    if (cls == ClassId::Schuetze && t.source >= 0 && t.source < int(std::size(WAYS))) return WAYS[t.source];
    if (cls == ClassId::Feldscher) return t.source >= 0 && t.source < int(std::size(REMEDIES)) ? REMEDIES[t.source] : BlastNature::Nature;
    return natureOf(elementOf(cls));
}
inline mm::Sfx blastSound(BlastNature nature) {
    switch (nature) {
        case BlastNature::Steam: return mm::Sfx::SteamBurst;
        case BlastNature::Fire: return mm::Sfx::FireBlast;
        case BlastNature::Frost: return mm::Sfx::FrostBurst;
        case BlastNature::Storm: return mm::Sfx::StormBurst;
        case BlastNature::Nature: return mm::Sfx::NatureBurst;
        case BlastNature::Shadow: return mm::Sfx::ShadowBurst;
        case BlastNature::Blood: return mm::Sfx::BloodBurst;
        case BlastNature::Radiant: return mm::Sfx::HolyBeam;
        case BlastNature::Tech: return mm::Sfx::TechArc;
        case BlastNature::Quake: return mm::Sfx::ImpactQuake;
        case BlastNature::Holy: return mm::Sfx::ImpactMending;
        case BlastNature::Wind: return mm::Sfx::StormCut;
        case BlastNature::Water: return mm::Sfx::Suction;
        case BlastNature::Plain: break;
    }
    return mm::Sfx::GrenadeBlast;
}

/** Sound of a zone an evolved effect opens, and of the blast some of them end in (`blast`). */
inline bool evolvedZoneSound(const SkillDef& def, const AbilityTrigger& t, bool blast, mm::Sfx& out, float& gain) {
    const ZoneDef& zone = def.zones[size_t(t.zone)];
    const bool oneOfMany = t.on == TriggerEvent::Travel;
    if (blast && zone.kind == ZoneKind::Stillness) return out = mm::Sfx::IceCollapse, gain = 1.0f, true;
    if (blast) return out = zone.kind == ZoneKind::Rift ? mm::Sfx::RiftBlast : blastSound(blastNature(def, t)), gain = zone.kind == ZoneKind::Rift ? 1.0f : 0.5f, true;
    switch (zone.kind) {
        case ZoneKind::Trail: return false;
        case ZoneKind::Wingman:
        case ZoneKind::Lens:
        case ZoneKind::Screen: out = mm::Sfx::DroneLaunch, gain = 0.5f; return true;
        case ZoneKind::Hauler:
        case ZoneKind::Layer:
        case ZoneKind::Spotter: out = mm::Sfx::DroneLaunch, gain = 0.9f; return true;
        case ZoneKind::Airstrike: out = mm::Sfx::BombFall, gain = 0.45f; return true;
        case ZoneKind::Cage: out = mm::Sfx::MineSet, gain = 1.0f; return true;
        case ZoneKind::Dud: out = mm::Sfx::MineSet, gain = 0.6f; return true;
        case ZoneKind::Charged: out = mm::Sfx::Thunder, gain = 0.6f; return true;
        case ZoneKind::Winch: out = mm::Sfx::MineSet, gain = 0.7f; return true;
        case ZoneKind::Storm: out = mm::Sfx::Thunder, gain = 0.8f; return true;
        case ZoneKind::Golem: out = mm::Sfx::BombFall, gain = 0.8f; return true;
        case ZoneKind::Rift: out = mm::Sfx::RiftTear, gain = 1.0f; return true;
        case ZoneKind::Fire: out = oneOfMany ? mm::Sfx::FireIgnite : mm::Sfx::MagmaOpen, gain = oneOfMany ? 0.25f : 0.8f; return true;
        case ZoneKind::Ice: out = mm::Sfx::IceGround, gain = oneOfMany ? 0.3f : 0.7f; return true;
        case ZoneKind::Wall: out = classOfAbility(def.id) == ClassId::Bollwerk ? mm::Sfx::SkGuard : mm::Sfx::IceWall, gain = 0.8f; return true;
        case ZoneKind::Clones: out = mm::Sfx::IceClone, gain = 0.8f; return true;
        case ZoneKind::Stillness: out = mm::Sfx::IceStill, gain = 1.0f; return true;
        case ZoneKind::Miasma: out = mm::Sfx::NatureBurst, gain = 0.45f; return true;
        case ZoneKind::Steam: out = mm::Sfx::SteamCloud, gain = 0.8f; return true;
        case ZoneKind::Vortex: out = mm::Sfx::Suction, gain = 0.8f; return true;
        case ZoneKind::Blood: out = mm::Sfx::BloodPool, gain = 0.8f; return true;
        case ZoneKind::Sanctum: out = mm::Sfx::HolyGround, gain = 0.8f; return true;
        case ZoneKind::Judgement: return false;
        case ZoneKind::Medic: out = mm::Sfx::TechDrone, gain = 0.7f; return true;
        case ZoneKind::Coil: out = mm::Sfx::TechCharge, gain = 0.8f; return true;
        case ZoneKind::Mushroom: return false;
        default: out = zone.burn > 0 ? mm::Sfx::FireIgnite : def.impactSound, gain = zone.burn > 0 ? 0.7f : 0.35f; return true;
    }
}

/** Sound of an evolved effect (CombatEvent::Evolved) or of the late blast of its zone (CombatEvent::EchoBlast). */
inline bool evolvedSound(const SkillDef& def, int trigger, mm::Sfx& out, float& gain, bool blast = false) {
    if (trigger < 0 || trigger >= def.triggerCount) return false;
    const AbilityTrigger& t = def.triggers[size_t(trigger)];
    if (t.on == TriggerEvent::Flight) return false;
    gain = 0.5f;
    switch (t.effect) {
        case TriggerEffect::Burst:
            if (t.on == TriggerEvent::MarkBurst && classOfAbility(def.look) == ClassId::Ronin) out = mm::Sfx::SteamMarkBurst, gain = 0.8f;
            else if (t.on == TriggerEvent::FieldCollapsed) out = mm::Sfx::Thunder, gain = 1.0f;
            else out = blastSound(blastNature(def, t)), gain = t.on == TriggerEvent::Overheated ? 0.9f : 0.55f;
            return true;
        case TriggerEffect::Strike: out = mm::Sfx::ParryWave, gain = 1.0f; return t.on == TriggerEvent::Warded;
        case TriggerEffect::Mark: out = mm::Sfx::SteamMark, gain = 0.4f; return true;
        case TriggerEffect::Freeze: out = mm::Sfx::IceFreeze, gain = 0.9f; return t.radius > 0;
        case TriggerEffect::ShareArmor: out = mm::Sfx::SpiritArmor, gain = 0.6f; return true;
        case TriggerEffect::Decoy: out = mm::Sfx::IceClone, gain = 0.8f; return true;
        case TriggerEffect::Ignite: out = mm::Sfx::FireIgnite, gain = 0.35f; return true;
        case TriggerEffect::Consume: out = mm::Sfx::FireConsume, gain = 0.7f; return true;
        case TriggerEffect::Overheat: out = mm::Sfx::FireOverheat, gain = 0.6f; return true;
        case TriggerEffect::Drain: out = mm::Sfx::BloodDrain; return t.on != TriggerEvent::Hit;
        case TriggerEffect::Harvest: out = mm::Sfx::BloodBurst, gain = 0.8f; return true;
        case TriggerEffect::Pact:
        case TriggerEffect::BloodBond: out = mm::Sfx::BloodDrain, gain = 0.6f; return t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Grace: out = mm::Sfx::HolyBless, gain = 0.7f; return true;
        case TriggerEffect::Dazzle: out = mm::Sfx::HolyBless, gain = 0.35f; return true;
        case TriggerEffect::Overclock:
        case TriggerEffect::Nanites: out = mm::Sfx::TechCharge, gain = 0.45f; return t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Melt: out = blastNature(def, t) == BlastNature::Fire ? mm::Sfx::FireIgnite : blastSound(blastNature(def, t)), gain = 0.25f; return true;
        case TriggerEffect::Weaken: out = mm::Sfx::FoeSlam, gain = 0.5f; return true;
        case TriggerEffect::Bond:
        case TriggerEffect::Undying: out = mm::Sfx::SpiritArmor, gain = 0.5f; return t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Notch: out = mm::Sfx::HitBlade; return true;
        case TriggerEffect::Venom: out = mm::Sfx::NatureBurst, gain = 0.4f; return t.radius > 0;
        case TriggerEffect::Erupt: out = mm::Sfx::NatureBurst, gain = 0.8f; return true;
        case TriggerEffect::Gust: out = mm::Sfx::StormCut, gain = 0.3f; return t.on != TriggerEvent::Hit;
        case TriggerEffect::Sever: out = mm::Sfx::ShadowBurst, gain = 0.35f; return t.radius > 0;
        case TriggerEffect::Petal: out = mm::Sfx::NatureBurst, gain = 0.25f; return t.on != TriggerEvent::Pulse && t.on != TriggerEvent::Travel;
        case TriggerEffect::Scatter: out = mm::Sfx::NatureBurst, gain = 0.8f; return true;
        case TriggerEffect::Prey: out = mm::Sfx::StormCut, gain = 0.25f; return t.on != TriggerEvent::Hit && t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Toxin: out = mm::Sfx::NatureBurst, gain = 0.3f; return t.radius > 0;
        case TriggerEffect::Shake: out = mm::Sfx::ImpactQuake, gain = 0.35f; return t.amount > 0;
        case TriggerEffect::Shade: out = mm::Sfx::ShadowBurst, gain = 0.45f; return true;
        case TriggerEffect::Thread: out = mm::Sfx::IceFreeze, gain = 0.2f; return t.on != TriggerEvent::Pulse;
        case TriggerEffect::Tighten: out = mm::Sfx::IceShatter, gain = 0.8f; return true;
        case TriggerEffect::Kindle: out = mm::Sfx::FireIgnite, gain = 0.4f; return t.radius > 0;
        case TriggerEffect::Polarize: out = mm::Sfx::StormBurst, gain = 0.25f; return t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Current: out = mm::Sfx::Suction, gain = 0.45f; return true;
        case TriggerEffect::Thorns: out = mm::Sfx::NatureBurst, gain = 0.2f; return t.on != TriggerEvent::ZoneTick && t.on != TriggerEvent::Hit;
        case TriggerEffect::Bristle: out = mm::Sfx::NatureBurst, gain = 0.9f; return true;
        case TriggerEffect::Tide: out = mm::Sfx::Suction, gain = 0.45f; return t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Spore: out = mm::Sfx::NatureBurst, gain = 0.2f; return t.on != TriggerEvent::Hit && t.on != TriggerEvent::ZoneTick;
        case TriggerEffect::Spend: out = t.resource == Resource::Pressure ? mm::Sfx::SteamMarkBurst : t.resource == Resource::Gusts ? mm::Sfx::StormCut : mm::Sfx::NatureBurst, gain = 0.8f; return true;
        case TriggerEffect::Vent: out = mm::Sfx::SteamMarkBurst, gain = 0.95f; return true;
        case TriggerEffect::Chain:
            if (classOfAbility(def.look) == ClassId::Klinge) out = mm::Sfx::StormBurst, gain = 0.35f;
            else if (blastNature(def, t) == BlastNature::Tech) out = mm::Sfx::TechArc;
            else out = blast ? mm::Sfx::PoleClash : mm::Sfx::ZoneTick, gain = blast ? 0.8f : 0.5f;
            return true;
        case TriggerEffect::Volley: out = classOfAbility(def.look) == ClassId::Klinge ? mm::Sfx::BladeLaunch : mm::Sfx::RifleShot; return true;
        case TriggerEffect::Tether: out = mm::Sfx::LiveRope, gain = 0.7f; return true;
        case TriggerEffect::Swarm: out = mm::Sfx::DroneLaunch, gain = 0.8f; return true;
        case TriggerEffect::Deploy: out = mm::Sfx::MineSet, gain = 0.5f; return true;
        case TriggerEffect::Zone: return evolvedZoneSound(def, t, blast, out, gain);
        default: return false;
    }
}

/** Sound of a healer's picture on a body; false for the ones that stay quiet or belong to somebody else. */
inline bool remedySound(BodyFlourish kind, mm::Sfx& out) {
    switch (kind) {
        case BodyFlourish::Saved: out = mm::Sfx::HolySaved; return true;
        case BodyFlourish::WoundTorn: out = mm::Sfx::BloodBurst; return true;
        case BodyFlourish::BloodPaid:
        case BodyFlourish::LifeFlow: out = mm::Sfx::BloodDrain; return true;
        case BodyFlourish::CoilArc: out = mm::Sfx::TechArc; return true;
        case BodyFlourish::MendBeam:
        case BodyFlourish::NaniteHop: out = mm::Sfx::TechCharge; return true;
        case BodyFlourish::TideReturned: out = mm::Sfx::Suction; return true;
        case BodyFlourish::SporeJump:
        case BodyFlourish::MushroomEaten: out = mm::Sfx::NatureBurst; return true;
        case BodyFlourish::Zephyr: out = mm::Sfx::StormCut; return true;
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
inline AttackMove basicMove(AttackStyle style, int step, int form) { return basicAttack(style, form).at(step).move; }

inline bool isFinalBlow(AttackStyle style, int step, int form) { return step == int(basicAttack(style, form).steps) - 1; }

inline SwingCue swingCue(AttackStyle style, int step, int form = PLAIN_FORM) {
    constexpr float SHOVE_PITCH = 0.8f, GREAT_BLADE_PITCH = 0.82f;
    const AttackMove move = basicMove(style, step, form);
    SwingCue c;
    if (style == AttackStyle::Rifle) {
        c.sfx = mm::Sfx::RifleVent, c.gain = 0.55f, c.silent = move != AttackMove::Vent;
        return c;
    }
    if (leadsWithShield(move)) {
        c.sfx = mm::Sfx::SwingCleaver, c.pitch = SHOVE_PITCH, c.gain = 0.7f;
        return c;
    }
    switch (style) {
        case AttackStyle::SabreShield: c.sfx = mm::Sfx::SwingSabre; break;
        case AttackStyle::LanternStaff: c.sfx = mm::Sfx::SwingStaff, c.gain = 0.75f; break;
        case AttackStyle::DualCleaver:
            if (strikesWithBoth(move)) c.sfx = mm::Sfx::CleaverFinisher, c.gain = 0.85f;
            else c.sfx = mm::Sfx::SwingCleaver, c.side = strikesWithLeft(move) ? -1.0f : 1.0f;
            break;
        case AttackStyle::GreatKatana: c.sfx = isFinalBlow(style, step, form) ? mm::Sfx::CleaverFinisher : mm::Sfx::SwingSabre, c.pitch = GREAT_BLADE_PITCH, c.gain = 0.85f; break;
        default: c.sfx = mm::Sfx(int(mm::Sfx::Swing1) + std::clamp(step, 0, 2)); break;
    }
    return c;
}

enum class HitCue { Material, ShieldBash, MaterialPlusSecondChop };
inline HitCue hitCue(AttackStyle style, int step, int form = PLAIN_FORM) {
    const AttackMove move = basicMove(style, step, form);
    if (leadsWithShield(move)) return HitCue::ShieldBash;
    if (style == AttackStyle::DualCleaver && strikesWithBoth(move)) return HitCue::MaterialPlusSecondChop;
    return HitCue::Material;
}

inline bool cutsWithBlade(AttackStyle style, int step, int form = PLAIN_FORM) {
    if (style == AttackStyle::LanternStaff || style == AttackStyle::Rifle) return false;
    return !leadsWithShield(basicMove(style, step, form));
}

struct StruckBody {
    BodyMaterial material = BodyMaterial::Flesh;
    bool guarded = false;
    float scale = 1;
};

inline mm::Sfx materialHit(const StruckBody& body, bool blade) {
    if (body.guarded) return mm::Sfx::HitMetal;
    switch (body.material) {
        case BodyMaterial::Plate: return mm::Sfx::HitMetal;
        case BodyMaterial::Machine: return mm::Sfx::HitAutomaton;
        case BodyMaterial::Wood: return mm::Sfx::HitWood;
        case BodyMaterial::Plant: return mm::Sfx::HitPlant;
        case BodyMaterial::Stone: return mm::Sfx::HitStone;
        case BodyMaterial::Spirit: return mm::Sfx::HitSpirit;
        case BodyMaterial::Hull: return mm::Sfx::HitHull;
        case BodyMaterial::Flesh: break;
    }
    return blade ? mm::Sfx::HitBlade : mm::Sfx::HitFlesh;
}

/** Bigger bodies answer deeper. */
inline float hitPitch(float scale) { return std::clamp(1.2f - 0.2f * scale, 0.72f, 1.08f); }

struct WallCue {
    mm::Sfx sfx = mm::Sfx::HitStone;
    float gain = 0.75f;
    bool ricochet = false;
};
/** What a wall, prop or the ground answers to a shot or to a blow that meets nobody. */
inline WallCue wallHit(FloorKind struck, bool shot) {
    switch (struck) {
        case FloorKind::Metal: return shot ? WallCue{mm::Sfx::Ricochet, 0.7f} : WallCue{mm::Sfx::HitMetal, 0.7f};
        case FloorKind::Wood: return {mm::Sfx::HitWood, 0.8f};
        case FloorKind::Glass: return {mm::Sfx::HitGlass, 0.7f};
        case FloorKind::Grass:
        case FloorKind::Dirt: return {mm::Sfx::HitEarth, 0.7f};
        case FloorKind::Water: return {mm::Sfx::StepWater, 0.7f};
        case FloorKind::Stone:
        case FloorKind::Unknown: break;
    }
    return {mm::Sfx::HitStone, 0.75f, shot};
}

inline mm::Sfx stepSound(FloorKind floor, FloorKind usual) {
    switch (floor == FloorKind::Unknown ? usual : floor) {
        case FloorKind::Metal: return mm::Sfx::StepGrate;
        case FloorKind::Wood: return mm::Sfx::StepWood;
        case FloorKind::Dirt: return mm::Sfx::StepDirt;
        case FloorKind::Water: return mm::Sfx::StepWater;
        case FloorKind::Glass:
        case FloorKind::Stone: return mm::Sfx::StepCobble;
        default: return mm::Sfx::StepGrass;
    }
}

inline bool enemyWarning(EnemyAbilityKind kind, mm::Sfx& out) {
    switch (kind) {
        case EnemyAbilityKind::Area: out = mm::Sfx::TelegraphWarn; return true;
        case EnemyAbilityKind::Charge: out = mm::Sfx::WarnCharge; return true;
        case EnemyAbilityKind::Leap:
        case EnemyAbilityKind::Vault: out = mm::Sfx::WarnLeap; return true;
        case EnemyAbilityKind::Trap: out = mm::Sfx::WarnTrap; return true;
        case EnemyAbilityKind::Blink:
        case EnemyAbilityKind::Rewind: out = mm::Sfx::WarnBlink; return true;
        case EnemyAbilityKind::Summon:
        case EnemyAbilityKind::Airdrop: out = mm::Sfx::WarnSummon; return true;
        case EnemyAbilityKind::Lob:
        case EnemyAbilityKind::Barrage: out = mm::Sfx::WarnBarrage; return true;
        case EnemyAbilityKind::Rally: out = mm::Sfx::WarnRally; return true;
        case EnemyAbilityKind::Mend: out = mm::Sfx::WarnMend; return true;
        case EnemyAbilityKind::Strike:
        case EnemyAbilityKind::Throw: return false;
    }
    return false;
}

inline mm::Sfx enemyLanding(EnemyAbilityKind kind) {
    switch (kind) {
        case EnemyAbilityKind::Blink:
        case EnemyAbilityKind::Rewind: return mm::Sfx::FoeBlink;
        case EnemyAbilityKind::Lob:
        case EnemyAbilityKind::Barrage: return mm::Sfx::GrenadeBlast;
        default: return mm::Sfx::FoeSlam;
    }
}

struct RewardCue {
    mm::Sfx sfx = mm::Sfx::Coins;
    float gain = 1;
};
inline bool rewardCue(RewardNotice::Kind kind, RewardCue& out) {
    switch (kind) {
        case RewardNotice::Coins: out = {mm::Sfx::Coins, 0.7f}; return true;
        case RewardNotice::Item:
        case RewardNotice::Material: out = {mm::Sfx::ItemGained, 0.7f}; return true;
        case RewardNotice::Legendary: out = {mm::Sfx::LegendaryFound, 0.75f}; return true;
        case RewardNotice::LevelUp: out = {mm::Sfx::LevelUp, 0.7f}; return true;
        case RewardNotice::QuestStarted: out = {mm::Sfx::QuestStarted, 0.85f}; return true;
        case RewardNotice::QuestDone:
        case RewardNotice::EventDone:
        case RewardNotice::DistrictWon: out = {mm::Sfx::QuestDone, 0.55f}; return true;
        case RewardNotice::EventStarted: out = {mm::Sfx::EventStarted, 0.6f}; return true;
        case RewardNotice::EventFailed:
        case RewardNotice::DistrictLost: out = {mm::Sfx::EventFailed, 0.6f}; return true;
        case RewardNotice::Experience:
        case RewardNotice::QuestProgress: return false;
    }
    return false;
}

/** What is heard when a titan's knees hit the ground, it gets up again, or a task against it is decided. */
inline std::vector<mm::Sfx> titanEventSounds(const TitanMoment& before, const TitanMoment& now) {
    std::vector<mm::Sfx> heard;
    if (!now.body || now.body != before.body || now.dying) return heard;
    if (now.kneeling && !before.kneeling) heard.push_back(mm::Sfx::TitanKneel);
    if (before.kneeling && !now.kneeling) heard.push_back(mm::Sfx::TitanRise);
    if (now.trialResult == before.trialResult) return heard;
    if (now.trialResult == TitanTrial::HeroesPrevailed) heard.push_back(mm::Sfx::TrialSuccess);
    if (now.trialResult == TitanTrial::HeroesFailed) heard.push_back(mm::Sfx::TrialFailure);
    return heard;
}

/** How far a blow pushes music and ambience back. */
inline float blowDuck(bool critical, bool kill) { return critical ? 0.55f : kill ? 0.4f : 0.0f; }

inline mm::Sfx heroVoice(Sex sex, HeroVoice moment) {
    const mm::Sfx first = sex == Sex::Male ? mm::Sfx::VoiceMaleEffort : mm::Sfx::VoiceFemaleEffort;
    return mm::Sfx(int(first) + int(moment));
}
inline float voicePitch(Species species) {
    switch (species) {
        case Species::Ratfolk: return 1.18f;
        case Species::Elf: return 1.05f;
        case Species::Dwarf: return 0.88f;
        case Species::Automaton: return 0.8f;
        default: return 1.0f;
    }
}

enum class FoeVoice : uint8_t { Attack, Pain, Death };
/** False for a faction without a voice of its own. */
inline bool foeVoice(const std::string& faction, FoeVoice moment, mm::Sfx& out) {
    static constexpr const char* FACTIONS[] = {"ashcoil", "blacksteam", "chronophage", "mirebound", "rustjack", "skybrass"};
    constexpr int MOMENTS = 3;
    for (int k = 0; k < int(std::size(FACTIONS)); ++k)
        if (faction == FACTIONS[k]) {
            out = mm::Sfx(int(mm::Sfx::FoeAshAttack) + k * MOMENTS + int(moment));
            return true;
        }
    return false;
}
inline float foeVoicePitch(EnemyRank rank) {
    switch (rank) {
        case EnemyRank::Common: return 1.06f;
        case EnemyRank::Specialist: return 1.0f;
        case EnemyRank::Elite: return 0.88f;
        case EnemyRank::Boss: return 0.76f;
    }
    return 1.0f;
}

/** Keeps a throat from speaking twice at once: one voice per actor every few moments. */
class VoiceGate {
public:
    void update(float dt) {
        for (Breath& b : breaths_) b.left -= dt;
        std::erase_if(breaths_, [](const Breath& b) { return b.left <= 0; });
    }
    bool speak(int actor, float seconds) {
        if (std::any_of(breaths_.begin(), breaths_.end(), [&](const Breath& b) { return b.actor == actor; })) return false;
        breaths_.push_back({actor, seconds});
        return true;
    }
    void hush(int actor) {
        std::erase_if(breaths_, [&](const Breath& b) { return b.actor == actor; });
    }

private:
    struct Breath {
        int actor = 0;
        float left = 0;
    };
    std::vector<Breath> breaths_;
};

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
        float left = 0;
        std::optional<EnemyAbilityKind> ability;
        uint32_t voice = 0;  // what onStart returned (e.g. a fuse loop to stop)
        bool seen = false;
        bool interrupted() const { return left > INTERRUPTED_FROM_SECONDS; }
    };
    static constexpr float INTERRUPTED_FROM_SECONDS = 0.25f;
    /** onStart(const Telegraph&) -> uint32_t voice; onEnd(const Item&). */
    template <class OnStart, class OnEnd>
    void update(const std::vector<Telegraph>& now, OnStart&& onStart, OnEnd&& onEnd) {
        update(now, onStart, onEnd, [](const Telegraph&) { return std::optional<EnemyAbilityKind>(); });
    }
    template <class OnStart, class OnEnd, class AbilityBehind>
    void update(const std::vector<Telegraph>& now, OnStart&& onStart, OnEnd&& onEnd, AbilityBehind&& abilityBehind) {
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
                match->left = t.windup - t.time;
                continue;
            }
            Item it{t.owner, t.center, t.shape, t.from, t.heal, t.tick > 0, t.windup - t.time, abilityBehind(t), 0, true};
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
