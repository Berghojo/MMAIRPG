#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace game {

/** Class skills on the keys 1-5. */
constexpr int SKILL_SLOTS = 5;
/** A Dash arrival cone this wide hits all round. */
constexpr float FULL_CIRCLE_CONE = 3.14159265f;

/** Playable classes. Each one fills a party role through its five class skills (docs/class_concepts.md). */
enum class ClassId : uint8_t { Bollwerk, Feldscher, Klinge, Schuetze, Count };
enum class PartyRole : uint8_t { Tank, Healer, Damage };

/**
 * How a skill acts. Every skill goes where its caster aims (no target is ever required): it either leaves the hand as
 * a projectile or moves the caster with damage attached (docs/class_concepts.md).
 */
enum class SkillEffect : uint8_t {
    Shot,      // `count` projectiles in a fan of `spread` radians along the aim; `radius` > 0 bursts on the first body or
               // at the end of `range` (allies healed, enemies hurt), else only the body hit is affected
    Lob,       // thrown to the aim point (at most `range` away), lands after `windup`: a burst in `radius`, or with
               // `duration` > 0 a zone that heals allies / hurts enemies every half second
    Dash,      // moves the caster `dash` metres along the aim: enemies within `pathWidth` of the path are hit once on
               // the way, then the arrival hit (`radius`, cone of `halfAngle`) and the ally effects within `allyRadius`
    BackJump,  // jumps `dash` metres back (away from the nearest enemy) while firing `count` shots the other way
};

enum class SkillAnim : uint8_t {
    None,
    ShieldRam,
    VentSlam,
    AnchorHaul,
    ShieldEdgeChop,
    IronRescue,
    TinctureFlick,
    MistPlant,
    ValveBurst,
    VialThrow,
    LanternFlash,
    HookLeap,
    SpinCleave,
    AxeThrow,
    BloodLetting,
    ButcherChop,
    HipFan,
    GrenadeLob,
    RecoilJump,
    ScopeShot,
    SlugBlast,
    Count,
    EnemyAlert,
    EnemySpawn,
    ClawSwipe,
    Pounce,
    ScrapToss,
    SignalLob,
    TrapPlant,
    HeavySwing,
    BoilerSlam,
    SteamCharge,
    SteamVent,
    PistonRoar,
    CannonVolley,
    ScrapMagnet,
    Overpressure,
    SporePuff,
    ReedLash,
    EyeBolt,
    RootDrink,
    GauntletSweep,
    LanternRain,
    RootGrasp,
    FurnaceBreath,
    ForgeRain,
    Overheat,
    SwordCleave,
    HexCast,
    ShieldBash,
    WardRaise,
    StaffVerdict,
    BarrierBreak,
    RopeLash,
    HookThrow,
    Vault,
    WingDive,
    GliderCrash,
    PistonPunch,
    SignalCall,
    StaffSweep,
    Broadside,
    Blink,
    Rewind,
    HourStrike,
    VoidLance,
    Total
};

struct SkillDef {
    const char* name = "";  // German UI name
    const char* hint = "";  // one-line German description (group panel / README)
    SkillEffect effect = SkillEffect::Shot;
    bool aimAtAllies = false;  // aim assist looks for hurt allies instead of enemies (healing throws)
    float cooldown = 5;     // seconds: the only gate (skills cost no resource); with charges: the lockout between two uses
    int charges = 1;        // > 1: up to this many uses are stored; each comes back on its own after `recharge`
    float recharge = 0;     // charges > 1: seconds to regain one charge (one at a time), independent of `cooldown`
    float castTime = 0;
    float animTime = 0.6f;
    float dashTime = 0;
    bool roots = false;
    SkillAnim anim = SkillAnim::None;
    float range = 3;        // metres: projectile flight, lob distance, aim assist reach
    float radius = 0;       // Shot: burst radius; Lob: landing circle; Dash: arrival hit radius
    float halfAngle = FULL_CIRCLE_CONE;  // Dash: arrival hit cone half angle
    float pathWidth = 0;    // Dash: enemies this close to the path are hit on the way
    bool stopAtEnemy = false;  // Dash: ends in melee in front of the first enemy along the path
    float damage = 0, heal = 0, shield = 0;
    float dot = 0, dotTime = 0;        // bleed / acid on enemies hit: damage per second for dotTime seconds
    float regen = 0, regenTime = 0;    // heal over time on allies reached: per second for regenTime seconds
    float guard = 0, guardTime = 0;    // damage reduction 0..1: the caster (Dash) and the allies reached
    float allyRadius = 0;   // Dash: allies within this of the arrival get heal / shield / guard / regen
    float duration = 0;     // Lob: seconds the landed zone lasts (0 = one burst)
    float threat = 1;       // threat multiplier of the skill's damage on top of the class's
    float dash = 0;         // Dash / BackJump distance
    int count = 1;          // Shot / BackJump: projectiles
    float spread = 0;       // fan angle of several projectiles
    float speed = 34;       // projectile speed m/s
    bool pierce = false;    // Shot: flies on through every enemy it hits
    float windup = 0;       // Lob: flight seconds until it lands
    // control: never on bosses; brutes can be stunned and interrupted but not moved
    float stun = 0;         // seconds; > 0 also interrupts a wind-up (the telegraph is cancelled)
    float slow = 0, slowTime = 0;  // movement x(1 - slow) for slowTime seconds
    float knockback = 0;    // metres the hit pushes the enemy away from the caster
    float pull = 0;         // Shot: metres the first enemy hit is dragged towards the caster
    float taunt = 0;        // seconds every enemy hit attacks only the caster
    float consume = 0;      // multiplier of the target's remaining bleed that lands at once (and ends it)
    float leech = 0;        // fraction of the damage dealt healed on the caster
    float execute = 0, threshold = 0;  // damage x(1 + execute) on enemies below `threshold` health
    float revive = 0;       // Lob: fallen allies in the circle stand up with this health fraction
    float refund = 0;       // Dash: seconds taken off the cooldown when the arrival hits something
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
    std::array<SkillDef, SKILL_SLOTS> skills;
    AttackStyle attackStyle = AttackStyle::Sword;  // the basic attack (basicAttack(attackStyle))
};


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
