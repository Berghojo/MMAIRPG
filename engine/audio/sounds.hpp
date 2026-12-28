#pragma once
// The sound set: recordings from assets/audio, with deterministic synthesis from a seed as fallback.
#include <cstdint>
#include <string>

#include "engine/audio/mixer.hpp"

namespace mm {

enum class Sfx : int {
    Swing1, Swing2, Swing3,  // sword whoosh per combo step
    HitFlesh, HitMetal, HitAutomaton, Kill,
    Dodge, Land,  // Dodge: the quick directional dash
    StepCobble, StepGrass, StepGrate, StepAutomaton,
    SkGuard, SkCharge, SkVent, SkHeal, SkHealArea, SkShot, SkLeap, SkSpin, SkEmpower,
    GrenadeFuse, GrenadeBlast, SkBackJump,
    // combat cues
    HealTick,       // a heal lands on someone (small brass chime)
    TelegraphWarn,  // enemy wind-up: rising pressure whistle over an accelerating ratchet
    TelegraphBoss,  // boss wind-up: two-tone steam horn
    Ricochet,       // a bullet hits iron / stone
    // interface (Ui bus, non-spatial)
    UiSkill, UiDenied, UiTarget, UiPanelOpen, UiPanelClose,
    // ambience one-shots (scheduled around the listener)
    AmbClank, AmbDrip, AmbGroan,
    DodgeAutomaton,  // the dash of an automaton (Dodge: everyone else)
    // class basic attacks (game::AttackStyle); enemies keep Swing1..3
    SwingSabre,        // Bollwerk sabre: thin, fast blade
    ShieldBash,        // Bollwerk step 2 lands: iron plate struck, body thud
    SwingStaff,        // Feldscher lantern staff: wooden/brass pole, lantern glass and chain rattle
    SparkHeal,         // Funkenglut: the staff hit's heal arrives at the ally as a soft crackle
    SwingCleaver,      // Klinge: short, heavy chopping cleaver
    CleaverFinisher,   // Klinge step 3: both cleavers cross
    CleaverSecondHit,  // Klinge step 3 hit: the second chop ~70 ms after the first (leading silence)
    RifleShot,         // Schuetze basic shot: lighter report than the Dampfbuechse skill (SkShot)
    RifleVent,         // Schuetze vent pause after every 6th shot
    LegSchuetzeHum,
    LegBollwerkChime,
    LegFeldscherResonance,
    LegKlingeWhisper,
    HitBlade, HitCritical, PerfectDodge, Interrupt, ShieldAbsorb, ZoneTick,
    CastTwinArc, CastShadowstep, CastPhantomGuard, CastEclipseDance, CastAetherInfusion, CastBeacon, CastWard,
    CastDrone, CastConcussive, CastBarrage, CastGreatArc, CastSpiritCall, CastIronStance, CastCloudPath,
    CastSkySeal,
    ImpactBlade, ImpactHammer, ImpactQuake, ImpactShield, ImpactAether, ImpactMending,
    VoiceMaleEffort, VoiceMaleShout, VoiceMalePain, VoiceMaleDeath, VoiceFemaleEffort, VoiceFemaleShout,
    VoiceFemalePain, VoiceFemaleDeath,
    FoeAshAttack, FoeAshPain, FoeAshDeath, FoeCovenantAttack, FoeCovenantPain, FoeCovenantDeath, FoeChronoAttack,
    FoeChronoPain, FoeChronoDeath, FoeMireAttack, FoeMirePain, FoeMireDeath, FoeRustAttack, FoeRustPain,
    FoeRustDeath, FoeSkyAttack, FoeSkyPain, FoeSkyDeath,
    TitanRoar, TitanStep, TitanBreak, QuestDone, LevelUp,
    StepWood, StepDirt, StepWater, WalkerStep,
    WarnCharge, WarnLeap, WarnTrap, WarnBlink, WarnSummon, WarnBarrage, WarnRally, WarnMend, FoeSlam, FoeBlink,
    Coins, ItemGained, LegendaryFound, ChestOpen, QuestStarted, EventStarted, EventFailed,
    UiMenuOpen, UiMenuClose, UiUnlock,
    ForgeHammer, SteamHammer, ShiftWhistle, TowerBell, ElectricArc, Clockwork, TownCough, GullCall, CrowCall, DogBark,
    CatMeow, RatSqueak, FrogCroak, OwlCall, CattleLow, SheepBleat, ShipHorn, ShipCreak, Thunder, ToxicBubbles,
    BlowGather, BlowFinisher, BlowUltimate,
    BladeLaunch, SpiritArmor, ParryWave, StormCut, SteamBurst, SteamMark, SteamMarkBurst, Suction, SteamCloud,
    FireIgnite, FireConsume, FireOverheat, FireBlast, MagmaOpen, RiftTear, RiftBlast,
    FrostBurst, IceWall, IceGround, StormBurst, NatureBurst, ShadowBurst,
    IceFreeze, IceShatter, IceClone, IceSwap, IceStill, IceSheathe, IceCollapse,
    MineSet, CastPump, Buckshot, HookThrow, HookLand, BombFall,
    HitWood, HitPlant, HitStone, HitSpirit, HitHull, HitGlass, HitEarth,
    SkyBolt, PoleClash, LiveRope, DroneLaunch, GolemSlam, BuckReturn,
    BloodDrain, BloodBurst, BloodPool, HolyBeam, HolyGround, HolyBless, HolySaved, TechArc, TechDrone, TechCharge,
    TitanKneel, TitanRise, TrialSuccess, TrialFailure,
    // seamless ambience loops
    LoopWorld, LoopCity, LoopUndercity, LoopVent, LoopRain, LoopMurmur, LoopWaves, LoopBirds, LoopCrickets,
    Count
};
const char* sfxName(Sfx s);
/** Seamless loops: the last sample flows into the first (play them with PlayParams::loop). */
bool sfxLoops(Sfx s);
/** How many variations the bank holds of `s` (loops one or two, frequent one-shots three). */
int sfxVariations(Sfx s);

/** The older sound whose synthesis stands in for `s` while its recordings are missing (`s` itself if it has its own). */
Sfx synthesisOf(Sfx s);

/** Synthesises one variation of a sound (pure function of id, variation and seed). */
SoundBuffer synthesize(Sfx s, int variation, uint32_t seed);
/**
 * All sounds. A sound with recordings in `recordingDir` (`<sfxName>_<n>.wav`, n = 0.., at most
 * MAX_RECORDED_VARIATIONS, see assets/audio/LICENSES.md) uses them; every other sound is synthesised,
 * sfxVariations() each, in parallel (the result does not depend on the threads). An empty or missing
 * directory gives the fully procedural bank (tests, headless).
 */
SoundBank buildSoundBank(uint32_t seed, const std::string& recordingDir = {});
constexpr int MAX_RECORDED_VARIATIONS = 8;
constexpr int SFX_VARIATIONS = 5;  // the most any sound has (footsteps, hits)
/** RMS every ambience loop (beds, vent) is normalised to (-20 dBFS); bedLevel() then sets the mix. */
constexpr float LOOP_RMS = 0.1f;

/** Feet that touched down while the stride phase went from `prev` to `cur` ([0,1), wraps): the left foot
 * lands at phase 0, the right at 0.5 (game/sim/character.cpp stance start). Bit 0 left, bit 1 right. */
inline int footfalls(float prev, float cur) {
    if (cur == prev) return 0;
    const bool wrapped = cur < prev;
    int r = 0;
    if (wrapped) r |= 1;                                      // crossed 1.0 == 0
    if ((!wrapped && prev < 0.5f && cur >= 0.5f) || (wrapped && (prev < 0.5f || cur >= 0.5f))) r |= 2;
    return r;
}

}  // namespace mm
