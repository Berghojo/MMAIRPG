// mm_audiorender --out <dir> [--recordings <dir>]: writes every sound (recorded or procedural) (all variations), a short combat mix, a class
// skill sequence, the class basic attacks and an ambience walk (open world -> city -> Undercity, with the environment reverb)
// through the mixer as 16-bit WAV files, for listening and offline analysis. No audio device needed.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "engine/audio/ambience.hpp"
#include "engine/audio/music.hpp"
#include "engine/audio/sounds.hpp"
#include "engine/audio/wav.hpp"
#include "engine/core/rng.hpp"
#include "game/sim/music_director.hpp"
#include "game/sim/world_sounds.hpp"

#ifndef MM_AUDIO_DIR
#define MM_AUDIO_DIR ""
#endif

namespace {
bool writeWav(const std::string& path, const std::vector<float>& x, int channels) { return mm::writeWav(path, x, channels, mm::Mixer::RATE); }
struct Cue {
    float time;
    mm::Sfx sound;
    mm::Vec3 at;
    float gain = 1, pitch = 1, duck = 0;
};

std::vector<Cue> skirmish() {
    using mm::Sfx;
    std::vector<Cue> cues;
    for (int step = 0; step < 14; ++step) cues.push_back({0.2f + 0.36f * float(step), Sfx::StepCobble, {0, 0, 0}, 0.75f});
    const mm::Vec3 hero{0, 1.2f, 0}, foe{0.3f, 1.2f, -1.8f}, second{-2.5f, 1.2f, -2.5f};
    cues.push_back({5.2f, Sfx::FoeRustAttack, foe, 0.85f});
    cues.push_back({5.2f, Sfx::TelegraphWarn, foe, 0.5f});
    cues.push_back({6.0f, Sfx::Dodge, hero, 0.9f});
    cues.push_back({6.1f, Sfx::PerfectDodge, hero});
    for (int combo = 0; combo < 3; ++combo) {
        const float from = 7.0f + 2.1f * float(combo);
        for (int blow = 0; blow < 2; ++blow) {
            const float at = from + 0.45f * float(blow);
            cues.push_back({at, Sfx::SwingCleaver, hero, 0.8f});
            cues.push_back({at + 0.12f, combo == 2 ? Sfx::HitMetal : Sfx::HitBlade, foe, 0.8f});
        }
        cues.push_back({from + 0.1f, Sfx::VoiceFemaleEffort, hero, 0.8f});
        cues.push_back({from + 0.6f, Sfx::FoeRustPain, foe, 0.85f});
        cues.push_back({from + 1.0f, Sfx::CleaverFinisher, hero, 0.85f});
        cues.push_back({from + 1.15f, Sfx::HitBlade, foe, 0.9f});
        cues.push_back({from + 1.15f, Sfx::CleaverSecondHit, foe, 0.8f});
        cues.push_back({from + 1.15f, Sfx::HitCritical, foe, 1, 1, 0.55f});
    }
    cues.push_back({10.2f, Sfx::Kill, foe, 1, 1, 0.4f});
    cues.push_back({10.2f, Sfx::FoeRustDeath, foe, 0.85f});
    cues.push_back({12.6f, Sfx::VoiceFemalePain, hero, 0.8f});
    cues.push_back({12.6f, Sfx::HitFlesh, hero, 0.8f});
    cues.push_back({13.6f, Sfx::CastTwinArc, hero});
    cues.push_back({13.6f, Sfx::VoiceFemaleShout, hero, 0.8f});
    cues.push_back({13.85f, Sfx::ImpactBlade, foe});
    cues.push_back({14.1f, Sfx::ImpactBlade, second, 0.7f});
    cues.push_back({14.15f, Sfx::Kill, second, 1, 1, 0.4f});
    cues.push_back({14.15f, Sfx::FoeAshDeath, second, 0.85f});
    cues.push_back({16.0f, Sfx::QuestDone, hero, 0.55f});
    return cues;
}

std::vector<Cue> surroundings() {
    using mm::Sfx;
    constexpr float STEP_EVERY = 0.4f, ON_EACH_FLOOR = 2.6f, WARNINGS_FROM = 21.0f, WARNING_EVERY = 1.9f, LANDS_AFTER = 1.0f, REWARDS_FROM = 37.0f;
    const mm::Vec3 feet{0, 0, 0}, foe{1.5f, 1.2f, -5.0f};
    std::vector<Cue> cues;
    float floorFrom = 0.4f;
    for (const Sfx step : {Sfx::StepCobble, Sfx::StepWood, Sfx::StepDirt, Sfx::StepGrate, Sfx::StepWater, Sfx::StepAutomaton}) {
        for (float at = 0; at < ON_EACH_FLOOR; at += STEP_EVERY) cues.push_back({floorFrom + at, step, feet, 0.8f});
        floorFrom += ON_EACH_FLOOR + 0.5f;
    }
    struct Attack {
        Sfx warning, landing;
    };
    float at = WARNINGS_FROM;
    for (const Attack& attack : {Attack{Sfx::TelegraphWarn, Sfx::FoeSlam}, Attack{Sfx::WarnCharge, Sfx::FoeSlam}, Attack{Sfx::WarnLeap, Sfx::FoeSlam},
                                 Attack{Sfx::WarnBlink, Sfx::FoeBlink}, Attack{Sfx::WarnBarrage, Sfx::GrenadeBlast}}) {
        cues.push_back({at, attack.warning, foe, 0.8f});
        cues.push_back({at + LANDS_AFTER, attack.landing, foe, 0.7f});
        at += WARNING_EVERY + 0.4f;
    }
    for (const Sfx warning : {Sfx::WarnTrap, Sfx::WarnSummon, Sfx::WarnRally, Sfx::WarnMend}) cues.push_back({at, warning, foe, 0.8f}), at += 1.0f;
    at = REWARDS_FROM;
    for (const Sfx reward : {Sfx::Coins, Sfx::ItemGained, Sfx::QuestStarted, Sfx::EventStarted, Sfx::EventFailed, Sfx::ChestOpen, Sfx::LegendaryFound, Sfx::UiMenuOpen,
                             Sfx::UiUnlock, Sfx::UiMenuClose}) {
        cues.push_back({at, reward, {0, 1.2f, 0}, 0.65f});
        at += reward == Sfx::LegendaryFound || reward == Sfx::EventFailed || reward == Sfx::ChestOpen ? 2.5f : 1.6f;
    }
    cues.push_back({at, Sfx::HordeHorn, {20, 2, -40}, 1.2f});
    cues.push_back({at + 3.0f, Sfx::WalkerStep, {4, 0, -12}});
    cues.push_back({at + 4.6f, Sfx::WalkerStep, {2, 0, -9}});
    return cues;
}

void renderSurroundings(const mm::SoundBank& bank, const std::string& path) {
    constexpr float SECONDS = 63, STEP = 0.01f, RAIN_FROM = 9.0f, RAIN_UNTIL = 20.0f, RAIN_LEVEL = 0.26f;
    mm::Mixer mixer(&bank);
    mixer.setEnabled(true);
    mixer.setListener({0, 2.2f, 4.6f}, {0, -0.15f, -1}, {0, 1, 0}, {0, 1.2f, 0});
    const mm::ReverbSetting room = mm::environmentReverb({0, 1, 0});
    mixer.setReverb(room.wet, room.room, room.damp);
    mm::PlayParams bed;
    bed.bus = mm::Bus::Ambience, bed.spatial = false, bed.loop = true, bed.gain = mm::bedLevel(mm::Bed::City), bed.reverb = 0;
    mixer.play(int(mm::Sfx::LoopCity), {}, bed);
    bed.gain = 0;
    const mm::Mixer::Handle rain = mixer.play(int(mm::Sfx::LoopRain), {}, bed);
    const std::vector<Cue> cues = surroundings();
    constexpr int CHUNK = int(STEP * mm::Mixer::RATE);
    std::vector<float> pcm(size_t(SECONDS * mm::Mixer::RATE) * 2);
    for (int c = 0; c * CHUNK < int(pcm.size() / 2); ++c) {
        const float now = float(c) * STEP;
        mixer.setGain(rain, RAIN_LEVEL * std::clamp(std::min(now - RAIN_FROM, RAIN_UNTIL - now), 0.0f, 1.0f));
        for (const Cue& cue : cues) {
            if (cue.time < now || cue.time >= now + STEP) continue;
            mm::PlayParams p;
            p.gain = cue.gain, p.pitch = cue.pitch, p.minDist = 6, p.maxDist = 100;
            mixer.play(int(cue.sound), cue.at, p);
        }
        mixer.render(pcm.data() + size_t(c) * CHUNK * 2, CHUNK);
    }
    writeWav(path, pcm, 2);
}

void renderSkirmish(const mm::SoundBank& bank, const std::string& music, const std::string& path) {
    constexpr float SECONDS = 22, STEP = 0.01f, FIGHT_FROM = 5.2f, CALM_FROM = 17.5f, MUSIC_LEVEL = 0.5f;
    enum { Street, Fight };
    mm::MusicPlayer player;
    std::string error;
    if (auto track = mm::MusicTrack::load(music + "/music_city.ogg", error)) player.setTrack(Street, std::move(track), true);
    if (auto track = mm::MusicTrack::load(music + "/music_combat.ogg", error)) player.setTrack(Fight, std::move(track), false);
    mm::Mixer mixer(&bank);
    mixer.setMusic(&player);
    mixer.setEnabled(true);
    mixer.setBusVolume(mm::Bus::Music, MUSIC_LEVEL);
    mixer.setListener({0, 2.2f, 4.6f}, {0, -0.15f, -1}, {0, 1, 0}, {0, 1.2f, 0});
    const mm::ReverbSetting room = mm::environmentReverb({0, 1, 0});
    mixer.setReverb(room.wet, room.room, room.damp);
    mm::PlayParams bed;
    bed.bus = mm::Bus::Ambience, bed.spatial = false, bed.loop = true, bed.gain = mm::bedLevel(mm::Bed::City), bed.reverb = 0;
    mixer.play(int(mm::Sfx::LoopCity), {}, bed);
    const std::vector<Cue> cues = skirmish();
    constexpr int CHUNK = int(STEP * mm::Mixer::RATE);
    std::vector<float> pcm(size_t(SECONDS * mm::Mixer::RATE) * 2);
    for (int c = 0; c * CHUNK < int(pcm.size() / 2); ++c) {
        const float now = float(c) * STEP;
        const bool fights = now >= FIGHT_FROM && now < CALM_FROM;
        player.play(fights ? Fight : Street, fights ? 1.2f : 5.0f);
        for (const Cue& cue : cues) {
            if (cue.time < now || cue.time >= now + STEP) continue;
            mm::PlayParams p;
            p.gain = cue.gain, p.pitch = cue.pitch, p.duck = cue.duck;
            mixer.play(int(cue.sound), cue.at, p);
        }
        mixer.render(pcm.data() + size_t(c) * CHUNK * 2, CHUNK);
    }
    writeWav(path, pcm, 2);
}

struct District {
    game::MapId map;
    bool night;
    float crowd, shore, rain;
};

void renderDistricts(const mm::SoundBank& bank, const std::string& music, const std::string& path) {
    constexpr float EACH = 24, STEP = 0.01f, MUSIC_LEVEL = 0.5f, HURRY = 0.35f, RAIN_LEVEL = 0.26f;
    constexpr int CHUNK = int(STEP * mm::Mixer::RATE), CHUNKS = int(EACH / STEP);
    constexpr District TOUR[] = {{game::MapId::Innenstadt, false, 0.6f, 0, 0},    {game::MapId::Industriebezirk, false, 0.5f, 0, 0}, {game::MapId::Hafenviertel, false, 0.4f, 1, 0},
                                 {game::MapId::DieTiefe, false, 0.3f, 0, 0},   {game::MapId::Wissenschaftsbezirk, false, 0, 0, 0}, {game::MapId::Aussenbezirk, false, 0, 0.3f, 0},
                                 {game::MapId::Aussenbezirk, true, 0, 0.5f, 0}, {game::MapId::Atoxic, false, 0, 0, 0},            {game::MapId::Innenstadt, true, 0, 0, 1}};
    mm::Rng rng(7);
    std::vector<float> pcm;
    for (const District& stop : TOUR) {
        game::MusicSituation situation;
        situation.map = stop.map, situation.night = stop.night;
        game::MusicDirector director;
        director.update(situation, 0);
        mm::MusicPlayer player;
        std::string error;
        if (auto track = mm::MusicTrack::load(music + "/" + game::musicFile(director.mood()) + ".ogg", error)) player.setTrack(0, std::move(track), true);
        player.play(0, 1.0f);
        mm::Mixer mixer(&bank);
        mixer.setMusic(&player);
        mixer.setEnabled(true);
        mixer.setBusVolume(mm::Bus::Music, MUSIC_LEVEL);
        mixer.setListener({0, 2.2f, 4.6f}, {0, -0.15f, -1}, {0, 1, 0}, {0, 1.2f, 0});
        const mm::ReverbSetting room = mm::environmentReverb({0, 1, 0});
        mixer.setReverb(room.wet, room.room, room.damp);
        const auto bed = [&](mm::Sfx sound, float gain) {
            mm::PlayParams p;
            p.bus = mm::Bus::Ambience, p.spatial = false, p.loop = true, p.gain = gain, p.reverb = 0;
            if (gain > 0) mixer.play(int(sound), {}, p);
        };
        const bool country = stop.map == game::MapId::Aussenbezirk;
        bed(country ? mm::Sfx::LoopWorld : mm::Sfx::LoopCity, mm::bedLevel(country ? mm::Bed::World : mm::Bed::City));
        const game::NatureLevels nature = game::natureLevels({stop.map, stop.night, false, false, stop.rain, stop.crowd, stop.shore});
        bed(mm::Sfx::LoopMurmur, nature.murmur), bed(mm::Sfx::LoopWaves, nature.waves), bed(mm::Sfx::LoopBirds, nature.birds), bed(mm::Sfx::LoopCrickets, nature.crickets);
        bed(mm::Sfx::LoopRain, stop.rain * RAIN_LEVEL);
        const auto accents = game::worldAccents(stop.map);
        std::vector<float> pause;
        for (const game::WorldAccent& accent : accents) pause.push_back(float(rng.range(1, accent.shortestPause * HURRY + 2)));
        const size_t from = pcm.size();
        pcm.resize(from + size_t(CHUNKS) * CHUNK * 2);
        for (int c = 0; c < CHUNKS; ++c) {
            for (size_t i = 0; i < accents.size(); ++i) {
                if ((pause[i] -= STEP) > 0) continue;
                const game::WorldAccent& accent = accents[i];
                pause[i] = float(rng.range(accent.shortestPause, accent.longestPause)) * HURRY;
                if (!game::heardNow(accent, stop.night, game::WorldPhase::Normal)) continue;
                const float angle = float(rng.range(0, 6.28)), metres = float(rng.range(accent.nearest, accent.farthest));
                mm::PlayParams p;
                p.bus = mm::Bus::Ambience, p.gain = accent.gain, p.minDist = std::max(3.0f, accent.farthest * 0.4f), p.maxDist = accent.farthest * 1.6f, p.reverb = 0.8f;
                mixer.play(int(accent.sound), {std::sin(angle) * metres, 3, std::cos(angle) * metres}, p);
            }
            mixer.render(pcm.data() + from + size_t(c) * CHUNK * 2, CHUNK);
        }
    }
    writeWav(path, pcm, 2);
}
}  // namespace

int main(int argc, char** argv) {
    std::string out = "audio", recordings = MM_AUDIO_DIR, music = MM_MUSIC_DIR;
    for (int i = 1; i + 1 < argc; ++i) {
        if (!std::strcmp(argv[i], "--out")) out = argv[++i];
        else if (!std::strcmp(argv[i], "--recordings")) recordings = argv[++i];  // "" = procedural only
        else if (!std::strcmp(argv[i], "--music")) music = argv[++i];
    }
    std::filesystem::create_directories(out);
    const mm::SoundBank bank = mm::buildSoundBank(1337, recordings);
    std::printf("%d von %d Klaengen aus Aufnahmen (%s)\n", bank.recordedCount(), int(mm::Sfx::Count), recordings.c_str());
    for (int s = 0; s < int(mm::Sfx::Count); ++s)
        for (size_t v = 0; v < bank.sounds[size_t(s)].size(); ++v)
            writeWav(out + "/" + mm::sfxName(mm::Sfx(s)) + "_" + std::to_string(v) + ".wav", bank.sounds[size_t(s)][v].toFloat(), 1);
    // a 4 s combat mix: footsteps walking past left to right, a three-hit combo in front, hits, a kill
    mm::Mixer mix(&bank);
    mix.setEnabled(true);
    mix.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
    std::vector<float> pcm(size_t(4 * mm::Mixer::RATE) * 2);
    const int chunk = 480;  // 10 ms
    for (int c = 0; c * chunk < int(pcm.size() / 2); ++c) {
        const float t = float(c) * 0.01f;
        if (c % 40 == 0) mix.play(int(mm::Sfx::StepCobble), {-6 + t * 3, 0, -3});
        if (c == 50 || c == 100 || c == 150) mix.play(int(mm::Sfx::Swing1) + (c / 50 - 1), {0, 1.2f, -1.5f});
        if (c == 62) mix.play(int(mm::Sfx::HitFlesh), {0, 1.2f, -2});
        if (c == 112) mix.play(int(mm::Sfx::HitMetal), {0.5f, 1.2f, -2});
        if (c == 165) mix.play(int(mm::Sfx::HitAutomaton), {0, 1.2f, -2}), mix.play(int(mm::Sfx::Kill), {0, 1, -2});
        if (c == 250) mix.play(int(mm::Sfx::Dodge), {0, 1, 0});
        if (c == 275) mix.play(int(mm::Sfx::DodgeAutomaton), {4, 1, -6});
        if (c % 45 == 10 && c > 200) mix.play(int(mm::Sfx::StepAutomaton), {4, 0, -6});
        if (c == 300) mix.play(int(mm::Sfx::Land), {0, 0, 0});
        mix.render(pcm.data() + size_t(c) * chunk * 2, chunk);
    }
    writeWav(out + "/mix_kampf.wav", pcm, 2);

    using mm::Sfx;
    auto at = [](float x, float z) { return mm::Vec3{x, 1.2f, z}; };
    // every class skill in turn (with the UI click), then an enemy and a boss wind-up, grenade fuse + blast
    {
        mm::Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
        mm::PlayParams ui;
        ui.bus = mm::Bus::Ui;
        ui.spatial = false;
        const Sfx skills[] = {Sfx::SkTaunt, Sfx::SkGuard, Sfx::SkCharge, Sfx::SkVent, Sfx::SkHeal, Sfx::SkHealArea, Sfx::SkShot,
                              Sfx::SkLeap, Sfx::SkSpin, Sfx::SkBleed, Sfx::SkEmpower, Sfx::SkBackJump, Sfx::SkGrenadeThrow};
        std::vector<float> o(size_t(36 * mm::Mixer::RATE) * 2);
        mm::Mixer::Handle fuse = 0;
        for (int c = 0; c * chunk < int(o.size() / 2); ++c) {
            if (c % 200 == 20 && c / 200 < 13) {
                m.play(int(Sfx::UiSkill), {}, ui);
                m.play(int(skills[c / 200]), at(0, -2));
                if (c / 200 == 4) m.play(int(Sfx::HealTick), at(1, -3));
            }
            if (c == 13 * 200 + 20) {
                mm::PlayParams lp;
                lp.loop = true;
                fuse = m.play(int(Sfx::GrenadeFuse), at(2, -6), lp);
            }
            if (c == 13 * 200 + 220) m.stop(fuse), m.play(int(Sfx::GrenadeBlast), at(2, -6));
            if (c == 2900) m.play(int(Sfx::TelegraphWarn), at(-3, -6)), m.play(int(Sfx::UiDenied), {}, ui);
            if (c == 3100) m.play(int(Sfx::SkVent), at(-3, -6), {0.9f, 0.8f});
            if (c == 3250) m.play(int(Sfx::TelegraphBoss), at(0, -15));
            if (c == 3530) m.play(int(Sfx::Ricochet), at(4, -8)), m.play(int(Sfx::UiTarget), {}, ui);
            m.render(o.data() + size_t(c) * chunk * 2, chunk);
        }
        writeWav(out + "/mix_faehigkeiten.wav", o, 2);
    }
    // the class basic attacks with the game's levels (game.cpp / sound_cues.hpp swingCue): Bollwerk sabre, sabre,
    // shield bash; Feldscher staff, staff hit + Funkenglut crackle at an ally; Klinge cleavers left/right/left and
    // the crossed finisher with its double chop; Schuetze: 12 basic shots at the 0.42 s cadence, then the vent
    {
        mm::Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 2.2f, 3.5f}, {0, -0.15f, -1}, {0, 1, 0});  // the game camera: behind the player
        auto p = [](float gain, float pitch = 1) {
            mm::PlayParams q;
            q.gain = gain, q.pitch = pitch;
            return q;
        };
        std::vector<float> o(size_t(14 * mm::Mixer::RATE) * 2);
        for (int c = 0; c * chunk < int(o.size() / 2); ++c) {
            if (c == 0 || c == 55) m.play(int(Sfx::SwingSabre), at(0, 0), p(0.8f));
            if (c == 8 || c == 63) m.play(int(Sfx::HitFlesh), at(0, -1.5f), p(0.8f));
            if (c == 110) m.play(int(Sfx::SwingCleaver), at(0, 0), p(0.7f, 0.8f));
            if (c == 125) m.play(int(Sfx::ShieldBash), at(0, -1.5f), p(0.9f));
            if (c == 250 || c == 320) m.play(int(Sfx::SwingStaff), at(0, 0), p(0.75f));
            if (c == 268) m.play(int(Sfx::HitFlesh), at(0, -2), p(0.8f)), m.play(int(Sfx::SparkHeal), at(-3, -2), p(0.6f));
            for (int k = 0; k < 3; ++k)
                if (c == 450 + 30 * k) m.play(int(Sfx::SwingCleaver), at(k == 1 ? 0.6f : -0.6f, 0), p(0.8f));
            if (c == 550) m.play(int(Sfx::CleaverFinisher), at(0, 0), p(0.85f));
            if (c == 565) m.play(int(Sfx::HitFlesh), at(0, -1.5f), p(0.9f)), m.play(int(Sfx::CleaverSecondHit), at(0, -1.5f), p(0.8f));
            if (c >= 700 && c < 700 + 12 * 42 && (c - 700) % 42 == 0) m.play(int(Sfx::RifleShot), {0, 1.35f, -0.5f}, p(0.6f));
            if (c == 700 + 12 * 42) m.play(int(Sfx::RifleVent), {0, 1.35f, 0}, p(0.55f));
            m.render(o.data() + size_t(c) * chunk * 2, chunk);
        }
        writeWav(out + "/mix_angriffe.wav", o, 2);
    }
    // ambience walk: 6 s open world, 2 s crossfade into the city (6 s), 2 s crossfade into the Undercity
    // (8 s, vents, drips, a groan); the same steam-rifle shot in each place shows the reverb
    {
        mm::Mixer m(&bank);
        m.setEnabled(true);
        m.setListener({0, 1.6f, 0}, {0, 0, -1}, {0, 1, 0});
        mm::BedFader fader;
        const Sfx bedSfx[mm::BEDS] = {Sfx::LoopWorld, Sfx::LoopCity, Sfx::LoopUndercity};
        mm::Mixer::Handle bed[mm::BEDS];
        for (size_t b = 0; b < mm::BEDS; ++b) {
            mm::PlayParams p;
            p.bus = mm::Bus::Ambience, p.spatial = false, p.loop = true, p.gain = 0, p.reverb = 0;
            bed[b] = m.play(int(bedSfx[b]), {}, p);
        }
        std::vector<float> o(size_t(22 * mm::Mixer::RATE) * 2);
        for (int c = 0; c * chunk < int(o.size() / 2); ++c) {
            const float t = float(c) * 0.01f;
            const mm::BedWeights target = t < 6 ? mm::bedTargets(false, 0) : t < 14 ? mm::bedTargets(false, 1) : mm::bedTargets(true, 0);
            fader.update(target, 0.01f);
            for (size_t b = 0; b < mm::BEDS; ++b) m.setGain(bed[b], fader.gain(mm::Bed(b)) * mm::bedLevel(mm::Bed(b)));
            const mm::ReverbSetting rv = mm::environmentReverb(fader.weights());
            m.setReverb(rv.wet, rv.room, rv.damp);
            if (c == 300 || c == 1100 || c == 1900) m.play(int(Sfx::SkShot), at(1, -3));
            if (c == 900) m.play(int(Sfx::AmbClank), {-12, 3, -15});
            if (c == 1400) {
                mm::PlayParams p;
                p.bus = mm::Bus::Ambience, p.loop = true, p.gain = 0.3f, p.minDist = 1.5f, p.maxDist = 20, p.reverb = 0.4f;
                m.play(int(Sfx::LoopVent), {-4, 1, -4}, p);
                p.pitch = 1.15f;
                m.play(int(Sfx::LoopVent), {9, 1, -9}, p);
            }
            if (c > 1450 && c % 130 == 0) m.play(int(Sfx::AmbDrip), {float(c % 7) - 3, 2, -6}, {0.45f, 1, mm::Bus::Ambience});
            if (c == 1700) m.play(int(Sfx::AmbGroan), {10, 2, -14}, {0.7f, 1, mm::Bus::Ambience});
            m.render(o.data() + size_t(c) * chunk * 2, chunk);
        }
        writeWav(out + "/mix_atmo.wav", o, 2);
    }
    renderSkirmish(bank, music, out + "/mix_gefecht.wav");
    renderSurroundings(bank, out + "/mix_umgebung.wav");
    renderDistricts(bank, music, out + "/mix_bezirke.wav");
    std::printf("%zu Sounds, %.2f MB PCM -> %s\n", bank.sounds.size(), double(bank.bytes()) / 1e6, out.c_str());
    return 0;
}
