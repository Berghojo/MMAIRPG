#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace game {

/** Playable classes. Each one fills a party role through its eight class skills (docs/class_concepts.md). */
enum class ClassId : uint8_t { Bollwerk, Feldscher, Klinge, Schuetze, Count };
enum class PartyRole : uint8_t { Tank, Healer, Damage };

/** Who a skill picks when it is used ("smart target": the player never has to click a frame). */
enum class SkillTarget : uint8_t {
    Self,         // the caster
    Enemy,        // the intent's target if hostile and in range, else the nearest enemy in front, else the nearest
    LowestAlly,   // the party member (caster included) in range with the lowest health fraction
    GroundEnemy,  // a spot on the ground: at the enemy target, or `range` ahead when there is none
    DeadAlly,     // the nearest fallen party member in range (no cast without one)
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
    // ---- slots 5-8 (docs/class_concepts.md). Shot, Guard and Heal above also take the control / aura fields.
    Pull,         // drags the target `dash` metres towards the caster (stops in melee), `damage` + `threat`
    Stun,         // `radius` 0: the target in `range`; else every enemy within `radius`: interrupt + `stun` s
    Intercept,    // dash to an ally (LowestAlly, others first): `shield` for `duration` on it, enemies within
                  // `radius` of the arrival are taunted for `taunt` s
    Regen,        // heal over time on the target: `heal` per second for `duration`
    Revive,       // a fallen ally stands up with `power` of its health
    Consume,      // the target's remaining bleed lands at once x`power`, plus `damage`; `leech` of it heals
    Execute,      // single hit `damage`, x(1 + `power`) below `threshold` health
    Barrage,      // a ground circle hurting enemies `dot` per second for `duration` (ticks every 0.5 s)
    ThreatDrop,   // the caster's threat on every enemy x(1 - `power`)
};

enum class SkillAnim : uint8_t {
    None,
    HornBlast,
    ShieldPlant,
    ShieldRam,
    VentSlam,
    AnchorHaul,
    ShieldEdgeChop,
    SteamWall,
    IronRescue,
    TinctureFlick,
    MistPlant,
    ValveBurst,
    VialThrow,
    SalveToss,
    BellRing,
    LanternFlash,
    KneelRevive,
    HookLeap,
    SpinCleave,
    SawSlash,
    PowerUp,
    AxeThrow,
    PommelStrike,
    BloodLetting,
    ButcherChop,
    AimedShot,
    HipFan,
    GrenadeLob,
    RecoilJump,
    ScopeShot,
    SlugBlast,
    MortarPlant,
    SmokePot,
    Count
};

struct SkillDef {
    const char* name = "";  // German UI name
    const char* hint = "";  // one-line German description (group panel / README)
    SkillEffect effect = SkillEffect::Spin;
    SkillTarget target = SkillTarget::Self;
    float cooldown = 5;     // seconds: the only gate (skills cost no resource); with charges: the lockout between two uses
    int charges = 1;        // > 1: up to this many uses are stored; each comes back on its own after `recharge`
    float recharge = 0;     // charges > 1: seconds to regain one charge (one at a time), independent of `cooldown`
    float castTime = 0;
    float animTime = 0.6f;
    float dashTime = 0;
    bool roots = false;
    SkillAnim anim = SkillAnim::None;
    float range = 3;        // metres (target pick, dash length cap, projectile range)
    float radius = 0;       // circle / cone radius of the effect; Guard / Heal: > 0 = every party member within it
    float halfAngle = 0.9f; // cone half angle (Charge, Bleed hit)
    float damage = 0, heal = 0, shield = 0, dot = 0;
    float power = 0;        // Guard: damage reduction 0..1; Empower: extra damage fraction; Revive: health fraction;
                            // Consume: bleed multiplier; Execute: bonus fraction; ThreatDrop: share shed
    float duration = 0;     // buff / taunt / dot / heal area / regen / barrage seconds
    float threat = 1;       // threat multiplier of the skill's damage on top of the class's
    float dash = 0;         // Charge / Leap / BackJump distance
    int count = 1;          // Shot: projectiles
    float spread = 0;       // Shot: fan angle
    float windup = 0;       // Grenade: telegraph seconds on the ground
    float speed = 34;       // Shot: projectile speed m/s
    // control (Shot, Stun): never on bosses; brutes can be stunned and interrupted but not moved
    float stun = 0;         // seconds; > 0 also interrupts a wind-up (the telegraph is cancelled)
    float slow = 0, slowTime = 0;  // movement x(1 - slow) for slowTime seconds
    float knockback = 0;    // metres the hit pushes the enemy away from the caster
    float taunt = 0;        // Intercept: taunt seconds on arrival
    float leech = 0;        // Consume: fraction of the damage healed on the caster
    float threshold = 0;    // Execute: health fraction below which the bonus applies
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
    std::array<SkillDef, 8> skills;  // keys 1-8: 0-3 the core kit, 4-7 control, group play and payoffs
    AttackStyle attackStyle = AttackStyle::Sword;  // the basic attack (basicAttack(attackStyle))
};

constexpr int SKILL_SLOTS = 8;

const ClassDef& classDef(ClassId c);
/** The basic attack definition of a style (Sword: the classic combo, for reference and animation timing). */
const BasicAttack& basicAttack(AttackStyle s);
/** Seconds of one step of a basic attack (Rifle step 1 = the vent). Pure: the animation calls it for Attack1..3. */
float attackStepDuration(AttackStyle style, int step);
struct SkillAnimTiming {
    float release = 0;
    float dash = 0;
    float length = 0;
    bool roots = false;
    float impact() const { return release + dash; }
};
const SkillAnimTiming& skillAnimTiming(SkillAnim a);
const char* skillAnimName(SkillAnim a);
const char* roleName(PartyRole r);
/** "bollwerk", "Feldscher", ... (case-insensitive, "schuetze"/"schutze" both accepted); false if unknown. */
bool parseClass(const std::string& s, ClassId& out);

}  // namespace game
