#include <cmath>

#include "game/game.hpp"
#include "game/sim/world_sounds.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float INDOOR_ACCENTS = 0.35f;

bool isWorkplace(CityNav::PoiKind kind) { return kind == CityNav::PoiKind::WorkshopDoor || kind == CityNav::PoiKind::FactoryGate; }
}  // namespace

void Game::followLoop(SteadyLoop& loop, Sfx sound, float wanted, float dt) {
    constexpr float FOLLOW_SECONDS = 0.6f, INAUDIBLE = 0.002f;
    loop.heard += (wanted - loop.heard) * (1.0f - std::exp(-dt / FOLLOW_SECONDS));
    if (loop.heard < INAUDIBLE) {
        if (loop.voice) mixer_.stop(loop.voice);
        loop.voice = 0;
        return;
    }
    if (loop.voice) return mixer_.setGain(loop.voice, loop.heard);
    PlayParams p;
    p.bus = Bus::Ambience;
    p.spatial = false;
    p.loop = true;
    p.vary = false;
    p.gain = loop.heard;
    p.reverb = 0;
    p.priority = NEVER_STEAL;
    loop.voice = mixer_.play(int(sound), {}, p);
}

void Game::updateRain(float dt) {
    constexpr float RAIN_LEVEL = 0.26f, UNDER_A_ROOF = 0.3f, THUNDER_FROM = 0.5f;
    constexpr float THUNDER_NEAR = 40.0f, THUNDER_FAR = 300.0f, THUNDER_HEIGHT = 50.0f, THUNDER_GAIN = 0.75f;
    const bool sheltered = activeIndoorBuilding_ >= 0;
    followLoop(rain_, Sfx::LoopRain, weather_.rain * RAIN_LEVEL * (sheltered ? UNDER_A_ROOF : 1.0f), dt);
    if (weather_.rain < THUNDER_FROM || (thunderPause_ -= dt) > 0) return;
    thunderPause_ = float(fx_.range(25, 70));
    const float angle = float(fx_.range(0, 2 * PI));
    PlayParams p;
    p.bus = Bus::Ambience;
    p.gain = THUNDER_GAIN * (sheltered ? UNDER_A_ROOF : 1.0f);
    p.minDist = THUNDER_NEAR;
    p.maxDist = THUNDER_FAR;
    mixer_.play(int(Sfx::Thunder), sim_->player().anim.pos + Vec3{std::sin(angle) * THUNDER_NEAR, THUNDER_HEIGHT, std::cos(angle) * THUNDER_NEAR}, p);
}

void Game::listenAround() {
    const Vec3 hero = sim_->player().anim.pos;
    const Vec2 here{hero.x, hero.z};
    around_.map = map_.id;
    around_.indoors = activeIndoorBuilding_ >= 0;
    around_.shore = shoreLevel(metresToWater(map_.water, here, [&](Vec2 at) { return sim_->ground().height(at.x, at.y); }));
    float company = 0;
    if (npcs_)
        for (const Npc& npc : npcs_->npcs())
            if (!npc.hidden && !npc.fallen) company += crowdShare(length(npc.pos - here));
    around_.crowd = crowdLevel(company);
}

bool Game::findHaunt(Haunt haunt, float nearest, float farthest, Vec3& at) {
    constexpr int TRIES = 12;
    constexpr float DOOR_HEIGHT = 1.4f, SKY_LOWEST = 7.0f, SKY_HIGHEST = 18.0f;
    const Vec3 hero = sim_->player().anim.pos;
    if (haunt == Haunt::Workshop) {
        if (!npcs_) return false;
        int found = 0;
        for (const CityNav::Poi& poi : npcs_->nav().data().pois) {
            if (!isWorkplace(poi.kind)) continue;
            const float metres = length(poi.pos - Vec2{hero.x, hero.z});
            if (metres < nearest || metres > farthest) continue;
            if (float(fx_.range(0, 1)) * float(++found) < 1.0f) at = {poi.pos.x, hero.y + DOOR_HEIGHT, poi.pos.y};
        }
        return found > 0;
    }
    for (int attempt = 0; attempt < TRIES; ++attempt) {
        const float angle = float(fx_.range(0, 2 * PI)), metres = float(fx_.range(nearest, farthest));
        at = hero + Vec3{std::sin(angle) * metres, haunt == Haunt::Sky ? float(fx_.range(SKY_LOWEST, SKY_HIGHEST)) : 0.4f, std::cos(angle) * metres};
        if (haunt != Haunt::Shore || map_.water.covers({at.x, at.z}, sim_->ground().height(at.x, at.z))) return true;
    }
    return false;
}

void Game::playAccent(const WorldAccent& accent) {
    constexpr float CLEAR_SHARE = 0.4f, FADES_OUT_AT = 1.6f, ECHO = 0.8f;
    Vec3 at;
    if (!findHaunt(accent.haunt, accent.nearest, accent.farthest, at)) return;
    PlayParams p;
    p.bus = Bus::Ambience;
    p.gain = accent.gain * (around_.indoors ? INDOOR_ACCENTS : 1.0f);
    p.pitch = float(fx_.range(0.94, 1.06));
    p.minDist = std::max(3.0f, accent.farthest * CLEAR_SHARE);
    p.maxDist = accent.farthest * FADES_OUT_AT;
    p.reverb = ECHO;
    p.priority = 0.5f;
    mixer_.play(int(accent.sound), at, p);
}

void Game::callTheHour(float dt) {
    constexpr float BETWEEN_STRIKES = 2.3f, TOWER_HEIGHT = 35.0f, CALL_NEAR = 50.0f, CALL_FAR = 600.0f, CALL_GAIN = 0.6f;
    const HourCall call = hourCall(map_.id);
    if (quarterOfDayPassed(hoursHeard_, hours_) && timeScale_ == 1 && streetsLive(sim_->worldPhase())) strikesLeft_ = call.strikes, strikePause_ = 0;
    hoursHeard_ = hours_;
    if (strikesLeft_ <= 0 || (strikePause_ -= dt) > 0) return;
    --strikesLeft_;
    strikePause_ = BETWEEN_STRIKES;
    PlayParams p;
    p.bus = Bus::Ambience;
    p.gain = CALL_GAIN * (around_.indoors ? INDOOR_ACCENTS : 1.0f);
    p.minDist = CALL_NEAR;
    p.maxDist = CALL_FAR;
    p.vary = false;
    p.reverb = 0.6f;
    p.priority = 1.5f;
    mixer_.play(int(call.sound), {map_.spawn.x, map_.spawnY + TOWER_HEIGHT, map_.spawn.y}, p);
}

void Game::updateWorldSounds(float dt) {
    constexpr float LISTEN_EVERY = 0.4f;
    const bool night = env_.sunDir.y < 0;
    around_.night = night;
    around_.rain = weather_.rain;
    around_.undercity = sim_->run().active || proving_;
    if ((listenPause_ -= dt) <= 0) listenPause_ = LISTEN_EVERY, listenAround();
    const NatureLevels levels = natureLevels(around_);
    followLoop(murmur_, Sfx::LoopMurmur, levels.murmur, dt);
    followLoop(waves_, Sfx::LoopWaves, levels.waves, dt);
    followLoop(birds_, Sfx::LoopBirds, levels.birds, dt);
    followLoop(crickets_, Sfx::LoopCrickets, levels.crickets, dt);
    if (around_.undercity) return;
    callTheHour(dt);
    const std::span<const WorldAccent> accents = worldAccents(map_.id);
    if (accentsOf_ != map_.id) {
        accentsOf_ = map_.id;
        worldAccentPause_.clear();
        for (const WorldAccent& accent : accents) worldAccentPause_.push_back(float(fx_.range(1, accent.longestPause)));
    }
    for (size_t i = 0; i < accents.size(); ++i) {
        if ((worldAccentPause_[i] -= dt) > 0) continue;
        worldAccentPause_[i] = float(fx_.range(accents[i].shortestPause, accents[i].longestPause));
        if (heardNow(accents[i], night, sim_->worldPhase())) playAccent(accents[i]);
    }
}

}  // namespace game
