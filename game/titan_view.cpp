#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float BLOW_SHAKE = 0.9f, BLOW_METRES = 260.0f, REHEARSAL_REST = 0.6f, REHEARSAL_TEMPO = 4.0f;
constexpr float PORTRAIT_SCALE = 45.0f, PORTRAIT_EXPOSURE = 0.25f;
constexpr float REHEARSAL_RISE = 0.42f, REHEARSAL_FOV = 40.0f;
constexpr float HERO_EYE = 1.8f, LOOK_UP = 0.22f, STRIKE_FOV = 68.0f;
constexpr const char* BEARING_ONLY = "haltung";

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
    prepareTitanLook(c);
    entrance_.begun.clear();
    titanStage_.death = loadTitanDeath(resolveAssetDir("effects/deaths/titans"), c, strikeStage_.look.element, problems);
    for (const std::string& problem : problems) std::printf("Titanbewegung: %s\n", problem.c_str());
}

void Game::rehearseTitan(float yawDegrees, float metres, float rise) {
    rehearsal_.on = true;
    rehearsal_.yaw = yawDegrees * PI / 180.0f, rehearsal_.metres = metres, rehearsal_.rise = rise;
}

void Game::setTitanStudio() {
    const ColossalFight& fight = sim_->colossus();
    RenderSettings& rs = renderer_->settings;
    rs.studio = true, rs.authoredScene = rs.grass = rs.vegetation = rs.city = false;
    rs.studioScale = PORTRAIT_SCALE, rs.fixedExposure = PORTRAIT_EXPOSURE;
    renderer_->focus = {fight.at.x, fight.footing, fight.at.y};
    const Vec3 off = camera_.eye - camera_.target;
    applyStudioEnvironment(std::atan2(off.x, off.z));
}

void Game::continueRehearsal(float dt) {
    const std::vector<TitanClip>& clips = titanStage_.clips.clips;
    if (clips.empty()) return;
    TitanStage& stage = titanStage_;
    if (rehearsal_.clip == BEARING_ONLY)
        while (clips[stage.rehearsed % clips.size()].windup > 0) ++stage.rehearsed;
    const TitanClip* wished = rehearsal_.clip.empty() ? nullptr : stage.clips.find(rehearsal_.clip);
    const TitanClip& clip = wished ? *wished : clips[stage.rehearsed % clips.size()];
    if (stage.clock == 0) std::printf("Titanprobe: %s %.2f %.2f Bild %d\n", clip.name.c_str(), double(clip.windup), double(clip.ends), rehearsal_.frame);
    ++rehearsal_.frame;
    stage.dying = clip.name == TITAN_DEATH ? stage.clock : 0.0f;
    stage.motion.show(&clip, int(stage.rehearsed), stage.clock - clip.windup, dt * REHEARSAL_TEMPO);
    stage.clock += dt * REHEARSAL_TEMPO;
    if (stage.clock < clip.windup + clip.ends + REHEARSAL_REST) return;
    stage.clock = 0;
    ++stage.rehearsed;
}

TitanScene Game::titanScene(const ColossalDef& c, const ColossalFight& fight, const Actor& boss) const {
    const TitanMoment moment = titanMoment(*sim_->district());
    TitanScene now;
    now.body = fight.body;
    now.alive = boss.alive();
    now.leaving = moment.victorious;
    now.marching = moment.marching;
    now.staggered = moment.staggered;
    now.ritual = moment.ritual;
    now.stage = moment.stage;
    now.brokenParts = moment.brokenParts;
    now.health = boss.hp / std::max(1.0f, boss.maxHp);
    if (fight.lastAttack >= 0) now.attack = c.attacks[size_t(fight.lastAttack)].id;
    now.sinceBlow = -fight.strikeIn;
    if (fight.rising > 0) now.entrance = COLOSSAL_RISE_SECONDS - fight.rising;
    if (fight.feet.size() != 2 || c.legs.glides) return now;
    now.stride = titanStage_.stride;
    for (size_t i = 0; i < fight.feet.size(); ++i)
        if (!fight.feet[i].planted()) now.stride = 0.5f * (float(i) + fight.feet[i].progress);
    return now;
}

void Game::moveTitan(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, float dt) {
    prepareTitanMotion(c);
    if (rehearsal_.on && boss.alive() && !continueStrikes(c, fight, dt)) return continueRehearsal(dt);
    TitanStage& stage = titanStage_;
    const TitanScene now = titanScene(c, fight, boss);
    stage.dying = now.alive ? 0.0f : stage.dying + dt;
    if (now.stride) stage.stride = *now.stride;
    const TitanAct act = stage.acting.choose(stage.clips, now, dt);
    stage.motion.show(act.clip, act.take, act.at, dt);
    stage.motion.jolt(stage.clips.find(TITAN_HIT), stage.acting.sinceHit());
    const float before = stage.sinceBlow;
    stage.sinceBlow = now.sinceBlow;
    if (!act.clip || act.clip->name != now.attack || !strikesBetween(*act.clip, before, now.sinceBlow)) return;
    const float distance = length(boss.anim.pos - camera_.eye);
    shake_ = std::min(1.0f, shake_ + BLOW_SHAKE * act.clip->weight * std::max(0.0f, 1.0f - distance / BLOW_METRES));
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
