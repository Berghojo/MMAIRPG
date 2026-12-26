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
    now.streets = map_.info().ambience == MapAmbience::Streets || hf_.plateauMask(hero.anim.pos.x, hero.anim.pos.z) > STREETS_FROM;
    now.fighting = hero.combatTime < IN_COMBAT_SECONDS;
    now.boss = now.fighting && fightsBoss();
    now.titan = colossusHudShown();
    musicDirector_.update(now, dt);
    if (int(musicDirector_.mood()) == musicPlaying_) return;
    if (musicPlaying_ == MusicPlayer::SILENCE) mixer_.setBusVolume(Bus::Music, MUSIC_LEVEL);
    musicPlaying_ = int(musicDirector_.mood());
    music_.play(musicPlaying_, musicDirector_.fadeSeconds());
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
    if (moment == HeroVoice::Death) voiceGate_.hush(hero.id);
    if (!voiceGate_.speak(hero.id, VOICE_PAUSE)) return;
    PlayParams p;
    p.gain = VOICE_GAIN * (hero.id == shownSim().player().id ? 1.0f : COMPANION_VOICE);
    p.pitch = voicePitch(archetypeAppearance(archetypeOf(hero)).species);
    p.maxDist = VOICE_METRES;
    p.priority = 2;
    mixer_.play(int(heroVoice(lookSex(hero.look), moment)), hero.anim.pos + Vec3{0, VOICE_HEIGHT, 0}, p);
}

void Game::cryAs(const Actor& foe, FoeVoice moment, float chance) {
    const EnemyDef* def = shownSim().enemyDef(foe);
    Sfx sound;
    if (!def || float(fx_.range(0, 1)) >= chance || !foeVoice(enemyCatalog().factions[size_t(def->faction)].id, moment, sound)) return;
    if (moment == FoeVoice::Death) voiceGate_.hush(foe.id);
    if (!voiceGate_.speak(foe.id, FOE_PAUSE)) return;
    PlayParams p;
    p.gain = def->towering() ? TOWERING_GAIN : FOE_GAIN;
    p.pitch = foeVoicePitch(def->rank);
    p.minDist = def->towering() ? 4.0f : 2.5f;
    p.maxDist = VOICE_METRES;
    p.priority = def->towering() ? 3.0f : 1.0f;
    mixer_.play(int(sound), foe.anim.pos + Vec3{0, VOICE_HEIGHT * foe.anim.scale, 0}, p);
}

void Game::voiceEvent(const CombatEvent& e) {
    const WorldSim& shown = shownSim();
    const Actor* attacker = shown.find(e.attacker);
    const Actor* target = shown.find(e.target);
    constexpr int ULTIMATE = SKILL_SLOTS - 1;
    switch (e.type) {
        case CombatEvent::Swing:
            if (!attacker) return;
            speakAs(*attacker, HeroVoice::Effort, SWING_VOICE_CHANCE);
            cryAs(*attacker, FoeVoice::Attack, FOE_SWING_CHANCE);
            return;
        case CombatEvent::Skill:
            if (attacker) speakAs(*attacker, e.skill == ULTIMATE ? HeroVoice::Shout : HeroVoice::Effort, SKILL_VOICE_CHANCE);
            return;
        case CombatEvent::Telegraph:
            if (attacker) cryAs(*attacker, FoeVoice::Attack, 1.0f);
            return;
        case CombatEvent::Hit:
            if (!target) return;
            speakAs(*target, HeroVoice::Pain, PAIN_VOICE_CHANCE);
            cryAs(*target, FoeVoice::Pain, FOE_PAIN_CHANCE);
            return;
        case CombatEvent::Kill:
            if (!target) return;
            speakAs(*target, HeroVoice::Death, 1.0f);
            cryAs(*target, FoeVoice::Death, 1.0f);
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

void Game::updateTitanVoice() {
    constexpr float ROAR_HEIGHT = 12.0f;
    const ColossalFight& fight = sim_->colossus();
    const TitanHeard now{fight.body, fight.stagger > 0, fight.farewell > 0};
    const Vec3 at{fight.at.x, fight.footing + ROAR_HEIGHT, fight.at.y};
    if (now.body && now.body != titanHeard_.body) playTitan(Sfx::TitanRoar, at, 1.0f, WAKING_PITCH);
    else if (now.body && now.dying && !titanHeard_.dying) playTitan(Sfx::TitanRoar, at, 1.1f, DYING_PITCH);
    else if (now.body && now.staggered && !titanHeard_.staggered) playTitan(Sfx::TitanRoar, at, 0.9f, STAGGERED_PITCH);
    titanHeard_ = now;
}

void Game::soundReward(const RewardNotice& notice) {
    constexpr float FANFARE_GAIN = 0.7f, QUEST_GAIN = 0.55f;
    if (notice.kind == RewardNotice::LevelUp) playInterface(Sfx::LevelUp, FANFARE_GAIN);
    if (notice.kind == RewardNotice::QuestDone || notice.kind == RewardNotice::EventDone) playInterface(Sfx::QuestDone, QUEST_GAIN);
}

}  // namespace game
