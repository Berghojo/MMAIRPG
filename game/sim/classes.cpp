#include "game/sim/classes.hpp"

#include <algorithm>
#include <cctype>

namespace game {

namespace {
using E = SkillEffect;
using T = SkillTarget;

SkillDef skill(const char* name, const char* hint, E effect, T target, float cooldown) {
    SkillDef s;
    s.name = name;
    s.hint = hint;
    s.effect = effect;
    s.target = target;
    s.cooldown = cooldown;
    return s;
}

/** Animation and timing of a skill: the effect lands at `release` s after the key press (the animation's release frame),
 * a movement skill travels for `dash` s after it, the whole animation lasts `length` s. */
void animate(SkillDef& s, SkillAnim a, float release, float length, float dash = 0, bool roots = false) {
    s.anim = a;
    s.castTime = release;
    s.animTime = length;
    s.dashTime = dash;
    s.roots = roots;
}

// Cooldowns are the only gate on skills (no resource): fillers stay short, burst / control / big heals
// are long enough that they are decisions, not rotation spam (see README "Faehigkeiten").
std::array<ClassDef, size_t(ClassId::Count)> makeClasses() {
    std::array<ClassDef, size_t(ClassId::Count)> c{};

    // ---- Bollwerk: tank. Every hit counts triple threat; mitigation comes from the steam shield, not a block.
    {
        ClassDef& d = c[size_t(ClassId::Bollwerk)];
        d = {"Bollwerk", "Verteidiger", PartyRole::Tank, 230, 0.8f, 3.0f, 1.8f, {}};
        d.attackStyle = AttackStyle::SabreShield;
        SkillDef& taunt = d.skills[0] = skill("Kesselpfeife", "Spott: der Gegner greift 4 s nur dich an", E::Taunt, T::Enemy, 12);
        taunt.range = 16;
        taunt.duration = 4;
        animate(taunt, SkillAnim::HornBlast, 0.25f, 0.9f);
        SkillDef& guard = d.skills[1] = skill("Dampfschild", "50 % weniger Schaden und 40 Schild fuer 5 s", E::Guard, T::Self, 20);
        guard.power = 0.5f;
        guard.shield = 40;
        guard.duration = 5;
        animate(guard, SkillAnim::ShieldPlant, 0.22f, 0.95f);
        SkillDef& charge = d.skills[2] = skill("Kolbenramme", "Ansturm 6 m, stoesst Gegner zurueck", E::Charge, T::Enemy, 10);
        charge.range = 9;
        charge.dash = 6;
        charge.radius = 2.8f;
        charge.halfAngle = 1.0f;
        charge.damage = 16;
        charge.threat = 2;
        animate(charge, SkillAnim::ShieldRam, 0.18f, 0.85f, 0.28f, true);
        SkillDef& vent = d.skills[3] = skill("Ueberdruckventil", "Dampfstoss um dich: Schaden und viel Bedrohung", E::Vent, T::Self, 6);
        vent.radius = 4.5f;
        vent.damage = 14;
        vent.threat = 4;
        animate(vent, SkillAnim::VentSlam, 0.3f, 0.85f);
    }
    // ---- Feldscher: healer. Smart heals pick the lowest ally; the area heal ticks on the ground.
    {
        ClassDef& d = c[size_t(ClassId::Feldscher)];
        d = {"Feldscher", "Heiler", PartyRole::Healer, 150, 0.6f, 1.0f, 8.0f, {}};
        d.attackStyle = AttackStyle::LanternStaff;
        SkillDef& heal = d.skills[0] = skill("Heiltinktur", "Heilt den schwaechsten Verbuendeten (40)", E::Heal, T::LowestAlly, 2.5f);
        heal.range = 16;
        heal.heal = 40;
        animate(heal, SkillAnim::TinctureFlick, 0.3f, 0.6f);  // cast on the move
        SkillDef& area = d.skills[1] = skill("Heilnebel", "Heilender Dampf am Boden: 8 je Sekunde, 6 s", E::HealArea, T::LowestAlly, 18);
        area.range = 16;
        area.radius = 4.5f;
        area.heal = 8;
        area.duration = 6;
        animate(area, SkillAnim::MistPlant, 0.45f, 0.9f);
        SkillDef& emergency = d.skills[2] = skill("Notventil", "Sofort 70 Heilung und 40 Schild, lange Abklingzeit", E::Heal, T::LowestAlly, 45);
        emergency.range = 16;
        emergency.heal = 70;
        emergency.shield = 40;
        emergency.duration = 6;
        animate(emergency, SkillAnim::KneelTreat, 0.4f, 1.05f, 0, true);  // the one heal that kneels
        SkillDef& acid = d.skills[3] = skill("Saeurephiole", "Wurfphiole auf den Gegner", E::Shot, T::Enemy, 1.2f);
        acid.range = 18;
        acid.damage = 15;
        animate(acid, SkillAnim::VialThrow, 0.22f, 0.55f);
    }
    // ---- Klinge: melee damage.
    {
        ClassDef& d = c[size_t(ClassId::Klinge)];
        d = {"Klinge", "Nahkampf", PartyRole::Damage, 160, 1.15f, 1.0f, 1.6f, {}};
        d.attackStyle = AttackStyle::DualCleaver;
        SkillDef& leap = d.skills[0] = skill("Hakensprung", "Sprung zum Gegner (bis 10 m) mit Treffer", E::Leap, T::Enemy, 10);
        leap.range = 10;
        leap.dash = 10;
        leap.damage = 22;
        animate(leap, SkillAnim::HookLeap, 0.16f, 0.85f, 0.34f, true);
        SkillDef& spin = d.skills[1] = skill("Kreiselhieb", "Wirbel: trifft alles im Umkreis von 3 m", E::Spin, T::Self, 6);
        spin.radius = 3.0f;
        spin.damage = 24;
        animate(spin, SkillAnim::SpinCleave, 0.22f, 0.6f);
        SkillDef& bleed = d.skills[2] = skill("Saegezahn", "Hieb, der 6 s blutet (7 je Sekunde)", E::Bleed, T::Enemy, 6);
        bleed.range = 2.6f;
        bleed.radius = 2.6f;
        bleed.damage = 12;
        bleed.dot = 7;
        bleed.duration = 6;
        animate(bleed, SkillAnim::SawSlash, 0.26f, 0.75f);
        SkillDef& boost = d.skills[3] = skill("Ueberdruck", "+40 % Schaden fuer 6 s", E::Empower, T::Self, 30);
        boost.power = 0.4f;
        boost.duration = 6;
        animate(boost, SkillAnim::PowerUp, 0.35f, 0.95f);
    }
    // ---- Schuetze: ranged damage with the steam rifle.
    {
        ClassDef& d = c[size_t(ClassId::Schuetze)];
        d = {"Schuetze", "Fernkampf", PartyRole::Damage, 135, 1.1f, 1.0f, 11.0f, {}};
        d.attackStyle = AttackStyle::Rifle;
        SkillDef& shot = d.skills[0] = skill("Dampfbuechse", "Gezielter Schuss (24 m)", E::Shot, T::Enemy, 0.8f);
        shot.range = 24;
        shot.damage = 20;
        animate(shot, SkillAnim::AimedShot, 0.22f, 0.65f);
        SkillDef& fan = d.skills[1] = skill("Schrotfaecher", "Fuenf Kugeln im Faecher (12 m)", E::Shot, T::Enemy, 8);
        fan.range = 12;
        fan.damage = 10;
        fan.count = 5;
        fan.spread = 0.7f;
        animate(fan, SkillAnim::HipFan, 0.22f, 0.65f);
        SkillDef& nade = d.skills[2] = skill("Druckgranate", "Granate: explodiert nach 0,9 s im Umkreis von 3,5 m", E::Grenade, T::GroundEnemy, 15);
        nade.range = 18;
        nade.radius = 3.5f;
        nade.damage = 42;
        nade.windup = 0.9f;
        animate(nade, SkillAnim::GrenadeLob, 0.35f, 0.75f);
        SkillDef& jump = d.skills[3] = skill("Rueckstoss", "Sprung 5 m zurueck", E::BackJump, T::Self, 8);
        jump.dash = 5;
        animate(jump, SkillAnim::RecoilJump, 0.1f, 0.8f, 0.35f, true);
    }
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
std::array<BasicAttack, 5> makeAttacks() {
    std::array<BasicAttack, 5> b{};
    {  // Bollwerk: weighty sabre cut, cut, then a shield bash (short frontal shove, stagger, bonus threat)
        BasicAttack& a = b[size_t(AttackStyle::SabreShield)];
        a.style = AttackStyle::SabreShield;
        a.steps = 3;
        a.step[0] = step(0.22f, 0.12f, 0.30f, 13, 2.4f, 1.1f);
        a.step[1] = step(0.20f, 0.12f, 0.32f, 13, 2.4f, 1.1f);
        a.step[2] = step(0.26f, 0.10f, 0.42f, 10, 1.9f, 0.8f);
        a.step[0].threat = a.step[1].threat = 1.5f;
        a.step[2].threat = 2.5f;
        a.step[2].knockback = 1.6f;
    }
    {  // Feldscher: sweeping staff swing, then a thrust with the lantern end; each hitting step sparks a small heal
        BasicAttack& a = b[size_t(AttackStyle::LanternStaff)];
        a.style = AttackStyle::LanternStaff;
        a.steps = 2;
        a.step[0] = step(0.22f, 0.14f, 0.30f, 12, 2.9f, 1.3f);
        a.step[1] = step(0.20f, 0.10f, 0.36f, 14, 3.2f, 0.5f);
        a.step[0].heal = 4;
        a.step[1].heal = 6;
    }
    {  // Klinge: fast alternating cleavers left, right, left, then a double cross-slash finisher
        BasicAttack& a = b[size_t(AttackStyle::DualCleaver)];
        a.style = AttackStyle::DualCleaver;
        a.steps = 4;
        a.comboWindow = 0.3f;
        for (int k = 0; k < 3; ++k) a.step[size_t(k)] = step(0.10f, 0.08f, 0.14f, 8, 2.0f, 1.0f);
        a.step[3] = step(0.16f, 0.12f, 0.28f, 20, 2.2f, 1.2f);
    }
    {  // Schuetze: hip-fired rifle shots at a steady cadence; every 6th shot the rifle vents its steam
        BasicAttack& a = b[size_t(AttackStyle::Rifle)];
        a.style = AttackStyle::Rifle;
        a.steps = 1;
        a.projectile = true;
        a.comboWindow = 0.3f;
        a.step[0] = step(0.08f, 0.04f, 0.30f, 11, 24.0f, 0.0f);
        a.step[0].stagger = false;
        a.step[1] = step(0.0f, 0.0f, 0.9f, 0, 0, 0);  // the vent: no shot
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

const SkillAnimTiming& skillAnimTiming(SkillAnim a) {
    static const auto table = [] {
        std::array<SkillAnimTiming, size_t(SkillAnim::Count)> t{};
        for (int c = 0; c < int(ClassId::Count); ++c)
            for (const SkillDef& s : classDef(ClassId(c)).skills)
                if (s.anim != SkillAnim::None) t[size_t(s.anim)] = {s.castTime, s.dashTime, s.animTime, s.roots};
        return t;
    }();
    return table[std::min(size_t(a), table.size() - 1)];
}

const char* skillAnimName(SkillAnim a) {
    static const char* names[] = {"keine",      "Kesselpfeife", "Dampfschild", "Kolbenramme",  "Ueberdruckventil", "Heiltinktur",
                                  "Heilnebel",  "Notventil",    "Saeurephiole", "Hakensprung", "Kreiselhieb",      "Saegezahn",
                                  "Ueberdruck", "Dampfbuechse", "Schrotfaecher", "Druckgranate", "Rueckstoss"};
    static_assert(sizeof(names) / sizeof(names[0]) == size_t(SkillAnim::Count));
    return names[std::min(size_t(a), size_t(SkillAnim::Count) - 1)];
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
    else return false;
    return true;
}

}  // namespace game
