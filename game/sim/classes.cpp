#include "game/sim/classes.hpp"

#include <algorithm>
#include <cctype>

#include "game/sim/ability_library.hpp"

namespace game {

namespace {
ClassDef describe(const char* name, const char* role, PartyRole partyRole, AttackStyle style, float maxHp, float damage, float threat, float preferredRange) {
    ClassDef d{};
    d.name = name;
    d.roleName = role;
    d.role = partyRole;
    d.attackStyle = style;
    d.maxHp = maxHp;
    d.damage = damage;
    d.threat = threat;
    d.preferredRange = preferredRange;
    return d;
}

void setCombatStats(ClassDef& d, float armor, float critChance, float critDamage, float healingPower) {
    d.armor = armor;
    d.critChance = critChance;
    d.critDamage = critDamage;
    d.healingPower = healingPower;
}

std::array<ClassDef, size_t(ClassId::Count)> makeClasses() {
    std::array<ClassDef, size_t(ClassId::Count)> c{};
    c[size_t(ClassId::Bollwerk)] = describe("Bollwerk", "Verteidiger", PartyRole::Tank, AttackStyle::SabreShield, 230, 0.8f, 3.0f, 1.8f);
    c[size_t(ClassId::Feldscher)] = describe("Feldscher", "Heiler", PartyRole::Healer, AttackStyle::LanternStaff, 150, 0.6f, 1.0f, 7.0f);
    c[size_t(ClassId::Klinge)] = describe("Klinge", "Nahkampf", PartyRole::Damage, AttackStyle::DualCleaver, 160, 1.15f, 1.0f, 1.6f);
    c[size_t(ClassId::Schuetze)] = describe("Schuetze", "Fernkampf", PartyRole::Damage, AttackStyle::Rifle, 135, 1.1f, 1.0f, 11.0f);
    c[size_t(ClassId::Ronin)] = describe("Ronin", "Fernkampf", PartyRole::Damage, AttackStyle::GreatKatana, 175, 1.1f, 1.1f, 8.0f);
    setCombatStats(c[size_t(ClassId::Bollwerk)], 30, 0.05f, 1.5f, 1.0f);
    setCombatStats(c[size_t(ClassId::Feldscher)], 12, 0.05f, 1.5f, 1.15f);
    setCombatStats(c[size_t(ClassId::Klinge)], 15, 0.20f, 1.75f, 1.0f);
    setCombatStats(c[size_t(ClassId::Schuetze)], 10, 0.15f, 2.0f, 1.0f);
    setCombatStats(c[size_t(ClassId::Ronin)], 20, 0.12f, 1.85f, 1.0f);
    for (const auto& ability : abilityLibrary().abilities) c[size_t(ability->classIndex)].skills.set(size_t(ability->slot), abilityDef(ability->base.id));
    return c;
}

AttackStep step(float windup, float active, float recovery, float damage, float range, float arc) {
    AttackStep s;
    s.windup = windup;
    s.active = active;
    s.recovery = recovery;
    s.damage = damage;
    s.range = range;
    s.arc = arc;
    return s;
}

using AttackForms = std::array<BasicAttack, ATTACK_FORMS>;

std::array<AttackForms, 6> makeAttacks() {
    std::array<AttackForms, 6> all{};
    const AbilityLibrary& library = abilityLibrary();
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const AttackStyle style = classDef(ClassId(c)).attackStyle;
        AttackForms& forms = all[size_t(style)];
        forms = library.attacks[size_t(c)];
        for (BasicAttack& form : forms) form.style = style;
    }
    {  // Sword: the classic combo (enemies, guards); mirrors actionDuration / inHitWindow in character.cpp
        BasicAttack& a = all[size_t(AttackStyle::Sword)][PLAIN_FORM];
        a.style = AttackStyle::Sword;
        a.steps = 3;
        a.step[0] = a.step[1] = step(0.186f, 0.124f, 0.31f, 14, 2.3f, 1.25f);
        a.step[2] = step(0.378f, 0.144f, 0.378f, 26, 2.3f, 1.25f);
        all[size_t(AttackStyle::Sword)].fill(BasicAttack(a));
    }
    return all;
}
}  // namespace

const BasicAttack& basicAttack(AttackStyle s, int form) {
    static const auto attacks = makeAttacks();
    return attacks[std::min(size_t(s), attacks.size() - 1)][size_t(std::clamp(form, 0, ATTACK_FORMS - 1))];
}

SwingBeats swingBeats(const AttackStep& step) {
    constexpr float FOLLOWS = 0.35f;
    return {step.windup, step.windup + 0.5f * step.active, step.windup + step.active + FOLLOWS * step.recovery, step.duration()};
}

float attackStepDuration(AttackStyle style, int step, int form) { return basicAttack(style, form).at(step).duration(); }

int attackFormOf(const std::array<AbilityBuild, SKILL_SLOTS>& builds) {
    int form = PLAIN_FORM, most = 0;
    for (int path = 0; path < EVOLUTION_DIRECTIONS; ++path) {
        int owned = 0;
        for (const AbilityBuild& build : builds)
            for (int node = path * NODES_PER_DIRECTION; node < (path + 1) * NODES_PER_DIRECTION; ++node) owned += build.has(node) ? 1 : 0;
        if (owned > most) most = owned, form = path + 1;
    }
    return form;
}

const ClassDef& classDef(ClassId c) {
    static const auto classes = makeClasses();
    return classes[size_t(std::min(c, ClassId(int(ClassId::Count) - 1)))];
}

const char* roleName(PartyRole r) {
    switch (r) {
        case PartyRole::Tank: return "Verteidiger";
        case PartyRole::Healer: return "Heiler";
        default: return "Schaden";
    }
}

bool parseClass(const std::string& s, ClassId& out) {
    std::string k;
    for (char ch : s) k += char(std::tolower(static_cast<unsigned char>(ch)));
    if (k == "bollwerk" || k == "tank") out = ClassId::Bollwerk;
    else if (k == "feldscher" || k == "heiler") out = ClassId::Feldscher;
    else if (k == "klinge") out = ClassId::Klinge;
    else if (k == "schuetze" || k == "schutze" || k == "schuetzin") out = ClassId::Schuetze;
    else if (k == "ronin" || k == "samurai") out = ClassId::Ronin;
    else return false;
    return true;
}

ClassId classOfAbility(AbilityId id) {
    switch (id) {
        case AbilityId::PistonStrike:
        case AbilityId::IronBastion:
        case AbilityId::SteamCharge:
        case AbilityId::SeismicHammer:
        case AbilityId::FortressProtocol: return ClassId::Bollwerk;
        case AbilityId::LanternPulse:
        case AbilityId::AetherInfusion:
        case AbilityId::RestorationBeacon:
        case AbilityId::EmergencyWard:
        case AbilityId::LifelineProtocol: return ClassId::Feldscher;
        case AbilityId::TwinArc:
        case AbilityId::Shadowstep:
        case AbilityId::Whirlwind:
        case AbilityId::PhantomGuard:
        case AbilityId::EclipseDance: return ClassId::Klinge;
        case AbilityId::AetherPulse:
        case AbilityId::PowderMine:
        case AbilityId::ScatterShot:
        case AbilityId::GrappleHook:
        case AbilityId::AirStrike: return ClassId::Schuetze;
        case AbilityId::GreatArc:
        case AbilityId::SteamMoon:
        case AbilityId::IronStance:
        case AbilityId::CloudPath:
        case AbilityId::SkySeal: return ClassId::Ronin;
        case AbilityId::None:
        case AbilityId::Count: break;
    }
    return ClassId::Schuetze;
}

}  // namespace game
