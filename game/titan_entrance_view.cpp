#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float WATCHED_FROM = 420.0f, OUT_OF_THE_GROUND = 1.6f, PLAN_AHEAD = 0.5f, NEAR_TITAN = 12.0f;
constexpr float LATEST_MOMENT = 0.5f, CLEAR_OF_AIRSHIPS = 115.0f;
constexpr float BAR_SHARE = 0.115f, BAR_SECONDS = 0.7f, ENTRANCE_SHAKE = 1.0f, JOLT_METRES = 1.3f;
constexpr float TITLE_AT = 0.72f, HINT_SECONDS = 4.0f;
}

void Game::prepareEntrance(const ColossalDef& c) {
    if (entrance_.titan == c.id) return;
    prepareTitanLook(c);
    std::vector<std::string> problems;
    entrance_ = EntranceStage{};
    entrance_.titan = c.id;
    entrance_.scene = loadTitanEntrance(resolveAssetDir("entrances"), c, strikeStage_.look.element, problems);
    for (const std::string& problem : problems) std::printf("Titanauftritt: %s\n", problem.c_str());
}

bool Game::entranceShown() const { return entrance_.watching; }

void Game::endEntrance() {
    entrance_.watching = false;
    camColState_ = {};
}

void Game::followEntrance(const ColossalDef& c, const ColossalFight& fight) {
    prepareEntrance(c);
    EntranceStage& stage = entrance_;
    const bool rises = fight.rising > 0 && fight.farewell <= 0;
    if (!rises) {
        if (stage.watching) endEntrance();
        stage.body = 0;
        return;
    }
    const Actor& hero = sim_->player();
    if (stage.body != fight.body) {
        stage.body = fight.body;
        stage.told = 0;
        stage.yaw = fight.yaw;
        stage.health = hero.hp;
        stage.framings.assign(stage.scene.shots.size(), std::nullopt);
        const bool present = length(Vec2{hero.anim.pos.x, hero.anim.pos.z} - fight.at) < WATCHED_FROM && hero.alive() && !hero.anim.diving;
        stage.watching = present && stage.scene.loaded() && !rehearsal_.on && !sim_->run().active && !arena_;
    }
    stage.seconds = COLOSSAL_RISE_SECONDS - fight.rising;
    if (hero.hp < stage.health - 1.0f || !hero.alive()) endEntrance();
    stage.health = hero.hp;
}

float Game::entranceHeight(const ColossalFight& fight) const {
    return entrance_.scene.loaded() && fight.rising > 0 && entrance_.body == fight.body ? entrance_.scene.heightAt(entrance_.seconds) : -fight.sunk;
}

const EntranceFraming& Game::entranceFraming(size_t shot, const ColossalDef& c, Vec3 ground) {
    std::optional<EntranceFraming>& framing = entrance_.framings[shot];
    if (framing) return *framing;
    if (!authoredMap_.loaded || authoredMap_.collision.empty()) return framing.emplace();
    const auto blocked = [&](Vec3 eye, Vec3 point) {
        const Vec3 way = point - eye;
        const float distance = length(way) - NEAR_TITAN;
        float hit = 0;
        if (eye.y < sim_->floorAt({eye.x, eye.z}) + OUT_OF_THE_GROUND) return true;
        return distance > 0 && authoredMap_.collision.raycast(eye, normalize(way), distance, hit);
    };
    const EntranceShot& planned = entrance_.scene.shots[shot];
    const Vec3 piece = titanPieceAt(c, planned.piece);
    return framing.emplace(clearFraming(planned, ground, entrance_.yaw, planned.piece.empty() ? nullptr : &piece, c.girth, blocked));
}

bool Game::aimAtEntrance() {
    const DistrictDef* def = sim_->district();
    if (!entranceShown() || !def) return false;
    const ColossalDef& c = def->colossus;
    const ColossalFight& fight = sim_->colossus();
    const EntranceShot& shot = entrance_.scene.shotAt(entrance_.seconds);
    const Vec3 ground{fight.at.x, fight.footing, fight.at.y};
    const size_t current = size_t(&shot - entrance_.scene.shots.data());
    const EntranceFraming framing = entranceFraming(current, c, ground);
    if (current + 1 < entrance_.scene.shots.size() && entrance_.scene.shots[current + 1].piece.empty() && entrance_.seconds > shot.time.from + PLAN_AHEAD) entranceFraming(current + 1, c, ground);
    const Vec3 piece = titanPieceAt(c, shot.piece);
    EntranceView view = viewOf(shot, entrance_.seconds, ground, entrance_.yaw, shot.piece.empty() ? nullptr : &piece, framing);
    view.eye.y = std::max(view.eye.y, sim_->floorAt({view.eye.x, view.eye.z}) + OUT_OF_THE_GROUND);
    const float t = entrance_.seconds, jolt = shake_ * shake_ * JOLT_METRES;
    const Vec3 shaken = Vec3{std::sin(t * 71.0f), std::sin(t * 53.0f + 1.3f), std::cos(t * 43.0f + 0.7f)} * jolt;
    shake_ = std::max(0.0f, shake_ - frameDt_ * 1.2f);
    camera_.eye = view.eye + shaken;
    camera_.target = view.target + shaken * 0.6f;
    camera_.fovY = view.field * PI / 180.0f;
    camera_.zNear = 0.3f;
    return true;
}

bool Game::spoilsEntrance(Vec3 at) const {
    if (!entranceShown()) return false;
    const Vec3 way = camera_.target - camera_.eye;
    const float share = std::clamp(dot(at - camera_.eye, way) / std::max(1.0f, dot(way, way)), 0.0f, 1.2f);
    return length(at - camera_.eye - way * share) < CLEAR_OF_AIRSHIPS;
}

void Game::showEntranceMoments(const ColossalDef& c, const ColossalFight& fight, float dt) {
    const EntranceStage& now = entrance_;
    if (fight.rising > 0 && now.scene.loaded()) {
        const std::vector<EntranceMoment>& moments = now.scene.moments;
        for (; entrance_.told < moments.size() && moments[entrance_.told].at <= now.seconds; ++entrance_.told)
            if (now.seconds - moments[entrance_.told].at < LATEST_MOMENT) beginMoment(c, fight, moments[entrance_.told]);
    }
    for (EntranceStage::Begun& begun : entrance_.begun) {
        begun.age += dt;
        LayerMoment moment;
        moment.age = begun.age, moment.seed = begun.moment->at;
        for (size_t k = 0; k < begun.moment->layers.size(); ++k)
            appendLayer(begun.moment->layers[k], strikeStage_.look, begun.spots[k].data(), int(begun.spots[k].size()), begun.moment->reach, moment, renderer_->effects);
    }
    std::erase_if(entrance_.begun, [](const EntranceStage::Begun& begun) { return begun.age > lastingSeconds(begun.moment->layers); });
}

void Game::beginMoment(const ColossalDef& c, const ColossalFight& fight, const EntranceMoment& moment) {
    const Vec3 at = moment.piece.empty() ? Vec3{fight.at.x, fight.footing + moment.lift, fight.at.y} : titanPieceAt(c, moment.piece);
    StrikeArea area;
    area.centre = {at.x, at.z}, area.radius = moment.reach;
    EntranceStage::Begun begun;
    begun.moment = &moment;
    const bool grounded = moment.piece.empty() && moment.lift == 0;
    for (const EffectLayer& layer : moment.layers) {
        std::vector<StrikeSpot>& spots = begun.spots.emplace_back();
        layOut(layer, area, spots);
        for (StrikeSpot& spot : spots)
            if (!grounded) spot.at.y = at.y;
    }
    scatterStrikeSparks(moment.sparks, strikeStage_.look, area);
    entrance_.begun.push_back(std::move(begun));
    if (entranceShown() || titanStage_.dying > 0) shake_ = std::min(1.0f, shake_ + ENTRANCE_SHAKE * moment.force);
    if (moment.sound) playTitan(*moment.sound, at, 1.0f, 0.8f);
}

void Game::drawEntrance(const hud::Kit& K, int w, int h) const {
    const DistrictDef* def = sim_->district();
    if (!def) return;
    const float t = entrance_.seconds, u = K.u, width = float(w), height = float(h);
    const float bar = height * BAR_SHARE * std::clamp(std::min(t, COLOSSAL_RISE_SECONDS - t) / BAR_SECONDS, 0.0f, 1.0f);
    const ShapeStyle black{packColor(0, 0, 0, 255)};
    K.b.shape(0, 0, width, bar, black);
    K.b.shape(0, height - bar, width, bar, black);
    drawTitanSpeech(K, w, h);
    if (const float shown = entrance_.scene.titleShown(t); shown > 0) {
        const float y = height * TITLE_AT;
        K.band(y - 62 * u, 118 * u, width, 0.8f * shown);
        K.text(def->colossus.name, width / 2, y - 12 * u, K.title(62, hud::withAlpha(hud::GOLD, shown)).at(Align::Center, VAlign::Middle));
        K.ornament(width / 2, y + 28 * u, 520 * u, hud::withAlpha(hud::GOLD, 0.8f * shown));
        K.text(def->colossus.title, width / 2, y + 45 * u, K.label(17, hud::withAlpha(hud::TEXT, shown)).at(Align::Center, VAlign::Middle));
    }
    if (t < HINT_SECONDS) K.text("LEERTASTE: UEBERSPRINGEN", width - 28 * u, height - bar / 2, K.label(13, hud::DIM).at(Align::Right, VAlign::Middle));
}

}
