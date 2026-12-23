#include "game/sim/classes.hpp"

#include <algorithm>
#include <cctype>

namespace game {

namespace {
constexpr float NEVER = 1e9f;

SkillDef ability(AbilityId id, const char* key, const char* name, const char* hint, MotionDef motion, float cooldown, float cost = 0) {
    SkillDef s;
    s.id = id;
    s.key = key;
    s.name = name;
    s.hint = hint;
    s.motion = motion;
    s.cooldown = cooldown;
    s.cost = cost;
    return s;
}

MotionDef move(MotionMode mode, float distance, float start, float end, float accelerate, float decelerate) {
    MotionDef m;
    m.mode = mode;
    m.distance = distance;
    m.start = start, m.end = end;
    m.accelerate = accelerate, m.decelerate = decelerate;
    return m;
}

void phases(SkillDef& s, float impact, float recovery, float length) {
    s.impact = impact;
    s.recovery = recovery;
    s.length = length;
}

void cancel(SkillDef& s, float dodgeFrom, float chainFrom, float moveFrom, bool interruptible = false) {
    s.cancel = {dodgeFrom, chainFrom, moveFrom, interruptible};
}

void mark(SkillDef& s, float time, AbilityCue cue, AbilityVfx vfx = AbilityVfx::None, float scale = 1, float shake = 0) {
    s.markers[size_t(s.markerCount++)] = {time, cue, vfx, scale, shake};
}

void sounds(SkillDef& s, mm::Sfx cast, mm::Sfx impact) {
    s.castSound = cast;
    s.impactSound = impact;
}

ZoneDef zone(ZoneKind kind, float life, float radius, float tick) {
    ZoneDef z;
    z.kind = kind;
    z.life = life;
    z.radius = radius;
    z.tick = tick;
    return z;
}

using Cue = AbilityCue;
using Vfx = AbilityVfx;
using Mode = MotionMode;
using mm::Sfx;

ClassDef makeBollwerk() {
    ClassDef d{"Bollwerk", "Verteidiger", PartyRole::Tank, 230, 0.8f, 3.0f, 1.8f, {}};
    d.attackStyle = AttackStyle::SabreShield;
    SkillDef& piston = d.skills[0] = ability(AbilityId::PistonStrike, "piston_strike", "Kolbenschlag", "Ausfall 1,5 m, Hammerschlag 2,8 m, verspottet",
                                             move(Mode::Lunge, 1.5f, 0.16f, 0.36f, 0.15f, 0.45f), 1.5f);
    phases(piston, 0.32f, 0.48f, 0.8f);
    cancel(piston, 0, 0.5f, 0.46f);
    mark(piston, 0.30f, Cue::Step, Vfx::Dust);
    mark(piston, 0.32f, Cue::Strike, Vfx::SlashUp, 1, 0.45f);
    piston.gain = 10;
    piston.range = 5;
    piston.radius = 2.8f, piston.halfAngle = 1.0f;
    piston.damage = 21;
    piston.knockback = 0.6f;
    piston.taunt = 1.5f;
    piston.threat = 2.5f;
    sounds(piston, Sfx::SkCharge, Sfx::ShieldBash);

    SkillDef& bastion = d.skills[1] = ability(AbilityId::IronBastion, "iron_bastion", "Eiserne Bastion", "Vormarsch 2 m: 45 % Schutz 5 s, Spott, 30 Schild",
                                              move(Mode::ShieldedAdvance, 2, 0.2f, 0.62f, 0.25f, 0.3f), 12, 20);
    phases(bastion, 0.62f, 0.82f, 1.1f);
    cancel(bastion, 0, 0.78f, 0.7f);
    mark(bastion, 0.2f, Cue::Guard);
    mark(bastion, 0.34f, Cue::Step, Vfx::Dust);
    mark(bastion, 0.56f, Cue::Step, Vfx::Dust);
    mark(bastion, 0.62f, Cue::Burst, Vfx::DomeBurst, 1, 0.35f);
    mark(bastion, 0.62f, Cue::Support);
    bastion.range = 6;
    bastion.radius = 5;
    bastion.damage = 6;
    bastion.taunt = 4;
    bastion.threat = 4;
    bastion.guard = 0.45f, bastion.guardTime = 5;
    bastion.allyRadius = 4, bastion.allyGuard = 0.2f, bastion.shield = 30;
    sounds(bastion, Sfx::SkGuard, Sfx::ShieldBash);

    SkillDef& charge = d.skills[2] = ability(AbilityId::SteamCharge, "steam_charge", "Dampfansturm", "Ansturm 6 m: rammt alles im Weg, unterbricht",
                                             move(Mode::Dash, 6, 0.18f, 0.58f, 0.25f, 0.1f), 9, 20);
    charge.motion.throughBodies = true;
    phases(charge, 0.58f, 0.74f, 1.0f);
    cancel(charge, 0, 0.72f, 0.68f);
    mark(charge, 0.18f, Cue::Step, Vfx::SteamBlast, 1, 0.25f);
    mark(charge, 0.32f, Cue::Step, Vfx::Dust);
    mark(charge, 0.45f, Cue::Step, Vfx::Dust);
    mark(charge, 0.58f, Cue::Burst, Vfx::Sparks, 1, 0.6f);
    charge.range = 9;
    charge.radius = 2.2f;
    charge.pathWidth = 1.3f;
    charge.damage = 17;
    charge.knockback = 2.5f;
    charge.stun = 0.6f;
    charge.taunt = 3;
    charge.threat = 2;
    charge.guard = 0.3f, charge.guardTime = 1;
    sounds(charge, Sfx::SkVent, Sfx::ShieldBash);

    SkillDef& hammer = d.skills[3] = ability(AbilityId::SeismicHammer, "seismic_hammer", "Bebenhammer", "Sprung 2,5 m: 30 im Umkreis 4 m, betaeubt 1,5 s",
                                             move(Mode::Leap, 2.5f, 0.28f, 0.66f, 0.1f, 0.1f), 15, 30);
    hammer.motion.height = 1.1f;
    phases(hammer, 0.66f, 0.86f, 1.2f);
    cancel(hammer, 0, 0.9f, 0.86f);
    mark(hammer, 0.28f, Cue::Step, Vfx::Dust);
    mark(hammer, 0.66f, Cue::Burst, Vfx::GroundCrack, 1, 0.9f);
    hammer.range = 7;
    hammer.radius = 4;
    hammer.damage = 30;
    hammer.stun = 1.5f;
    hammer.slow = 0.3f, hammer.slowTime = 3;
    hammer.threat = 2;
    sounds(hammer, Sfx::SkLeap, Sfx::GrenadeBlast);

    SkillDef& fortress = d.skills[4] = ability(AbilityId::FortressProtocol, "fortress_protocol", "Festungsprotokoll", "2 m vor: Aura 7 m, 35 % Schutz, 45 Schild, 10 s",
                                               move(Mode::ShieldedAdvance, 2, 0.35f, 0.75f, 0.3f, 0.4f), 75, 40);
    phases(fortress, 0.8f, 1.05f, 1.4f);
    cancel(fortress, 0, 1.0f, 0.95f);
    mark(fortress, 0.1f, Cue::Guard, Vfx::GroundRune);
    mark(fortress, 0.5f, Cue::Step, Vfx::Dust);
    mark(fortress, 0.8f, Cue::Support, Vfx::LightPillars, 1, 0.6f);
    mark(fortress, 0.8f, Cue::Burst);
    mark(fortress, 0.8f, Cue::Deploy);
    fortress.range = 8;
    fortress.radius = 7;
    fortress.damage = 12;
    fortress.taunt = 5;
    fortress.threat = 4;
    fortress.guard = 0.5f, fortress.guardTime = 10;
    fortress.allyRadius = 7, fortress.shield = 45, fortress.allyGuard = 0.35f;
    fortress.zone = zone(ZoneKind::Aura, 10, 7, 0.5f);
    fortress.zone.guard = 0.35f;
    fortress.zone.follows = true;
    sounds(fortress, Sfx::SkEmpower, Sfx::SkGuard);
    return d;
}

ClassDef makeFeldscher() {
    ClassDef d{"Feldscher", "Heiler", PartyRole::Healer, 150, 0.6f, 1.0f, 7.0f, {}};
    d.attackStyle = AttackStyle::LanternStaff;
    SkillDef& pulse = d.skills[0] = ability(AbilityId::LanternPulse, "lantern_pulse", "Laternenpuls", "1 m vor: heilt 22 im Umkreis 9 m, blendet Gegner",
                                            move(Mode::Lunge, 1, 0.2f, 0.4f, 0.25f, 0.4f), 2);
    phases(pulse, 0.4f, 0.55f, 0.8f);
    cancel(pulse, 0, 0.5f, 0.45f);
    mark(pulse, 0.34f, Cue::Step, Vfx::Dust);
    mark(pulse, 0.4f, Cue::Support, Vfx::HealRing);
    mark(pulse, 0.4f, Cue::Burst);
    pulse.gain = 8;
    pulse.targeting = Targeting::SoftAlly;
    pulse.range = 9;
    pulse.allyRadius = 9, pulse.heal = 22;
    pulse.radius = 3.5f, pulse.damage = 12;
    pulse.slow = 0.25f, pulse.slowTime = 2;
    sounds(pulse, Sfx::SkHeal, Sfx::HealTick);

    SkillDef& infusion = d.skills[1] = ability(AbilityId::AetherInfusion, "aether_infusion", "Aetherinfusion", "Seitschritt 1,5 m: Ziel +50, dann 7 je s fuer 5 s",
                                               move(Mode::Strafe, 1.5f, 0.3f, 0.6f, 0.25f, 0.4f), 8, 20);
    phases(infusion, 0.6f, 0.78f, 1.0f);
    cancel(infusion, 0, 0.72f, 0.66f, true);
    mark(infusion, 0.5f, Cue::Step, Vfx::Dust);
    mark(infusion, 0.6f, Cue::Infuse, Vfx::InfuseSpiral);
    infusion.targeting = Targeting::SoftAlly;
    infusion.range = 22;
    infusion.heal = 50;
    infusion.regen = 7, infusion.regenTime = 5;
    sounds(infusion, Sfx::SkHeal, Sfx::SkHeal);

    SkillDef& beacon = d.skills[2] = ability(AbilityId::RestorationBeacon, "restoration_beacon", "Genesungsbake", "2 m vor: Laterne heilt 9 je s im Umkreis 7 m, 10 s",
                                             move(Mode::Lunge, 2, 0.3f, 0.6f, 0.2f, 0.35f), 20, 30);
    phases(beacon, 0.6f, 0.85f, 1.1f);
    cancel(beacon, 0, 0.82f, 0.78f, true);
    mark(beacon, 0.4f, Cue::Step, Vfx::Dust);
    mark(beacon, 0.56f, Cue::Step, Vfx::Dust);
    mark(beacon, 0.6f, Cue::Deploy, Vfx::GroundRune);
    mark(beacon, 0.62f, Cue::Support, Vfx::HealRing);
    beacon.targeting = Targeting::SoftAlly;
    beacon.range = 14;
    beacon.allyRadius = 7, beacon.heal = 12;
    beacon.zone = zone(ZoneKind::Beacon, 10, 7, 1);
    beacon.zone.heal = 9;
    beacon.zone.ahead = 0.8f;
    sounds(beacon, Sfx::SkHealArea, Sfx::SkHealArea);

    SkillDef& ward = d.skills[3] = ability(AbilityId::EmergencyWard, "emergency_ward", "Notfallbarriere", "2,5 m zurueck: 45 Schild, 35 % Schutz im Umkreis 5 m",
                                           move(Mode::Backstep, 2.5f, 0.12f, 0.42f, 0.1f, 0.4f), 15, 25);
    phases(ward, 0.42f, 0.62f, 0.9f);
    cancel(ward, 0, 0.58f, 0.52f);
    mark(ward, 0.12f, Cue::Guard, Vfx::Dust);
    mark(ward, 0.4f, Cue::Step, Vfx::Dust);
    mark(ward, 0.42f, Cue::Support, Vfx::DomeBurst);
    mark(ward, 0.42f, Cue::Deploy);
    mark(ward, 0.42f, Cue::Burst);
    ward.targeting = Targeting::SoftAlly;
    ward.range = 10;
    ward.radius = 5, ward.damage = 4, ward.knockback = 2.5f;
    ward.allyRadius = 5, ward.shield = 45, ward.allyGuard = 0.35f;
    ward.guard = 0.35f, ward.guardTime = 5;
    ward.zone = zone(ZoneKind::Ward, 5, 5, 0.5f);
    ward.zone.guard = 0.35f;
    ward.zone.follows = true;
    ward.evadeFrom = 0.12f, ward.evadeTo = 0.4f;
    sounds(ward, Sfx::SkBackJump, Sfx::SkGuard);

    SkillDef& lifeline = d.skills[4] = ability(AbilityId::LifelineProtocol, "lifeline_protocol", "Lebenslinie", "4 m im Gehen: 5 x 20 im Umkreis 12 m, holt Gefallene",
                                               move(Mode::Channel, 4, 0.45f, 1.05f, 0.2f, 0.25f), 90, 40);
    phases(lifeline, 0.9f, 1.1f, 1.3f);
    cancel(lifeline, 0, 1.12f, 1.06f, true);
    mark(lifeline, 0.45f, Cue::Support, Vfx::GroundRune);
    mark(lifeline, 0.45f, Cue::Deploy);
    for (const float at : {0.6f, 0.75f, 0.9f, 1.05f}) mark(lifeline, at, Cue::Support, Vfx::HealRing);
    lifeline.targeting = Targeting::SoftAlly;
    lifeline.range = 12;
    lifeline.allyRadius = 12, lifeline.heal = 20;
    lifeline.revive = 0.4f;
    lifeline.guard = 0.3f, lifeline.guardTime = 2;
    lifeline.zone = zone(ZoneKind::Aura, 5, 8, 1);
    lifeline.zone.heal = 8;
    lifeline.zone.follows = true;
    sounds(lifeline, Sfx::SkHealArea, Sfx::SkEmpower);
    return d;
}

ClassDef makeKlinge() {
    ClassDef d{"Klinge", "Nahkampf", PartyRole::Damage, 160, 1.15f, 1.0f, 1.6f, {}};
    d.attackStyle = AttackStyle::DualCleaver;
    SkillDef& twin = d.skills[0] = ability(AbilityId::TwinArc, "twin_arc", "Zwillingsbogen", "Diagonal 2 m: zwei Schnitte zu 12, Blutung 3 s",
                                           move(Mode::Lunge, 2, 0.12f, 0.36f, 0.15f, 0.4f), 1);
    twin.motion.skew = 0.5f;
    phases(twin, 0.36f, 0.5f, 0.72f);
    cancel(twin, 0, 0.42f, 0.4f);
    mark(twin, 0.24f, Cue::Strike, Vfx::SlashLeft, 1, 0.15f);
    mark(twin, 0.34f, Cue::Step, Vfx::Dust);
    mark(twin, 0.36f, Cue::Strike, Vfx::SlashRight, 1, 0.25f);
    twin.gain = 8;
    twin.range = 6;
    twin.radius = 2.7f, twin.halfAngle = 1.3f;
    twin.damage = 12;
    twin.dot = 4, twin.dotTime = 3;
    sounds(twin, Sfx::SkSpin, Sfx::CleaverFinisher);

    SkillDef& shadow = d.skills[1] = ability(AbilityId::Shadowstep, "shadowstep", "Schattenschritt", "Sprung durch die Schatten 5 m, trifft den ganzen Weg",
                                             move(Mode::Teleport, 5, 0.12f, 0.24f, 0, 0), 7, 20);
    shadow.motion.throughBodies = true;
    phases(shadow, 0.24f, 0.42f, 0.6f);
    cancel(shadow, 0, 0.36f, 0.34f);
    mark(shadow, 0.12f, Cue::Blink, Vfx::Smoke);
    mark(shadow, 0.24f, Cue::Burst, Vfx::Smoke, 1, 0.2f);
    shadow.range = 8;
    shadow.pathWidth = 1.2f, shadow.radius = 2.2f, shadow.damage = 16;
    shadow.slow = 0.4f, shadow.slowTime = 2;
    shadow.evadeFrom = 0.08f, shadow.evadeTo = 0.32f;
    sounds(shadow, Sfx::SkLeap, Sfx::SwingCleaver);

    SkillDef& whirl = d.skills[2] = ability(AbilityId::Whirlwind, "whirlwind", "Wirbelsturm", "Wandernder Wirbel 3 m: vier Treffer zu 9 rundum",
                                            move(Mode::Dash, 3, 0.16f, 0.6f, 0.15f, 0.2f), 10, 25);
    whirl.motion.throughBodies = true;
    phases(whirl, 0.6f, 0.7f, 0.9f);
    cancel(whirl, 0, 0.66f, 0.64f);
    for (const float at : {0.22f, 0.34f, 0.46f}) mark(whirl, at, Cue::Burst, Vfx::SpinRing, 1, 0.12f);
    mark(whirl, 0.6f, Cue::Burst, Vfx::Shockwave, 1.4f, 0.35f);
    whirl.range = 6;
    whirl.radius = 2.9f;
    whirl.damage = 9;
    whirl.dot = 5, whirl.dotTime = 4;
    sounds(whirl, Sfx::SkSpin, Sfx::SwingCleaver);

    SkillDef& guard = d.skills[3] = ability(AbilityId::PhantomGuard, "phantom_guard", "Phantomwacht", "Ausweichschritt 1,5 m: 80 % Schutz 1 s, Konterhieb",
                                            move(Mode::Strafe, 1.5f, 0.06f, 0.26f, 0.1f, 0.4f), 8, 15);
    phases(guard, 0.32f, 0.45f, 0.7f);
    cancel(guard, 0, 0.45f, 0.4f);
    mark(guard, 0.02f, Cue::Guard, Vfx::CounterArc);
    mark(guard, 0.24f, Cue::Step, Vfx::Dust);
    mark(guard, 0.38f, Cue::Strike, Vfx::SlashUp, 1, 0.25f);
    guard.range = 5;
    guard.radius = 2.8f, guard.halfAngle = 1.4f, guard.damage = 18;
    guard.stun = 0.8f;
    guard.guard = 0.8f, guard.guardTime = 1;
    guard.evadeFrom = 0.04f, guard.evadeTo = 0.26f;
    sounds(guard, Sfx::SkGuard, Sfx::CleaverSecondHit);

    SkillDef& eclipse = d.skills[4] = ability(AbilityId::EclipseDance, "eclipse_dance", "Finsternistanz", "Bogen 4 m: fuenf Hiebe, Finale; stark unter 35 %",
                                              move(Mode::Curve, 4, 0.2f, 0.9f, 0.15f, 0.2f), 60, 40);
    eclipse.motion.bend = 2.4f;
    eclipse.motion.throughBodies = true;
    phases(eclipse, 0.95f, 1.1f, 1.35f);
    cancel(eclipse, 0, 1.08f, 1.05f);
    mark(eclipse, 0.02f, Cue::Step, Vfx::GroundRune);
    mark(eclipse, 0.28f, Cue::Burst, Vfx::SlashLeft, 1, 0.15f);
    mark(eclipse, 0.42f, Cue::Burst, Vfx::SlashRight, 1, 0.15f);
    mark(eclipse, 0.56f, Cue::Burst, Vfx::SlashUp, 1, 0.15f);
    mark(eclipse, 0.70f, Cue::Burst, Vfx::SlashLeft, 1, 0.15f);
    mark(eclipse, 0.82f, Cue::Burst, Vfx::SpinRing, 1, 0.2f);
    mark(eclipse, 0.95f, Cue::Burst, Vfx::Shockwave, 2.4f, 0.7f);
    eclipse.range = 8;
    eclipse.radius = 3.4f;
    eclipse.damage = 16;
    eclipse.leech = 0.2f;
    eclipse.execute = 0.5f, eclipse.threshold = 0.35f;
    eclipse.evadeFrom = 0.15f, eclipse.evadeTo = 0.95f;
    sounds(eclipse, Sfx::SkEmpower, Sfx::CleaverFinisher);
    return d;
}

ClassDef makeSchuetze() {
    ClassDef d{"Schuetze", "Fernkampf", PartyRole::Damage, 135, 1.1f, 1.0f, 11.0f, {}};
    d.attackStyle = AttackStyle::Rifle;
    SkillDef& pulse = d.skills[0] = ability(AbilityId::AetherPulse, "aether_pulse", "Aetherpuls", "Seitschritt 1,2 m, Aethergeschoss 30 m: 24 Schaden",
                                            move(Mode::Strafe, 1.2f, 0.1f, 0.3f, 0.15f, 0.45f), 1);
    phases(pulse, 0.26f, 0.38f, 0.55f);
    cancel(pulse, 0, 0.36f, 0.32f);
    mark(pulse, 0.26f, Cue::Shot, Vfx::MuzzleGear, 1, 0.2f);
    mark(pulse, 0.28f, Cue::Step, Vfx::Dust);
    pulse.gain = 8;
    pulse.range = 30;
    pulse.projectileSpeed = 46;
    pulse.damage = 24;
    sounds(pulse, Sfx::SkShot, Sfx::HitMetal);

    SkillDef& drone = d.skills[1] = ability(AbilityId::ClockworkDrone, "clockwork_drone", "Uhrwerkdrohne", "1,5 m vor: Drohne schiesst 12 s auf Gegner, 18 m",
                                            move(Mode::Lunge, 1.5f, 0.2f, 0.5f, 0.2f, 0.4f), 18, 25);
    phases(drone, 0.55f, 0.72f, 0.95f);
    cancel(drone, 0, 0.7f, 0.66f);
    mark(drone, 0.34f, Cue::Step, Vfx::Dust);
    mark(drone, 0.48f, Cue::Step, Vfx::Dust);
    mark(drone, 0.55f, Cue::Deploy, Vfx::GroundRune);
    drone.range = 18;
    drone.projectileSpeed = 40;
    drone.zone = zone(ZoneKind::Drone, 12, 18, 0.8f);
    drone.zone.damage = 9;
    drone.zone.ahead = 0.7f;
    sounds(drone, Sfx::RifleVent, Sfx::SkEmpower);

    SkillDef& slip = d.skills[2] = ability(AbilityId::SlipstreamStep, "slipstream_step", "Sogschritt", "Sprint 5 m in Laufrichtung, unberuehrbar",
                                           move(Mode::Dash, 5, 0.05f, 0.3f, 0.1f, 0.3f), 7, 15);
    slip.motion.throughBodies = true;
    slip.targeting = Targeting::FreeAim;
    phases(slip, 0.3f, 0.38f, 0.5f);
    cancel(slip, NEVER, 0.3f, 0.3f);
    mark(slip, 0.05f, Cue::Step, Vfx::SteamBlast, 1, 0.15f);
    mark(slip, 0.18f, Cue::Step, Vfx::Dust);
    mark(slip, 0.3f, Cue::Step, Vfx::Sparks);
    slip.evadeFrom = 0.02f, slip.evadeTo = 0.32f;
    sounds(slip, Sfx::SkBackJump, Sfx::Land);

    SkillDef& field = d.skills[3] = ability(AbilityId::ConcussiveField, "concussive_field", "Druckfeld", "2 m zurueck: Feld 3,5 m, betaeubt und bremst 5 s",
                                            move(Mode::Backstep, 2, 0.14f, 0.44f, 0.1f, 0.4f), 12, 20);
    phases(field, 0.44f, 0.56f, 0.75f);
    cancel(field, 0, 0.5f, 0.46f);
    mark(field, 0.12f, Cue::Deploy, Vfx::GroundRune);
    mark(field, 0.14f, Cue::Burst, Vfx::Shockwave, 1, 0.45f);
    mark(field, 0.42f, Cue::Step, Vfx::Dust);
    field.range = 10;
    field.radius = 3.5f;
    field.damage = 18;
    field.stun = 1, field.knockback = 1.5f;
    field.slow = 0.5f, field.slowTime = 1;
    field.zone = zone(ZoneKind::Field, 5, 3.5f, 0.5f);
    field.zone.damage = 4;
    field.zone.slow = 0.5f;
    field.zone.atStart = true;
    sounds(field, Sfx::SkVent, Sfx::GrenadeBlast);

    SkillDef& barrage = d.skills[4] = ability(AbilityId::OverclockBarrage, "overclock_barrage", "Ueberdrucksalve", "Seitlauf 3 m: acht durchschlagende Bolzen zu 20",
                                              move(Mode::Strafe, 3, 0.2f, 1.1f, 0.12f, 0.15f), 60, 40);
    phases(barrage, 1.1f, 1.2f, 1.5f);
    cancel(barrage, 0, 1.18f, 1.14f);
    for (int shot = 0; shot < 8; ++shot) mark(barrage, 0.24f + 0.12f * float(shot), Cue::Shot, Vfx::MuzzleGear, 1, 0.22f);
    barrage.range = 32;
    barrage.projectileSpeed = 58;
    barrage.pierce = true;
    barrage.damage = 20;
    sounds(barrage, Sfx::SkShot, Sfx::RifleVent);
    return d;
}

std::array<ClassDef, size_t(ClassId::Count)> makeClasses() {
    std::array<ClassDef, size_t(ClassId::Count)> c{};
    c[size_t(ClassId::Bollwerk)] = makeBollwerk();
    c[size_t(ClassId::Feldscher)] = makeFeldscher();
    c[size_t(ClassId::Klinge)] = makeKlinge();
    c[size_t(ClassId::Schuetze)] = makeSchuetze();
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
