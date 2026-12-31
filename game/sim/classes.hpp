#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "game/sim/ability.hpp"
#include "game/sim/attack_moves.hpp"

namespace game {

/** Class skills on the keys 1-5. */
constexpr int SKILL_SLOTS = 5;

/** Playable classes. Each one fills a party role through its five class skills (docs/class_concepts.md). */
enum class ClassId : uint8_t { Bollwerk, Feldscher, Klinge, Schuetze, Ronin, Count };
enum class PartyRole : uint8_t { Tank, Healer, Damage };

/** How a class's basic attack (left mouse) looks and works. Sword = the classic 3-hit combo of enemies, guards and
 *  anyone without a party class (those keep their old timings in character.cpp / world_sim.cpp). */
enum class AttackStyle : uint8_t { SabreShield, LanternStaff, DualCleaver, Rifle, GreatKatana, Sword };

/** One step of a basic attack. The step's melee hit (or the rifle's shot) happens in [windup, windup + active). */
struct AttackStep {
    float windup = 0.2f, active = 0.1f, recovery = 0.3f;  // seconds
    float damage = 10;     // before the class damage / gear / buff multiplier (outgoing)
    float range = 2.3f;    // metres: melee reach, or projectile range
    float arc = 1.25f;     // half angle (radians) of the melee cone
    float knockback = 0;   // metres the hit pushes enemies back (not brutes or the boss)
    float threat = 1;      // threat multiplier on top of the class's
    bool stagger = true;   // the hit can make the target flinch
    float waveRange = 0;   // metres the cut flies on as a blade wave, 0 = melee only
    float waveWidth = 0;   // half its width
    float heal = 0;        // LanternStaff "Funkenglut": heals the lowest ally in range once per hitting step
    int notches = 0;
    AttackMove move = AttackMove::None;
    float advance = 0;     // metres the blow carries whoever strikes it from the spot
    int pellets = 1;       // Rifle: shots side by side, `spread` radians between them
    float spread = 0;
    float homing = 0;
    int pierces = 0;
    AbilityId carrier = AbilityId::None;  // holds the triggers of the step like an ability of its own
    float duration() const { return windup + active + recovery; }
};

constexpr int RIFLE_SHOT = 0, RIFLE_VENT = 1, RIFLE_LAST_SHOT = 2;

/** A class's basic attack: `steps` steps that chain while attack is pressed inside the combo window, then wrap. */
struct BasicAttack {
    AttackStyle style = AttackStyle::Sword;
    uint8_t steps = 3;
    std::array<AttackStep, 4> step{};
    bool projectile = false;   // Rifle: step 0 fires one Projectile, step[1] is the steam vent (not part of the cycle)
    float projectileSpeed = 42;
    bool sendsWaves() const { return step[0].waveRange > 0; }
    float reach() const { return sendsWaves() ? step[0].waveRange : step[0].range; }
    int heatShots = 6;         // Rifle: every heatShots-th shot is followed by the vent step
    float sparkRange = 14;     // LanternStaff: metres around the healer in which the spark finds an ally
    std::string name, text;
    const AttackStep& at(int index) const { return step[size_t(std::clamp(index, 0, int(step.size()) - 1))]; }
    bool lastBeforeCooling() const { return projectile && step[RIFLE_LAST_SHOT].move != AttackMove::None; }
};
/** Forms of a basic attack: 0 = the plain one of the class, 1.. = the one of path `form - 1` (assets/abilities/attacks.json). */
constexpr int PLAIN_FORM = 0;
constexpr int ATTACK_FORMS = 1 + EVOLUTION_DIRECTIONS;
/** Triggers of basic attacks speak from a slot behind those of the abilities. */
constexpr int BASIC_SLOT = SKILL_SLOTS;

/** The five base abilities of a class, in slot order: a view on the ability library. */
class SkillSet {
public:
    class Iterator {
    public:
        using iterator_category = std::input_iterator_tag;
        using value_type = SkillDef;
        using difference_type = std::ptrdiff_t;
        using pointer = const SkillDef*;
        using reference = const SkillDef&;
        explicit Iterator(const SkillDef* const* at) : at_(at) {}
        const SkillDef& operator*() const { return **at_; }
        Iterator& operator++() {
            ++at_;
            return *this;
        }
        Iterator operator++(int) {
            const Iterator before = *this;
            ++at_;
            return before;
        }
        bool operator==(const Iterator& other) const { return at_ == other.at_; }
        bool operator!=(const Iterator& other) const { return at_ != other.at_; }

    private:
        const SkillDef* const* at_;
    };
    const SkillDef& operator[](size_t slot) const { return *skills_[slot]; }
    size_t size() const { return skills_.size(); }
    Iterator begin() const { return Iterator(skills_.data()); }
    Iterator end() const { return Iterator(skills_.data() + skills_.size()); }
    void set(size_t slot, const SkillDef& skill) { skills_[slot] = &skill; }

private:
    std::array<const SkillDef*, SKILL_SLOTS> skills_{};
};

struct ClassDef {
    const char* name;     // German UI name ("Bollwerk")
    const char* roleName; // German role ("Verteidiger")
    PartyRole role;
    float maxHp;
    float damage;         // basic-attack and skill damage multiplier
    float threat;         // threat multiplier of everything the class does (the tank's passive)
    float preferredRange; // where bots of this class like to stand from their target
    float armor;          // hits are multiplied by armorFactor(armor)
    float critChance;     // 0..1 per hit
    float critDamage;     // multiplier of a critical hit
    float healingPower;   // multiplier of healing and shields given
    SkillSet skills;
    AttackStyle attackStyle = AttackStyle::Sword;  // the basic attack (basicAttack(attackStyle))
};


const ClassDef& classDef(ClassId c);
/** The basic attack definition of a style (Sword: the classic combo, for reference and animation timing). */
const BasicAttack& basicAttack(AttackStyle s, int form = PLAIN_FORM);
SwingBeats swingBeats(const AttackStep& step);
/** Seconds of one step of a basic attack (Rifle step 1 = the vent). Pure: the animation calls it for Attack1..3. */
float attackStepDuration(AttackStyle style, int step, int form = PLAIN_FORM);
/** The path a hero fights in even without an ability: the one with the most nodes, the plain form before the first of them. */
int attackFormOf(const std::array<AbilityBuild, SKILL_SLOTS>& builds);
const char* roleName(PartyRole r);
/** "bollwerk", "Feldscher", ... (case-insensitive, "schuetze"/"schutze" both accepted); false if unknown. */
bool parseClass(const std::string& s, ClassId& out);
ClassId classOfAbility(AbilityId id);

}  // namespace game
