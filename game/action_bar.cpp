#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "game/game.hpp"
#include "game/raid_hud.hpp"
#include "game/sim/hero_stats.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float BAR_TOP = 122.0f;
constexpr float BAR_MARGIN = 14.0f;
constexpr float SLOT = 52.0f;
constexpr float SMALL_SLOT = 42.0f;
constexpr float SLOT_GAP = 6.0f;
constexpr float SIDE_GAP = 18.0f;
constexpr float SKILLS_TOP = 15.0f;
constexpr float HEALTH_TOP = 85.0f;
constexpr float HEALTH_HEIGHT = 18.0f;
constexpr float ENERGY_TOP = 107.0f;
constexpr float ENERGY_HEIGHT = 6.0f;
constexpr float EMBLEM = 92.0f;
constexpr float EMBLEM_OVERLAP = 14.0f;
constexpr float STATS_WIDTH = 224.0f;
constexpr float STATS_HEIGHT = 114.0f;
constexpr size_t STAT_COLUMNS = 2;
constexpr size_t STAT_ROWS = 4;
constexpr float PURSE_WIDTH = 152.0f;
constexpr float PURSE_HEIGHT = 56.0f;

std::string fmt(const char* f, auto... args) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}

constexpr uint32_t BAR_FILL = packColor(12, 14, 20, 226);
constexpr uint32_t BAR_EDGE = packColor(150, 118, 66, 235);
constexpr uint32_t WELL = packColor(5, 6, 10, 235);
constexpr uint32_t EXPERIENCE = packColor(150, 118, 224);
constexpr uint32_t BREATH = packColor(72, 236, 224);
constexpr uint32_t BULWARK_PRESSURE = packColor(255, 152, 48);
constexpr uint32_t PRESSURE = packColor(255, 206, 140);
constexpr uint32_t GUSTS = packColor(166, 240, 226), PETALS = packColor(122, 226, 118);
constexpr uint32_t PREY_STEPS = packColor(214, 250, 236);
constexpr uint32_t THREADS = packColor(180, 228, 255);
constexpr uint32_t THORNS = packColor(150, 204, 84);
constexpr uint32_t GALE_LINKS = packColor(214, 255, 244);
constexpr uint32_t EBBED_HEALTH = packColor(70, 172, 255, 170);
constexpr float BREATH_WIDTH = 7.0f;
constexpr float BREATH_HEIGHT = 12.0f;

bool usesBreath(const Actor& hero) {
    for (const SkillDef& skill : classDef(hero.cls).skills)
        if (skill.breath.gain > 0) return true;
    return false;
}

bool usesPressure(const Actor& hero) {
    if (hero.fx.pressure > 0) return true;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        const SkillDef& skill = skillOf(hero, slot);
        for (int k = 0; k < skill.triggerCount; ++k)
            if (skill.triggers[size_t(k)].effect == TriggerEffect::Pressure) return true;
    }
    return false;
}

bool ridesTheWind(const Actor& hero) {
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        if (skillOf(hero, slot).gale > 0) return true;
    return false;
}

bool catchesTheBreeze(const Actor& hero) {
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        if (skillOf(hero, slot).breeze > 0) return true;
    return false;
}

void drawPips(const hud::Kit& K, int filled, int most, uint32_t colour, float x, float y, float height) {
    const float u = K.u, step = height / float(most), tall = std::min(BREATH_HEIGHT * u, 0.75f * step);
    for (int k = 0; k < most; ++k) {
        const float top = y + height - step * float(k + 1) + (step - tall) / 2;
        const bool held = k < filled;
        if (held) K.glow(x, top, BREATH_WIDTH * u, tall, hud::withAlpha(colour, 0.7f), 7 * u, 3);
        K.b.shape(x, top, BREATH_WIDTH * u, tall, ShapeStyle{held ? colour : WELL, held ? colour : hud::withAlpha(BAR_EDGE, 0.6f), 2 * u, std::max(1.0f, u)});
    }
}

void barPanel(const hud::Kit& K, float x, float y, float w, float h) {
    const float u = K.u, below = 8 * u;
    K.b.shape(x - 3 * u, y - 3 * u, w + 6 * u, h + below, ShapeStyle{hud::SHADOW, 0, 8 * u, 0, 8 * u});
    K.b.shape(x, y, w, h + below, ShapeStyle{BAR_FILL, BAR_EDGE, 6 * u, std::max(1.0f, 1.5f * u), 1, 0.72f});
}

uint32_t statColour(const StatValue& value) { return value.raised() ? hud::GOOD : value.lowered() ? hud::HOSTILE : hud::TEXT; }

struct ActionSlot {
    HudIcon glyph = HudIcon::Attack;
    uint32_t tint = hud::TEXT;
    const Texture* painted = nullptr;
    std::array<float, 4> uv{};
    bool ready = true;
    float wait = 0, span = 0;
    int count = -1;
    float denied = 0, flash = 0;
};

void drawSlot(const hud::Kit& K, float x, float y, float size, const char* key, const ActionSlot& slot) {
    const float u = K.u, r = 4 * u;
    if (slot.flash > 0) K.glow(x, y, size, size, hud::withAlpha(hud::GOLD, std::min(1.0f, slot.flash * 4)), 18 * u, 9);
    if (slot.denied > 0) K.glow(x, y, size, size, hud::withAlpha(hud::HOSTILE, std::min(1.0f, slot.denied * 3)), 16 * u, 9);
    const uint32_t edge = slot.denied > 0 ? hud::HOSTILE : slot.flash > 0 ? hud::GOLD : hud::withAlpha(BAR_EDGE, slot.ready ? 1.0f : 0.45f);
    K.b.shape(x, y, size, size, ShapeStyle{WELL, edge, r, std::max(1.0f, 1.5f * u)});
    if (slot.painted) {
        const float inner = size - 6 * u;
        K.b.draw(*slot.painted, double(x + size / 2), double(y + size / 2), inner, inner, UvRect{slot.uv[0], slot.uv[1], slot.uv[2], slot.uv[3]},
                 slot.ready ? 0xffffffffu : packColor(118, 118, 132));
    } else {
        K.b.shape(x + 3 * u, y + 3 * u, size - 6 * u, size - 6 * u, ShapeStyle{hud::withAlpha(slot.tint, slot.ready ? 0.22f : 0.08f), 0, r - 3 * u, 0, 1, 0.25f});
        K.icon(slot.glyph, x + size / 2, y + size / 2, size * 0.64f, slot.ready ? hud::mix(slot.tint, hud::TEXT, 0.5f) : packColor(118, 116, 120));
    }
    if (slot.wait > 0 && slot.span > 0) {
        const float left = std::clamp(slot.wait / slot.span, 0.0f, 1.0f);
        K.b.shape(x + 2 * u, y + 2 * u, size - 4 * u, size - 4 * u, ShapeStyle{packColor(0, 0, 0, 165), 0, r - 2 * u, 0, 1, 1, left});
        if (slot.count <= 0 || slot.wait >= 0.3f)
            K.text(fmt(slot.wait >= 1 ? "%.0f" : "%.1f", double(slot.wait)), x + size / 2, y + size / 2, K.number(size / u * 0.36f).at(Align::Center, VAlign::Middle));
    }
    if (slot.count >= 0)
        K.text(fmt("%d", slot.count), x + size - 5 * u, y + size - 5 * u, K.number(14, slot.count > 0 ? hud::GOLD : hud::HOSTILE).at(Align::Right, VAlign::Baseline));
    K.keycap(key, x - 5 * u, y - 7 * u, 18 * u);
}
}  // namespace

void Game::drawPlayerHud(const hud::Kit& K, int w, int h) {
    const float u = K.u, width = hud::ACTION_ROW_WIDTH * u;
    const float x = (float(w) - width) / 2, top = float(h) - BAR_TOP * u;
    Actor hero = sim_->player();
    parseEffects(opts_.previewEffects, hero.maxHp, hero.fx);

    if (raidRunning(*sim_)) drawRadiationMeter(K, hero, x, top - 40 * u, width * 0.4f);
    drawCurse(K, hero, x, top - 14 * u);
    const float left = x - BAR_MARGIN * u, right = x + width + BAR_MARGIN * u;
    const float emblemX = left - (EMBLEM / 2 - EMBLEM_OVERLAP) * u;
    drawHeroStats(K, hero, emblemX - STATS_WIDTH * u, float(h) - STATS_HEIGHT * u);
    drawPurse(K, right, float(h) - PURSE_HEIGHT * u);
    barPanel(K, left, top, right - left, BAR_TOP * u);
    drawHeroEmblem(K, hero, emblemX, float(h) - (EMBLEM / 2 + 6) * u);
    drawSkillRow(K, hero, x, top + SKILLS_TOP * u);
    drawVitals(K, hero, x, top, width);
    drawSteamGauge(K, hero, w, h);
}

void Game::drawHeroStats(const hud::Kit& K, const Actor& hero, float x, float y) const {
    const float u = K.u;
    barPanel(K, x, y, STATS_WIDTH * u, STATS_HEIGHT * u);
    const float cellW = (STATS_WIDTH - EMBLEM / 2) * u / float(STAT_COLUMNS), cellH = (STATS_HEIGHT - 8) * u / float(STAT_ROWS);
    const auto stats = heroStats(hero);
    for (size_t i = 0; i < HERO_STATS; ++i) {
        const HeroStat stat = HeroStat(i);
        const uint32_t colour = statColour(stats[i]);
        const float cx = x + 6 * u + float(i % STAT_COLUMNS) * cellW, cy = y + 5 * u + (float(i / STAT_COLUMNS) + 0.5f) * cellH;
        if (colour != hud::TEXT) K.b.shape(cx, cy - cellH / 2 + u, cellW - 4 * u, cellH - 2 * u, ShapeStyle{hud::withAlpha(colour, 0.13f), 0, 3 * u});
        K.icon(statIcon(stat), cx + 13 * u, cy, 17 * u, colour == hud::TEXT ? hud::GOLD : colour);
        K.text(heroStatText(stat, stats[i].now), cx + 27 * u, cy - 5 * u, K.number(14, colour).at(Align::Left, VAlign::Middle));
        K.text(heroStatName(stat), cx + 27 * u, cy + 8 * u, K.body(10, hud::DIM).at(Align::Left, VAlign::Middle));
    }
}

void Game::drawHeroEmblem(const hud::Kit& K, const Actor& hero, float centreX, float centreY) const {
    const float u = K.u;
    const auto disc = [&](float size, ShapeStyle style) {
        style.radius = size * u / 2;
        K.b.shape(centreX - size * u / 2, centreY - size * u / 2, size * u, size * u, style);
    };
    const HeroProgress& progress = sim_->progress();
    const uint32_t role = hud::roleColor(int(classDef(hero.cls).role));
    disc(EMBLEM, {BAR_FILL, BAR_EDGE, 0, std::max(1.0f, 1.5f * u)});
    disc(EMBLEM - 5, {packColor(34, 28, 50)});
    const float learned = std::clamp(float(progress.xp) / float(xpToNextLevel(progress.level)), 0.0f, 1.0f);
    if (learned > 0) disc(EMBLEM - 5, {EXPERIENCE, 0, 0, 0, 1, 1, learned});
    disc(EMBLEM - 15, {WELL, BAR_EDGE, 0, std::max(1.0f, u)});
    disc(EMBLEM - 20, {hud::withAlpha(role, 0.24f), 0, 0, 0, 1, 0.3f});
    K.icon(hud::roleIcon(int(classDef(hero.cls).role)), centreX, centreY - 5 * u, 42 * u, hero.alive() ? hud::mix(role, hud::TEXT, 0.35f) : hud::FAINT);
    const float badgeW = 34 * u, badgeH = 20 * u, badgeY = centreY + (EMBLEM / 2 - 22) * u;
    K.b.shape(centreX - badgeW / 2, badgeY, badgeW, badgeH, ShapeStyle{WELL, BAR_EDGE, badgeH / 2, std::max(1.0f, u)});
    K.text(fmt("%d", progress.level), centreX, badgeY + badgeH / 2, K.number(13, hud::GOLD).at(Align::Center, VAlign::Middle));
}

void Game::drawSkillRow(const hud::Kit& K, const Actor& hero, float x, float y) const {
    const float u = K.u, slotSize = SLOT * u, smallSize = SMALL_SLOT * u, smallY = y + slotSize - smallSize;
    ActionSlot attack;
    attack.tint = packColor(220, 214, 200);
    drawSlot(K, x, smallY, smallSize, "LMB", attack);
    const float pipsX = x + smallSize + (SIDE_GAP - BREATH_WIDTH) * u / 2;
    if (usesBreath(hero)) drawPips(K, hero.breath, MAX_BREATH, hero.cls == ClassId::Bollwerk ? BULWARK_PRESSURE : BREATH, pipsX, smallY, smallSize);
    else if (usesPressure(hero)) drawPips(K, hero.fx.pressure, MAX_PRESSURE, PRESSURE, pipsX, smallY, smallSize);
    constexpr float FURTHER_PIPS = 6.0f;
    float further = x - (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (ridesTheWind(hero)) drawPips(K, hero.fx.gusts, MAX_GUSTS, GUSTS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (hero.fx.petals > 0) drawPips(K, hero.fx.petals, MAX_PETALS, PETALS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (hero.fx.preySteps > 0) drawPips(K, hero.fx.preySteps, MAX_PREY, PREY_STEPS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (hero.fx.threadCount > 0) drawPips(K, hero.fx.threadCount, MAX_THREAD_ANCHORS, THREADS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (hero.fx.petals > 0) drawPips(K, hero.fx.petals, MAX_PETALS, PETALS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (hero.fx.thorns > 0) drawPips(K, hero.fx.thorns, MAX_THORNS, THORNS, further, smallY, smallSize), further -= (BREATH_WIDTH + FURTHER_PIPS) * u;
    if (catchesTheBreeze(hero)) drawPips(K, hero.fx.breezeLinks, BREEZE_LINKS, GALE_LINKS, further, smallY, smallSize);
    x += smallSize + SIDE_GAP * u;
    for (int s = 0; s < SKILL_SLOTS; ++s) {
        const size_t i = size_t(s);
        const SkillDef& skill = skillOf(hero, s);
        ActionSlot slot;
        slot.painted = icons_.get(), slot.uv = iconAtlas_.uv(skillIconIndex(hero.cls, s));
        slot.ready = skillReady(hero, s);
        slot.wait = hero.cooldown[i], slot.span = skill.cooldown;
        if (skill.charges > 1) slot.count = skillCharges(hero, s);
        if (hero.pause[i] > 0 && skillCharges(hero, s) > 0) slot.wait = hero.pause[i], slot.span = skill.between;
        if (const AbilityZone* field = sim_->fieldToCollapse(hero, s)) {
            const float life = zoneDef(abilityDef(field->ability, field->build), field->part).life;
            slot.ready = true, slot.wait = life - field->time, slot.span = life;
        }
        slot.denied = skillDenied_[i], slot.flash = skillReadyFlash_[i];
        if (hero.prelude[i] > 0) slot.wait = hero.prelude[i], slot.span = skill.prelude, slot.flash = 0.35f;
        if (const Actor* likeness = shownSim().decoyOf(hero, s); likeness && !likeness->decoy.swapped && skill.swaps > 0)
            slot.wait = likeness->decoy.left, slot.span = likeness->decoy.span, slot.flash = 0.35f, slot.ready = true;
        const char key[2] = {char('1' + s), 0};
        drawSlot(K, x, y, slotSize, key, slot);
        evolutionPips(K, skill, x + slotSize / 2, y + slotSize);
        x += slotSize + SLOT_GAP * u;
    }
    x += (SIDE_GAP - SLOT_GAP) * u;
    const float dodgeCost = WorldSim::movesOf(hero).dodge.energy;
    ActionSlot dodge;
    dodge.glyph = HudIcon::Dodge, dodge.tint = hud::ENERGY, dodge.ready = hero.energy >= dodgeCost;
    dodge.count = int(hero.energy / dodgeCost), dodge.denied = dodgeDenied_;
    drawSlot(K, x, smallY, smallSize, "V", dodge);
}

void Game::drawVitals(const hud::Kit& K, const Actor& hero, float x, float top, float width) {
    const float u = K.u, share = hero.hp / hero.maxHp, healthY = top + HEALTH_TOP * u;
    K.bar(x, healthY, width, HEALTH_HEIGHT * u, share, hud::BarStyle{hud::HP}, hpTrail(hero.id, share), hero.fx.shield / hero.maxHp);
    const float fit = 1.0f / std::max(1.0f, share + hero.fx.shield / hero.maxHp), held = std::clamp(share * fit, 0.0f, 1.0f);
    const float returnable = std::min(hero.fx.ebb / hero.maxHp * fit, 1.0f - held);
    if (returnable > 0) K.b.shape(x + width * held, healthY, width * returnable, HEALTH_HEIGHT * u, mm::ShapeStyle{EBBED_HEALTH, 0, u});
    const std::string shield = hero.fx.shield >= 1 ? fmt(" +%.0f", double(hero.fx.shield)) : std::string();
    K.text(fmt("%.0f%s / %.0f", double(std::max(0.0f, hero.hp)), shield.c_str(), double(hero.maxHp)), x + width / 2, healthY + HEALTH_HEIGHT * u / 2,
           K.number(13).at(Align::Center, VAlign::Middle));
    const float dodgeCost = WorldSim::movesOf(hero).dodge.energy;
    const bool canDodge = hero.energy >= dodgeCost, denied = dodgeDenied_ > 0;
    hud::BarStyle energy;
    energy.fill = denied ? hud::HOSTILE : canDodge ? hud::ENERGY : hud::mix(hud::ENERGY, hud::FAINT, 0.6f);
    energy.back = denied ? packColor(70, 14, 10, 220) : packColor(26, 20, 10, 210);
    energy.radius = 1, energy.segments = int(std::lround(hero.maxEnergy / dodgeCost));
    K.bar(x, top + ENERGY_TOP * u, width, ENERGY_HEIGHT * u, hero.energy / hero.maxEnergy, energy);
}

void Game::drawPurse(const hud::Kit& K, float x, float y) const {
    if (!sim_->enemies()) return;
    const float u = K.u, textX = x + 14 * u;
    const HeroProgress& progress = sim_->progress();
    barPanel(K, x - 8 * u, y, PURSE_WIDTH * u, PURSE_HEIGHT * u);
    K.text(fmt("%d Kronen", progress.coins), textX, y + 17 * u, K.label(12, hud::GOLD).at(Align::Left, VAlign::Middle));
    const int points = skillPoints().available(progress.evolution, sim_->player().cls, progress.level);
    const float cap = 16 * u, rowY = y + 39 * u;
    const float keyW = K.keycap("K", textX, rowY - cap / 2, cap, points > 0 ? hud::GOLD : hud::DIM);
    K.text(fmt("%d %s", points, points == 1 ? "Punkt frei" : "Punkte frei"), textX + keyW + 6 * u, rowY,
           K.label(11, points > 0 ? hud::GOLD : hud::DIM).at(Align::Left, VAlign::Middle));
}

void Game::drawSteamGauge(const hud::Kit& K, const Actor& hero, int w, int h) const {
    const bool steamMissing = hero.steam < hero.maxSteam - 0.5f;
    if (!hero.alive() || !(hero.anim.airborne || hero.steamBoosting || steamMissing)) return;
    const float u = K.u, radius = 74 * u;
    float heroX = 0, heroY = 0;
    if (!camera_.worldToScreen(hero.anim.pos + Vec3{0, 1.25f, 0}, heroX, heroY)) heroX = float(w) * 0.5f, heroY = float(h) * 0.5f;
    const float centreX = std::clamp(heroX + 18 * u, 90 * u, float(w) - radius - 32 * u);
    const float centreY = std::clamp(heroY, radius + 30 * u, float(h) - radius - BAR_TOP * u);
    const float full = std::max(1.0f, hero.maxSteam);
    const bool replenishing = !hero.steamBoosting && !hero.anim.airborne && steamMissing;
    K.steamTachometer(centreX, centreY, radius, std::clamp(hero.steam / full, 0.0f, 1.0f), STEAM_BOOST_MIN / full, hero.steamBoosting, replenishing);
}

}  // namespace game
