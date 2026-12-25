#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.hpp"
#include "game/minimap.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float ANNOUNCEMENT_SIZE = 28.0f, ANNOUNCEMENT_MARGIN = 16.0f;
constexpr float PLATE_METRES = 34.0f, PLATE_ABOVE_HEAD = 2.05f;
constexpr float TOAST_SECONDS = 4.0f, TOAST_FADE = 0.7f;
constexpr size_t MAX_TOASTS = 7;

std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}

uint32_t rankColour(EnemyRank rank) {
    switch (rank) {
        case EnemyRank::Specialist: return packColor(120, 190, 240);
        case EnemyRank::Elite: return hud::GOLD;
        case EnemyRank::Boss: return packColor(244, 92, 70);
        default: return packColor(200, 196, 186);
    }
}

void drawHeat(const hud::Kit& K, const Actor& a, float x, float y, float width) {
    const bool open = a.enemy.overheated > 0;
    hud::BarStyle bar{open ? packColor(255, 214, 120) : packColor(238, 120, 40)};
    bar.radius = 1;
    K.bar(x, y, width, 3 * K.u, std::clamp(a.enemy.heat, 0.0f, 1.0f), bar);
    if (open) K.text("UEBERHITZT", x + width / 2, y - 16 * K.u, K.label(12, packColor(255, 190, 90)).at(Align::Center, VAlign::Baseline));
}

void drawBarrier(const hud::Kit& K, const Actor& a, float x, float y, float width) {
    hud::BarStyle bar{packColor(96, 222, 224)};
    bar.radius = 1;
    K.bar(x, y, width, 3 * K.u, a.enemy.barrierFull > 0 ? std::clamp(a.enemy.barrier / a.enemy.barrierFull, 0.0f, 1.0f) : 0.0f, bar);
    if (a.enemy.staggered > 0) K.text("BARRIERE GEBROCHEN", x + width / 2, y - 16 * K.u, K.label(12, packColor(150, 236, 236)).at(Align::Center, VAlign::Baseline));
}

void drawFlight(const hud::Kit& K, const Actor& a, float x, float y, float width) {
    const bool down = a.enemy.crashed > 0;
    if (!down && a.enemy.aloft <= 0) return;
    K.text(down ? "ABGESTUERZT" : "IN DER LUFT", x + width / 2, y - 16 * K.u, K.label(12, down ? packColor(255, 214, 120) : packColor(150, 196, 255)).at(Align::Center, VAlign::Baseline));
}
}  // namespace

void Game::drawCurse(const hud::Kit& K, const Actor& cursed, float x, float y) {
    const CurseState& curse = cursed.fx.curse;
    if (cursed.fx.stallTime > 0) K.text("ZEIT STOCKT", x, y - (curse.marks > 0 ? 20 : 0) * K.u, K.label(12, packColor(168, 150, 255)).at(Align::Left, VAlign::Middle));
    if (curse.marks == 0) return;
    const float u = K.u, step = 19 * u;
    const bool ripe = curse.marks + 1 >= MAX_CURSE_MARKS;
    const uint32_t violet = ripe ? packColor(236, 96, 214) : packColor(178, 104, 240);
    for (int k = 0; k < MAX_CURSE_MARKS; ++k) K.diamond(x + 7 * u + float(k) * step, y, (ripe ? 15 : 13) * u, k < curse.marks ? violet : packColor(40, 30, 52, 200), packColor(0, 0, 0, 220));
    K.text(fmt("Fluch  %.0f s", double(std::ceil(curse.left))), x + float(MAX_CURSE_MARKS) * step + 6 * u, y, K.label(12, violet).at(Align::Left, VAlign::Middle));
}

void Game::collectRewards(float dt) {
    for (RewardToast& t : rewardToasts_) t.age += dt;
    std::erase_if(rewardToasts_, [](const RewardToast& t) { return t.age > TOAST_SECONDS; });
    auto toast = [&](std::string text, uint32_t colour) { rewardToasts_.push_back({std::move(text), colour, 0}); };
    for (const RewardNotice& n : sim_->notices()) {
        switch (n.kind) {
            case RewardNotice::Experience: toast(fmt("+%d Erfahrung", n.amount), packColor(178, 150, 236)); break;
            case RewardNotice::Coins: toast(fmt("+%d Kronen", n.amount) + (n.text == "Muenzen" ? "" : " (" + n.text + ")"), hud::GOLD); break;
            case RewardNotice::Item: toast(n.amount > 1 ? fmt("%d x ", n.amount) + n.text : n.text, hud::TEXT); break;
            case RewardNotice::Legendary: toast("Legendaer: " + n.text, packColor(255, 150, 50)); break;
            case RewardNotice::Material: toast(fmt("+%d ", n.amount) + n.text, packColor(255, 190, 110)); break;
            case RewardNotice::LevelUp: toast(fmt("Stufe %d erreicht", n.amount), hud::STEAM); break;
            case RewardNotice::QuestStarted: toast("Neuer Auftrag: " + n.text, hud::GOLD); break;
            case RewardNotice::QuestDone: toast("Auftrag erfuellt: " + n.text, hud::GOOD); break;
            case RewardNotice::QuestProgress: break;
            case RewardNotice::EventStarted: toast("Ereignis: " + n.text, hud::GOLD); break;
            case RewardNotice::EventDone: toast("Ereignis gemeistert: " + n.text, hud::GOOD); break;
            case RewardNotice::DistrictWon: toast(n.text + " ist besiegt", hud::GOLD); break;
            case RewardNotice::DistrictLost: toast(n.text + " hat gewonnen", hud::HOSTILE); break;
            case RewardNotice::EventFailed: toast("Ereignis verloren: " + n.text, hud::HOSTILE); break;
        }
    }
    if (rewardToasts_.size() > MAX_TOASTS) rewardToasts_.erase(rewardToasts_.begin(), rewardToasts_.end() - std::ptrdiff_t(MAX_TOASTS));
}

void Game::drawEnemyPlates(const hud::Kit& K, const Actor* focus) {
    const float u = K.u;
    const Actor& p = sim_->player();
    for (const Actor& a : sim_->actors()) {
        const EnemyDef* def = sim_->enemyDef(a);
        if (!def || !a.alive() || a.enemy.hidden()) continue;
        const float distance = length(a.anim.pos - p.anim.pos);
        float sx, sy;
        if (distance > PLATE_METRES || !camera_.worldToScreen(a.anim.pos + Vec3{0, PLATE_ABOVE_HEAD * a.anim.scale, 0}, sx, sy)) continue;
        const bool isFocus = &a == focus;
        if (a.enemy.horde() && !isFocus && a.hp >= a.maxHp) continue;
        const float width = (def->towering() ? 104 : 72) * u, height = (isFocus ? 7 : 5) * u, k = a.hp / a.maxHp;
        const uint32_t rank = rankColour(def->rank);
        hud::BarStyle bar{hud::HP};
        bar.radius = 2;
        K.bar(sx - width / 2, sy, width, height, k, bar, hpTrail(a.id, k), a.fx.shield / a.maxHp);
        if (def->rank == EnemyRank::Boss) K.icon(HudIcon::Skull, sx + width / 2 + 12 * u, sy + height / 2, 16 * u, rank);
        else if (def->rank != EnemyRank::Common) K.diamond(sx + width / 2 + 9 * u, sy + height / 2, (def->rank == EnemyRank::Elite ? 10 : 7) * u, rank, packColor(0, 0, 0, 200));
        const bool warded = def->barrier.active() || a.enemy.barrier > 0;
        if (isFocus || def->towering()) K.text(a.name, sx, sy - (def->heat.active() || warded ? 9 : 6) * u, K.label(12, rank).at(Align::Center, VAlign::Baseline));
        if (def->heat.active()) drawHeat(K, a, sx - width / 2, sy - 4 * u, width);
        if (def->flight.active()) drawFlight(K, a, sx - width / 2, sy - 4 * u, width);
        if (warded) drawBarrier(K, a, sx - width / 2, sy - 4 * u, width);
        const EnemyAbility* cast = sim_->enemyAbility(a);
        if (!cast || a.casting <= 0 || a.enemy.ability == 0) continue;
        const float castK = std::clamp(1.0f - a.casting * a.enemy.haste / std::max(cast->windup, 0.05f), 0.0f, 1.0f), castY = sy + height + 4 * u;
        hud::BarStyle castBar{cast->signature ? hud::HOSTILE : hud::GOLD};
        castBar.radius = 2;
        K.bar(sx - width / 2, castY, width, 4 * u, castK, castBar);
        K.text(cast->name, sx, castY + 14 * u, K.label(11, cast->signature ? hud::HOSTILE : hud::GOLD).at(Align::Center, VAlign::Middle));
    }
}

void Game::drawProgressHud(const hud::Kit& K, int w, int h) {
    if (!sim_->enemies()) return;
    const float u = K.u, width = hud::ACTION_ROW_WIDTH * u, x = (float(w) - width) / 2, y = float(h) - 11 * u;
    const HeroProgress& hero = sim_->progress();
    hud::BarStyle bar{packColor(150, 118, 224)};
    bar.radius = 1.5f;
    K.bar(x, y, width, 3 * u, float(hero.xp) / float(xpToNextLevel(hero.level)), bar);
    K.text(fmt("Stufe %d", hero.level), x - 8 * u, y - 2 * u, K.label(11, hud::TEXT).at(Align::Right, VAlign::Middle));
    K.text(fmt("%d Kronen", hero.coins), x + width + 8 * u, y - 2 * u, K.label(11, hud::GOLD).at(Align::Left, VAlign::Middle));
    const int points = skillPoints().available(hero.evolution, sim_->player().cls, hero.level);
    if (points <= 0) return;
    const std::string free = fmt("%d %s frei", points, points == 1 ? "Punkt" : "Punkte");
    const TextStyle style = K.label(11, hud::GOLD);
    const float cap = 15 * u, right = x - 8 * u, textY = y - 22 * u;
    K.text(free, right, textY, TextStyle(style).at(Align::Right, VAlign::Middle));
    K.keycap("K", right - K.measure(free, style) - 6 * u - K.keycapWidth("K", cap), textY - cap / 2, cap, hud::GOLD);
}

void Game::drawRewardToasts(const hud::Kit& K, int h) {
    const float u = K.u;
    float y = float(h) * 0.80f;
    for (size_t i = rewardToasts_.size(); i-- > 0;) {
        const RewardToast& t = rewardToasts_[i];
        const float alpha = std::clamp((TOAST_SECONDS - t.age) / TOAST_FADE, 0.0f, 1.0f);
        K.text(t.text, 28 * u, y, K.label(14, hud::withAlpha(t.colour, alpha)).outlined(hud::withAlpha(hud::INK, alpha), std::max(1.0f, 1.2f * u)).at(Align::Left, VAlign::Middle));
        y -= 22 * u;
    }
}

void Game::drawQuestTracker(const hud::Kit& K, int w) {
    const EnemyCatalog* catalog = sim_->enemies();
    if (!catalog || sim_->run().active) return;
    const float u = K.u, right = float(w) - 24 * u, width = 250 * u;
    float y = drawDistrictStatus(K, w, minimapLayout(hudScale(), w).bottom + 62 * u);
    y = drawEventTracker(K, w, y);
    const Vec3 hero = sim_->player().anim.pos;
    for (size_t q = 0; q < catalog->quests.size(); ++q) {
        const QuestDef& def = catalog->quests[q];
        const QuestProgress& quest = sim_->progress().quests[q];
        if (quest.state != QuestProgress::Active || (!def.map.empty() && def.map != map_.info().key)) continue;
        K.panel(right - width, y, width, 58 * u, hud::GOLD_DEEP, 0.85f);
        K.text(def.name, right - width + 12 * u, y + 9 * u, K.label(13, hud::GOLD));
        const EnemyDef* prey = catalog->enemy(def.killEnemy);
        const std::string goal = prey ? prey->name : def.collectItem >= 0 ? catalog->items[size_t(def.collectItem)].name : std::string();
        K.text(fmt("%s %d / %d", goal.c_str(), quest.count, def.count), right - width + 12 * u, y + 32 * u, K.body(13, hud::TEXT));
        if (const Actor* quarry = sim_->questQuarry(int(q))) {
            const float away = length(quarry->anim.pos - hero);
            K.text(fmt("%.0f m", double(away)), right - 12 * u, y + 32 * u, K.body(13, hud::DIM).at(Align::Right));
        }
        y += 66 * u;
    }
}

void Game::drawAnnouncement(const hud::Kit& K, int w, int h) {
    if (sim_->announcementTime() <= 0) return;
    const float u = K.u, alpha = std::min(1.0f, sim_->announcementTime()), y = float(h) * 0.24f;
    const MinimapLayout map = minimapLayout(hudScale(), w);
    const float room = 2 * (map.cx - map.radius - map.bezel - ANNOUNCEMENT_MARGIN * u) - float(w);
    const float size = ANNOUNCEMENT_SIZE * std::min(1.0f, room / std::max(1.0f, K.measure(sim_->announcement(), K.title(ANNOUNCEMENT_SIZE))));
    K.band(y - 34 * u, 68 * u, float(w), alpha * 0.8f);
    K.text(sim_->announcement(), float(w) / 2, y, K.title(size, hud::withAlpha(hud::HOSTILE, alpha)).at(Align::Center, VAlign::Middle));
}

}  // namespace game
