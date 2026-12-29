#include <algorithm>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/content/clear_view.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float FOE_METRES = 55.0f, CHEST = 1.1f, GATHER_REACH = 0.9f;
constexpr float FOE_FLASH_METRES = 7.0f, FOE_FLASH_LIFE = 0.28f, FOE_FLASH_FORCE = 1.6f;
constexpr size_t MOST_FOE_SHAPES = 420, MOST_LANDED = 16;

const char* strikeName(StrikeArea::Form form) { return FOE_STRIKES[form == StrikeArea::Ring ? 1 : form == StrikeArea::Beam ? 2 : 0]; }
bool strikesOnce(const Telegraph& t) { return t.from == Faction::Hostile && !t.heal && t.attack < 0 && t.segment < 0 && t.tick <= 0 && !t.arrival; }
}

void Game::loadFoeLooks() {
    std::vector<std::string> problems;
    for (const EnemyFaction& faction : enemyCatalog().factions) foeStage_.looks.push_back(loadFoeLook(resolveAssetDir("effects/enemies"), faction.id, problems));
    for (const std::string& problem : problems) std::printf("Gegnereffekt: %s\n", problem.c_str());
}

void Game::landFoeStrike(const StrikeArea& area) {
    const TitanLook& look = foeStage_.looks[size_t(area.attack)];
    const StrikeLook* strike = look.find(strikeName(area.form));
    if (!strike || foeStage_.landed.size() >= MOST_LANDED) return;
    FoeStage::Landed& landed = foeStage_.landed.emplace_back();
    landed.faction = size_t(area.attack), landed.look = strike, landed.area = area;
    for (const EffectLayer& layer : strike->impact) layOut(layer, area, landed.spots.emplace_back());
    if (drama_.level() != DramaLevel::Off) scatterStrikeSparks(strike->sparks, look, area);
    if (area.form != StrikeArea::Disc) return;
    flashLights_.push_back({{area.centre.x, sim_->floorAt(area.centre) + 1.0f, area.centre.y}, FOE_FLASH_METRES, look.ember * FOE_FLASH_FORCE, 0, FOE_FLASH_LIFE});
}

void Game::showFoeGathering(const StrikeLook& strike, const TitanLook& look, const Actor& foe, float share) {
    StrikeArea here;
    here.centre = {foe.anim.pos.x, foe.anim.pos.z}, here.radius = GATHER_REACH * foe.anim.scale;
    LayerMoment now;
    now.seed = float(foe.id % 17) * 0.13f;
    for (const EffectLayer& layer : strike.gather) {
        const int items = itemsOf(layer, here);
        foeStage_.spots.clear();
        for (int k = 0; k < items; ++k) {
            foeStage_.spots.push_back(spotOf(layer, here, k, items));
            foeStage_.spots.back().at.y = foe.anim.pos.y + CHEST * foe.anim.scale;
        }
        now.age = share;
        appendLayer(layer, look, foeStage_.spots.data(), items, here.radius, now, renderer_->effects);
    }
}

void Game::showFoeStrikes(float dt) {
    if (foeStage_.looks.empty()) loadFoeLooks();
    foeStage_.areas.clear();
    const size_t before = renderer_->effects.size();
    const auto crowded = [&] { return renderer_->effects.size() - before > MOST_FOE_SHAPES; };
    for (const Telegraph& t : sim_->telegraphs()) {
        const Actor* foe = strikesOnce(t) ? sim_->find(t.owner) : nullptr;
        const EnemyDef* def = foe ? sim_->enemyDef(*foe) : nullptr;
        if (!def || length(foe->anim.pos - camera_.eye) > FOE_METRES) continue;
        StrikeArea area = strikeAreaOf(t);
        area.attack = def->faction, area.echo = foe->id;
        foeStage_.areas.push_back(area);
        const TitanLook& look = foeStage_.looks[size_t(def->faction)];
        const StrikeLook* strike = look.find(strikeName(area.form));
        if (strike && !crowded() && !foe->enemy.hidden()) showFoeGathering(*strike, look, *foe, std::clamp(t.progress(), 0.0f, 0.999f));
    }
    for (const StrikeArea& area : foeStage_.watch.landed(foeStage_.areas)) landFoeStrike(area);
    for (FoeStage::Landed& landed : foeStage_.landed) {
        landed.age += dt;
        LayerMoment now;
        now.age = landed.age, now.seed = strikeSeed(landed.area);
        for (size_t k = 0; k < landed.look->impact.size() && !crowded(); ++k)
            appendLayer(landed.look->impact[k], foeStage_.looks[landed.faction], landed.spots[k].data(), int(landed.spots[k].size()), unitOf(landed.look->impact[k], landed.area), now, renderer_->effects);
    }
    if (clearView_)
        for (size_t i = before; i < renderer_->effects.size(); ++i) renderer_->effects[i].alpha *= FOE_EFFECT_SHARE;
    std::erase_if(foeStage_.landed, [](const FoeStage::Landed& landed) { return landed.age > lastingSeconds(landed.look->impact); });
}

}
