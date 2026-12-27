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

// Basic attacks (left mouse). Damage is before the class multiplier (Bollwerk 0.8, Feldscher 0.6, Klinge 1.15,
// Schuetze 1.1); see README "Grundangriffe" for the resulting cycle damage per second.
std::array<BasicAttack, 6> makeAttacks() {
    std::array<BasicAttack, 6> b{};
    {
        BasicAttack& a = b[size_t(AttackStyle::SabreShield)];
        a.style = AttackStyle::SabreShield;
        a.steps = 3;
        a.step[0] = step(0.19f, 0.11f, 0.24f, 13, 2.4f, 1.1f);
        a.step[1] = step(0.17f, 0.11f, 0.24f, 13, 2.4f, 1.1f);
        a.step[2] = step(0.22f, 0.10f, 0.30f, 10, 1.9f, 0.8f);
        a.step[0].threat = a.step[1].threat = 1.5f;
        a.step[2].threat = 2.5f;
        a.step[2].knockback = 1.6f;
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::LanternStaff)];
        a.style = AttackStyle::LanternStaff;
        a.steps = 2;
        a.step[0] = step(0.18f, 0.12f, 0.22f, 12, 2.9f, 1.3f);
        a.step[1] = step(0.17f, 0.10f, 0.26f, 14, 3.2f, 0.5f);
        a.step[0].heal = 4;
        a.step[1].heal = 6;
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::DualCleaver)];
        a.style = AttackStyle::DualCleaver;
        a.steps = 4;
        for (int k = 0; k < 3; ++k) a.step[size_t(k)] = step(0.09f, 0.08f, 0.14f, 8, 2.0f, 1.0f);
        a.step[3] = step(0.14f, 0.11f, 0.21f, 20, 2.2f, 1.2f);
        a.step[3].notches = 1;
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::Rifle)];
        a.style = AttackStyle::Rifle;
        a.steps = 1;
        a.projectile = true;
        a.projectileSpeed = 52;
        a.step[0] = step(0.06f, 0.04f, 0.24f, 11, 24.0f, 0.0f);
        a.step[0].stagger = false;
        a.step[1] = step(0.0f, 0.0f, 0.68f, 0, 0, 0);
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::GreatKatana)];
        a.style = AttackStyle::GreatKatana;
        a.steps = 3;
        a.step[0] = step(0.22f, 0.12f, 0.24f, 17, 3.0f, 1.2f);
        a.step[1] = step(0.22f, 0.12f, 0.26f, 17, 3.0f, 1.2f);
        a.step[2] = step(0.34f, 0.13f, 0.36f, 30, 3.2f, 0.8f);
        a.projectileSpeed = 26;
        for (int k = 0; k < 3; ++k) a.step[size_t(k)].waveRange = 13, a.step[size_t(k)].waveWidth = k < 2 ? 0.9f : 1.4f;
    }
    {  // Sword: the classic combo (enemies, guards); mirrors actionDuration / inHitWindow in character.cpp
        BasicAttack& a = b[size_t(AttackStyle::Sword)];
        a.style = AttackStyle::Sword;
        a.steps = 3;
        a.step[0] = a.step[1] = step(0.186f, 0.124f, 0.31f, 14, 2.3f, 1.25f);
        a.step[2] = step(0.378f, 0.144f, 0.378f, 26, 2.3f, 1.25f);
    }
    return b;
}
}  // namespace

const BasicAttack& basicAttack(AttackStyle s) {
    static const auto attacks = makeAttacks();
    return attacks[std::min(size_t(s), attacks.size() - 1)];
}

float attackStepDuration(AttackStyle style, int step) {
    const BasicAttack& a = basicAttack(style);
    return a.step[size_t(std::clamp(step, 0, 3))].duration();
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
        case AbilityId::ClockworkDrone:
        case AbilityId::SlipstreamStep:
        case AbilityId::ConcussiveField:
        case AbilityId::OverclockBarrage: return ClassId::Schuetze;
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
