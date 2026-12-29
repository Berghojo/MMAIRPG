#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.hpp"
#include "game/sim/objective_guide.hpp"
#include "game/ui/controls.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float REWARD_SECONDS = 14.0f, REWARD_FADE = 1.0f;
constexpr float SITE_LABEL_METRES = 40.0f;
constexpr float COLOSSUS_HUD_METRES = 90.0f;

std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}

uint32_t phaseColour(DistrictPhase phase) {
    switch (phase) {
        case DistrictPhase::Normal: return hud::STEAM;
        case DistrictPhase::Escalation: return packColor(240, 150, 60);
        case DistrictPhase::Encounter: return hud::HOSTILE;
        case DistrictPhase::Aftermath: return packColor(184, 130, 220);
        case DistrictPhase::Reconstruction: return hud::GOLD;
        case DistrictPhase::Restored: return hud::GOOD;
        case DistrictPhase::Count: break;
    }
    return hud::TEXT;
}

const char* phaseWord(DistrictPhase phase) {
    switch (phase) {
        case DistrictPhase::Normal: return "RUHE";
        case DistrictPhase::Escalation: return "ESKALATION";
        case DistrictPhase::Encounter: return "WELTENBOSS";
        case DistrictPhase::Aftermath: return "NACHWEHEN";
        case DistrictPhase::Reconstruction: return "WIEDERAUFBAU";
        case DistrictPhase::Restored: return "BLUETE";
        case DistrictPhase::Count: break;
    }
    return "";
}

const char* outcomeWord(EncounterOutcome outcome) {
    switch (outcome) {
        case EncounterOutcome::Won: return "gewonnen";
        case EncounterOutcome::Lost: return "verloren";
        case EncounterOutcome::Abandoned: return "niemand kam";
        case EncounterOutcome::Repelled: return "unterwegs besiegt";
        case EncounterOutcome::Expired: return "Zeit abgelaufen";
        case EncounterOutcome::None: break;
    }
    return "";
}

const char* outcomeTitle(EncounterOutcome outcome) {
    switch (outcome) {
        case EncounterOutcome::Repelled: return "Vor dem Ziel gestoppt";
        case EncounterOutcome::Won: return "Am Ziel besiegt";
        case EncounterOutcome::Expired: return "Er zieht wieder ab";
        default: return "Bezirk verwuestet";
    }
}

std::string clockText(float seconds) {
    const int minutes = std::max(0, int(std::ceil(seconds / 60.0f)));
    return minutes >= 60 ? fmt("%d h %02d min", minutes / 60, minutes % 60) : fmt("%d min", minutes);
}

float rebuiltShare(const DistrictStatus& s) {
    float sum = 0;
    for (const StructureStatus& b : s.structures) sum += b.rebuilding ? b.repair : b.integrity;
    return s.structures.empty() ? 1.0f : sum / float(s.structures.size());
}

float meterOf(const DistrictStatus& s) { return s.phase == DistrictPhase::Reconstruction ? rebuiltShare(s) : s.progress; }

const char* meterName(DistrictPhase phase) {
    switch (phase) {
        case DistrictPhase::Normal: return "Unruhe";
        case DistrictPhase::Escalation: return "Bis zum Angriff";
        case DistrictPhase::Encounter: return "Kampfzeit";
        case DistrictPhase::Aftermath: return "Aufraeumen";
        case DistrictPhase::Reconstruction: return "Wiederaufbau";
        default: return "Festzeit";
    }
}

void drawPhasePips(const hud::Kit& K, DistrictPhase phase, float x, float y, float step) {
    for (int p = 0; p < DISTRICT_PHASES; ++p) {
        const bool now = p == int(phase);
        const uint32_t colour = phaseColour(DistrictPhase(p));
        K.diamond(x + float(p) * step, y, (now ? 12 : 8) * K.u, now ? colour : hud::withAlpha(colour, 0.32f), packColor(0, 0, 0, 210));
    }
}

uint32_t rankColour(ContributionRank rank) {
    return rank == ContributionRank::Gold ? hud::GOLD : rank == ContributionRank::Silver ? packColor(206, 212, 222) : packColor(196, 132, 84);
}
}

bool Game::colossusHudShown() const {
    const DistrictDef* def = sim_->district();
    if (!def || !sim_->colossusFights()) return false;
    if (districts_->status(stageMap()).encounter.forsaken()) return true;
    const Vec3 hero = sim_->player().anim.pos;
    const float range = def->colossus.arena + COLOSSUS_HUD_METRES;
    return length(Vec2{hero.x, hero.z} - sim_->colossus().at) < range || length(Vec2{hero.x, hero.z} - sim_->colossalStop().field) < range;
}

float Game::drawDistrictStatus(const hud::Kit& K, int w, float y) {
    const DistrictDef* def = sim_->district();
    if (!def || sim_->run().active) return y;
    const float u = K.u, right = float(w) - 24 * u, width = 250 * u, left = right - width, height = 74 * u;
    const DistrictStatus& s = districts_->status(stageMap());
    const DistrictPhaseDef& phase = def->phase(s.phase);
    const uint32_t colour = phaseColour(s.phase);
    K.panel(left, y, width, height, colour, 0.85f);
    K.text(phase.title, left + 12 * u, y + 9 * u, K.font.fit(phase.title, K.label(13, colour), width - 116 * u, 9 * u));
    drawPhasePips(K, s.phase, right - 88 * u, y + 17 * u, 15 * u);
    K.text(fmt("%s %.0f %%", meterName(s.phase), double(100.0f * meterOf(s))), left + 12 * u, y + 31 * u, K.body(12, hud::TEXT));
    K.text(clockText(s.remaining()), right - 12 * u, y + 31 * u, K.body(12, hud::DIM).at(Align::Right));
    hud::BarStyle bar{colour};
    bar.radius = 2;
    K.bar(left + 12 * u, y + 48 * u, width - 24 * u, 5 * u, meterOf(s), bar);
    K.text(phase.hint, left + 12 * u, y + 57 * u, K.font.fit(phase.hint, K.body(11, hud::DIM), width - 24 * u, 8 * u));
    return y + height + 8 * u;
}

void Game::drawColossusParts(const hud::Kit& K, const DistrictDef& def, float x, float y, float width) {
    const float u = K.u;
    const EncounterStatus& e = districts_->status(stageMap()).encounter;
    std::vector<size_t> shown;
    for (size_t i = 0; i < def.colossus.parts.size(); ++i)
        if (def.colossus.parts[i].role != PartRole::Device) shown.push_back(i);
    if (shown.empty()) return;
    const float gap = 10 * u, each = (width - gap * float(shown.size() - 1)) / float(shown.size());
    for (size_t k = 0; k < shown.size(); ++k) {
        const ColossalPartDef& p = def.colossus.parts[shown[k]];
        const PartStatus& part = e.parts[shown[k]];
        const float left = x + float(k) * (each + gap);
        const uint32_t colour = p.role == PartRole::Shield ? hud::SHIELD : p.role == PartRole::Mender ? hud::GOOD : packColor(240, 150, 60);
        hud::BarStyle bar{part.health > 0 ? colour : packColor(90, 84, 78)};
        bar.radius = 2;
        K.bar(left, y, each, 6 * u, part.health > 0 ? part.health : 1.0f - part.reform / std::max(1.0f, p.reform), bar);
        const std::string label = part.health > 0 ? p.name : fmt("%s  %.0f s", p.name.c_str(), double(std::ceil(part.reform)));
        K.text(label, left + each / 2, y + 13 * u, K.font.fit(label, K.label(10, part.health > 0 ? hud::TEXT : hud::FAINT), each, 8 * u).at(Align::Center, VAlign::Middle));
    }
}

std::string Game::colossusState(bool guarded, bool open) const {
    if (sim_->colossusMarches()) return "ZIEHT WEITER";
    if (sim_->colossusOnTrial()) return "NUR DAS EREIGNIS SCHADET IHM";
    if (open) return fmt("ER KNIET  %.0f s", double(std::ceil(sim_->colossus().stagger)));
    return guarded ? "GESCHUETZT" : "GLEICH OFFEN";
}

void Game::drawColossusHud(const hud::Kit& K, int w, int h) {
    drawRewardSummary(K, w, h);
    const DistrictDef* def = sim_->district();
    if (!def || sim_->run().active) return;
    const float u = K.u, cx = float(w) / 2;
    const Vec3 hero = sim_->player().anim.pos;
    const DistrictStatus& s = districts_->status(stageMap());
    auto label = [&](Vec3 at, const std::string& text, uint32_t colour, float range, bool attackable = false) {
        float sx, sy;
        if (length(at - hero) > range || !camera_.worldToScreen(at, sx, sy)) return;
        if (attackable) K.attackMark(sx, sy + 7 * u, 16 * u);
        else K.diamond(sx, sy, 12 * u, colour, packColor(0, 0, 0, 210));
        K.text(text, sx, sy - 13 * u, K.label(12, colour).at(Align::Center, VAlign::Baseline));
    };
    for (size_t i = 0; i < def->structures.size() && i < sectors_.floors().size(); ++i) {
        const StructureStatus& b = s.structures[i];
        if (b.state() != StructureState::Rebuilding) continue;
        const StructureDef& site = def->structures[i];
        label({site.at.x, sectors_.floors()[i] + 3.2f, site.at.y}, fmt("%s  %.0f %%", site.name.c_str(), double(100 * b.repair)), hud::GOLD, SITE_LABEL_METRES);
    }
    if (!colossusHudShown()) return;
    const ColossalDef& c = def->colossus;
    const ColossalFight& fight = sim_->colossus();
    const EncounterStatus& e = s.encounter;
    const float width = 520 * u, x = cx - width / 2, y = 38 * u;
    K.panel(x - 14 * u, 6 * u, width + 28 * u, 86 * u, hud::BOSS, 0.7f);
    const bool guarded = sim_->colossusGuarded(), open = sim_->colossusOpen();
    K.text(c.name, cx, y - 8 * u, K.title(18, hud::TEXT).at(Align::Center, VAlign::Baseline));
    hud::BarStyle health{open ? packColor(255, 150, 60) : guarded ? packColor(126, 74, 84) : hud::BOSS};
    K.bar(x, y, width, 13 * u, e.health, health, hpTrail(fight.body, e.health));
    for (size_t k = 1; k < c.stages.size(); ++k) K.diamond(x + width * c.stages[k].below, y + 6.5f * u, 10 * u, hud::GOLD, packColor(0, 0, 0, 220));
    if (e.floor > 0) K.diamond(x + width * (sim_->colossusOnTrial() ? std::max(LAST_STAND_SHARE, e.health - c.trialShare) : e.floor), y + 6.5f * u, 9 * u, hud::STEAM, packColor(0, 0, 0, 220));
    const std::string state = colossusState(guarded, open);
    K.text(state, x + width - 6 * u, y + 6.5f * u, K.number(11, open ? hud::GOLD : hud::TEXT).at(Align::Right, VAlign::Middle));
    K.text(fmt("%.0f %%", double(std::ceil(100 * e.health))), x + 6 * u, y + 6.5f * u, K.number(11).at(Align::Left, VAlign::Middle));
    drawColossusParts(K, *def, x, y + 17 * u, width);
    const float meterY = y + 41 * u, meterWidth = 260 * u;
    hud::BarStyle meter{e.pressure > 0.75f ? hud::HOSTILE : packColor(178, 104, 240)};
    meter.segments = 4;
    K.bar(cx - meterWidth / 2, meterY, meterWidth, 7 * u, e.pressure, meter);
    K.text(fmt("%s %.0f %%", c.meter.c_str(), double(100 * e.pressure)), cx - meterWidth / 2 - 8 * u, meterY + 3.5f * u, K.label(12, hud::TEXT).at(Align::Right, VAlign::Middle));
    K.text(clockText(s.remaining()), cx + meterWidth / 2 + 8 * u, meterY + 3.5f * u, K.label(12, hud::DIM).at(Align::Left, VAlign::Middle));
    drawRoute(K, *def, cx, 100 * u);
    if (fight.channel > 0 && !e.forsaken()) {
        const float castY = meterY + 74 * u;
        K.bar(cx - meterWidth / 2, castY, meterWidth, 11 * u, 1.0f - fight.channel / std::max(0.1f, c.ritual.seconds), hud::BarStyle{hud::HOSTILE});
        K.text(c.ritual.name + ": UNTERBRECHEN!", cx, castY + 22 * u, K.label(14, hud::HOSTILE).at(Align::Center, VAlign::Middle));
    } else if (e.forsaken()) {
        K.text(fmt("ZURUECK IN DEN KAMPF!  %.0f s", double(std::ceil(std::max(0.0f, DESERTION_SECONDS - e.deserted)))), cx, meterY + 80 * u, K.label(14, hud::HOSTILE).at(Align::Center, VAlign::Middle));
    } else if (fight.moveTime > 0) {
        K.text(fight.moveName, cx, meterY + 80 * u, K.label(14, hud::withAlpha(hud::GOLD, std::min(1.0f, fight.moveTime))).at(Align::Center, VAlign::Middle));
    }
    for (size_t i = 0; i < c.parts.size(); ++i) {
        const ColossalPartDef& p = c.parts[i];
        if (e.parts[i].health <= 0 || (p.role == PartRole::Device && (sim_->colossusMarches() || sim_->colossusOnTrial()))) continue;
        const Vec2 spot = sim_->colossalPartAt(i);
        const Vec3 at{spot.x, sim_->floorAt(spot) + p.height + 0.7f, spot.y};
        const bool device = p.role == PartRole::Device, attackable = titanPartAttackable(*sim_, i);
        if (!device && !attackable) continue;
        label(at, device ? p.name : fmt("%s  %.0f %%", p.name.c_str(), double(std::ceil(100 * e.parts[i].health))), device ? hud::STEAM : hud::HOSTILE, PART_LABEL_METRES, attackable);
    }
    if (const std::optional<Vec3> foot = attackableTitanFoot(*sim_, {hero.x, hero.z})) label(*foot, "", hud::HOSTILE, PART_LABEL_METRES, true);
    for (const Vec2 shard : fight.shards) label({shard.x, sim_->floorAt(shard) + 1.9f, shard.y}, c.shardName, hud::GOLD, PART_LABEL_METRES);
    if (const int device = sim_->nearbyDevice(hero); device >= 0)
        K.text("E  " + c.parts[size_t(device)].action, cx, float(h) * 0.64f, K.label(16, hud::STEAM).at(Align::Center, VAlign::Middle));
}

void Game::drawRoute(const hud::Kit& K, const DistrictDef& def, float cx, float y) {
    const float u = K.u, step = 112 * u;
    const BossRouteGraph& graph = def.colossus.route;
    const RouteProgress& route = sim_->colossalRoute();
    std::vector<int> stops = route.visited;
    if (route.travelling()) stops.push_back(graph.edges[size_t(route.edge)].to);
    const bool arrived = !stops.empty() && stops.back() == graph.goal;
    const float left = cx - step * float(stops.size() - (arrived ? 1 : 0)) / 2;
    auto stop = [&](size_t i, const std::string& name, uint32_t colour, float size) {
        const float x = left + step * float(i);
        K.diamond(x, y + 6 * u, size * u, colour, packColor(0, 0, 0, 220));
        K.text(name, x, y + 21 * u, K.font.fit(name, K.label(10, colour), step - 6 * u, 7 * u).at(Align::Center, VAlign::Middle));
    };
    for (size_t i = 0; i < stops.size(); ++i) {
        const bool heading = route.travelling() && i + 1 == stops.size();
        stop(i, graph.nodes[size_t(stops[i])].name, heading ? hud::HOSTILE : i + (route.travelling() ? 2 : 1) >= stops.size() ? hud::TEXT : hud::FAINT, heading ? 12 : 8);
    }
    if (!arrived) stop(stops.size(), "ZIEL: " + graph.nodes[size_t(graph.goal)].name, hud::GOLD, 10);
    if (arrived && !route.travelling()) K.text(def.colossus.objective, cx, y + 36 * u, K.label(12, hud::GOLD).at(Align::Center, VAlign::Middle));
}

void Game::drawRewardSummary(const hud::Kit& K, int w, int h) {
    if (!rewardShown_ || rewardAge_ > REWARD_SECONDS) return;
    const float u = K.u, width = 380 * u, height = 230 * u, x = (float(w) - width) / 2, y = float(h) * 0.32f;
    const float alpha = std::min(1.0f, (REWARD_SECONDS - rewardAge_) / REWARD_FADE);
    const RewardSummary& r = *rewardShown_;
    const bool won = titanFell(r.outcome);
    K.panel(x, y, width, height, won ? hud::GOLD : hud::HOSTILE, alpha);
    K.text(outcomeTitle(r.outcome), x + width / 2, y + 26 * u, K.title(22, hud::withAlpha(won ? hud::GOLD : hud::HOSTILE, alpha)).at(Align::Center, VAlign::Middle));
    K.text(fmt("Beitrag: %s", contributionRankName(r.rank)), x + width / 2, y + 52 * u, K.label(15, hud::withAlpha(rankColour(r.rank), alpha)).at(Align::Center, VAlign::Middle));
    const char* const names[CONTRIBUTION_KINDS] = {"Kampf", "Aufgaben", "Bergung", "Einsatz", "Heilung", "Geleit", "Handgriffe"};
    for (int k = 0; k < CONTRIBUTION_KINDS; ++k) {
        const float rowY = y + (78 + 18 * float(k)) * u;
        K.text(names[k], x + 24 * u, rowY, K.body(13, hud::withAlpha(hud::DIM, alpha)).at(Align::Left, VAlign::Middle));
        K.text(fmt("%.0f", double(r.contribution.points[size_t(k)])), x + 150 * u, rowY, K.body(13, hud::withAlpha(hud::TEXT, alpha)).at(Align::Right, VAlign::Middle));
    }
    K.text(fmt("+%d Erfahrung", r.xp), x + width - 24 * u, y + 88 * u, K.label(15, hud::withAlpha(packColor(178, 150, 236), alpha)).at(Align::Right, VAlign::Middle));
    K.text(fmt("+%d Kronen", r.coins), x + width - 24 * u, y + 114 * u, K.label(15, hud::withAlpha(hud::GOLD, alpha)).at(Align::Right, VAlign::Middle));
}

void Game::drawWorldPanel(const hud::Kit& K, int w, int h) {
    if (!worldPanel_ || !districts_) return;
    const float u = K.u, row = 46 * u, pad = 20 * u;
    const std::vector<DistrictDef>& all = districts_->catalog().districts;
    const float width = std::min(760 * u, float(w) * 0.94f), height = 2 * pad + 40 * u + row * float(all.size());
    const float x = (float(w) - width) / 2, top = std::max(16 * u, (float(h) - height) / 2);
    K.panel(x, top, width, height, hud::GOLD);
    K.text("Lage in Aetherhaven und Atoxic", x + pad, top + pad, K.title(20, hud::GOLD));
    K.text(std::string(controlBinding(Control::WorldPanel).keyLabel) + " schliesst", x + width - pad, top + pad + 4 * u, K.body(12, hud::DIM).at(Align::Right));
    float y = top + pad + 40 * u;
    for (const DistrictDef& def : all) {
        const DistrictStatus& s = districts_->status(def.map);
        const uint32_t colour = phaseColour(s.phase);
        const bool here = def.map == stageMap();
        const float mid = y + 14 * u, barX = x + pad + 390 * u, barWidth = width - 2 * pad - 390 * u - 90 * u;
        K.diamond(x + pad + 6 * u, mid, (here ? 13 : 9) * u, colour, packColor(0, 0, 0, 200));
        K.text(mapInfo(def.map).name, x + pad + 22 * u, mid, K.label(14, here ? hud::GOLD : hud::TEXT).at(Align::Left, VAlign::Middle));
        K.text(phaseWord(s.phase), x + pad + 230 * u, mid, K.label(12, colour).at(Align::Left, VAlign::Middle));
        hud::BarStyle bar{colour};
        bar.radius = 2;
        K.bar(barX, mid - 3 * u, barWidth, 6 * u, meterOf(s), bar);
        K.text(clockText(s.remaining()), x + width - pad, mid, K.body(12, hud::DIM).at(Align::Right, VAlign::Middle));
        const int broken = int(std::count_if(s.structures.begin(), s.structures.end(), [](const StructureStatus& b) { return b.integrity < 1.0f; }));
        std::string note = def.phase(s.phase).title;
        if (broken > 0) note += fmt("  \xC2\xB7  %d von %zu Bauwerken beschaedigt", broken, s.structures.size());
        if (s.outcome != EncounterOutcome::None) note += std::string("  \xC2\xB7  ") + def.colossus.title + " " + outcomeWord(s.outcome);
        K.text(note, x + pad + 22 * u, mid + 17 * u, K.body(11, hud::DIM).at(Align::Left, VAlign::Middle));
        y += row;
    }
}

}
