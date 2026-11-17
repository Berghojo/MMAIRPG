#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace game {

/** Playable classes. Each one fills a party role through its four class skills. */
enum class ClassId : uint8_t { Bollwerk, Feldscher, Klinge, Schuetze, Count };
enum class PartyRole : uint8_t { Tank, Healer, Damage };

/** Who a skill picks when it is used ("smart target": the player never has to click a frame). */
enum class SkillTarget : uint8_t {
    Self,         // the caster
    Enemy,        // the intent's target if hostile and in range, else the nearest enemy in front, else the nearest
    LowestAlly,   // the party member (caster included) in range with the lowest health fraction
    GroundEnemy,  // a spot on the ground: at the enemy target, or `range` ahead when there is none
};

/** What a skill does when it resolves. The numbers live in SkillDef; skills.cpp interprets them. */
enum class SkillEffect : uint8_t {
    Taunt,        // forces the target onto the caster for `duration`, puts the caster on top of its threat
    Guard,        // damage reduction `power` (0..1) for `duration`, plus a `shield` absorb
    Charge,       // dash `dash` metres forward, then a frontal cone hit with knock-back
    Vent,         // instant circle around the caster: damage + `threat` multiplier on every enemy hit
    Heal,         // instant heal (`heal`) on the target, plus an optional `shield`
    HealArea,     // a lasting ground circle that heals allies inside every tick (heal per second)
    Shot,         // one projectile per `count` in a fan of `spread` radians, `damage` each
    Leap,         // dash `dash` metres to the target (stops in melee), hits it on arrival
    Spin,         // instant circle around the caster
    Bleed,        // frontal melee hit + damage over time (`dot` per second for `duration`)
    Empower,      // outgoing damage x(1 + power) for `duration`
    Grenade,      // a telegraphed ground circle that explodes after `windup`
    BackJump,     // dash `dash` metres backwards (away from where the caster faces)
};

struct SkillDef {
    const char* name = "";  // German UI name
    const char* hint = "";  // one-line German description (group panel / README)
    SkillEffect effect = SkillEffect::Spin;
    SkillTarget target = SkillTarget::Self;
    float cooldown = 5;     // seconds
    float cost = 10;        // Dampfdruck
    float castTime = 0;     // 0 = instant; otherwise the effect lands at the end of the cast
    bool roots = false;     // the caster stands still while casting (most skills are cast on the move)
    float range = 3;        // metres (target pick, dash length cap, projectile range)
    float radius = 0;       // circle / cone radius of the effect
    float halfAngle = 0.9f; // cone half angle (Charge, Bleed hit)
    float damage = 0, heal = 0, shield = 0, dot = 0;
    float power = 0;        // Guard: damage reduction 0..1; Empower: extra damage fraction
    float duration = 0;     // buff / taunt / dot / heal area seconds
    float threat = 1;       // threat multiplier of the skill's damage on top of the class's
    float dash = 0;         // Charge / Leap / BackJump distance
    int count = 1;          // Shot: projectiles
    float spread = 0;       // Shot: fan angle
    float windup = 0;       // Grenade: telegraph seconds on the ground
};

struct ClassDef {
    const char* name;     // German UI name ("Bollwerk")
    const char* roleName; // German role ("Verteidiger")
    PartyRole role;
    float maxHp;
    float damage;         // basic-attack and skill damage multiplier
    float threat;         // threat multiplier of everything the class does (the tank's passive)
    float preferredRange; // where bots of this class like to stand from their target
    std::array<SkillDef, 4> skills;
};

constexpr int SKILL_SLOTS = 4;
constexpr float MAX_PRESSURE = 100;      // Dampfdruck
constexpr float PRESSURE_REGEN = 12;     // per second

const ClassDef& classDef(ClassId c);
const char* roleName(PartyRole r);
/** "bollwerk", "Feldscher", ... (case-insensitive, "schuetze"/"schutze" both accepted); false if unknown. */
bool parseClass(const std::string& s, ClassId& out);

}  // namespace game
