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

// Cooldowns are the only gate on skills (no resource): fillers stay short, burst / control / big heals
// are long enough that they are decisions, not rotation spam (see README "Faehigkeiten").
std::array<ClassDef, size_t(ClassId::Count)> makeClasses() {
    std::array<ClassDef, size_t(ClassId::Count)> c{};

    // ---- Bollwerk: tank. Every hit counts triple threat; mitigation comes from the steam shield, not a block.
    {
        ClassDef& d = c[size_t(ClassId::Bollwerk)];
        d = {"Bollwerk", "Verteidiger", PartyRole::Tank, 230, 0.8f, 3.0f, 1.8f, {}};
        SkillDef& taunt = d.skills[0] = skill("Kesselpfeife", "Spott: der Gegner greift 4 s nur dich an", E::Taunt, T::Enemy, 12);
        taunt.range = 16;
        taunt.duration = 4;
        SkillDef& guard = d.skills[1] = skill("Dampfschild", "50 % weniger Schaden und 40 Schild fuer 5 s", E::Guard, T::Self, 20);
        guard.power = 0.5f;
        guard.shield = 40;
        guard.duration = 5;
        SkillDef& charge = d.skills[2] = skill("Kolbenramme", "Ansturm 6 m, stoesst Gegner zurueck", E::Charge, T::Enemy, 10);
        charge.range = 9;
        charge.dash = 6;
        charge.radius = 2.8f;
        charge.halfAngle = 1.0f;
        charge.damage = 16;
        charge.threat = 2;
        SkillDef& vent = d.skills[3] = skill("Ueberdruckventil", "Dampfstoss um dich: Schaden und viel Bedrohung", E::Vent, T::Self, 6);
        vent.radius = 4.5f;
        vent.damage = 14;
        vent.threat = 4;
    }
    // ---- Feldscher: healer. Smart heals pick the lowest ally; the area heal ticks on the ground.
    {
        ClassDef& d = c[size_t(ClassId::Feldscher)];
        d = {"Feldscher", "Heiler", PartyRole::Healer, 150, 0.6f, 1.0f, 8.0f, {}};
        SkillDef& heal = d.skills[0] = skill("Heiltinktur", "Heilt den schwaechsten Verbuendeten (40)", E::Heal, T::LowestAlly, 2.5f);
        heal.range = 16;
        heal.heal = 40;
        heal.castTime = 0.3f;  // cast on the move
        SkillDef& area = d.skills[1] = skill("Heilnebel", "Heilender Dampf am Boden: 8 je Sekunde, 6 s", E::HealArea, T::LowestAlly, 18);
        area.range = 16;
        area.radius = 4.5f;
        area.heal = 8;
        area.duration = 6;
        SkillDef& emergency = d.skills[2] = skill("Notventil", "Sofort 70 Heilung und 40 Schild, lange Abklingzeit", E::Heal, T::LowestAlly, 45);
        emergency.range = 16;
        emergency.heal = 70;
        emergency.shield = 40;
        emergency.duration = 6;
        SkillDef& acid = d.skills[3] = skill("Saeurephiole", "Wurfphiole auf den Gegner", E::Shot, T::Enemy, 1.2f);
        acid.range = 18;
        acid.damage = 15;
    }
    // ---- Klinge: melee damage.
    {
        ClassDef& d = c[size_t(ClassId::Klinge)];
        d = {"Klinge", "Nahkampf", PartyRole::Damage, 160, 1.15f, 1.0f, 1.6f, {}};
        SkillDef& leap = d.skills[0] = skill("Hakensprung", "Sprung zum Gegner (bis 10 m) mit Treffer", E::Leap, T::Enemy, 10);
        leap.range = 10;
        leap.dash = 10;
        leap.damage = 22;
        SkillDef& spin = d.skills[1] = skill("Kreiselhieb", "Wirbel: trifft alles im Umkreis von 3 m", E::Spin, T::Self, 6);
        spin.radius = 3.0f;
        spin.damage = 24;
        SkillDef& bleed = d.skills[2] = skill("Saegezahn", "Hieb, der 6 s blutet (7 je Sekunde)", E::Bleed, T::Enemy, 6);
        bleed.range = 2.6f;
        bleed.radius = 2.6f;
        bleed.damage = 12;
        bleed.dot = 7;
        bleed.duration = 6;
        SkillDef& boost = d.skills[3] = skill("Ueberdruck", "+40 % Schaden fuer 6 s", E::Empower, T::Self, 30);
        boost.power = 0.4f;
        boost.duration = 6;
    }
    // ---- Schuetze: ranged damage with the steam rifle.
    {
        ClassDef& d = c[size_t(ClassId::Schuetze)];
        d = {"Schuetze", "Fernkampf", PartyRole::Damage, 135, 1.1f, 1.0f, 11.0f, {}};
        SkillDef& shot = d.skills[0] = skill("Dampfbuechse", "Gezielter Schuss (24 m)", E::Shot, T::Enemy, 0.8f);
        shot.range = 24;
        shot.damage = 20;
        SkillDef& fan = d.skills[1] = skill("Schrotfaecher", "Fuenf Kugeln im Faecher (12 m)", E::Shot, T::Enemy, 8);
        fan.range = 12;
        fan.damage = 10;
        fan.count = 5;
        fan.spread = 0.7f;
        SkillDef& nade = d.skills[2] = skill("Druckgranate", "Granate: explodiert nach 0,9 s im Umkreis von 3,5 m", E::Grenade, T::GroundEnemy, 15);
        nade.range = 18;
        nade.radius = 3.5f;
        nade.damage = 42;
        nade.windup = 0.9f;
        nade.castTime = 0.2f;
        SkillDef& jump = d.skills[3] = skill("Rueckstoss", "Sprung 5 m zurueck", E::BackJump, T::Self, 8);
        jump.dash = 5;
    }
    return c;
}
}  // namespace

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
    else return false;
    return true;
}

}  // namespace game
