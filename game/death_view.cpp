#include <algorithm>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/content/clear_view.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float DEATH_METRES = 45.0f, DEATH_SOUND_METRES = 38.0f, LATEST_MOMENT = 0.4f;
constexpr size_t MOST_DEATH_SHAPES = 420, MOST_BEGUN = 40;
}

void Game::loadFoeDeaths() {
    std::vector<std::string> problems;
    if (foeStage_.looks.empty()) loadFoeLooks();
    for (const EnemyDef& def : enemyCatalog().enemies)
        deathStage_.shows.push_back(loadFoeDeath(resolveAssetDir("effects/deaths"), def.id, foeStage_.looks[size_t(def.faction)].element, problems));
    for (const std::string& problem : problems) std::printf("Gegnertod: %s\n", problem.c_str());
}

void Game::beginFoeDeath(const Actor& a, const EnemyDef& def, float scale, const EntranceMoment& moment) {
    const TitanLook& look = foeStage_.looks[size_t(def.faction)];
    const std::optional<Vec3> bone = moment.piece.empty() ? std::nullopt : enemyView_.jointDrawnLast(a, moment.piece);
    const Vec3 at = bone.value_or(a.anim.pos + Vec3{0, moment.lift * scale, 0});
    const bool grounded = !bone && moment.lift == 0;
    StrikeArea area;
    area.centre = {at.x, at.z}, area.radius = moment.reach * scale;
    if (deathStage_.begun.size() < MOST_BEGUN) {
        DeathStage::Begun& begun = deathStage_.begun.emplace_back();
        begun.moment = &moment, begun.faction = size_t(def.faction), begun.unit = area.radius;
        for (const EffectLayer& layer : moment.layers) {
            std::vector<StrikeSpot>& spots = begun.spots.emplace_back();
            layOut(layer, area, spots);
            for (StrikeSpot& spot : spots) spot.at.y = grounded ? a.anim.pos.y : at.y;
        }
    }
    if (drama_.level() != DramaLevel::Off) scatterStrikeSparks(moment.sparks, look, area);
    if (!moment.sound || !mixer_.enabled()) return;
    PlayParams sound;
    sound.gain = 0.8f, sound.maxDist = DEATH_SOUND_METRES;
    mixer_.play(int(*moment.sound), at, sound);
}

void Game::watchFoeDeath(const Actor& a, const EnemyDef& def, float scale, float since, ActorFx& fx) {
    if (deathStage_.shows.empty()) loadFoeDeaths();
    if (size_t(a.enemy.def) >= deathStage_.shows.size()) return;
    const std::vector<EntranceMoment>& moments = deathStage_.shows[size_t(a.enemy.def)].moments;
    const bool near = length(a.anim.pos - camera_.eye) < DEATH_METRES;
    for (; fx.deathTold < moments.size() && moments[fx.deathTold].at <= since; ++fx.deathTold)
        if (near && since - moments[fx.deathTold].at < LATEST_MOMENT) beginFoeDeath(a, def, scale, moments[fx.deathTold]);
}

void Game::showFoeDeaths(float dt) {
    const size_t before = renderer_->effects.size();
    for (DeathStage::Begun& begun : deathStage_.begun) {
        begun.age += dt;
        LayerMoment now;
        now.age = begun.age, now.seed = begun.moment->at;
        for (size_t k = 0; k < begun.moment->layers.size() && renderer_->effects.size() - before < MOST_DEATH_SHAPES; ++k)
            appendLayer(begun.moment->layers[k], foeStage_.looks[begun.faction], begun.spots[k].data(), int(begun.spots[k].size()), begun.unit, now, renderer_->effects);
    }
    if (clearView_)
        for (size_t i = before; i < renderer_->effects.size(); ++i) renderer_->effects[i].alpha *= DEATH_EFFECT_SHARE;
    std::erase_if(deathStage_.begun, [](const DeathStage::Begun& begun) { return begun.age > lastingSeconds(begun.moment->layers); });
}

void Game::showTitanDeath(const ColossalDef& c, const ColossalFight& fight) {
    TitanStage& stage = titanStage_;
    if (stage.dying <= 0) stage.deathTold = 0;
    const std::vector<EntranceMoment>& moments = stage.death.moments;
    for (; stage.dying > 0 && stage.deathTold < moments.size() && moments[stage.deathTold].at <= stage.dying; ++stage.deathTold)
        if (stage.dying - moments[stage.deathTold].at < LATEST_MOMENT) beginMoment(c, fight, moments[stage.deathTold]);
}

}
