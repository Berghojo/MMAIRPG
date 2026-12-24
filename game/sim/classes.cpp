#include "game/sim/classes.hpp"

#include <algorithm>
#include <cctype>

namespace game {

namespace {
using E = SkillEffect;

SkillDef skill(const char* name, const char* hint, E effect, float cooldown) {
    SkillDef s;
    s.name = name;
    s.hint = hint;
    s.effect = effect;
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

void charges(SkillDef& s, int count, float recharge) {
    s.charges = count;
    s.recharge = recharge;
}

// Five skills per class, all cast where the player aims: projectiles or movement with damage (docs/class_concepts.md).
// Cooldowns are the only gate (no resource): fillers are short, control and burst long enough to be decisions.
std::array<ClassDef, size_t(ClassId::Count)> makeClasses() {
    std::array<ClassDef, size_t(ClassId::Count)> c{};

    // ---- Bollwerk: the boiler knight. Every hit counts triple threat; he rams, hooks and blasts enemies onto himself.
    {
        ClassDef& d = c[size_t(ClassId::Bollwerk)];
        d = {"Bollwerk", "Verteidiger", PartyRole::Tank, 230, 0.8f, 3.0f, 1.8f, {}};
        d.attackStyle = AttackStyle::SabreShield;
        SkillDef& ram = d.skills[0] = skill("Kolbenramme", "2 Ladungen: Ansturm 7 m, verspottet alles im Weg", E::Dash, 1.0f);
        charges(ram, 2, 10);
        ram.range = 7;
        ram.dash = 7;
        ram.pathWidth = 1.3f;
        ram.damage = 16;
        ram.knockback = 2.5f;
        ram.taunt = 3;
        ram.threat = 2;
        ram.guard = 0.3f, ram.guardTime = 3;
        animate(ram, SkillAnim::ShieldRam, 0.18f, 0.85f, 0.28f, true);
        SkillDef& anchor = d.skills[1] = skill("Schleppanker", "2 Ladungen: Harpune 16 m zieht den Gegner heran", E::Shot, 1.5f);
        charges(anchor, 2, 14);
        anchor.range = 16;
        anchor.speed = 40;
        anchor.damage = 10;
        anchor.pull = 14;
        anchor.taunt = 4;
        anchor.threat = 3;
        animate(anchor, SkillAnim::AnchorHaul, 0.22f, 0.9f);
        SkillDef& wave = d.skills[2] = skill("Druckwelle", "Dampffaecher 9 m: stoesst zurueck, verspottet", E::Shot, 7);
        wave.range = 9;
        wave.count = 5;
        wave.spread = 0.9f;
        wave.speed = 26;
        wave.damage = 9;
        wave.knockback = 1.5f;
        wave.taunt = 3;
        wave.threat = 3;
        animate(wave, SkillAnim::VentSlam, 0.3f, 0.85f);
        SkillDef& slam = d.skills[3] = skill("Schottsprung", "Sprung 6 m, Landung betaeubt 1,5 s im Umkreis 3,5 m", E::Dash, 14);
        slam.range = 6;
        slam.dash = 6;
        slam.radius = 3.5f;
        slam.damage = 14;
        slam.stun = 1.5f;
        slam.threat = 2;
        animate(slam, SkillAnim::ShieldEdgeChop, 0.2f, 0.9f, 0.32f, true);
        SkillDef& succour = d.skills[4] = skill("Eiserner Beistand", "Sturm zum Verbuendeten (14 m): 45 Schild, Spott",
                                                E::Dash, 25);
        succour.aimAtAllies = true;
        succour.range = 14;
        succour.dash = 14;
        succour.radius = 5;
        succour.damage = 10;
        succour.taunt = 3;
        succour.threat = 2;
        succour.allyRadius = 5;
        succour.shield = 45;
        succour.guard = 0.25f, succour.guardTime = 6;
        animate(succour, SkillAnim::IronRescue, 0.15f, 0.95f, 0.4f, true);
    }
    // ---- Feldscher: the field surgeon. Thrown vials and canisters heal the allies they reach, the lantern sprints in.
    {
        ClassDef& d = c[size_t(ClassId::Feldscher)];
        d = {"Feldscher", "Heiler", PartyRole::Healer, 150, 0.6f, 1.0f, 8.0f, {}};
        d.attackStyle = AttackStyle::LanternStaff;
        SkillDef& tincture = d.skills[0] = skill("Heiltinktur", "3 Phiolen: platzt am Ziel, heilt 34 im Umkreis", E::Shot, 0.8f);
        charges(tincture, 3, 3);
        tincture.aimAtAllies = true;
        tincture.range = 18;
        tincture.speed = 26;
        tincture.radius = 2.5f;
        tincture.heal = 34;
        tincture.damage = 10;
        animate(tincture, SkillAnim::TinctureFlick, 0.3f, 0.6f);
        SkillDef& mist = d.skills[1] = skill("Heilnebel", "Wurfkanister: heilender Dampf, 8 je Sekunde fuer 6 s", E::Lob, 18);
        mist.aimAtAllies = true;
        mist.range = 16;
        mist.radius = 4.5f;
        mist.windup = 0.6f;
        mist.heal = 8;
        mist.duration = 6;
        animate(mist, SkillAnim::MistPlant, 0.45f, 0.9f);
        SkillDef& acid = d.skills[2] = skill("Saeurephiole", "2 Phiolen: Saeure 2,5 m, aetzt 4 s, verlangsamt", E::Shot, 1.2f);
        charges(acid, 2, 6);
        acid.range = 18;
        acid.speed = 26;
        acid.radius = 2.5f;
        acid.damage = 12;
        acid.dot = 5, acid.dotTime = 4;
        acid.slow = 0.3f, acid.slowTime = 3;
        animate(acid, SkillAnim::VialThrow, 0.22f, 0.55f);
        SkillDef& sprint = d.skills[3] = skill("Laternensprint", "Sprint 8 m: heilt Verbuendete am Weg, blendet Gegner", E::Dash, 12);
        sprint.range = 8;
        sprint.dash = 8;
        sprint.pathWidth = 1.6f;
        sprint.damage = 8;
        sprint.slow = 0.4f, sprint.slowTime = 3;
        sprint.allyRadius = 3;
        sprint.heal = 20;
        sprint.regen = 6, sprint.regenTime = 5;
        animate(sprint, SkillAnim::LanternFlash, 0.15f, 0.8f, 0.3f, true);
        SkillDef& valve = d.skills[4] = skill("Notventil", "Kanister: 60 Heilung, 30 Schild, belebt Gefallene", E::Lob, 45);
        valve.aimAtAllies = true;
        valve.range = 14;
        valve.radius = 5;
        valve.windup = 0.5f;
        valve.heal = 60;
        valve.shield = 30;
        valve.revive = 0.4f;
        animate(valve, SkillAnim::ValveBurst, 0.3f, 0.8f);
    }
    // ---- Klinge: the cleaver duellist. Always moving: leaps, glides and dashes through, bleeds and cashes them in.
    {
        ClassDef& d = c[size_t(ClassId::Klinge)];
        d = {"Klinge", "Nahkampf", PartyRole::Damage, 160, 1.15f, 1.0f, 1.6f, {}};
        d.attackStyle = AttackStyle::DualCleaver;
        SkillDef& leap = d.skills[0] = skill("Hakensprung", "2 Ladungen: Sprung bis 10 m, Treffer kuerzt Abkl.", E::Dash, 1);
        charges(leap, 2, 10);
        leap.range = 10;
        leap.dash = 10;
        leap.stopAtEnemy = true;
        leap.radius = 2.2f;
        leap.halfAngle = 0.8f;
        leap.damage = 22;
        leap.refund = 3;
        animate(leap, SkillAnim::HookLeap, 0.16f, 0.85f, 0.34f, true);
        SkillDef& spin = d.skills[1] = skill("Kreiselhieb", "Wirbel 5 m nach vorn: trifft alles am Weg, Blutung", E::Dash, 6);
        spin.range = 5;
        spin.dash = 5;
        spin.pathWidth = 1.8f;
        spin.radius = 3;
        spin.damage = 16;
        spin.dot = 5, spin.dotTime = 4;
        animate(spin, SkillAnim::SpinCleave, 0.12f, 0.7f, 0.3f, true);
        SkillDef& axes = d.skills[2] = skill("Beilwurf", "2 Ladungen: zwei Beile 15 m, Blutung, 3 s langsamer", E::Shot, 0.8f);
        charges(axes, 2, 8);
        axes.range = 15;
        axes.count = 2;
        axes.spread = 0.16f;
        axes.speed = 30;
        axes.damage = 12;
        axes.dot = 6, axes.dotTime = 5;
        axes.slow = 0.4f, axes.slowTime = 3;
        animate(axes, SkillAnim::AxeThrow, 0.2f, 0.55f);
        SkillDef& letting = d.skills[3] = skill("Aderlass", "Durchbruch 6 m: Blutung sofort x1,5, heilt dich", E::Dash, 12);
        letting.range = 6;
        letting.dash = 6;
        letting.pathWidth = 1.5f;
        letting.damage = 10;
        letting.consume = 1.5f;
        letting.leech = 0.5f;
        animate(letting, SkillAnim::BloodLetting, 0.18f, 0.8f, 0.25f, true);
        SkillDef& chop = d.skills[4] = skill("Schlachterhieb", "Ausfall 5 m: 26, x2,5 unter 35 %, unterbricht", E::Dash, 9);
        chop.range = 5;
        chop.dash = 5;
        chop.stopAtEnemy = true;
        chop.radius = 2.8f;
        chop.halfAngle = 0.9f;
        chop.damage = 26;
        chop.execute = 1.5f, chop.threshold = 0.35f;
        chop.stun = 1;
        animate(chop, SkillAnim::ButcherChop, 0.2f, 0.85f, 0.22f, true);
    }
    // ---- Schuetze: the steam rifleman. Shots, a scatter fan, grenades to the crosshair, and a recoil jump out.
    {
        ClassDef& d = c[size_t(ClassId::Schuetze)];
        d = {"Schuetze", "Fernkampf", PartyRole::Damage, 135, 1.1f, 1.0f, 11.0f, {}};
        d.attackStyle = AttackStyle::Rifle;
        SkillDef& scope = d.skills[0] = skill("Fernrohrschuss", "Anlegen (0,45 s): 55, durchschlaegt alles, 32 m", E::Shot, 8);
        scope.range = 32;
        scope.speed = 80;
        scope.damage = 55;
        scope.pierce = true;
        animate(scope, SkillAnim::ScopeShot, 0.45f, 0.95f, 0, true);
        SkillDef& fan = d.skills[1] = skill("Schrotfaecher", "Sechs Kugeln im Faecher (12 m), stoesst zurueck", E::Shot, 6);
        fan.range = 12;
        fan.count = 6;
        fan.spread = 0.6f;
        fan.damage = 9;
        fan.knockback = 1;
        animate(fan, SkillAnim::HipFan, 0.22f, 0.65f);
        SkillDef& nade = d.skills[2] = skill("Druckgranate", "2 Granaten zum Fadenkreuz (18 m), Umkreis 3,5 m", E::Lob, 1.5f);
        charges(nade, 2, 14);
        nade.range = 18;
        nade.radius = 3.5f;
        nade.damage = 40;
        nade.windup = 0.8f;
        animate(nade, SkillAnim::GrenadeLob, 0.35f, 0.75f);
        SkillDef& jump = d.skills[3] = skill("Rueckstoss", "2 Ladungen: Sprung 6 m zurueck, 3er-Hueftschuss", E::BackJump, 1);
        charges(jump, 2, 9);
        jump.dash = 6;
        jump.range = 12;
        jump.count = 3;
        jump.spread = 0.28f;
        jump.speed = 30;
        jump.damage = 9;
        jump.slow = 0.35f, jump.slowTime = 2;
        jump.threat = 0.6f;
        animate(jump, SkillAnim::RecoilJump, 0.1f, 0.8f, 0.35f, true);
        SkillDef& slug = d.skills[4] = skill("Prellschuss", "Stoesst 4 m zurueck, unterbricht und betaeubt 1 s", E::Shot, 14);
        slug.range = 18;
        slug.speed = 46;
        slug.damage = 14;
        slug.knockback = 4;
        slug.stun = 1;
        animate(slug, SkillAnim::SlugBlast, 0.22f, 0.7f);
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
    {
        BasicAttack& a = b[size_t(AttackStyle::SabreShield)];
        a.style = AttackStyle::SabreShield;
        a.steps = 3;
        a.comboWindow = 0.28f;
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
        a.comboWindow = 0.28f;
        a.step[0] = step(0.18f, 0.12f, 0.22f, 12, 2.9f, 1.3f);
        a.step[1] = step(0.17f, 0.10f, 0.26f, 14, 3.2f, 0.5f);
        a.step[0].heal = 4;
        a.step[1].heal = 6;
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::DualCleaver)];
        a.style = AttackStyle::DualCleaver;
        a.steps = 4;
        a.comboWindow = 0.25f;
        for (int k = 0; k < 3; ++k) a.step[size_t(k)] = step(0.09f, 0.08f, 0.14f, 8, 2.0f, 1.0f);
        a.step[3] = step(0.14f, 0.11f, 0.21f, 20, 2.2f, 1.2f);
    }
    {
        BasicAttack& a = b[size_t(AttackStyle::Rifle)];
        a.style = AttackStyle::Rifle;
        a.steps = 1;
        a.projectile = true;
        a.comboWindow = 0.25f;
        a.projectileSpeed = 52;
        a.step[0] = step(0.06f, 0.04f, 0.24f, 11, 24.0f, 0.0f);
        a.step[0].stagger = false;
        a.step[1] = step(0.0f, 0.0f, 0.68f, 0, 0, 0);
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

namespace {
void addEnemyTimings(std::array<SkillAnimTiming, size_t(SkillAnim::Total)>& timing) {
    auto set = [&](SkillAnim anim, float release, float dash, float length) { timing[size_t(anim)] = {release, dash, length, true}; };
    set(SkillAnim::EnemyAlert, 0.45f, 0, 1.0f);
    set(SkillAnim::EnemySpawn, 0.9f, 0, 1.25f);
    set(SkillAnim::ClawSwipe, 0.3f, 0, 0.75f);
    set(SkillAnim::Pounce, 0.38f, 0.35f, 1.15f);
    set(SkillAnim::ScrapToss, 0.42f, 0, 0.9f);
    set(SkillAnim::SignalLob, 0.52f, 0, 1.05f);
    set(SkillAnim::TrapPlant, 0.65f, 0, 1.15f);
    set(SkillAnim::HeavySwing, 0.55f, 0, 1.15f);
    set(SkillAnim::BoilerSlam, 0.95f, 0, 1.75f);
    set(SkillAnim::SteamCharge, 0.85f, 0.55f, 1.95f);
    set(SkillAnim::SteamVent, 0.85f, 0, 1.75f);
    set(SkillAnim::PistonRoar, 0.8f, 0, 1.9f);
    set(SkillAnim::CannonVolley, 0.9f, 0, 2.1f);
    set(SkillAnim::ScrapMagnet, 1.1f, 0, 2.1f);
    set(SkillAnim::Overpressure, 1.7f, 0, 2.8f);
    set(SkillAnim::SporePuff, 0.75f, 0, 1.35f);
    set(SkillAnim::ReedLash, 0.55f, 0, 1.15f);
    set(SkillAnim::EyeBolt, 0.55f, 0, 1.05f);
    set(SkillAnim::RootDrink, 1.6f, 0, 2.5f);
    set(SkillAnim::GauntletSweep, 0.65f, 0, 1.35f);
    set(SkillAnim::LanternRain, 1.1f, 0, 2.3f);
    set(SkillAnim::RootGrasp, 1.2f, 0, 2.2f);
    set(SkillAnim::FurnaceBreath, 1.0f, 0, 2.3f);
    set(SkillAnim::ForgeRain, 1.2f, 0, 2.5f);
    set(SkillAnim::Overheat, 0.5f, 0, 3.0f);
    set(SkillAnim::SwordCleave, 0.42f, 0, 0.95f);
    set(SkillAnim::HexCast, 0.60f, 0, 1.15f);
    set(SkillAnim::ShieldBash, 0.50f, 0, 1.05f);
    set(SkillAnim::WardRaise, 0.75f, 0, 1.55f);
    set(SkillAnim::StaffVerdict, 1.5f, 0, 2.6f);
    set(SkillAnim::BarrierBreak, 0.35f, 0, 2.4f);
    set(SkillAnim::RopeLash, 0.50f, 0, 1.10f);
    set(SkillAnim::HookThrow, 0.70f, 0, 1.40f);
    set(SkillAnim::Vault, 0.26f, 0.55f, 1.15f);
    set(SkillAnim::WingDive, 0.80f, 0.45f, 1.75f);
    set(SkillAnim::GliderCrash, 0.40f, 0, 2.6f);
    set(SkillAnim::PistonPunch, 0.60f, 0, 1.30f);
    set(SkillAnim::SignalCall, 0.80f, 0, 1.75f);
    set(SkillAnim::StaffSweep, 0.55f, 0, 1.25f);
    set(SkillAnim::Broadside, 1.10f, 0, 2.5f);
    set(SkillAnim::Blink, 0.50f, 0, 1.05f);
    set(SkillAnim::Rewind, 1.20f, 0, 2.1f);
    set(SkillAnim::HourStrike, 1.05f, 0, 2.2f);
    set(SkillAnim::VoidLance, 0.55f, 0, 1.15f);
}
}  // namespace

const SkillAnimTiming& skillAnimTiming(SkillAnim a) {
    static const auto table = [] {
        std::array<SkillAnimTiming, size_t(SkillAnim::Total)> timing{};
        addEnemyTimings(timing);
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
