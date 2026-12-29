#include <algorithm>

#include "game/content/boss_intro.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/game.hpp"
#include "game/sim/ground_marks.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float INTRO_WATCHED_FROM = 45.0f, BODY_METRES = 1.85f, WALL_CLEARANCE = 0.35f, LEAST_EYE_METRES = 0.8f, ABOVE_FLOOR = 0.25f;
constexpr float BAR_SHARE = 0.115f, TITLE_AT = 0.73f, HINT_SECONDS = 2.5f, STRAIN_SHOWN = 0.15f;
}

bool Game::filmShown() const { return entranceShown() || bossIntro_.watching; }

void Game::endFilm() {
    if (entranceShown()) endEntrance();
    if (bossIntro_.watching) bossIntro_.watching = false, camColState_ = {};
}

void Game::followBossIntro() {
    const Actor& hero = sim_->player();
    const Actor* shown = sim_->find(bossIntro_.body);
    if (!shown || shown->enemy.presenting <= 0) {
        if (bossIntro_.watching) endFilm();
        bossIntro_ = {};
        for (const Actor& a : sim_->actors()) {
            if (a.enemy.presenting <= 0 || !a.alive() || length(a.anim.pos - hero.anim.pos) > INTRO_WATCHED_FROM) continue;
            bossIntro_.body = a.id;
            bossIntro_.health = hero.hp;
            bossIntro_.watching = hero.alive() && !hero.anim.diving && !entranceShown() && !sim_->run().active && !flyCam_;
            return;
        }
        return;
    }
    if (hero.hp < bossIntro_.health - 1.0f || !hero.alive() || entranceShown()) bossIntro_.watching = false, camColState_ = {};
    bossIntro_.health = hero.hp;
}

bool Game::aimAtBossIntro() {
    if (!bossIntro_.watching) return false;
    const Actor* boss = sim_->find(bossIntro_.body);
    const EnemyDef* def = boss ? sim_->enemyDef(*boss) : nullptr;
    if (!def) return false;
    EntranceView view = bossIntroView(1.0f - boss->enemy.presenting / BOSS_INTRO_SECONDS, boss->anim.pos, boss->anim.yaw, BODY_METRES * boss->anim.scale);
    const Vec3 way = view.eye - view.target;
    const float metres = length(way);
    float hit = 0;
    if (authoredMap_.loaded && !authoredMap_.collision.empty() && authoredMap_.collision.raycast(view.target, way * (1.0f / metres), metres + WALL_CLEARANCE, hit))
        view.eye = view.target + way * (std::max(LEAST_EYE_METRES, hit - WALL_CLEARANCE) / metres);
    view.eye.y = std::max(view.eye.y, sim_->floorAt({view.eye.x, view.eye.z}) + ABOVE_FLOOR);
    camera_.eye = view.eye;
    camera_.target = view.target;
    camera_.fovY = view.field * PI / 180.0f;
    camera_.zNear = 0.1f;
    return true;
}

void Game::drawBossTitle(const hud::Kit& K, const std::string& fullName, float y, float width, float shown) const {
    const float u = K.u;
    const BossTitle title = bossTitleOf(fullName);
    K.band(y - 62 * u, 122 * u, width, 0.8f * shown);
    K.text(title.name, width / 2, y - 12 * u, K.title(62, hud::withAlpha(hud::GOLD, shown)).at(Align::Center, VAlign::Middle));
    K.ornament(width / 2, y + 28 * u, 520 * u, hud::withAlpha(hud::GOLD, 0.8f * shown));
    K.text(title.rank, width / 2, y + 46 * u, K.label(19, hud::withAlpha(hud::TEXT, shown)).at(Align::Center, VAlign::Middle));
}

void Game::drawBossIntro(const hud::Kit& K, int w, int h) const {
    const Actor* boss = sim_->find(bossIntro_.body);
    if (!boss) return;
    const float left = boss->enemy.presenting, seconds = BOSS_INTRO_SECONDS - left, width = float(w), height = float(h);
    const float bar = height * BAR_SHARE * letterboxShare(seconds, left);
    const ShapeStyle black{packColor(0, 0, 0, 255)};
    K.b.shape(0, 0, width, bar, black);
    K.b.shape(0, height - bar, width, bar, black);
    if (const float shown = bossTitleShown(seconds / BOSS_INTRO_SECONDS); shown > 0) drawBossTitle(K, boss->name, height * TITLE_AT, width, shown);
    if (seconds < HINT_SECONDS) K.text("LEERTASTE: UEBERSPRINGEN", width - 28 * K.u, height - bar / 2, K.label(13, hud::DIM).at(Align::Right, VAlign::Middle));
}

void Game::drawBoundaryWarning(const hud::Kit& K, int w, int h) const {
    const float strain = boundaryStrain(*sim_);
    if (strain < STRAIN_SHOWN) return;
    K.text("Bleib im Kreis, sonst bricht der Boss den Kampf ab", float(w) / 2, float(h) * 0.3f, K.label(18, hud::withAlpha(hud::HOSTILE, strain)).at(Align::Center, VAlign::Middle));
}

}
