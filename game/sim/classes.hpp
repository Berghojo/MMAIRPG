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

/**
 * The animation of a class skill (SIM -> ANIM, one per skill; character.cpp poses it, skill_anim.cpp keys it).
 * Its timing comes from the SkillDef: the effect lands at castTime (the release frame), a movement skill travels
 * for dashTime after it, and the whole animation lasts animTime.
 */
enum class SkillAnim : uint8_t {
    None,
    HornBlast,      // Kesselpfeife: inhale, raise the brass horn, blow with the chest out
    ShieldPlant,    // Dampfschild: shield lifted, planted forward, braced low
    ShieldRam,      // Kolbenramme: crouch, shield-first charge, impact recoil
    VentSlam,       // Ueberdruckventil: rise, slam the fist down, vent burst stance
    TinctureFlick,  // Heiltinktur: a quick backhand flick of the tincture towards the ally
    MistPlant,      // Heilnebel: raise the lantern staff, plant it into the ground
    KneelTreat,     // Notventil: drop to one knee, reach and inject, rise
    VialThrow,      // Saeurephiole: overhand throw with the free hand
    HookLeap,       // Hakensprung: crouch, leap arc with both cleavers raised, landing strike
    SpinCleave,     // Kreiselhieb: full-body spin, both cleavers out
    SawSlash,       // Saegezahn: heavy diagonal slash that saws on through
    PowerUp,        // Ueberdruck: cleavers crossed, scraped apart, chest out
    AimedShot,      // Dampfbuechse: shoulder, aim, recoil kick, vent
    HipFan,         // Schrotfaecher: hip-fire sweep across the arc
    GrenadeLob,     // Druckgranate: pull the pin, overhand lob
    RecoilJump,     // Rueckstoss: fire, thrown backwards by the recoil, landing crouch
    Count
};

struct SkillDef {
    const char* name = "";  // German UI name
    const char* hint = "";  // one-line German description (group panel / README)
    SkillEffect effect = SkillEffect::Spin;
    SkillTarget target = SkillTarget::Self;
    float cooldown = 5;     // seconds: the only gate (skills cost no resource)
    float castTime = 0;     // seconds from the key press to the release frame of the animation, where the effect lands
    float animTime = 0.6f;  // seconds of the whole skill animation (follow-through and recovery after the release)
    float dashTime = 0;     // Charge / Leap / BackJump: seconds the dash travels after the release
    bool roots = false;     // the caster stands still for the whole animation (leap, charge, kneeling heal);
                            // everything else is cast on the move (the legs keep running, the upper body acts)
    SkillAnim anim = SkillAnim::None;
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

/** How a class's basic attack (left mouse) looks and works. Sword = the classic 3-hit combo of enemies, guards and
 *  anyone without a party class (those keep their old timings in character.cpp / world_sim.cpp). */
enum class AttackStyle : uint8_t { SabreShield, LanternStaff, DualCleaver, Rifle, Sword };

/** One step of a basic attack. The step's melee hit (or the rifle's shot) happens in [windup, windup + active). */
struct AttackStep {
    float windup = 0.2f, active = 0.1f, recovery = 0.3f;  // seconds
    float damage = 10;     // before the class damage / gear / buff multiplier (outgoing)
    float range = 2.3f;    // metres: melee reach, or projectile range
    float arc = 1.25f;     // half angle (radians) of the melee cone
    float knockback = 0;   // metres the hit pushes enemies back (not brutes or the boss)
    float threat = 1;      // threat multiplier on top of the class's
    bool stagger = true;   // the hit can make the target flinch
    float heal = 0;        // LanternStaff "Funkenglut": heals the lowest ally in range once per hitting step
    float duration() const { return windup + active + recovery; }
};

/** A class's basic attack: `steps` steps that chain while attack is pressed inside the combo window, then wrap. */
struct BasicAttack {
    AttackStyle style = AttackStyle::Sword;
    uint8_t steps = 3;
    std::array<AttackStep, 4> step{};
    bool projectile = false;   // Rifle: step 0 fires one Projectile, step[1] is the steam vent (not part of the cycle)
    float comboWindow = 0.35f; // fraction of a step after which a press queues the next step
    float projectileSpeed = 42;
    int heatShots = 6;         // Rifle: every heatShots-th shot is followed by the vent step
    float sparkRange = 14;     // LanternStaff: metres around the healer in which the spark finds an ally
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
    AttackStyle attackStyle = AttackStyle::Sword;  // the basic attack (basicAttack(attackStyle))
};

constexpr int SKILL_SLOTS = 4;

const ClassDef& classDef(ClassId c);
/** The basic attack definition of a style (Sword: the classic combo, for reference and animation timing). */
const BasicAttack& basicAttack(AttackStyle s);
/** Seconds of one step of a basic attack (Rifle step 1 = the vent). Pure: the animation calls it for Attack1..3. */
float attackStepDuration(AttackStyle style, int step);
/** Timing of a skill animation, from the one skill that uses it (all zero for SkillAnim::None). */
struct SkillAnimTiming {
    float release = 0;  // s: the effect lands (castTime)
    float dash = 0;     // s: travel after the release (movement skills)
    float length = 0;   // s: whole animation
    bool roots = false;
    float impact() const { return release + dash; }  // movement skills: the landing / ram contact
};
const SkillAnimTiming& skillAnimTiming(SkillAnim a);
const char* skillAnimName(SkillAnim a);
const char* roleName(PartyRole r);
/** "bollwerk", "Feldscher", ... (case-insensitive, "schuetze"/"schutze" both accepted); false if unknown. */
bool parseClass(const std::string& s, ClassId& out);

}  // namespace game
