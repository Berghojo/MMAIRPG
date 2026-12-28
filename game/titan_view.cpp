#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float BLOW_SHAKE = 0.9f, BLOW_METRES = 260.0f, REHEARSAL_REST = 0.6f, REHEARSAL_TEMPO = 4.0f;
constexpr float REHEARSAL_RISE = 0.42f, REHEARSAL_FOV = 40.0f;
constexpr float HERO_EYE = 1.8f, LOOK_UP = 0.22f, STRIKE_FOV = 68.0f;

float lastPoseOf(const TitanClip& clip) {
    float last = 0;
    for (const MotionTrack& track : clip.tracks) last = std::max(last, track.keys[track.keys.size() - 2].at);
    return last;
}

bool strikesBetween(const TitanClip& clip, float before, float now) {
    return std::any_of(clip.blows.begin(), clip.blows.end(), [&](float blow) { return before < blow && now >= blow; });
}
}

void Game::prepareTitanMotion(const ColossalDef& c) {
    if (titanStage_.titan == c.id) return;
    std::vector<std::string> problems;
    titanStage_ = TitanStage{};
    titanStage_.titan = c.id;
    titanStage_.clips = loadTitanClips(resolveAssetDir("anims/titans"), c, problems);
    titanStage_.motion = TitanMotion(c.figure.size());
    for (const std::string& problem : problems) std::printf("Titanbewegung: %s\n", problem.c_str());
}

void Game::rehearseTitan(float yawDegrees, float metres, float rise) {
    rehearsal_ = {true, yawDegrees * PI / 180.0f, metres, rise, rehearsal_.strikes};
}

void Game::continueRehearsal(float dt) {
    const std::vector<TitanClip>& clips = titanStage_.clips.clips;
    if (clips.empty()) return;
    TitanStage& stage = titanStage_;
    const TitanClip& clip = clips[stage.rehearsed % clips.size()];
    if (stage.clock == 0) std::printf("Titanprobe: %s %.2f %.2f\n", clip.name.c_str(), double(clip.windup), double(clip.ends));
    stage.motion.show(&clip, int(stage.rehearsed), stage.clock - clip.windup, dt * REHEARSAL_TEMPO);
    stage.clock += dt * REHEARSAL_TEMPO;
    if (stage.clock < clip.windup + clip.ends + REHEARSAL_REST) return;
    stage.clock = 0;
    ++stage.rehearsed;
}

void Game::moveTitan(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, float dt) {
    prepareTitanMotion(c);
    if (rehearsal_.on && !continueStrikes(c, fight, dt)) return continueRehearsal(dt);
    TitanStage& stage = titanStage_;
    const bool strikesOnly = rehearsal_.on;
    const TitanClip* held = fight.stagger > 0 ? stage.clips.find(TITAN_STAGGER) : fight.channel > 0 ? stage.clips.find(TITAN_RITUAL) : nullptr;
    if (!strikesOnly) stage.clock = held && held == stage.held ? stage.clock + dt : 0.0f;
    stage.held = held;
    const float before = -stage.strikeIn, at = -fight.strikeIn;
    if (at < before) ++stage.take;
    stage.strikeIn = fight.strikeIn;
    if (!boss.alive()) return stage.motion.show(nullptr, 0, 0, dt);
    if (fight.rising > 0) return stage.motion.show(stage.clips.find(TITAN_ENTRANCE), 0, COLOSSAL_RISE_SECONDS - fight.rising, dt);
    if (held) return stage.motion.show(held, 0, std::min(stage.clock, lastPoseOf(*held)), dt);
    const TitanClip* clip = fight.lastAttack >= 0 ? stage.clips.find(c.attacks[size_t(fight.lastAttack)].id) : nullptr;
    if (clip && at >= clip->ends) clip = nullptr;
    stage.motion.show(clip, clip ? stage.take : 0, at, dt);
    if (!clip || !strikesBetween(*clip, before, at)) return;
    const float distance = length(boss.anim.pos - camera_.eye);
    shake_ = std::min(1.0f, shake_ + BLOW_SHAKE * clip->weight * std::max(0.0f, 1.0f - distance / BLOW_METRES));
}

bool Game::aimAtRehearsal() {
    const Actor* boss = rehearsal_.on ? sim_->find(sim_->colossus().body) : nullptr;
    const DistrictDef* def = sim_->district();
    if (!boss || !def) return false;
    if (!rehearsal_.strikes.empty()) {
        const Vec3 hero = sim_->player().anim.pos, off = hero - boss->anim.pos;
        const float angle = std::atan2(off.x, off.z) + rehearsal_.yaw;
        camera_.eye = hero + Vec3{std::sin(angle), rehearsal_.rise, std::cos(angle)} * rehearsal_.metres + Vec3{0, HERO_EYE, 0};
        camera_.target = hero + Vec3{0, HERO_EYE + LOOK_UP * rehearsal_.metres, 0};
        camera_.fovY = STRIKE_FOV * PI / 180.0f;
        camera_.zNear = 0.2f;
        return true;
    }
    const float angle = boss->anim.yaw + rehearsal_.yaw, height = def->colossus.height * REHEARSAL_RISE;
    const Vec3 middle = boss->anim.pos + Vec3{0, height, 0};
    camera_.eye = middle + Vec3{std::sin(angle), rehearsal_.rise, std::cos(angle)} * rehearsal_.metres;
    camera_.target = middle;
    camera_.fovY = REHEARSAL_FOV * PI / 180.0f;
    camera_.zNear = 0.4f;
    return true;
}

}
