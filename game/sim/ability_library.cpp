#include "game/sim/ability_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <map>
#include <stdexcept>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/sim/classes.hpp"

namespace game {
using mm::JsonVal;

namespace {
constexpr const char* CLASS_FILES[] = {"bollwerk", "feldscher", "klinge", "schuetze", "ronin"};
constexpr float LARGEST = 1000;
constexpr float LONGEST_ABILITY = 6;

const NameTable<AbilityId> KNOWN_ABILITIES{
    {"piston_strike", AbilityId::PistonStrike},
    {"iron_bastion", AbilityId::IronBastion},
    {"steam_charge", AbilityId::SteamCharge},
    {"seismic_hammer", AbilityId::SeismicHammer},
    {"fortress_protocol", AbilityId::FortressProtocol},
    {"lantern_pulse", AbilityId::LanternPulse},
    {"aether_infusion", AbilityId::AetherInfusion},
    {"restoration_beacon", AbilityId::RestorationBeacon},
    {"emergency_ward", AbilityId::EmergencyWard},
    {"lifeline_protocol", AbilityId::LifelineProtocol},
    {"twin_arc", AbilityId::TwinArc},
    {"shadowstep", AbilityId::Shadowstep},
    {"whirlwind", AbilityId::Whirlwind},
    {"phantom_guard", AbilityId::PhantomGuard},
    {"eclipse_dance", AbilityId::EclipseDance},
    {"aether_pulse", AbilityId::AetherPulse},
    {"powder_mine", AbilityId::PowderMine},
    {"scatter_shot", AbilityId::ScatterShot},
    {"grapple_hook", AbilityId::GrappleHook},
    {"air_strike", AbilityId::AirStrike},
    {"ronin_great_arc", AbilityId::GreatArc},
    {"ronin_steam_moon", AbilityId::SteamMoon},
    {"ronin_iron_stance", AbilityId::IronStance},
    {"ronin_cloud_path", AbilityId::CloudPath},
    {"ronin_sky_seal", AbilityId::SkySeal},
};
const NameTable<MotionMode> MOTION_MODES{{"lunge", MotionMode::Lunge}, {"strafe", MotionMode::Strafe}, {"backstep", MotionMode::Backstep}, {"dash", MotionMode::Dash},
                                         {"leap", MotionMode::Leap}, {"teleport", MotionMode::Teleport}, {"channel", MotionMode::Channel}, {"curve", MotionMode::Curve},
                                         {"shielded_advance", MotionMode::ShieldedAdvance}, {"grapple", MotionMode::Grapple}};
const NameTable<StageAim> STAGE_AIMS{{"natural", StageAim::Natural}, {"forward", StageAim::Forward}, {"back", StageAim::Back}, {"side", StageAim::Side},
                                     {"other_side", StageAim::OtherSide}, {"wish", StageAim::Wish}, {"target", StageAim::Target}, {"origin", StageAim::Origin}};
const NameTable<Targeting> TARGETINGS{{"free_aim", Targeting::FreeAim}, {"soft_enemy", Targeting::SoftEnemy}, {"soft_ally", Targeting::SoftAlly}, {"self", Targeting::Self}};
const NameTable<AbilityCue> CUES{{"step", AbilityCue::Step}, {"shot", AbilityCue::Shot}, {"strike", AbilityCue::Strike}, {"burst", AbilityCue::Burst},
                                 {"support", AbilityCue::Support}, {"infuse", AbilityCue::Infuse}, {"guard", AbilityCue::Guard}, {"deploy", AbilityCue::Deploy},
                                 {"blink", AbilityCue::Blink}, {"evolve", AbilityCue::Evolve}, {"wave", AbilityCue::Wave}, {"armor", AbilityCue::Armor}, {"hunt", AbilityCue::Hunt}, {"reap", AbilityCue::Reap}};
const NameTable<AbilityVfx> EFFECTS{{"none", AbilityVfx::None}, {"dust", AbilityVfx::Dust}, {"muzzle_gear", AbilityVfx::MuzzleGear}, {"slash_up", AbilityVfx::SlashUp},
                                    {"slash_left", AbilityVfx::SlashLeft}, {"slash_right", AbilityVfx::SlashRight}, {"spin_ring", AbilityVfx::SpinRing},
                                    {"shockwave", AbilityVfx::Shockwave}, {"ground_crack", AbilityVfx::GroundCrack}, {"dome_burst", AbilityVfx::DomeBurst},
                                    {"ground_rune", AbilityVfx::GroundRune}, {"light_pillars", AbilityVfx::LightPillars}, {"heal_ring", AbilityVfx::HealRing},
                                    {"infuse_spiral", AbilityVfx::InfuseSpiral}, {"smoke", AbilityVfx::Smoke}, {"sparks", AbilityVfx::Sparks},
                                    {"steam_blast", AbilityVfx::SteamBlast}, {"counter_arc", AbilityVfx::CounterArc}, {"buckshot", AbilityVfx::BuckShot}, {"rope", AbilityVfx::Rope}, {"sky_bolt", AbilityVfx::SkyBolt}};
const NameTable<ZoneKind> ZONE_KINDS{{"none", ZoneKind::None}, {"drone", ZoneKind::Drone}, {"field", ZoneKind::Field}, {"beacon", ZoneKind::Beacon}, {"ward", ZoneKind::Ward},
                                     {"aura", ZoneKind::Aura}, {"scout", ZoneKind::Scout}, {"relay", ZoneKind::Relay}, {"trail", ZoneKind::Trail},
                                     {"echo", ZoneKind::Echo}, {"vortex", ZoneKind::Vortex}, {"fire", ZoneKind::Fire}, {"ice", ZoneKind::Ice}, {"wall", ZoneKind::Wall}, {"stillness", ZoneKind::Stillness}, {"clones", ZoneKind::Clones}, {"steam", ZoneKind::Steam}, {"miasma", ZoneKind::Miasma}, {"rift", ZoneKind::Rift}, {"mine", ZoneKind::Mine}, {"airstrike", ZoneKind::Airstrike},
                                     {"wingman", ZoneKind::Wingman}, {"lens", ZoneKind::Lens}, {"storm", ZoneKind::Storm}, {"golem", ZoneKind::Golem}, {"screen", ZoneKind::Screen}, {"winch", ZoneKind::Winch}, {"charged", ZoneKind::Charged}, {"dud", ZoneKind::Dud}, {"spotter", ZoneKind::Spotter}, {"layer", ZoneKind::Layer}, {"hauler", ZoneKind::Hauler}, {"cage", ZoneKind::Cage},
                                     {"blood", ZoneKind::Blood}, {"sanctum", ZoneKind::Sanctum}, {"judgement", ZoneKind::Judgement}, {"medic", ZoneKind::Medic}, {"coil", ZoneKind::Coil},
                                     {"mushroom", ZoneKind::Mushroom}};
const NameTable<TriggerEvent> TRIGGER_EVENTS{
    {"start", TriggerEvent::Start}, {"effect", TriggerEvent::Effect}, {"stage_end", TriggerEvent::StageEnd}, {"finale", TriggerEvent::Finale}, {"travel", TriggerEvent::Travel},
    {"release", TriggerEvent::Release}, {"impact", TriggerEvent::Impact}, {"strike", TriggerEvent::Strike}, {"hit", TriggerEvent::Hit}, {"kill", TriggerEvent::Kill}, {"mark_burst", TriggerEvent::MarkBurst},
    {"prelude", TriggerEvent::Prelude}, {"armor_dodge", TriggerEvent::ArmorDodge}, {"armor_beat", TriggerEvent::ArmorBeat}, {"armor_hit", TriggerEvent::ArmorHit}, {"armor_end", TriggerEvent::ArmorEnd}, {"armor_struck", TriggerEvent::ArmorStruck}, {"shattered", TriggerEvent::Shattered}, {"decoy_end", TriggerEvent::DecoyEnd}, {"overheated", TriggerEvent::Overheated}, {"flight", TriggerEvent::Flight},
    {"heal", TriggerEvent::Heal}, {"zone_tick", TriggerEvent::ZoneTick}, {"zone_end", TriggerEvent::ZoneEnd}, {"warded", TriggerEvent::Warded}, {"saved", TriggerEvent::Saved}, {"pulse", TriggerEvent::Pulse},
    {"deployed", TriggerEvent::Deployed}, {"hooked", TriggerEvent::Hooked}, {"tether_beat", TriggerEvent::TetherBeat}, {"tether_end", TriggerEvent::TetherEnd}, {"ride_end", TriggerEvent::RideEnd}, {"spotted", TriggerEvent::Spotted}, {"laid", TriggerEvent::Laid}, {"passive", TriggerEvent::Passive}, {"riddled", TriggerEvent::Riddled}, {"crashed", TriggerEvent::Crashed}, {"blast_jump", TriggerEvent::BlastJump}, {"zone_strike", TriggerEvent::ZoneStrike}, {"field_collapsed", TriggerEvent::FieldCollapsed},
    {"ruptured", TriggerEvent::Ruptured}, {"collapsed", TriggerEvent::Collapsed}, {"poison_death", TriggerEvent::PoisonDeath}, {"slammed", TriggerEvent::Slammed},
    {"gale", TriggerEvent::Gale}, {"severed", TriggerEvent::Severed}, {"petal_lost", TriggerEvent::PetalLost},
    {"prey_full", TriggerEvent::PreyFull}, {"toxin_spent", TriggerEvent::ToxinSpent}, {"quaked", TriggerEvent::Quaked},
    {"shade_struck", TriggerEvent::ShadeStruck}, {"thread_cut", TriggerEvent::ThreadCut}, {"burnt_out", TriggerEvent::BurntOut},
    {"clashed", TriggerEvent::Clashed}, {"undertow", TriggerEvent::Undertow}, {"thorn_struck", TriggerEvent::ThornStruck},
    {"flooded", TriggerEvent::Flooded}, {"sprouted", TriggerEvent::Sprouted}, {"mushroom_eaten", TriggerEvent::MushroomEaten}, {"zephyr", TriggerEvent::Zephyr}, {"caught", TriggerEvent::Caught}};
const NameTable<ImpactWeight> WEIGHTS{{"quick", ImpactWeight::Quick}, {"finisher", ImpactWeight::Finisher}, {"ultimate", ImpactWeight::Ultimate}};
const NameTable<TriggerEffect> TRIGGER_EFFECTS{
    {"burst", TriggerEffect::Burst}, {"volley", TriggerEffect::Volley}, {"chain", TriggerEffect::Chain}, {"mend", TriggerEffect::Mend}, {"shield", TriggerEffect::Shield},
    {"guard", TriggerEffect::Guard}, {"pull", TriggerEffect::Pull}, {"zone", TriggerEffect::Zone}, {"echo", TriggerEffect::Echo}, {"refund", TriggerEffect::Refund},
    {"haste", TriggerEffect::Haste}, {"empower", TriggerEffect::Empower}, {"strike", TriggerEffect::Strike}, {"advance", TriggerEffect::Advance}, {"quicken", TriggerEffect::Quicken}, {"mark", TriggerEffect::Mark}, {"ignite", TriggerEffect::Ignite}, {"consume", TriggerEffect::Consume}, {"overheat", TriggerEffect::Overheat},
    {"frost", TriggerEffect::Frost}, {"freeze", TriggerEffect::Freeze}, {"share_armor", TriggerEffect::ShareArmor}, {"relieve", TriggerEffect::Relieve}, {"decoy", TriggerEffect::Decoy},
    {"deploy", TriggerEffect::Deploy}, {"swarm", TriggerEffect::Swarm}, {"tether", TriggerEffect::Tether},
    {"drain", TriggerEffect::Drain}, {"harvest", TriggerEffect::Harvest}, {"pact", TriggerEffect::Pact}, {"grace", TriggerEffect::Grace}, {"dazzle", TriggerEffect::Dazzle},
    {"overclock", TriggerEffect::Overclock}, {"nanites", TriggerEffect::Nanites}, {"blood_bond", TriggerEffect::BloodBond},
    {"melt", TriggerEffect::Melt}, {"weaken", TriggerEffect::Weaken}, {"bond", TriggerEffect::Bond}, {"undying", TriggerEffect::Undying},
    {"notch", TriggerEffect::Notch}, {"venom", TriggerEffect::Venom}, {"erupt", TriggerEffect::Erupt}, {"pressure", TriggerEffect::Pressure}, {"vent", TriggerEffect::Vent}, {"flash", TriggerEffect::Flash},
    {"gust", TriggerEffect::Gust}, {"sever", TriggerEffect::Sever}, {"petal", TriggerEffect::Petal}, {"scatter", TriggerEffect::Scatter},
    {"prey", TriggerEffect::Prey}, {"toxin", TriggerEffect::Toxin}, {"shake", TriggerEffect::Shake},
    {"shade", TriggerEffect::Shade}, {"thread", TriggerEffect::Thread}, {"tighten", TriggerEffect::Tighten}, {"kindle", TriggerEffect::Kindle},
    {"polarize", TriggerEffect::Polarize}, {"current", TriggerEffect::Current}, {"thorns", TriggerEffect::Thorns}, {"bristle", TriggerEffect::Bristle},
    {"tide", TriggerEffect::Tide}, {"spore", TriggerEffect::Spore}, {"spend", TriggerEffect::Spend}};
const NameTable<Resource> RESOURCES{{"pressure", Resource::Pressure}, {"petals", Resource::Petals}, {"gusts", Resource::Gusts}, {"thorns", Resource::Thorns}};
const NameTable<ModifierCategory> CATEGORIES{
    {"movement", ModifierCategory::Movement}, {"targeting", ModifierCategory::Targeting}, {"projectile", ModifierCategory::Projectile}, {"geometry", ModifierCategory::Geometry},
    {"damage", ModifierCategory::Damage}, {"status", ModifierCategory::Status}, {"deployable", ModifierCategory::Deployable}, {"secondary", ModifierCategory::Secondary},
    {"animation", ModifierCategory::Animation}, {"visual", ModifierCategory::Visual}, {"resource", ModifierCategory::Resource}};
const NameTable<ExecutionPhase> PHASES{{"cast", ExecutionPhase::Cast}, {"travel", ExecutionPhase::Travel}, {"effect", ExecutionPhase::Effect}, {"aftermath", ExecutionPhase::Aftermath}};
const NameTable<OverlapRule> OVERLAPS{{"stack", OverlapRule::Stack}, {"sequence", OverlapRule::Sequence}, {"replace", OverlapRule::Replace}};
const NameTable<AbilityFeature> FEATURES{{"projectile", AbilityFeature::Projectile}, {"zone", AbilityFeature::Zone}, {"ally", AbilityFeature::Ally},
                                         {"strike", AbilityFeature::Strike}, {"guard", AbilityFeature::Guard}, {"node", AbilityFeature::Node}};
const NameTable<ModifierOp> OPERATIONS{{"set", ModifierOp::Set}, {"add", ModifierOp::Add}, {"multiply", ModifierOp::Multiply}, {"enable", ModifierOp::Enable},
                                       {"stage", ModifierOp::Stage}, {"reshape", ModifierOp::Reshape}, {"trigger", ModifierOp::Trigger}, {"tune", ModifierOp::Tune}};
const NameTable<AbilityFlag> FLAGS{{"any_direction", AbilityFlag::AnyDirection}, {"through_bodies", AbilityFlag::ThroughBodies}, {"evasive", AbilityFlag::Evasive},
                                   {"pierce", AbilityFlag::Pierce}, {"zone_follows", AbilityFlag::ZoneFollows}, {"full_circle", AbilityFlag::FullCircle}};

template <typename Enum>
const char* nameIn(const NameTable<Enum>& table, Enum value) {
    for (const auto& [name, known] : table)
        if (known == value) return name;
    return "?";
}

const NameTable<mm::Sfx>& soundNames() {
    static const NameTable<mm::Sfx> table = [] {
        NameTable<mm::Sfx> all;
        for (int s = 0; s < int(mm::Sfx::Count); ++s) all.emplace_back(mm::sfxName(mm::Sfx(s)), mm::Sfx(s));
        return all;
    }();
    return table;
}

void refuseUnknownKeys(const JsonReader& in, const std::set<std::string>& known) {
    for (const auto& [key, value] : in.json().obj)
        if (!known.contains(key)) in.complain("unbekanntes Feld '" + key + "'");
}

MotionDef readMotion(const JsonReader& in) {
    refuseUnknownKeys(in, {"mode", "distance", "start", "end", "accelerate", "decelerate", "skew", "bend", "height", "hang", "throughBodies"});
    MotionDef m;
    in.choice("mode", m.mode, MOTION_MODES, true);
    in.number("distance", m.distance, 0, m.mode == MotionMode::Grapple ? 30.0f : 12.0f, true);
    in.number("start", m.start, 0.01f, 2, true);
    in.number("end", m.end, 0.02f, LONGEST_ABILITY, true);
    in.number("accelerate", m.accelerate, 0, 1);
    in.number("decelerate", m.decelerate, 0, 1);
    in.number("skew", m.skew, -3.2f, 3.2f);
    in.number("bend", m.bend, -6.3f, 6.3f);
    in.number("height", m.height, 0, 4);
    in.number("hang", m.hang, 0, 0.9f);
    in.flag("throughBodies", m.throughBodies);
    if (m.start >= m.end) in.complain("'start' muss vor 'end' liegen");
    return m;
}

constexpr int FROST_LIMIT = 3, VENOM_LIMIT = 10;

ZoneDef readZone(const JsonReader& in) {
    refuseUnknownKeys(in, {"kind", "life", "radius", "tick", "heal", "damage", "slow", "burn", "burnTime", "guard", "ahead", "follows", "atStart", "pull", "stun", "knockback", "shield", "maxAlive", "growth", "growSeconds", "fuse", "fuel", "frost", "freeze", "shatters", "atTarget", "spacing",
                           "toss", "crash", "domino", "crawl", "shots", "last", "turn", "expose", "heir", "venom", "drain", "dazzle", "seeks", "repels", "batted"});
    ZoneDef z;
    in.choice("kind", z.kind, ZONE_KINDS, true);
    in.number("life", z.life, 0.1f, 60, true);
    in.number("radius", z.radius, 0.3f, 30, true);
    in.number("tick", z.tick, 0.1f, 30);
    in.number("heal", z.heal, 0, LARGEST);
    in.number("damage", z.damage, 0, LARGEST);
    in.number("slow", z.slow, 0, 0.9f);
    in.number("burn", z.burn, 0, LARGEST);
    in.number("burnTime", z.burnTime, 0, 20, z.burn > 0);
    in.number("guard", z.guard, 0, 0.9f);
    in.number("ahead", z.ahead, 0, 20);
    in.flag("atTarget", z.atTarget);
    in.number("spacing", z.spacing, 0, 6, z.kind == ZoneKind::Airstrike);
    in.number("pull", z.pull, 0, 6);
    in.number("stun", z.stun, 0, 5);
    in.number("knockback", z.knockback, 0, 8);
    in.number("shield", z.shield, 0, LARGEST);
    in.number("growth", z.growth, 0, 10);
    in.number("growSeconds", z.growSeconds, 0, 20);
    in.number("fuse", z.fuse, 0.2f, 5, z.kind == ZoneKind::Rift || z.kind == ZoneKind::Stillness || z.kind == ZoneKind::Mine || z.kind == ZoneKind::Airstrike || z.kind == ZoneKind::Golem || z.kind == ZoneKind::Judgement);
    in.number("fuel", z.fuel, 0, LARGEST);
    in.number("toss", z.toss, 0, 4);
    in.number("crash", z.crash, 0, LARGEST);
    in.number("domino", z.domino, 0, 1);
    in.number("crawl", z.crawl, 0, 8, z.kind == ZoneKind::Golem);
    in.number("shots", z.shots, 0, LARGEST);
    in.number("last", z.last, 0, 2);
    in.number("turn", z.turn, -3.2f, 3.2f);
    in.number("expose", z.expose, 0, 1);
    in.flag("heir", z.heir);
    in.number("maxAlive", z.maxAlive, 1, 12);
    in.number("drain", z.drain, 0, 1, z.kind == ZoneKind::Blood);
    in.number("dazzle", z.dazzle, 0, 0.9f);
    in.number("seeks", z.seeks, 0, 20);
    in.number("repels", z.repels, 0, 1);
    in.number("batted", z.batted, 0, 25);
    if (z.kind == ZoneKind::Judgement && z.fuse >= z.life) in.complain("'fuse' muss vor dem Ende von 'life' liegen");
    in.whole("frost", z.frost, 0, FROST_LIMIT);
    in.number("freeze", z.freeze, 0, 5);
    in.flag("shatters", z.shatters);
    in.whole("venom", z.venom, 0, VENOM_LIMIT);
    in.flag("follows", z.follows);
    in.flag("atStart", z.atStart);
    if (z.kind == ZoneKind::Mushroom && z.heal <= 0) in.complain("braucht 'heal'");
    if (z.kind == ZoneKind::Mushroom) z.maxAlive = float(MOST_MUSHROOMS);
    if (z.kind == ZoneKind::Echo) z.tick = z.life;
    return z;
}

void readMarkers(const JsonReader& in, SkillDef& s) {
    for (const JsonReader& m : in.list("markers")) {
        refuseUnknownKeys(m, {"time", "cue", "vfx", "scale", "shake", "weight"});
        if (s.markerCount >= int(MAX_ABILITY_MARKERS)) return m.complain("zu viele Marker");
        AbilityMarker marker;
        m.number("time", marker.time, 0.001f, LONGEST_ABILITY, true);
        m.choice("cue", marker.cue, CUES, true);
        m.choice("vfx", marker.vfx, EFFECTS);
        m.number("scale", marker.scale, 0, 10);
        m.number("shake", marker.shake, 0, 2);
        m.choice("weight", marker.weight, WEIGHTS);
        if (s.markerCount > 0 && marker.time < s.markers[size_t(s.markerCount - 1)].time) m.complain("Marker muessen nach der Zeit geordnet sein");
        s.markers[size_t(s.markerCount++)] = marker;
    }
    if (s.markerCount == 0) in.complain("braucht mindestens einen Marker");
}

void readBase(const JsonReader& in, SkillDef& s) {
    s.motion = readMotion(in.child("motion"));
    const JsonReader phases = in.child("phases"), cancel = in.child("cancel"), values = in.child("values"), sounds = in.child("sounds");
    phases.number("impact", s.impact, 0.01f, LONGEST_ABILITY, true);
    phases.number("recovery", s.recovery, 0.01f, LONGEST_ABILITY, true);
    phases.number("length", s.length, 0.05f, LONGEST_ABILITY, true);
    cancel.number("chainFrom", s.cancel.chainFrom, 0.01f, LONGEST_ABILITY, true);
    cancel.number("moveFrom", s.cancel.moveFrom, 0.01f, LONGEST_ABILITY, true);
    cancel.flag("interruptible", s.cancel.interruptible);
    in.choice("targeting", s.targeting, TARGETINGS);
    readMarkers(in, s);
    for (const auto& [name, value] : values.json().obj) {
        const int stat = abilityStatIndex(name);
        if (stat < 0) values.complain("unbekannter Wert '" + name + "'");
        else values.number(name.c_str(), abilityStats()[size_t(stat)].of(s), -LARGEST, LARGEST);
    }
    in.flag("pierce", s.pierce);
    in.flag("parries", s.parries);
    in.flag("burns", s.burns);
    if (in.has("zone")) s.zone = readZone(in.child("zone"));
    sounds.choice("cast", s.castSound, soundNames());
    sounds.choice("impact", s.impactSound, soundNames());
    if (!(s.impact < s.recovery && s.recovery < s.length && s.motion.end < s.length)) phases.complain("die Phasen liegen nicht in der Reihenfolge impact < recovery < length");
}

void readBreath(const JsonReader& in, BreathRule& b) {
    refuseUnknownKeys(in, {"gain", "parry", "power"});
    in.whole("gain", b.gain, 0, MAX_BREATH);
    in.whole("parry", b.parry, 0, MAX_BREATH);
    in.number("power", b.power, 0, 1);
}

void readCharge(const JsonReader& in, const SkillDef& s, ChargeRule& c) {
    refuseUnknownKeys(in, {"at", "seconds", "walk", "damage", "size", "knockback", "reach", "pierce", "spread"});
    in.number("at", c.at, 0.01f, LONGEST_ABILITY, true);
    in.number("seconds", c.seconds, 0.1f, 5, true);
    in.number("walk", c.walk, 0, 1);
    in.number("damage", c.damage, 1, 5);
    in.number("size", c.size, 1, 4);
    in.number("knockback", c.knockback, 1, 8);
    in.number("reach", c.reach, 1, 3);
    in.number("pierce", c.pierce, 0, 12);
    in.number("spread", c.spread, 0.1f, 1);
    if (c.at >= s.motion.start || c.at >= s.impact) in.complain("die Ladung muss vor Bewegung und Wirkung warten");
}

void readArmor(const JsonReader& in, ArmorRule& a) {
    refuseUnknownKeys(in, {"seconds", "shield", "haste", "dodge"});
    in.number("seconds", a.seconds, 0.5f, 60, true);
    in.number("shield", a.shield, 0, LARGEST);
    in.number("haste", a.haste, 0, 1);
    in.number("dodge", a.dodge, 0, 10);
}

constexpr float MOST_SHIFTED = 0.8f;

AbilityTrigger readTrigger(const JsonReader& in) {
    refuseUnknownKeys(in, {"op", "on", "effect", "vfx", "depth", "limit", "count", "every", "delay", "damage", "heal", "amount", "radius", "angle", "seconds", "stun",
                           "slow", "slowTime", "knockback", "burn", "burnTime", "iced", "charged", "zone", "later", "full", "venom", "resource"});
    AbilityTrigger t;
    in.choice("on", t.on, TRIGGER_EVENTS, true);
    in.choice("effect", t.effect, TRIGGER_EFFECTS, true);
    in.choice("vfx", t.vfx, EFFECTS);
    in.whole("depth", t.depth, 0, DEEPEST_GENERATION - 1);
    in.whole("limit", t.limit, 0, 20);
    in.whole("count", t.count, 1, 12);
    in.number("every", t.every, 0.4f, 10);
    in.number("delay", t.delay, 0, 1);
    in.number("damage", t.damage, 0, LARGEST);
    in.number("heal", t.heal, 0, LARGEST);
    in.number("amount", t.amount, 0, LARGEST);
    in.number("radius", t.radius, 0, 30);
    in.number("angle", t.angle, 0, 6.3f);
    in.number("seconds", t.seconds, 0, 60);
    in.number("stun", t.stun, 0, 5);
    in.number("slow", t.slow, 0, 0.9f);
    in.number("slowTime", t.slowTime, 0, 20);
    in.number("knockback", t.knockback, 0, 8);
    in.number("burn", t.burn, 0, LARGEST);
    in.number("burnTime", t.burnTime, 0, 20, t.burn > 0);
    in.number("iced", t.iced, 1, 5);
    in.whole("venom", t.venom, 0, VENOM_LIMIT);
    in.number("charged", t.charged, 1, 5);
    in.number("later", t.later, 0, 20);
    in.flag("full", t.full);
    in.choice("resource", t.resource, RESOURCES, t.effect == TriggerEffect::Spend);
    if (t.effect == TriggerEffect::Spend && t.damage <= 0 && t.heal <= 0 && t.amount <= 0 && t.seconds <= 0) in.complain("braucht 'damage', 'heal', 'amount' oder 'seconds'");
    if (t.effect == TriggerEffect::Spend && t.damage > 0 && t.radius <= 0) in.complain("braucht 'radius'");
    const bool harms = t.effect == TriggerEffect::Burst || t.effect == TriggerEffect::Volley || t.effect == TriggerEffect::Chain ||
                       t.effect == TriggerEffect::Tether || t.effect == TriggerEffect::Drain || t.effect == TriggerEffect::Harvest;
    if (harms && t.damage <= 0) in.complain("braucht 'damage'");
    if ((t.effect == TriggerEffect::Burst || t.effect == TriggerEffect::Chain || t.effect == TriggerEffect::Pull) && t.radius <= 0) in.complain("braucht 'radius'");
    if (t.effect == TriggerEffect::Mend && t.heal <= 0) in.complain("braucht 'heal'");
    if ((t.effect == TriggerEffect::Shield || t.effect == TriggerEffect::Guard || t.effect == TriggerEffect::Pull || t.effect == TriggerEffect::Haste ||
         t.effect == TriggerEffect::Empower || t.effect == TriggerEffect::Advance || t.effect == TriggerEffect::Deploy) && t.amount <= 0)
        in.complain("braucht 'amount'");
    if ((t.effect == TriggerEffect::Refund || t.effect == TriggerEffect::Quicken) && t.seconds <= 0) in.complain("braucht 'seconds' (Abklingzeit)");
    const bool shared = t.effect == TriggerEffect::Pact || t.effect == TriggerEffect::Grace || t.effect == TriggerEffect::Dazzle || t.effect == TriggerEffect::Overclock || t.effect == TriggerEffect::BloodBond;
    if ((shared || t.effect == TriggerEffect::Drain || t.effect == TriggerEffect::Harvest) && (t.amount <= 0 || t.amount > 1)) in.complain("braucht 'amount' als Anteil bis 1");
    if ((shared || t.effect == TriggerEffect::Nanites) && t.seconds <= 0) in.complain("braucht 'seconds'");
    if ((t.effect == TriggerEffect::Harvest || t.effect == TriggerEffect::Nanites || t.effect == TriggerEffect::BloodBond) && t.radius <= 0) in.complain("braucht 'radius'");
    if (t.effect == TriggerEffect::Nanites && t.heal <= 0) in.complain("braucht 'heal'");
    if (t.effect == TriggerEffect::Ignite && t.burn <= 0) in.complain("braucht 'burn'");
    if (t.effect == TriggerEffect::Swarm && (t.damage <= 0 || t.seconds <= 0 || t.count <= 0)) in.complain("braucht 'count', 'damage' und 'seconds'");
    if (t.effect == TriggerEffect::Overheat && (t.damage <= 0 || t.seconds <= 0)) in.complain("braucht 'damage' und 'seconds'");
    if ((t.effect == TriggerEffect::Mark || t.effect == TriggerEffect::Freeze || t.effect == TriggerEffect::Decoy || t.effect == TriggerEffect::Tether) && t.seconds <= 0) in.complain("braucht 'seconds'");
    if ((t.effect == TriggerEffect::ShareArmor || t.effect == TriggerEffect::Relieve || t.effect == TriggerEffect::Decoy) && t.radius <= 0) in.complain("braucht 'radius'");
    if ((t.effect == TriggerEffect::Erupt || t.effect == TriggerEffect::Vent) && t.damage <= 0) in.complain("braucht 'damage'");
    if ((t.effect == TriggerEffect::Vent || t.effect == TriggerEffect::Flash) && t.radius <= 0) in.complain("braucht 'radius'");
    const bool amongBlows = t.on == TriggerEvent::Hit || t.on == TriggerEvent::Kill || t.on == TriggerEvent::Impact || t.on == TriggerEvent::Heal || t.on == TriggerEvent::Travel;
    if (t.effect == TriggerEffect::Flash && amongBlows) in.complain("'flash' darf nicht mitten in einem Hieb versetzen");
    if (t.effect == TriggerEffect::Relieve && t.amount <= 0) in.complain("braucht 'amount'");
    const bool lessens = t.effect == TriggerEffect::Melt || t.effect == TriggerEffect::Weaken || t.effect == TriggerEffect::Bond;
    if (lessens && (t.amount <= 0 || t.amount > MOST_SHIFTED || t.seconds <= 0)) in.complain("braucht 'seconds' und 'amount' als Anteil");
    if ((t.effect == TriggerEffect::Bond || t.effect == TriggerEffect::Undying) && (t.radius <= 0 || t.seconds <= 0)) in.complain("braucht 'radius' und 'seconds'");
    if ((t.effect == TriggerEffect::Sever || t.effect == TriggerEffect::Scatter) && t.damage <= 0) in.complain("braucht 'damage'");
    if (t.effect == TriggerEffect::Scatter && t.seconds <= 0) in.complain("braucht 'seconds'");
    if (t.on == TriggerEvent::Severed && t.effect == TriggerEffect::Sever) in.complain("verborgene Schnitte duerfen keine neuen legen");
    if (t.effect == TriggerEffect::Toxin && (t.damage <= 0 || t.amount <= 0 || t.seconds <= 0)) in.complain("braucht 'damage', 'amount' und 'seconds'");
    if (t.effect == TriggerEffect::Shake && (t.damage <= 0 || t.radius <= 0 || t.seconds <= 0)) in.complain("braucht 'damage', 'radius' und 'seconds'");
    const bool feedsItself = (t.on == TriggerEvent::PreyFull && t.effect == TriggerEffect::Prey) || (t.on == TriggerEvent::ToxinSpent && t.effect == TriggerEffect::Toxin) ||
                             (t.on == TriggerEvent::Quaked && t.effect == TriggerEffect::Shake);
    if (feedsItself) in.complain("ein Ereignis darf seine eigene Wirkung nicht neu ausloesen");
    if (t.effect == TriggerEffect::Shade && (t.amount <= 0 || t.amount > 1 || t.radius <= 0 || t.seconds <= 0)) in.complain("braucht 'radius', 'seconds' und 'amount' als Anteil bis 1");
    if (t.effect == TriggerEffect::Thread && (t.damage <= 0 || t.seconds <= 0 || t.radius > 7)) in.complain("braucht 'damage' und 'seconds', 'radius' bis 7");
    if (t.effect == TriggerEffect::Tighten && t.damage <= 0) in.complain("braucht 'damage'");
    if (t.effect == TriggerEffect::Kindle && (t.damage <= 0 || t.seconds <= 0 || t.amount <= 0 || t.amount > 3)) in.complain("braucht 'damage', 'seconds' und 'amount' bis 3");
    if (t.on == TriggerEvent::ShadeStruck && (t.effect == TriggerEffect::Shade || t.effect == TriggerEffect::Strike)) in.complain("der Schatten darf sich nicht selbst rufen");
    if (t.on == TriggerEvent::ThreadCut && (t.effect == TriggerEffect::Thread || t.effect == TriggerEffect::Tighten)) in.complain("ein Fadenschnitt darf keine neuen Faeden ziehen oder reissen");
    if ((t.effect == TriggerEffect::Polarize || t.effect == TriggerEffect::Bristle) && (t.damage <= 0 || t.radius <= 0)) in.complain("braucht 'damage' und 'radius'");
    if (t.effect == TriggerEffect::Polarize && t.seconds <= 0) in.complain("braucht 'seconds'");
    if (t.effect == TriggerEffect::Current && (t.radius <= 0 || t.seconds <= 0 || t.amount <= 0 || t.amount > 0.5f)) in.complain("braucht 'radius', 'seconds' und 'amount' als Anteil bis 0,5");
    if (t.on == TriggerEvent::Clashed && t.effect == TriggerEffect::Polarize) in.complain("ein Zusammenprall darf nicht neu aufladen");
    if (t.on == TriggerEvent::Undertow && t.effect == TriggerEffect::Current) in.complain("ein Sog darf keinen neuen Strom legen");
    if (t.on == TriggerEvent::ThornStruck && t.effect == TriggerEffect::Thorns) in.complain("stechende Dornen duerfen nicht nachwachsen");
    if (t.effect == TriggerEffect::Tide && (t.amount <= 0 || t.amount > 1)) in.complain("braucht 'amount' als Anteil bis 1");
    if (t.effect == TriggerEffect::Spore && (t.damage <= 0 || t.seconds <= 0 || t.radius <= 0)) in.complain("braucht 'damage', 'seconds' und 'radius'");
    if (t.on == TriggerEvent::Flooded && t.effect == TriggerEffect::Tide) in.complain("eine grosse Flut darf keine neue Flut rufen");
    if ((t.on == TriggerEvent::Sprouted || t.on == TriggerEvent::MushroomEaten) && t.effect == TriggerEffect::Spore) in.complain("Heilpilze duerfen keine neuen Sporen saeen");
    if ((t.effect == TriggerEffect::Zone || t.effect == TriggerEffect::Spore) != in.has("zone")) in.complain("'zone' gehoert genau zu den Wirkungen 'zone' und 'spore'");
    return t;
}

void readOwnTriggers(const JsonReader& in, SkillDef& s) {
    for (const JsonReader& t : in.list("triggers")) {
        if (s.triggerCount >= MAX_TRIGGERS) return t.complain("zu viele Ausloeser");
        const AbilityTrigger own = readTrigger(t);
        const bool fixedMoment = own.on == TriggerEvent::Start || own.on == TriggerEvent::Effect || own.on == TriggerEvent::StageEnd || own.on == TriggerEvent::Finale;
        if (fixedMoment || own.effect == TriggerEffect::Zone) t.complain("die Grundform kennt nur Antworten auf Ereignisse, ohne Zone");
        s.triggers[size_t(s.triggerCount++)] = own;
    }
}

ModifierOperation readOperation(const JsonReader& in) {
    ModifierOperation o;
    in.choice("op", o.op, OPERATIONS, true);
    switch (o.op) {
        case ModifierOp::Set:
        case ModifierOp::Add:
        case ModifierOp::Multiply: {
            refuseUnknownKeys(in, {"op", "stat", "value"});
            const std::string name = in.text("stat", true);
            o.stat = abilityStatIndex(name);
            if (o.stat < 0) in.complain("unbekannter Wert '" + name + "'");
            in.number("value", o.value, -LARGEST, LARGEST, true);
            break;
        }
        case ModifierOp::Enable:
            refuseUnknownKeys(in, {"op", "flag"});
            in.choice("flag", o.flag, FLAGS, true);
            break;
        case ModifierOp::Reshape:
            refuseUnknownKeys(in, {"op", "mode", "height", "bend"});
            in.choice("mode", o.stage.mode, MOTION_MODES, true);
            in.number("height", o.stage.height, 0, 4, o.stage.mode == MotionMode::Leap);
            in.number("bend", o.stage.bend, -6.3f, 6.3f, o.stage.mode == MotionMode::Curve);
            break;
        case ModifierOp::Stage:
            refuseUnknownKeys(in, {"op", "mode", "aim", "distance", "seconds", "pause", "height", "bend", "through", "evasive", "recast", "recasts", "brush"});
            in.choice("mode", o.stage.mode, MOTION_MODES, true);
            in.choice("aim", o.stage.aim, STAGE_AIMS, true);
            in.number("distance", o.stage.distance, 0.5f, 12, true);
            in.number("seconds", o.stage.end, 0.08f, 1.5f, true);
            o.stage.start = 0.07f;
            in.number("pause", o.stage.start, 0.06f, 0.6f);
            in.number("height", o.stage.height, 0, 4, o.stage.mode == MotionMode::Leap);
            in.number("bend", o.stage.bend, -6.3f, 6.3f, o.stage.mode == MotionMode::Curve);
            in.flag("through", o.stage.throughBodies);
            in.flag("evasive", o.stage.evasive);
            in.number("recast", o.recast, 0, 3);
            in.number("brush", o.stage.brush, 0, 1);
            in.whole("recasts", o.recasts, 1, 6);
            break;
        case ModifierOp::Trigger:
            o.trigger = readTrigger(in);
            if (in.has("zone")) o.zone = readZone(in.child("zone"));
            if (o.trigger.effect == TriggerEffect::Spore && o.zone.kind != ZoneKind::Mushroom) in.complain("Sporen wachsen nur zu einer Zone 'mushroom'");
            break;
        case ModifierOp::Tune: {
            refuseUnknownKeys(in, {"op", "effect", "on", "field", "by"});
            in.choice("effect", o.trigger.effect, TRIGGER_EFFECTS, true);
            in.choice("on", o.trigger.on, TRIGGER_EVENTS);
            o.anyMoment = !in.has("on");
            const std::string name = in.text("field", true);
            o.field = triggerFieldIndex(name);
            if (o.field < 0) in.complain("unbekanntes Feld '" + name + "'");
            in.number("by", o.value, -0.5f, 1, true);
            break;
        }
    }
    return o;
}

void readAccent(const JsonReader& in, AnimationAccent& a) {
    refuseUnknownKeys(in, {"spins", "lean", "crouch", "twist", "reach"});
    in.number("spins", a.spins, -3, 3);
    in.number("lean", a.lean, -1, 1);
    in.number("crouch", a.crouch, 0, 0.4f);
    in.number("twist", a.twist, -1.2f, 1.2f);
    in.number("reach", a.reach, 0, 1);
}

EvolutionRank readNode(const JsonReader& in, int directionIndex, int rank) {
    refuseUnknownKeys(in, {"id", "requires", "name", "text", "category", "phase", "priority", "compatibility", "operations", "animation", "visual", "bound"});
    EvolutionRank r;
    AbilityModifier& m = r.modifier;
    m.id = in.text("id", true);
    m.direction = directionIndex;
    m.rank = rank;
    r.previous = in.text("requires");
    r.name = in.text("name", true);
    r.text = in.text("text", true);
    in.choice("category", m.category, CATEGORIES, true);
    in.choice("phase", m.phase, PHASES, true);
    in.whole("priority", m.priority, 0, 1000, true);
    const JsonReader compatibility = in.child("compatibility");
    compatibility.choice("overlap", m.overlap, OVERLAPS, true);
    if (const JsonVal* needs = compatibility.json().get("needs"))
        for (const JsonVal& need : needs->arr) {
            const auto known = std::find_if(FEATURES.begin(), FEATURES.end(), [&](const auto& f) { return need.asStr() == f.first; });
            if (known == FEATURES.end()) compatibility.complain("unbekannte Voraussetzung '" + need.asStr() + "'");
            else m.needs.push_back(known->second);
        }
    for (const JsonReader& o : in.list("operations")) m.operations.push_back(readOperation(o));
    if (m.operations.empty()) in.complain("braucht mindestens eine Operation");
    for (ModifierOperation& o : m.operations) o.trigger.source = directionIndex;
    if (in.has("animation")) readAccent(in.child("animation"), m.accent);
    const JsonReader visual = in.child("visual");
    refuseUnknownKeys(visual, {"gears", "arcs", "embers", "ghosts", "size"});
    visual.whole("gears", m.gears, 0, 4);
    visual.whole("arcs", m.arcs, 0, 4);
    visual.whole("embers", m.embers, 0, 6);
    visual.whole("ghosts", m.ghosts, 0, 4);
    visual.number("size", m.size, 0, 1);
    return r;
}

EvolutionRank readRank(const JsonReader& in, const std::string& ability, const std::string& direction, int directionIndex, int rank) {
    EvolutionRank r = readNode(in, directionIndex, rank);
    in.flag("bound", r.bound);
    const std::string line = ability + "." + direction + ".";
    if (r.modifier.id != line + std::to_string(rank)) in.complain("'id' muss '" + line + std::to_string(rank) + "' heissen");
    if (r.previous != (rank > 1 ? line + std::to_string(rank - 1) : std::string())) in.complain("'requires' muss den Rang davor nennen");
    return r;
}

EvolutionDefinition readDirection(const JsonReader& in, const std::string& ability, int index) {
    refuseUnknownKeys(in, {"id", "name", "text", "colour", "ranks", "core", "ways"});
    EvolutionDefinition d;
    d.id = in.text("id", true);
    d.name = in.text("name", true);
    d.text = in.text("text", true);
    in.colour("colour", d.colour);
    if (in.has("ways")) {
        d.tiered = true;
        d.ranks[0] = readRank(in.child("core"), ability, d.id, index, 1);
        const std::vector<JsonReader> ways = in.list("ways");
        if (ways.size() != d.ways.size()) in.complain("braucht genau drei Richtungen in 'ways'");
        for (size_t w = 0; w < std::min(ways.size(), d.ways.size()); ++w) d.ways[w] = {ways[w].text("name", true), ways[w].text("text", true)};
        return d;
    }
    const std::vector<JsonReader> ranks = in.list("ranks");
    if (ranks.size() != size_t(EVOLUTION_RANKS)) in.complain("braucht genau drei Raenge");
    for (size_t r = 0; r < std::min(ranks.size(), size_t(EVOLUTION_RANKS)); ++r) d.ranks[r] = readRank(ranks[r], ability, d.id, index, int(r) + 1);
    return d;
}

struct BoostKind {
    StatBoost small, large;
};
using BoostKinds = std::map<std::string, BoostKind>;

constexpr std::array<std::pair<const char*, HeroStat>, HERO_STATS> BOOSTED_STATS{{{"attack", HeroStat::Attack},
                                                                                  {"armor", HeroStat::Armor},
                                                                                  {"critChance", HeroStat::CritChance},
                                                                                  {"critDamage", HeroStat::CritDamage},
                                                                                  {"healingPower", HeroStat::HealingPower},
                                                                                  {"healing", HeroStat::Healing},
                                                                                  {"speed", HeroStat::Speed},
                                                                                  {"recovery", HeroStat::Recovery}}};

BoostKinds readBoosts(const JsonReader& in) {
    constexpr float SMALLEST_BOOST = 0.01f, LARGEST_BOOST = 20;
    BoostKinds kinds;
    for (const JsonReader& b : in.list("boosts")) {
        refuseUnknownKeys(b, {"id", "small", "large"});
        const std::string id = b.text("id", true);
        const auto known = std::find_if(BOOSTED_STATS.begin(), BOOSTED_STATS.end(), [&](const auto& s) { return id == s.first; });
        if (known == BOOSTED_STATS.end()) {
            b.complain("unbekannter Wert '" + id + "'");
            continue;
        }
        BoostKind kind;
        kind.small.stat = kind.large.stat = known->second;
        b.number("small", kind.small.amount, SMALLEST_BOOST, LARGEST_BOOST, true);
        b.number("large", kind.large.amount, SMALLEST_BOOST, LARGEST_BOOST, true);
        if (!kinds.emplace(id, kind).second) b.complain("'" + id + "' doppelt");
    }
    if (kinds.size() != HERO_STATS) in.complain("'boosts' muss jeden Heldenwert genau einmal nennen");
    return kinds;
}

std::vector<std::string> wordsOf(const std::string& line) {
    std::istringstream in(line);
    return {std::istream_iterator<std::string>(in), std::istream_iterator<std::string>()};
}

std::string roman(int number) {
    constexpr std::pair<int, const char*> DIGITS[] = {{10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
    std::string out;
    for (const auto& [value, digit] : DIGITS)
        for (; number >= value; number -= value) out += digit;
    return out;
}

EvolutionRank facetRank(const JsonReader& in) {
    refuseUnknownKeys(in, {"id", "name", "text", "add", "operations", "special", "visual"});
    EvolutionRank r;
    in.flag("special", r.special);
    r.name = in.text("name", true);
    r.text = in.text("text", true);
    AbilityModifier& m = r.modifier;
    m.category = ModifierCategory::Damage;
    for (const auto& [stat, value] : in.child("add").json().obj) {
        ModifierOperation o;
        o.op = ModifierOp::Add;
        o.stat = abilityStatIndex(stat);
        o.value = float(value.num);
        if (o.stat < 0 || o.value == 0) in.complain("'add' nennt keinen bekannten Wert: " + stat);
        else m.operations.push_back(o);
    }
    for (const JsonReader& o : in.list("operations")) m.operations.push_back(readOperation(o));
    const bool brings = std::any_of(m.operations.begin(), m.operations.end(), [](const ModifierOperation& o) { return o.op == ModifierOp::Trigger; });
    if (brings && !r.special) in.complain("nur ein Knoten mit 'special' bringt einen Ausloeser");
    if (m.operations.empty()) in.complain("braucht mindestens einen Wert in 'add' oder 'operations'");
    if (in.has("visual")) in.child("visual").whole("ghosts", m.ghosts, 0, 4);
    return r;
}

std::vector<std::string> spokesOf(const JsonReader& in, const char* key, int count) {
    std::vector<std::string> spokes;
    if (const JsonVal* rows = in.json().get(key))
        for (const JsonVal& row : rows->arr) spokes.push_back(row.asStr());
    if (spokes.size() != size_t(count)) in.complain(std::string("'") + key + "' braucht drei Speichen je Pfad");
    spokes.resize(size_t(count));
    return spokes;
}

float boostWeight(const EvolutionBalance& balance, int node) {
    return isRankNode(node) ? balance.rankBoost[size_t(rankOfNode(node) - 1)] : 1.0f;
}

/** Only a third of a path in tiers can be taken, so each of its nodes gives more. */
float tieredWeight(const EvolutionBalance& balance, const AbilityDefinition& a, int node) {
    constexpr float SMALL_NODE = 3, KEY_NODE = 1.5f;
    if (!a.tiered(node)) return 1;
    return a.isKey(node) ? KEY_NODE * balance.rankBoost[size_t(a.keyNumber(node) - 1)] : SMALL_NODE;
}

void giveBoost(const JsonReader& in, const BoostKinds& kinds, const std::string& value, float weight, bool large, EvolutionRank& r) {
    const auto kind = kinds.find(value);
    if (kind == kinds.end()) return in.complain("unbekannter Heldenwert '" + value + "'");
    StatBoost boost = large ? kind->second.large : kind->second.small;
    boost.amount *= weight;
    r.boosts.push_back(boost);
}

EvolutionRank& rankAt(AbilityDefinition& a, int node) {
    return a.directions[size_t(directionOfNode(node))].ranks[size_t(rankOfNode(node) - 1)];
}

void readWeb(const JsonReader& in, const BoostKinds& boosts, const EvolutionBalance& balance, AbilityDefinition& a) {
    std::map<std::string, EvolutionRank> facets;
    for (const JsonReader& f : in.list("facets")) facets[f.text("id", true)] = facetRank(f);
    a.web.assign(size_t(EVOLUTION_NODES), {});
    const std::vector<std::string> improvements = spokesOf(in, "web", a.paths * SPOKES_PER_DIRECTION), stats = spokesOf(in, "stats", a.paths * SPOKES_PER_DIRECTION);
    std::map<std::string, int> used;
    for (int spoke = 0; spoke < a.paths * SPOKES_PER_DIRECTION; ++spoke) {
        const std::vector<std::string> words = wordsOf(improvements[size_t(spoke)]), values = wordsOf(stats[size_t(spoke)]);
        if (words.size() != size_t(EVOLUTION_RINGS) || values.size() != size_t(EVOLUTION_RINGS)) return in.complain("jede Speiche braucht neun Eintraege");
        for (int ring = 0; ring < EVOLUTION_RINGS; ++ring) {
            const int node = webNode(spoke, ring);
            const std::string &word = words[size_t(ring)], &value = values[size_t(ring)];
            const bool ranked = isRankNode(node) && !a.tiered(node);
            if (ranked != (word == "*")) return in.complain("'*' gehoert genau an die Raenge");
            if (word == "*") {
                giveBoost(in, boosts, value, boostWeight(balance, node), false, rankAt(a, node));
                continue;
            }
            const auto facet = facets.find(word);
            if (facet == facets.end()) return in.complain("unbekannte Facette '" + word + "'");
            EvolutionRank& r = a.web[size_t(node)];
            r = facet->second;
            if (r.special != ((a.tiered(node) && a.isKey(node)) || a.isAnswer(node))) return in.complain("'" + word + "' steht am falschen Platz: Knoten mit eigener Wirkung haben feste Plaetze");
            if (!r.special) r.name += " " + roman(++used[word]);
            const bool key = a.tiered(node);
            giveBoost(in, boosts, value, tieredWeight(balance, a, node), !key && ring == EVOLUTION_RINGS - 1, r);
            r.modifier.id = a.id + ".web." + std::to_string(spoke) + "." + std::to_string(ring);
            r.modifier.priority = 600 + node;
            r.modifier.direction = directionOfSpoke(spoke);
            for (ModifierOperation& o : r.modifier.operations) o.trigger.source = r.modifier.direction;
        }
    }
}

void refuseClashingReplacements(const JsonReader& in, const AbilityDefinition& a) {
    std::map<std::string, float> replaced;
    size_t triggers = size_t(a.base.triggerCount), stages = 0, zones = 0;
    for (int node = 0; node < a.nodeCount(); ++node) {
        if (a.tiered(node)) continue;
        for (const ModifierOperation& o : a.node(node).modifier.operations) {
            std::string property;
            if (o.op == ModifierOp::Set && o.stat >= 0) property = abilityStats()[size_t(o.stat)].name;
            if (o.op == ModifierOp::Reshape) property = "motion.mode";
            if (!property.empty() && !replaced.emplace(property, o.value).second && (o.op == ModifierOp::Reshape || replaced[property] != o.value)) in.complain("zwei Raenge ersetzen '" + property + "': einer ginge verloren");
            triggers += o.op == ModifierOp::Trigger;
            stages += o.op == ModifierOp::Stage;
            zones += o.op == ModifierOp::Trigger && o.trigger.effect == TriggerEffect::Zone;
        }
    }
    if (triggers > size_t(MAX_TRIGGERS)) in.complain("zu viele Ausloeser zusammen");
    if (stages > size_t(MAX_EXTRA_STAGES)) in.complain("zu viele Bewegungsstufen zusammen");
    if (zones > size_t(MAX_EXTRA_ZONES)) in.complain("zu viele Zonen zusammen");
}

AbilityId abilityIdOf(const std::string& name, int& newcomers) {
    for (const auto& [known, id] : KNOWN_ABILITIES)
        if (name == known) return id;
    return AbilityId(int(AbilityId::Count) + newcomers++);
}

std::unique_ptr<AbilityDefinition> readAbility(const JsonReader& in, int classIndex, int slot, const BoostKinds& boosts, const EvolutionBalance& balance, int& newcomers) {
    refuseUnknownKeys(in, {"id", "name", "hint", "look", "motion", "phases", "cancel", "targeting", "markers", "values", "charge", "armor", "pierce", "parries", "burns", "zone", "triggers", "breath", "sounds", "directions", "facets", "web", "stats"});
    auto a = std::make_unique<AbilityDefinition>();
    a->id = in.text("id", true);
    a->name = in.text("name", true);
    a->hint = in.text("hint", true);
    a->classIndex = classIndex;
    a->slot = slot;
    readBase(in, a->base);
    readOwnTriggers(in, a->base);
    if (in.has("breath")) readBreath(in.child("breath"), a->base.breath);
    if (in.has("charge")) readCharge(in.child("charge"), a->base, a->base.charge);
    if (in.has("armor")) readArmor(in.child("armor"), a->base.armor);
    a->base.id = abilityIdOf(a->id, newcomers);
    a->base.look = a->base.id;
    in.choice("look", a->base.look, KNOWN_ABILITIES, a->base.id >= AbilityId::Count);
    a->base.key = a->id.c_str();
    a->base.name = a->name.c_str();
    a->base.hint = a->hint.c_str();
    const std::vector<JsonReader> directions = in.list("directions");
    if (directions.size() != size_t(FIRST_DIRECTIONS) && directions.size() != size_t(EVOLUTION_DIRECTIONS)) in.complain("braucht drei oder sechs Entwicklungsrichtungen");
    a->paths = directions.size() == size_t(EVOLUTION_DIRECTIONS) ? EVOLUTION_DIRECTIONS : FIRST_DIRECTIONS;
    for (size_t d = 0; d < std::min(directions.size(), size_t(a->paths)); ++d) a->directions[d] = readDirection(directions[d], a->id, int(d));
    readWeb(in, boosts, balance, *a);
    refuseClashingReplacements(in, *a);
    return a;
}

std::string readText(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

uint64_t mixText(uint64_t hash, const std::string& text) {
    constexpr uint64_t FNV_PRIME = 1099511628211ull;
    for (const char c : text) hash = (hash ^ uint8_t(c)) * FNV_PRIME;
    return hash;
}

bool parseFile(const std::string& path, AbilityLibrary& library, JsonVal& out, std::vector<std::string>& problems) {
    const std::string text = readText(path);
    if (!text.empty() && mm::parseJson(text, out) && out.kind == JsonVal::Obj) {
        library.fingerprint = mixText(library.fingerprint, text);
        return true;
    }
    problems.push_back(path + ": fehlt oder ist kein gueltiges JSON");
    return false;
}

void readBalance(const JsonReader& in, EvolutionBalance& b) {
    refuseUnknownKeys(in, {"startPoints", "pointsPerLevel", "rankCost", "minorCost", "notableCost", "tierKeyCost", "tierCost", "resetCost", "evolvedDamage", "evolvedHealing", "boosts", "rankBoost"});
    if (const JsonVal* weights = in.json().get("rankBoost"); weights && weights->arr.size() == size_t(EVOLUTION_RANKS))
        for (size_t r = 0; r < weights->arr.size(); ++r) b.rankBoost[r] = std::clamp(weights->arr[r].asFloat(), 1.0f, 50.0f);
    else in.complain("'rankBoost' braucht drei Zahlen");
    in.whole("startPoints", b.startPoints, 0, 200, true);
    in.number("pointsPerLevel", b.pointsPerLevel, 0, 10, true);
    in.whole("resetCost", b.resetCost, 0, 1000000);
    in.whole("minorCost", b.minorCost, 1, 100, true);
    in.whole("notableCost", b.notableCost, 1, 100, true);
    in.whole("tierCost", b.tierCost, 1, 100, true);
    const JsonVal* keys = in.json().get("tierKeyCost");
    if (!keys || keys->arr.size() != b.tierKeyCost.size()) in.complain("'tierKeyCost' braucht drei Zahlen");
    else
        for (size_t k = 0; k < b.tierKeyCost.size(); ++k) b.tierKeyCost[k] = std::clamp(keys->arr[k].asInt(), 1, 100);
    in.number("evolvedDamage", b.evolvedDamage, 0.01f, 10);
    in.number("evolvedHealing", b.evolvedHealing, 0.01f, 10);
    const JsonVal* cost = in.json().get("rankCost");
    if (!cost || cost->arr.size() != size_t(EVOLUTION_RANKS)) return in.complain("'rankCost' braucht drei Zahlen");
    for (size_t r = 0; r < cost->arr.size(); ++r) {
        b.rankCost[r] = cost->arr[r].asInt();
        if (b.rankCost[r] < 1 || b.rankCost[r] > 100) in.complain("'rankCost' muss zwischen 1 und 100 liegen");
    }
}

/** The triggers of one blow, dressed as a small ability of the path so that everything which answers to triggers knows them. */
std::unique_ptr<AbilityDefinition> readCarrier(const JsonReader& in, const AbilityDefinition& kin, const std::string& id, int path, int& newcomers) {
    constexpr float FULL_THEME = 1.0f;
    auto carrier = std::make_unique<AbilityDefinition>();
    carrier->id = id, carrier->name = kin.directions[size_t(path)].name;
    carrier->classIndex = kin.classIndex, carrier->slot = BASIC_SLOT, carrier->paths = kin.paths;
    SkillDef& s = carrier->base;
    s.id = abilityIdOf(id, newcomers), s.look = kin.base.look;
    s.key = carrier->id.c_str(), s.name = carrier->name.c_str();
    s.damage = 0;
    for (int d = 0; d < kin.paths; ++d) s.evolution.colour[size_t(d)] = kin.directions[size_t(d)].colour;
    s.evolution.theme[size_t(path)] = FULL_THEME, s.evolution.blend = kin.directions[size_t(path)].colour, s.evolution.strength = FULL_THEME;
    for (const JsonReader& t : in.list("triggers")) {
        if (s.triggerCount >= MAX_TRIGGERS) break;
        AbilityTrigger own = readTrigger(t);
        const bool known = own.on == TriggerEvent::Hit || own.on == TriggerEvent::Effect || own.on == TriggerEvent::Strike;
        if (!known) t.complain("ein Grundangriff kennt nur 'effect', 'strike' und 'hit'");
        own.source = path, own.vfx = pictureOf(own);
        if (t.has("zone") && s.zoneCount < MAX_EXTRA_ZONES) own.zone = s.zoneCount, s.zones[size_t(s.zoneCount++)] = readZone(t.child("zone"));
        s.burns = s.burns || own.burn > 0;
        s.triggers[size_t(s.triggerCount++)] = own;
    }
    return carrier;
}

AttackStep readAttackStep(const JsonReader& in) {
    constexpr float LONGEST_PHASE = 1.5f;
    refuseUnknownKeys(in, {"move", "time", "damage", "range", "arc", "advance", "wave", "heal", "knockback", "threat", "notches", "pellets", "spread", "homing", "pierces", "triggers"});
    AttackStep s;
    if (const std::string move = in.text("move", true); !parseAttackMove(move, s.move)) in.complain("unbekannte Bewegung '" + move + "'");
    const JsonVal* time = in.json().get("time");
    if (time && time->arr.size() == 3) s.windup = time->arr[0].asFloat(), s.active = time->arr[1].asFloat(), s.recovery = time->arr[2].asFloat();
    else in.complain("'time' braucht Ausholen, Treffen und Ausklang");
    if (s.windup < 0 || s.active < 0 || s.recovery <= 0 || s.duration() > LONGEST_PHASE) in.complain("'time' ist ungueltig");
    in.number("damage", s.damage, 0, LARGEST, true);
    in.number("range", s.range, 0, 60, true);
    in.number("arc", s.arc, 0, FULL_CIRCLE_CONE, true);
    in.number("advance", s.advance, 0, 3);
    in.number("heal", s.heal, 0, LARGEST);
    in.number("knockback", s.knockback, 0, 8);
    in.number("threat", s.threat, 0, 10);
    in.whole("notches", s.notches, 0, 5);
    in.whole("pellets", s.pellets, 1, 9);
    in.number("spread", s.spread, 0, 0.5f, s.pellets > 1);
    in.number("homing", s.homing, 0, 10);
    in.whole("pierces", s.pierces, 0, 20);
    if (const JsonVal* wave = in.json().get("wave"); wave && wave->arr.size() == 2) s.waveRange = wave->arr[0].asFloat(), s.waveWidth = wave->arr[1].asFloat();
    s.stagger = !shootsWith(s.move);
    return s;
}

BasicAttack readAttack(const JsonReader& in, const AbilityDefinition& kin, const std::string& id, int path, AbilityLibrary& library, int& newcomers) {
    constexpr float WAVE_SPEED = 26, SHOT_SPEED = 52;
    refuseUnknownKeys(in, {"name", "text", "shots", "speed", "steps"});
    BasicAttack a;
    a.name = in.text("name", true), a.text = in.text("text", true);
    const std::vector<JsonReader> steps = in.list("steps");
    if (steps.empty() || steps.size() > a.step.size()) in.complain("braucht einen bis vier Schritte");
    a.steps = uint8_t(std::min(steps.size(), a.step.size()));
    for (size_t k = 0; k < size_t(a.steps); ++k) {
        a.step[k] = readAttackStep(steps[k]);
        if (!steps[k].has("triggers")) continue;
        if (path < 0) {
            steps[k].complain("die Grundform hat keine Ausloeser");
            continue;
        }
        library.carriers.push_back(readCarrier(steps[k], kin, id + "." + std::to_string(k + 1), path, newcomers));
        a.step[k].carrier = library.carriers.back()->base.id;
    }
    a.projectile = shootsWith(a.step[RIFLE_SHOT].move);
    a.projectileSpeed = a.projectile ? SHOT_SPEED : WAVE_SPEED;
    in.number("speed", a.projectileSpeed, 10, 200);
    in.whole("shots", a.heatShots, 2, 20, a.projectile);
    if (a.projectile && (a.steps <= RIFLE_VENT || a.step[RIFLE_VENT].move != AttackMove::Vent)) in.complain("ein Gewehr braucht nach dem Schuss den Schritt 'dampf_ablassen'");
    if (a.projectile) a.steps = 1;
    return a;
}

void readAttacks(const JsonReader& root, AbilityLibrary& library, int& newcomers) {
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const auto kin = std::find_if(library.abilities.begin(), library.abilities.end(), [&](const auto& a) { return a->classIndex == c; });
        if (kin == library.abilities.end()) continue;
        const std::string cls = CLASS_FILES[c];
        if (!root.has(cls.c_str())) {
            root.complain("Grundangriffe fuer '" + cls + "' fehlen");
            continue;
        }
        const JsonReader forms = root.child(cls.c_str());
        std::set<std::string> known{"plain"};
        for (int form = PLAIN_FORM; form <= (*kin)->paths; ++form) {
            const std::string path = form == PLAIN_FORM ? "plain" : (*kin)->directions[size_t(form - 1)].id;
            known.insert(path);
            if (forms.has(path.c_str())) library.attacks[size_t(c)][size_t(form)] = readAttack(forms.child(path.c_str()), **kin, cls + "." + path, form - 1, library, newcomers);
            else forms.complain("der Grundangriff '" + path + "' fehlt");
        }
        refuseUnknownKeys(forms, known);
    }
}

DodgeForm readDodge(const JsonReader& in, const AbilityDefinition& kin, const std::string& id, int path, AbilityLibrary& library, int& newcomers) {
    refuseUnknownKeys(in, {"name", "text", "move", "distance", "burst", "energy", "triggers"});
    DodgeForm f;
    f.name = in.text("name", true), f.text = in.text("text", true);
    if (const std::string move = in.text("move", true); !parseDodgeMove(move, f.move)) in.complain("unbekannte Bewegung '" + move + "'");
    in.number("distance", f.distance, 1, 9, true);
    in.number("burst", f.burst, 0.08f, 0.4f, true);
    in.number("energy", f.energy, 10, 60, true);
    if (in.has("triggers")) {
        if (path < 0) in.complain("die Grundform hat keine Ausloeser");
        else library.carriers.push_back(readCarrier(in, kin, id, path, newcomers)), f.carrier = library.carriers.back()->base.id;
    }
    return f;
}

FlightForm readFlight(const JsonReader& in) {
    refuseUnknownKeys(in, {"name", "text", "move", "speed", "climb", "drain", "turn"});
    FlightForm f;
    f.name = in.text("name", true), f.text = in.text("text", true);
    if (const std::string move = in.text("move", true); !parseFlightMove(move, f.move)) in.complain("unbekannte Bewegung '" + move + "'");
    in.number("speed", f.speed, 6, 20, true);
    in.number("climb", f.climb, 0.5f, 2);
    in.number("drain", f.drain, 0.4f, 2.5f);
    in.number("turn", f.turn, 0.3f, 3);
    return f;
}

MoveForm readMovement(const JsonReader& in, const AbilityDefinition& kin, const std::string& id, int path, AbilityLibrary& library, int& newcomers) {
    refuseUnknownKeys(in, {"dodge", "flight"});
    MoveForm m;
    if (in.has("dodge")) m.dodge = readDodge(in.child("dodge"), kin, id, path, library, newcomers);
    else in.complain("'dodge' fehlt");
    if (in.has("flight")) m.flight = readFlight(in.child("flight"));
    else in.complain("'flight' fehlt");
    return m;
}

void readMovements(const JsonReader& root, AbilityLibrary& library, int& newcomers) {
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const auto kin = std::find_if(library.abilities.begin(), library.abilities.end(), [&](const auto& a) { return a->classIndex == c; });
        if (kin == library.abilities.end()) continue;
        const std::string cls = CLASS_FILES[c];
        if (!root.has(cls.c_str())) {
            root.complain("Bewegungsformen fuer '" + cls + "' fehlen");
            continue;
        }
        const JsonReader forms = root.child(cls.c_str());
        std::set<std::string> known{"plain"};
        for (int form = PLAIN_FORM; form <= (*kin)->paths; ++form) {
            const std::string path = form == PLAIN_FORM ? "plain" : (*kin)->directions[size_t(form - 1)].id;
            known.insert(path);
            if (forms.has(path.c_str())) library.moves[size_t(c)][size_t(form)] = readMovement(forms.child(path.c_str()), **kin, "dodge." + cls + "." + path, form - 1, library, newcomers);
            else forms.complain("die Bewegungsformen '" + path + "' fehlen");
        }
        refuseUnknownKeys(forms, known);
    }
}

void refuseDuplicates(const AbilityLibrary& library, std::vector<std::string>& problems) {
    std::set<std::string> ids;
    for (const auto& a : library.abilities) {
        if (!ids.insert(a->id).second) problems.push_back(a->id + ": Faehigkeit doppelt vergeben");
        for (int node = 0; node < a->nodeCount(); ++node) {
            const std::string& id = a->node(node).modifier.id;
            if (!id.empty() && !ids.insert(id).second) problems.push_back(id + ": Rang doppelt vergeben");
        }
    }
}
}  // namespace

const std::vector<AbilityStat>& abilityStats() {
#define STAT(name) {#name, [](SkillDef& s) -> float& { return s.name; }}
#define MOTION_STAT(name) {#name, [](SkillDef& s) -> float& { return s.motion.name; }}
#define ARMOR_STAT(name) {"armor." #name, [](SkillDef& s) -> float& { return s.armor.name; }}
#define STORE_STAT(name) {"store." #name, [](SkillDef& s) -> float& { return s.store.name; }}
#define CHARGE_STAT(name) {"charge." #name, [](SkillDef& s) -> float& { return s.charge.name; }}
#define ZONE_STAT(name) {"zone." #name, [](SkillDef& s) -> float& { return s.zone.name; }}
    static const std::vector<AbilityStat> stats{
        STAT(cooldown), STAT(range), STAT(radius), STAT(halfAngle), STAT(falloff), STAT(behind), STAT(pathWidth), STAT(allyRadius), STAT(projectileSpeed), STAT(waveRange),
        STAT(evadeFrom), STAT(evadeTo), STAT(damage), STAT(heal), STAT(shield), STAT(dot), STAT(dotTime), STAT(markTime), STAT(regen), STAT(regenTime), STAT(guard), STAT(guardTime),
        STAT(allyGuard), STAT(threat), STAT(stun), STAT(slow), STAT(slowTime), STAT(knockback), STAT(taunt), STAT(leech), STAT(execute), STAT(threshold), STAT(revive),
        STAT(volley), STAT(volleyAngle), STAT(volleyShare), STAT(pierceBodies), STAT(homing), STAT(seeks), STAT(beam), STAT(beamSeconds), STAT(ricochet), STAT(echoShare), STAT(echoRadius), STAT(stanceWalk), STAT(charges), STAT(between), STAT(tempo), STAT(travelTime), STAT(prelude), STAT(surge), STAT(shelter), STAT(swaps), STAT(notches), STAT(reap), STAT(toxin), STAT(huntRange), STAT(price), STAT(overflow), STAT(slam), STAT(gale), STAT(prey), STAT(thorn), STAT(breeze),
        STAT(pressureCuts), STAT(threadSlow), STAT(threadHaste), STAT(flanking), STAT(toxinPush), STAT(toxinScare), STAT(quakeSlow), STAT(preyHaste), STAT(polarRest), STAT(polarStunned), STAT(currentSlow), STAT(thornGuard), STAT(mushroomGrowth), STAT(sporeSlow), STAT(gustDodge), STAT(gustOnDodge), STAT(gustKeep), STAT(returns),
        STORE_STAT(share), STORE_STAT(most),
        STAT(bounces), STAT(prism), STAT(chainPull), STAT(conducts), STAT(surgeTime), STAT(surgeReach), STAT(surgeCrit), STAT(surgeCritDamage), STAT(surgeTempo), STAT(surgeHaste), STAT(rideSpeed), STAT(rideRest), STAT(blastJump), STAT(fenceStun), STAT(fenceDamage), STAT(collapses), STAT(crash), STAT(reels), STAT(skewers), STAT(anchors), STAT(dangles), STAT(legacy),
        CHARGE_STAT(at), CHARGE_STAT(seconds), CHARGE_STAT(walk), CHARGE_STAT(damage), CHARGE_STAT(size), CHARGE_STAT(knockback), CHARGE_STAT(pierce), CHARGE_STAT(spread),
        MOTION_STAT(distance), MOTION_STAT(turnRate), MOTION_STAT(skew), MOTION_STAT(bend), MOTION_STAT(height),
        ARMOR_STAT(seconds), ARMOR_STAT(shield), ARMOR_STAT(haste), ARMOR_STAT(dodge),
        ZONE_STAT(life), ZONE_STAT(radius), ZONE_STAT(tick), ZONE_STAT(heal), ZONE_STAT(damage), ZONE_STAT(slow), ZONE_STAT(guard), ZONE_STAT(burn), ZONE_STAT(burnTime), ZONE_STAT(drain), ZONE_STAT(dazzle), ZONE_STAT(repels),
        ZONE_STAT(stun), ZONE_STAT(knockback), ZONE_STAT(toss), ZONE_STAT(crash), ZONE_STAT(domino), ZONE_STAT(crawl), ZONE_STAT(shots), ZONE_STAT(solo), ZONE_STAT(last),
        {"zone.maxAlive", [](SkillDef& s) -> float& { return s.zone.maxAlive; }}};
#undef STAT
#undef MOTION_STAT
#undef ZONE_STAT
#undef ARMOR_STAT
#undef STORE_STAT
    return stats;
}

const std::vector<TriggerField>& triggerFields() {
#define OWN_FIELD(name) {#name, [](AbilityTrigger& t, ZoneDef&) -> float& { return t.name; }, false}
#define GROUND_FIELD(name) {"zone." #name, [](AbilityTrigger&, ZoneDef& z) -> float& { return z.name; }, true}
    static const std::vector<TriggerField> fields{
        OWN_FIELD(damage), OWN_FIELD(heal), OWN_FIELD(amount), OWN_FIELD(radius), OWN_FIELD(seconds), OWN_FIELD(stun), OWN_FIELD(slow), OWN_FIELD(slowTime), OWN_FIELD(knockback), OWN_FIELD(burn), OWN_FIELD(burnTime), OWN_FIELD(every),
        GROUND_FIELD(life), GROUND_FIELD(radius), GROUND_FIELD(damage), GROUND_FIELD(heal), GROUND_FIELD(slow), GROUND_FIELD(pull), GROUND_FIELD(guard), GROUND_FIELD(shield), GROUND_FIELD(burn), GROUND_FIELD(stun), GROUND_FIELD(knockback), GROUND_FIELD(fuel), GROUND_FIELD(drain), GROUND_FIELD(dazzle), GROUND_FIELD(expose), GROUND_FIELD(freeze)};
#undef OWN_FIELD
#undef GROUND_FIELD
    return fields;
}

int triggerFieldIndex(const std::string& name) {
    const std::vector<TriggerField>& all = triggerFields();
    const auto found = std::find_if(all.begin(), all.end(), [&](const TriggerField& f) { return name == f.name; });
    return found == all.end() ? -1 : int(found - all.begin());
}

int abilityStatIndex(const std::string& name) {
    const std::vector<AbilityStat>& all = abilityStats();
    const auto found = std::find_if(all.begin(), all.end(), [&](const AbilityStat& s) { return name == s.name; });
    return found == all.end() ? -1 : int(found - all.begin());
}

const AbilityDefinition* AbilityLibrary::find(AbilityId id) const {
    for (const auto* all : {&abilities, &carriers}) {
        const auto found = std::find_if(all->begin(), all->end(), [&](const auto& a) { return a->base.id == id; });
        if (found != all->end()) return found->get();
    }
    return nullptr;
}

const AbilityDefinition* AbilityLibrary::find(const std::string& id) const {
    const auto found = std::find_if(abilities.begin(), abilities.end(), [&](const auto& a) { return a->id == id; });
    return found == abilities.end() ? nullptr : found->get();
}

AbilityLibrary loadAbilityLibrary(const std::string& directory, std::vector<std::string>& problems) {
    constexpr uint64_t FNV_OFFSET = 14695981039346656037ull;
    AbilityLibrary library;
    library.fingerprint = FNV_OFFSET;
    int newcomers = 0;
    const std::string balancePath = directory + "/balance.json";
    JsonVal balance;
    BoostKinds boosts;
    if (parseFile(balancePath, library, balance, problems)) {
        const JsonReader root(balance, balancePath, problems);
        readBalance(root, library.balance);
        boosts = readBoosts(root);
    }
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const std::string path = directory + "/" + CLASS_FILES[c] + ".json";
        JsonVal json;
        if (!parseFile(path, library, json, problems)) continue;
        const JsonReader root(json, path, problems);
        const std::vector<JsonReader> abilities = root.list("abilities");
        if (abilities.size() != size_t(SKILL_SLOTS)) root.complain("eine Klasse braucht genau fuenf Faehigkeiten");
        for (size_t k = 0; k < std::min(abilities.size(), size_t(SKILL_SLOTS)); ++k) library.abilities.push_back(readAbility(abilities[k], c, int(k), boosts, library.balance, newcomers));
    }
    const std::string attackPath = directory + "/attacks.json";
    if (JsonVal attacks; parseFile(attackPath, library, attacks, problems)) readAttacks(JsonReader(attacks, attackPath, problems), library, newcomers);
    const std::string movePath = directory + "/movement.json";
    if (JsonVal moves; parseFile(movePath, library, moves, problems)) readMovements(JsonReader(moves, movePath, problems), library, newcomers);
    refuseDuplicates(library, problems);
    return library;
}

const AbilityLibrary& abilityLibrary() {
    static const AbilityLibrary library = [] {
        std::vector<std::string> problems;
        AbilityLibrary loaded = loadAbilityLibrary(resolveAssetDir("abilities"), problems);
        if (problems.empty()) return loaded;
        std::string message = "Die Faehigkeiten lassen sich nicht laden:";
        for (const std::string& p : problems) message += "\n  " + p;
        throw std::runtime_error(message);
    }();
    return library;
}

const EvolutionRank& AbilityDefinition::node(int index) const {
    if (isRankNode(index) && !tiered(index)) return directions[size_t(directionOfNode(index))].ranks[size_t(rankOfNode(index) - 1)];
    return web[size_t(index)];
}

AbilityBuild AbilityDefinition::everyNode() const {
    AbilityBuild all;
    for (int n = 0; n < nodeCount(); ++n)
        if (!tiered(n) || spokeOfNode(n) % SPOKES_PER_DIRECTION == RANK_SPOKE) all.nodes.set(size_t(n));
    return all;
}

int AbilityDefinition::chosenOnTier(const AbilityBuild& build, int node) const {
    const int first = directionOfNode(node) * SPOKES_PER_DIRECTION;
    for (int spoke = first; spoke < first + SPOKES_PER_DIRECTION; ++spoke)
        if (const int n = webNode(spoke, ringOfNode(node)); build.has(n)) return n;
    return -1;
}

bool AbilityDefinition::swaps(const AbilityBuild& owned, int node) const {
    if (node < 0 || node >= nodeCount() || !tiered(node)) return false;
    const int taken = chosenOnTier(owned, node);
    return taken >= 0 && taken != node;
}

AbilityBuild AbilityDefinition::choose(const AbilityBuild& build, int node) const {
    AbilityBuild out = build;
    if (tiered(node))
        for (int taken = chosenOnTier(out, node); taken >= 0; taken = chosenOnTier(out, node)) out = out.withoutNode(taken);
    return out.withNode(node);
}

AbilityBuild AbilityDefinition::merged(const AbilityBuild& owned, const AbilityBuild& wanted) const {
    AbilityBuild kept = owned;
    for (bool grew = true; grew;) {
        grew = false;
        for (int n = 0; n < nodeCount(); ++n) {
            if (!wanted.has(n) || kept.has(n)) continue;
            const bool alsoWanted = swaps(kept, n) && wanted.has(chosenOnTier(kept, n)) && !owned.has(chosenOnTier(kept, n));
            if (!alsoWanted && (opens(kept, n) || swaps(kept, n))) kept = choose(kept, n), grew = true;
        }
    }
    return kept;
}

int AbilityDefinition::mastery(const AbilityBuild& build) const {
    int tier = masteryTier(build);
    for (int d = 0; d < paths; ++d) {
        if (!directions[size_t(d)].tiered) continue;
        const int taken = build.onPath(d).invested();
        tier = std::max(tier, int(std::count_if(TIERS_FOR_MASTERY.begin(), TIERS_FOR_MASTERY.end(), [&](int needed) { return taken >= needed; })));
    }
    return tier;
}

StatBoosts AbilityDefinition::boosts(const AbilityBuild& build) const {
    StatBoosts sum;
    for (int n = 0; n < nodeCount(); ++n) {
        if (!build.has(n)) continue;
        for (const StatBoost& boost : node(n).boosts) sum.add(boost);
    }
    return sum;
}

mm::Vec3 AbilityDefinition::nodeColour(int index) const { return directions[size_t(directionOfNode(index))].colour; }

bool AbilityDefinition::adjacent(int node, int other) {
    if (directionOfNode(node) != directionOfNode(other)) return false;
    return std::abs(spokeOfNode(node) - spokeOfNode(other)) + std::abs(ringOfNode(node) - ringOfNode(other)) == 1;
}

bool AbilityDefinition::isEntry(int node) { return node >= 0 && node < EVOLUTION_NODES && node == entryNode(directionOfNode(node)); }

int AbilityDefinition::requiredRank(int index) const {
    if (tiered(index) || !isRankNode(index) || rankOfNode(index) == 1) return -1;
    return rankOfNode(index) == EVOLUTION_RANKS || node(index).bound ? rankNode(directionOfNode(index), rankOfNode(index) - 1) : -1;
}

bool AbilityDefinition::opens(const AbilityBuild& owned, int index) const {
    if (index < 0 || index >= nodeCount()) return false;
    if (const int needed = requiredRank(index); needed >= 0 && !owned.has(needed)) return false;
    if (tiered(index)) {
        const int ring = ringOfNode(index);
        return chosenOnTier(owned, index) < 0 && (ring == 0 || chosenOnTier(owned, index - 1) >= 0);
    }
    if (isEntry(index)) return true;
    const int first = directionOfNode(index) * NODES_PER_DIRECTION;
    for (int n = first; n < first + NODES_PER_DIRECTION; ++n)
        if (owned.has(n) && adjacent(index, n)) return true;
    return false;
}

AbilityBuild AbilityDefinition::reachablePart(const AbilityBuild& build) const {
    AbilityBuild reached;
    for (bool grew = true; grew;) {
        grew = false;
        for (int n = 0; n < EVOLUTION_NODES; ++n)
            if (build.has(n) && !reached.has(n) && opens(reached, n)) reached = reached.withNode(n), grew = true;
    }
    return reached;
}

bool AbilityDefinition::reachable(const AbilityBuild& build) const { return reachablePart(build) == build; }

bool parseBuild(const std::string& text, AbilityBuild& out) {
    if (text == "voll") {
        out.nodes.set();
        return true;
    }
    if (const size_t colon = text.find(':'); colon == 1 && text.size() == colon + 1 + size_t(EVOLUTION_RINGS)) {
        const int path = text[0] - '1';
        if (path < 0 || path >= EVOLUTION_DIRECTIONS) return false;
        out = {};
        for (int ring = 0; ring < EVOLUTION_RINGS; ++ring) {
            const int choice = text[colon + 1 + size_t(ring)] - '0';
            if (choice < 0 || choice > SPOKES_PER_DIRECTION) return false;
            if (choice > 0) out.nodes.set(size_t(webNode(path * SPOKES_PER_DIRECTION + choice - 1, ring)));
        }
        return true;
    }
    std::istringstream in(text);
    std::vector<int> ranks;
    for (std::string word; std::getline(in, word, '/');) {
        if (word.size() != 1 || word[0] < '0' || word[0] > '0' + EVOLUTION_RANKS) return false;
        ranks.push_back(word[0] - '0');
    }
    if (ranks.size() != size_t(FIRST_DIRECTIONS) && ranks.size() != size_t(EVOLUTION_DIRECTIONS)) return false;
    out = {};
    for (size_t d = 0; d < ranks.size(); ++d) out = out.with(int(d), ranks[d]);
    return true;
}

std::string ranksText(const AbilityBuild& build, const char* between) {
    int shown = FIRST_DIRECTIONS;
    for (int d = FIRST_DIRECTIONS; d < EVOLUTION_DIRECTIONS; ++d)
        if (build.rank(d) > 0) shown = EVOLUTION_DIRECTIONS;
    std::string out;
    for (int d = 0; d < shown; ++d) out += (d > 0 ? between : "") + std::to_string(build.rank(d));
    return out;
}

std::string buildName(const AbilityBuild& build) { return ranksText(build, "/") + " (" + std::to_string(build.invested()) + " Knoten)"; }

const char* phaseName(ExecutionPhase phase) { return nameIn(PHASES, phase); }
const char* overlapName(OverlapRule rule) { return nameIn(OVERLAPS, rule); }
const char* categoryName(ModifierCategory category) { return nameIn(CATEGORIES, category); }
const char* triggerEventName(TriggerEvent event) { return nameIn(TRIGGER_EVENTS, event); }
const char* triggerEffectName(TriggerEffect effect) { return nameIn(TRIGGER_EFFECTS, effect); }
const char* resourceName(Resource resource) { return nameIn(RESOURCES, resource); }
const char* cueName(AbilityCue cue) { return nameIn(CUES, cue); }
const char* motionModeName(MotionMode mode) { return nameIn(MOTION_MODES, mode); }
const char* zoneKindName(ZoneKind kind) { return nameIn(ZONE_KINDS, kind); }

}  // namespace game
