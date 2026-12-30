#include <cstdio>
#include <filesystem>

#include "engine/audio/sounds.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float MUSIC_LEVEL = 0.5f;
constexpr float BOSS_MUSIC_METRES = 45.0f, IN_COMBAT_SECONDS = 1.0f, STREETS_FROM = 0.5f;
constexpr float VOICE_HEIGHT = 1.6f, VOICE_GAIN = 0.8f, COMPANION_VOICE = 0.6f, VOICE_METRES = 35.0f;
constexpr float SWING_VOICE_CHANCE = 0.3f, SKILL_VOICE_CHANCE = 0.7f, PAIN_VOICE_CHANCE = 0.6f, VOICE_PAUSE = 1.1f;
constexpr float FOE_SWING_CHANCE = 0.4f, FOE_PAIN_CHANCE = 0.35f, FOE_PAUSE = 2.0f, FOE_GAIN = 0.85f, TOWERING_GAIN = 1.1f;
constexpr float TITAN_NEAR = 18.0f, TITAN_FAR = 220.0f, TITAN_PRIORITY = 10.0f;
constexpr float WAKING_PITCH = 1.0f, STAGGERED_PITCH = 1.15f, DYING_PITCH = 0.8f;

bool isPartyMember(const Actor& a) { return a.faction == Faction::Player && a.slot >= 0; }
}  // namespace

void Game::loadMusic() {
    if (!opts_.music) return;
    std::error_code ec;
    const std::filesystem::path directory = std::filesystem::is_directory(MM_MUSIC_DIR, ec) ? MM_MUSIC_DIR : "assets/music";
    for (int mood = 0; mood < int(MusicMood::Count); ++mood) {
        std::string error;
        std::unique_ptr<MusicTrack> track = MusicTrack::load((directory / (std::string(musicFile(MusicMood(mood))) + ".ogg")).string(), error);
        if (track) music_.setTrack(mood, std::move(track), explores(MusicMood(mood)));
        else std::printf("Musik fehlt: %s\n", error.c_str());
    }
    mixer_.setMusic(&music_);
}

bool Game::fightsBoss() const {
    const WorldSim& sim = *sim_;
    const Vec3 hero = sim.player().anim.pos;
    for (const Actor& a : sim.actors()) {
        const EnemyDef* def = sim.enemyDef(a);
        const bool boss = a.kind == EnemyKind::Boss || (def && def->rank == EnemyRank::Boss);
        if (boss && a.faction == Faction::Hostile && a.alive() && length(a.anim.pos - hero) < BOSS_MUSIC_METRES) return true;
    }
    return false;
}

void Game::updateMusic(float dt) {
    const Actor& hero = sim_->player();
    MusicSituation now;
    now.undercity = sim_->run().active;
    now.map = stageMap();
    now.night = env_.sunDir.y < 0;
    now.fighting = hero.combatTime < IN_COMBAT_SECONDS;
    now.boss = now.fighting && fightsBoss();
    now.titan = colossusHudShown();
    now.titanFinale = sim_->colossus().finale;
    musicDirector_.update(now, dt);
    if (int(musicDirector_.mood()) == musicPlaying_) return;
    if (musicPlaying_ == MusicPlayer::SILENCE) mixer_.setBusVolume(Bus::Music, MUSIC_LEVEL);
    musicPlaying_ = int(musicDirector_.mood());
    MusicMood heard = musicDirector_.mood();
    while (!music_.has(int(heard)) && standInFor(heard) != heard) heard = standInFor(heard);
    music_.play(int(heard), musicDirector_.fadeSeconds());
}

void Game::playInterface(Sfx sound, float gain) {
    PlayParams p;
    p.gain = gain;
    p.bus = Bus::Ui;
    p.spatial = false;
    p.reverb = 0;
    p.priority = 50;
    mixer_.play(int(sound), {}, p);
}

void Game::speakAs(const Actor& hero, HeroVoice moment, float chance) {
    if (!isPartyMember(hero) || float(fx_.range(0, 1)) >= chance) return;
    if (moment == HeroVoice::Death) voiceGate_.hush(hero.id), breakOffSpeech(hero.id);
    if (!voiceGate_.speak(hero.id, VOICE_PAUSE)) return;
    PlayParams p;
    p.gain = VOICE_GAIN * (hero.id == shownSim().player().id ? 1.0f : COMPANION_VOICE);
    p.pitch = heroPitch(hero);
    p.bus = Bus::Voice;
    p.maxDist = VOICE_METRES;
    p.priority = 2;
    const std::optional<SpokenLine> own = voices_.heroLine(hero.cls, lookSex(hero.look), cryLine(hero.cls, moment));
    mixer_.play(own ? own->sound : int(heroVoice(lookSex(hero.look), moment)), hero.anim.pos + Vec3{0, VOICE_HEIGHT, 0}, p);
}

void Game::cryAs(const Actor& foe, FoeVoice moment, float chance) {
    const EnemyDef* def = shownSim().enemyDef(foe);
    Sfx sound;
    if (!def || float(fx_.range(0, 1)) >= chance || !foeVoice(enemyCatalog().factions[size_t(def->faction)].id, moment, sound)) return;
    const bool leader = def->rank == EnemyRank::Boss;
    if (leader && moment == FoeVoice::Death && voices_.castLine(def->id + ".dying", 0)) return;
    if (moment == FoeVoice::Death) voiceGate_.hush(foe.id);
    if (!voiceGate_.speak(foe.id, FOE_PAUSE)) return;
    const std::optional<SpokenLine> own = leader ? voices_.castLine(def->id + (moment == FoeVoice::Pain ? ".pain" : ".effort"), 0) : std::nullopt;
    PlayParams p;
    p.gain = def->towering() ? TOWERING_GAIN : FOE_GAIN;
    p.pitch = own ? 1.0f : foeVoicePitch(def->rank);
    if (own) p.bus = Bus::Voice;
    p.minDist = def->towering() ? 4.0f : 2.5f;
    p.maxDist = VOICE_METRES;
    p.priority = def->towering() ? 3.0f : 1.0f;
    mixer_.play(own ? own->sound : int(sound), foe.anim.pos + Vec3{0, VOICE_HEIGHT * foe.anim.scale, 0}, p);
}

void Game::voiceEvent(const CombatEvent& e) {
    const WorldSim& shown = shownSim();
    const Actor* attacker = shown.find(e.attacker);
    const Actor* target = shown.find(e.target);
    constexpr int ULTIMATE = SKILL_SLOTS - 1;
    switch (e.type) {
        case CombatEvent::Swing:
            if (!attacker) return;
            if (!shoutAtStrike(*attacker, e)) speakAs(*attacker, HeroVoice::Effort, SWING_VOICE_CHANCE);
            if (!foeTaunts(*attacker)) cryAs(*attacker, FoeVoice::Attack, FOE_SWING_CHANCE);
            return;
        case CombatEvent::Skill:
            if (attacker && !shoutFor(*attacker, e.skill)) speakAs(*attacker, e.skill == ULTIMATE ? HeroVoice::Shout : HeroVoice::Effort, SKILL_VOICE_CHANCE);
            return;
        case CombatEvent::Telegraph:
            if (attacker) cryAs(*attacker, FoeVoice::Attack, 1.0f);
            return;
        case CombatEvent::Hit:
            if (!target) return;
            heroHurt(*target);
            speakAs(*target, HeroVoice::Pain, PAIN_VOICE_CHANCE);
            cryAs(*target, FoeVoice::Pain, FOE_PAIN_CHANCE);
            return;
        case CombatEvent::Kill:
            if (!target) return;
            speakAs(*target, HeroVoice::Death, 1.0f);
            cryAs(*target, FoeVoice::Death, 1.0f);
            speakOfDeath(*target, attacker);
            return;
        case CombatEvent::PerfectDodge:
            if (target) heroDodged(*target);
            return;
        default: return;
    }
}

void Game::playTitan(Sfx sound, Vec3 at, float gain, float pitch) {
    PlayParams p;
    p.gain = gain;
    p.pitch = pitch;
    p.minDist = TITAN_NEAR;
    p.maxDist = TITAN_FAR;
    p.priority = TITAN_PRIORITY;
    p.duck = 0.5f;
    mixer_.play(int(sound), at, p);
}

void Game::soundBrokenParts(bool sameTitan) {
    constexpr float PART_HEIGHT = 3.0f;
    const std::vector<PartStatus>& parts = sim_->districts()->encounter(stageMap()).parts;
    uint32_t broken = 0;
    for (size_t i = 0; i < parts.size(); ++i) broken |= parts[i].health > 0 ? 0u : 1u << i;
    const uint32_t fresh = sameTitan ? broken & ~brokenParts_ : 0u;
    brokenParts_ = broken;
    for (size_t i = 0; i < parts.size(); ++i) {
        const Vec2 at = sim_->colossalPartAt(i);
        if (fresh >> i & 1u) playTitan(Sfx::TitanBreak, {at.x, sim_->colossus().footing + PART_HEIGHT, at.y}, 1.0f, 1.0f);
    }
}

void Game::updateTitanVoice() {
    constexpr float ROAR_HEIGHT = 12.0f;
    const ColossalFight& fight = sim_->colossus();
    const TitanHeard now{fight.body, fight.stagger > 0, fight.farewell > 0};
    const Vec3 at{fight.at.x, fight.footing + ROAR_HEIGHT, fight.at.y};
    if (now.body && now.body != titanHeard_.body) playTitan(Sfx::TitanRoar, at, 1.0f, WAKING_PITCH);
    else if (now.body && now.dying && !titanHeard_.dying) playTitan(Sfx::TitanRoar, at, 1.1f, DYING_PITCH);
    else if (now.body && now.staggered && !titanHeard_.staggered) playTitan(Sfx::TitanRoar, at, 0.9f, STAGGERED_PITCH);
    if (now.body) soundBrokenParts(now.body == titanHeard_.body);
    titanHeard_ = now;
}

void Game::soundReward(const RewardNotice& notice) {
    constexpr float REWARD_PAUSE = 0.15f;
    RewardCue cue;
    if (rewardCue(notice.kind, cue) && rewardGate_.speak(int(cue.sfx), REWARD_PAUSE)) playInterface(cue.sfx, cue.gain);
}

void Game::playAt(Sfx sound, Vec3 at, float gain, float pitch, float maxDist) {
    PlayParams p;
    p.gain = gain;
    p.pitch = pitch;
    p.maxDist = maxDist;
    mixer_.play(int(sound), at, p);
}

StruckBody Game::struckBody(const Actor& body) const {
    const WorldSim& shown = shownSim();
    const bool guarded = body.fx.guard > 0;
    if (body.colossal != NOT_COLOSSAL) {
        const DistrictDef* district = districts_->def(stageMap());
        const EnemyDef* titan = district ? enemyCatalog().enemy(district->colossus.enemy) : nullptr;
        const bool grown = titan && titan->body == BodyMaterial::Wood;
        return {grown ? BodyMaterial::Wood : BodyMaterial::Hull, false, body.anim.scale};
    }
    if (const EnemyDef* def = shown.enemyDef(body)) return {def->body, guarded, def->scale};
    if (archetypeAppearance(archetypeOf(body)).species == Species::Automaton) return {BodyMaterial::Machine, guarded, body.anim.scale};
    const bool plated = body.kind == EnemyKind::Brute || body.kind == EnemyKind::Boss || body.cls == ClassId::Bollwerk;
    return {plated ? BodyMaterial::Plate : BodyMaterial::Flesh, guarded, body.anim.scale};
}

FloorKind Game::struckWall(Vec3 from, Vec3 dir, float reach, Vec3& at) const {
    float distance = 0;
    uint8_t material = UNKNOWN_MATERIAL;
    if (!authoredMap_.loaded || !authoredMap_.collision.raycast(from, dir, reach, distance, nullptr, &material)) return FloorKind::Unknown;
    at = from + dir * distance;
    return FloorKind(material);
}

void Game::soundWall(const WallCue& cue, Vec3 at, float gain) {
    constexpr float WALL_METRES = 40.0f, RICOCHET_GAIN = 0.3f;
    playAt(cue.sfx, at, cue.gain * gain, 1.0f, WALL_METRES);
    if (cue.ricochet) playAt(Sfx::Ricochet, at, RICOCHET_GAIN * gain, 1.0f, WALL_METRES);
}

void Game::soundImpact(const CombatEvent& shot, const Actor* shooter) {
    constexpr float BEFORE_WALL = 1.2f, THROUGH_WALL = 2.6f, CHEST = 1.2f, BODY_GAIN = 0.7f, BODY_METRES = 30.0f;
    if (shot.target != 0 || !shooter) return playAt(Sfx::Ricochet, shot.where, BODY_GAIN, 1.0f, BODY_METRES);
    const Vec3 way = shot.where - (shooter->anim.pos + Vec3{0, CHEST, 0});
    const float distance = std::sqrt(dot(way, way));
    if (distance < 0.01f) return playAt(Sfx::Ricochet, shot.where, BODY_GAIN, 1.0f, BODY_METRES);
    const Vec3 dir = way * (1.0f / distance);
    Vec3 at = shot.where;
    const FloorKind wall = struckWall(shot.where - dir * std::min(BEFORE_WALL, distance), dir, THROUGH_WALL, at);
    soundWall(wallHit(wall, true), at, shot.attacker == shownSim().player().id ? 1.0f : 0.6f);
}

void Game::soundWallBlow(float dt) {
    constexpr float CHEST = 1.15f, REACH = 1.7f;
    if (wallBlow_.left <= 0) return;
    wallBlow_.left -= dt;
    const Actor& hero = shownSim().player();
    if (wallBlow_.left > 0 || !hero.alive() || hero.anim.attackStyle == AttackStyle::Rifle) return;
    const Vec3 ahead{std::sin(hero.anim.yaw), 0, std::cos(hero.anim.yaw)};
    Vec3 at;
    float distance = 0;
    const Vec3 chest = hero.anim.pos + Vec3{0, CHEST * hero.anim.scale, 0};
    if (!authoredMap_.loaded || !authoredMap_.collision.raycast(chest, ahead, REACH, distance)) return;
    soundWall(wallHit(struckWall(chest, ahead, REACH, at), false), at, 1.0f);
}

void Game::stepSounds(const Actor& walker, float gain, float pitch) {
    constexpr float STEP_METRES = 25.0f, FLOOR_REACH = 0.35f;
    constexpr float PUDDLES_FROM = 0.6f, PUDDLE_GAIN = 0.3f;
    const Vec3 feet = walker.anim.pos;
    const bool below = sim_->run().active;
    const bool paved = map_.info().ambience == MapAmbience::Streets || hf_.plateauMask(feet.x, feet.z) > STREETS_FROM;
    const FloorKind usual = below ? FloorKind::Metal : paved ? FloorKind::Stone : FloorKind::Grass;
    const FloorKind floor = below || !authoredMap_.loaded ? usual : FloorKind(authoredMap_.collision.floorMaterial(feet, FLOOR_REACH));
    const Sfx step = stepSound(floor, usual);
    const bool machine = archetypeAppearance(archetypeOf(walker)).species == Species::Automaton;
    if (!machine || step == Sfx::StepWater) playAt(step, feet, gain, pitch, STEP_METRES);
    if (machine) playAt(Sfx::StepAutomaton, feet, gain, pitch, STEP_METRES);
    const bool outdoors = activeIndoorBuilding_ < 0;
    if (step == Sfx::StepCobble && outdoors && weather_.wet > PUDDLES_FROM) playAt(Sfx::StepWater, feet, gain * PUDDLE_GAIN, pitch, STEP_METRES);
}

void Game::warnOfAbility(const Actor& foe, int before) {
    const EnemyDef* def = sim_->enemyDef(foe);
    Sfx sound;
    if (!def || !foe.alive() || foe.enemy.ability < 0 || foe.enemy.ability == before) return;
    foeCallsAbility(foe, *def, foe.enemy.ability);
    if (!enemyWarning(def->abilities[size_t(foe.enemy.ability)].kind, sound)) return;
    PlayParams p;
    p.gain = def->towering() ? 0.9f : 0.7f;
    p.pitch = foeVoicePitch(def->rank);
    p.minDist = def->towering() ? 10.0f : 6.0f;
    p.maxDist = def->towering() ? 65.0f : 45.0f;
    p.priority = 8;
    mixer_.play(int(sound), foe.anim.pos + Vec3{0, VOICE_HEIGHT * foe.anim.scale, 0}, p);
}

void Game::soundLanding(const TelegraphWatch::Item& zone) {
    const bool endsInASwing = zone.shape == Telegraph::Cone && !zone.ability;
    if (zone.heal || zone.ticking || zone.interrupted() || endsInASwing) return;
    const Vec3 at{zone.center.x, sim_->ground().height(zone.center.x, zone.center.y) + 0.5f, zone.center.y};
    PlayParams p;
    p.priority = 5;
    p.maxDist = 60;
    Sfx sound = Sfx::GrenadeBlast;
    if (zone.from != Faction::Player) {
        sound = enemyLanding(zone.ability.value_or(EnemyAbilityKind::Area));
        p.gain = 0.7f;
    }
    mixer_.play(int(sound), at, p);
}

void Game::updateMenuSounds() {
    constexpr float MENU_GAIN = 0.8f;
    const bool open = heroMenu_.isOpen() || evolutionMenu_.isOpen() || legendaryMenu_.isOpen() || menu_.open() || districtMap_;
    if (open != menuHeard_) playInterface(open ? Sfx::UiMenuOpen : Sfx::UiMenuClose, MENU_GAIN);
    menuHeard_ = open;
}

void Game::updateChestSound() {
    const InstanceRun& run = sim_->run();
    const bool opened = run.active && run.chestOpened;
    if (opened && !chestHeard_) playInterface(Sfx::ChestOpen, 0.8f);
    chestHeard_ = opened;
}

}  // namespace game
