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

void animate(SkillDef& s, SkillAnim anim, float release, float length, float dash = 0, bool roots = false) {
    s.anim = anim;
    s.castTime = release;
    s.animTime = length;
    s.dashTime = dash;
    s.roots = roots;
}

// Cooldowns are the only gate on skills (no resource): fillers stay short, burst / control / big heals
// are long enough that they are decisions, not rotation spam (see README "Faehigkeiten"). Slots 0-3 are the
// core kit, 4-7 the second row; the class fantasies and roles behind them: docs/class_concepts.md.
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
        SkillDef& charge = d.skills[2] = skill("Kolbenramme", "2 Ladungen: Ansturm 6 m, stoesst Gegner zurueck", E::Charge, T::Enemy, 1.5f);
        charge.charges = 2, charge.recharge = 12;  // in, out, in again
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
        // slots 5-8: position enemies, switch off wind-ups, spend the armour on others
        SkillDef& anchor = d.skills[4] = skill("Schleppanker", "2 Ladungen: zieht einen Gegner bis 14 m heran", E::Pull, T::Enemy, 2);
        anchor.charges = 2, anchor.recharge = 16;  // two harpoons in the shield
        anchor.range = 14;
        anchor.dash = 14;
        anchor.damage = 10;
        anchor.threat = 3;
        animate(anchor, SkillAnim::AnchorHaul, 0.22f, 0.9f);
        SkillDef& slam = d.skills[5] = skill("Schottschlag", "Schildkante: unterbricht und betaeubt 1,5 s", E::Stun, T::Enemy, 16);
        slam.range = 3.0f;
        slam.damage = 12;
        slam.stun = 1.5f;
        slam.threat = 2;
        animate(slam, SkillAnim::ShieldEdgeChop, 0.2f, 0.6f);
        SkillDef& wall = d.skills[6] = skill("Dampfwand", "Gruppe bis 10 m: 25 % weniger Schaden fuer 6 s", E::Guard, T::Self, 40);
        wall.radius = 10;
        wall.power = 0.25f;
        wall.duration = 6;
        animate(wall, SkillAnim::SteamWall, 0.35f, 1.0f);
        SkillDef& succour = d.skills[7] = skill("Eiserner Beistand", "Zum bedraengten Verbuendeten: 45 Schild, Spott",
                                                E::Intercept, T::LowestAlly, 25);
        succour.range = 15;
        succour.dash = 15;
        succour.shield = 45;
        succour.duration = 6;
        succour.radius = 5;
        succour.taunt = 3;
        animate(succour, SkillAnim::IronRescue, 0.15f, 0.95f, 0.4f, true);
    }
    // ---- Feldscher: healer. Smart heals pick the lowest ally; the area heal ticks on the ground.
    {
        ClassDef& d = c[size_t(ClassId::Feldscher)];
        d = {"Feldscher", "Heiler", PartyRole::Healer, 150, 0.6f, 1.0f, 8.0f, {}};
        d.attackStyle = AttackStyle::LanternStaff;
        SkillDef& heal = d.skills[0] = skill("Heiltinktur", "3 Phiolen: heilt den Schwaechsten um 40", E::Heal, T::LowestAlly, 0.8f);
        heal.charges = 3, heal.recharge = 3;  // a belt of three vials: burst on a spike, one back every 3 s
        heal.range = 16;
        heal.heal = 40;
        animate(heal, SkillAnim::TinctureFlick, 0.3f, 0.6f);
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
        animate(emergency, SkillAnim::ValveBurst, 0.3f, 0.8f);
        SkillDef& acid = d.skills[3] = skill("Saeurephiole", "Wurfphiole auf den Gegner", E::Shot, T::Enemy, 1.2f);
        acid.range = 18;
        acid.damage = 15;
        animate(acid, SkillAnim::VialThrow, 0.22f, 0.55f);
        // slots 5-8: heal over time, group heal, a lantern flash for herself, and nobody stays down
        SkillDef& salve = d.skills[4] = skill("Wundsalbe", "2 Tiegel: der Schwaechste heilt 9/s fuer 8 s", E::Regen, T::LowestAlly, 1);
        salve.charges = 2, salve.recharge = 8;
        salve.range = 16;
        salve.heal = 9;
        salve.duration = 8;
        animate(salve, SkillAnim::SalveToss, 0.25f, 0.6f);
        SkillDef& bell = d.skills[5] = skill("Lazarettglocke", "Heilt die ganze Gruppe bis 14 m um 30", E::Heal, T::Self, 24);
        bell.radius = 14;
        bell.heal = 30;
        animate(bell, SkillAnim::BellRing, 0.35f, 1.0f);
        SkillDef& flash = d.skills[6] = skill("Blendlaterne", "Blitz: Gegner bis 6 m 2 s betaeubt, unterbrochen", E::Stun, T::Self, 30);
        flash.radius = 6;
        flash.stun = 2;
        animate(flash, SkillAnim::LanternFlash, 0.3f, 0.85f);
        SkillDef& salts = d.skills[7] = skill("Riechsalz", "Belebt einen Gefallenen (10 m) mit 40 % Leben", E::Revive, T::DeadAlly, 60);
        salts.range = 10;
        salts.power = 0.4f;
        animate(salts, SkillAnim::KneelRevive, 0.5f, 1.2f, 0, true);
    }
    // ---- Klinge: melee damage.
    {
        ClassDef& d = c[size_t(ClassId::Klinge)];
        d = {"Klinge", "Nahkampf", PartyRole::Damage, 160, 1.15f, 1.0f, 1.6f, {}};
        d.attackStyle = AttackStyle::DualCleaver;
        SkillDef& leap = d.skills[0] = skill("Hakensprung", "2 Ladungen: Sprung zum Gegner (10 m), Treffer", E::Leap, T::Enemy, 1);
        leap.charges = 2, leap.recharge = 10;  // in and back out to the next target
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
        // slots 5-8: a snare and an interrupt for the group, then the payoffs: bleed and low health
        SkillDef& throwC = d.skills[4] = skill("Beilwurf", "2 Beile, 15 m: 4 s um 50 % langsamer", E::Shot, T::Enemy, 0.8f);
        throwC.charges = 2, throwC.recharge = 9;
        throwC.range = 15;
        throwC.damage = 14;
        throwC.slow = 0.5f;
        throwC.slowTime = 4;
        throwC.speed = 30;
        animate(throwC, SkillAnim::AxeThrow, 0.2f, 0.55f);
        SkillDef& pommel = d.skills[5] = skill("Knaufschlag", "Unterbricht und betaeubt 1 s", E::Stun, T::Enemy, 14);
        pommel.range = 2.6f;
        pommel.damage = 8;
        pommel.stun = 1;
        animate(pommel, SkillAnim::PommelStrike, 0.16f, 0.5f);
        SkillDef& letting = d.skills[6] = skill("Aderlass", "Blutung sofort x1,5, heilt dich um die Haelfte",
                                                E::Consume, T::Enemy, 12);
        letting.range = 2.8f;
        letting.damage = 10;
        letting.power = 1.5f;
        letting.leech = 0.5f;
        animate(letting, SkillAnim::BloodLetting, 0.28f, 0.8f);
        SkillDef& chop = d.skills[7] = skill("Schlachterhieb", "Doppelhieb 26, x2,5 unter 35 % Leben", E::Execute, T::Enemy, 9);
        chop.range = 2.8f;
        chop.damage = 26;
        chop.power = 1.5f;
        chop.threshold = 0.35f;
        animate(chop, SkillAnim::ButcherChop, 0.34f, 0.85f);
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
        SkillDef& nade = d.skills[2] = skill("Druckgranate", "2 Granaten: nach 0,9 s, Umkreis 3,5 m", E::Grenade, T::GroundEnemy, 1.5f);
        nade.charges = 2, nade.recharge = 16;
        nade.range = 18;
        nade.radius = 3.5f;
        nade.damage = 42;
        nade.windup = 0.9f;
        animate(nade, SkillAnim::GrenadeLob, 0.35f, 0.75f);
        SkillDef& jump = d.skills[3] = skill("Rueckstoss", "2 Ladungen: Sprung 5 m zurueck", E::BackJump, T::Self, 1);
        jump.charges = 2, jump.recharge = 9;
        jump.dash = 5;
        animate(jump, SkillAnim::RecoilJump, 0.1f, 0.8f, 0.35f, true);
        // slots 5-8: the scope, pressure as control, an area for packs, and smoke to leave the threat to the tank
        SkillDef& scope = d.skills[4] = skill("Fernrohrschuss", "Anlegen (0,5 s, steht): 62 Schaden bis 32 m", E::Shot, T::Enemy, 10);
        scope.range = 32;
        scope.damage = 62;
        scope.speed = 70;
        animate(scope, SkillAnim::ScopeShot, 0.5f, 1.0f, 0, true);
        SkillDef& slug = d.skills[5] = skill("Prellschuss", "Stoesst 4 m zurueck, unterbricht und betaeubt 1 s", E::Shot, T::Enemy, 16);
        slug.range = 18;
        slug.damage = 14;
        slug.knockback = 4;
        slug.stun = 1;
        slug.speed = 46;
        animate(slug, SkillAnim::SlugBlast, 0.22f, 0.7f);
        SkillDef& barrage = d.skills[6] = skill("Sperrfeuer", "Moerser am Boden: 4 m, 16 je Sekunde, 4 s", E::Barrage, T::GroundEnemy, 20);
        barrage.range = 20;
        barrage.radius = 4;
        barrage.dot = 16;
        barrage.duration = 4;
        animate(barrage, SkillAnim::MortarPlant, 0.3f, 0.8f);
        SkillDef& smoke = d.skills[7] = skill("Nebeltopf", "Rauch: halbiert deine Bedrohung bei allen Gegnern", E::ThreatDrop, T::Self, 25);
        smoke.power = 0.5f;
        smoke.radius = 3;
        animate(smoke, SkillAnim::SmokePot, 0.25f, 0.8f);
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
        std::array<SkillAnimTiming, size_t(SkillAnim::Count)> timing{};
        for (int c = 0; c < int(ClassId::Count); ++c)
            for (const SkillDef& s : classDef(ClassId(c)).skills)
                if (s.anim != SkillAnim::None) timing[size_t(s.anim)] = {s.castTime, s.dashTime, s.animTime, s.roots};
        return timing;
    }();
    return table[std::min(size_t(a), table.size() - 1)];
}

const char* skillAnimName(SkillAnim a) {
    for (int c = 0; c < int(ClassId::Count); ++c)
        for (const SkillDef& s : classDef(ClassId(c)).skills)
            if (s.anim == a && a != SkillAnim::None) return s.name;
    return "keine";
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
