#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/game.hpp"
#include "game/minimap.hpp"
#include "game/sim/event_reach.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {
constexpr int TRACKER_MAX = 3;
constexpr float VIEWING_DISTANCE = 16.0f;
constexpr float MARKER_METRES = 60.0f;
constexpr float MARKER_HEIGHT = 2.6f, PANEL_COLUMN = 340.0f, EDGE_MARKER_HEIGHT = 0.42f;
constexpr float WAYPOINT_MARGIN = 95.0f, AT_EVENT_METRES = 30.0f;
constexpr float INSTRUCTION_Y = 104.0f, INSTRUCTION_BELOW_ANNOUNCEMENT = 60.0f;

struct Nearby {
    const WorldEvent* event;
    float distance;
};

std::vector<Nearby> nearestFirst(const WorldSim& sim, Vec2 hero) {
    std::vector<Nearby> out;
    for (const WorldEvent& e : sim.worldEvents()) out.push_back({&e, length(sim.eventFocus(e) - hero)});
    std::sort(out.begin(), out.end(), [](const Nearby& a, const Nearby& b) { return a.distance < b.distance; });
    return out;
}

const char* labelOr(const std::string& label, const char* usual) { return label.empty() ? usual : label.c_str(); }

std::string progressText(const WorldEvent& e, const EventStage& stage) {
    char text[96];
    const double left = double(stage.time - e.stageTime);
    const int done = int(std::count(e.turned.begin(), e.turned.end(), 1));
    if (!e.engaged) std::snprintf(text, sizeof(text), "noch %.0f s", double(e.patienceLeft));
    else if (stage.goal == EventGoal::Valves) std::snprintf(text, sizeof(text), "%s %d / %zu   %.0f s", labelOr(stage.counter, "Ventile"), done, e.turned.size(), left);
    else if (stage.goal == EventGoal::Collect) std::snprintf(text, sizeof(text), "%s %d / %zu   %.0f s", labelOr(stage.counter, "Eingefangen"), done, e.turned.size(), left);
    else if (stage.goal == EventGoal::Work) std::snprintf(text, sizeof(text), "%s %d / %zu   %.0f s", labelOr(stage.counter, "Erledigt"), done, e.turned.size(), left);
    else if (stage.goal == EventGoal::Deliver) std::snprintf(text, sizeof(text), "%s %d / %zu   %.0f s", labelOr(stage.counter, "Abgeliefert"), done, e.turned.size(), left);
    else if (stage.goal == EventGoal::Jump) std::snprintf(text, sizeof(text), "Huepfer %.0f / %.0f   %.0f s", double(e.count), double(stage.amount), left);
    else if (stage.goal == EventGoal::Hold) std::snprintf(text, sizeof(text), "Bewacht %.0f / %.0f s   %.0f s", double(e.count), double(stage.amount), left);
    else if (stage.goal == EventGoal::Chase) std::snprintf(text, sizeof(text), "Er entwischt in %.0f s", left);
    else if (stage.goal == EventGoal::Escort && stage.gentle) std::snprintf(text, sizeof(text), "Nicht rennen!   %.0f s", left);
    else std::snprintf(text, sizeof(text), "Welle %d / %zu   %.0f s", e.wavesSpawned, stage.waves.size(), left);
    return text;
}

/** Where to show a warning: above the spot, or at the screen edge on its side when it is out of view. */
Vec2 warningSpot(const Camera& camera, Vec3 at, float margin, float panels) {
    float x = 0, y = 0;
    const float wide = float(camera.width), high = float(camera.height);
    const bool ahead = camera.worldToScreen(at, x, y);
    if (ahead && x > margin && x < wide - panels && y > margin) return {x, std::min(y, high * 0.6f)};
    const Vec4 clip = camera.viewProj * Vec4{at.x, at.y, at.z, 1};
    if (ahead && x > margin && x < wide - panels) return {x, margin};
    return {clip.x < 0 ? margin : wide - panels, high * EDGE_MARKER_HEIGHT};
}

bool losable(EventGoal goal) { return goal == EventGoal::Defend || goal == EventGoal::Escort; }
}

/** On the same level as the event, not on the roof next to it. */
Vec2 Game::viewingSpot(Vec2 at) const {
    constexpr int DIRECTIONS = 8;
    constexpr float STEP = 1.0f, HIGHEST_STEP = 0.6f;
    auto openTo = [&](Vec2 spot) {
        const int steps = std::max(1, int(length(spot - at) / STEP));
        float floor = sim_->floorAt(at);
        for (int i = 1; i <= steps; ++i) {
            const float next = sim_->floorAt(at + (spot - at) * (float(i) / float(steps)));
            if (std::abs(next - floor) > HIGHEST_STEP) return false;
            floor = next;
        }
        return true;
    };
    for (const float distance : {VIEWING_DISTANCE, VIEWING_DISTANCE * 0.6f})
        for (int k = 0; k < DIRECTIONS; ++k) {
            const float angle = PI + 2 * PI * float(k) / float(DIRECTIONS);
            const Vec2 spot = sim_->findSpawn(at.x + std::sin(angle) * distance, at.y + std::cos(angle) * distance);
            if (openTo(spot) && length(spot - at) < VIEWING_DISTANCE * 1.3f) return spot;
        }
    return at;
}

bool Game::startEventNearby(const std::string& id) {
    const EventCatalog* catalog = sim_->eventDefs();
    const int def = catalog ? catalog->index(id) : -1;
    if (def < 0 || catalog->events[size_t(def)].map != map_.info().key) return false;
    Actor& p = sim_->player();
    const int site = sim_->nearestEventSite(def, {p.anim.pos.x, p.anim.pos.z});
    const DistrictDef* district = sim_->district();
    const EventDef& event = catalog->events[size_t(def)];
    if (event.sites.empty() && !district) return false;
    const Vec2 at = event.sites.empty() ? district->structures[size_t(site)].yard.at : event.sites[size_t(site)].at;
    const Vec2 spot = viewingSpot(at);
    p.anim.pos = {spot.x, sim_->floorAt(spot), spot.y};
    p.anim.yaw = std::atan2(at.x - spot.x, at.y - spot.y);
    camFocus_ = p.anim.pos;
    camYaw_ = p.anim.yaw + PI;
    return sim_->startEvent(def, site) != 0;
}

void Game::drawEventMarkers(const hud::Kit& K) {
    const EventCatalog* catalog = sim_->eventDefs();
    if (!catalog || sim_->run().active) return;
    const float u = K.u;
    const Vec3 hero = sim_->player().anim.pos;
    auto mark = [&](Vec2 at, const std::string& label, uint32_t colour) {
        const float distance = length(at - Vec2{hero.x, hero.z});
        float sx, sy;
        if (distance > MARKER_METRES || !camera_.worldToScreen({at.x, sim_->floorAt(at) + MARKER_HEIGHT, at.y}, sx, sy)) return;
        K.diamond(sx, sy, 14 * u, colour, packColor(0, 0, 0, 210));
        K.text(label, sx, sy - 14 * u, K.label(12, colour).at(Align::Center, VAlign::Baseline));
    };
    for (const WorldEvent& e : sim_->worldEvents()) {
        const EventDef& def = catalog->events[size_t(e.def)];
        const EventSite& site = sim_->eventSite(e);
        const EventStage& stage = def.stages[size_t(e.stage)];
        const EventGoal goal = stage.goal;
        if (goal == EventGoal::Valves) {
            for (size_t i = 0; i < e.turned.size(); ++i) mark(sim_->eventObjective(e, i), e.turned[i] ? "ERLEDIGT" : labelOr(stage.marker, "VENTIL"), e.turned[i] ? hud::GOOD : hud::GOLD);
        } else if (goal == EventGoal::Defend) {
            for (size_t i = 0; i < site.objectives.size(); ++i) mark(sim_->eventObjective(e, i), labelOr(stage.marker, "SCHUETZEN"), hud::GOLD);
        } else if (goal == EventGoal::Escort) {
            mark(sim_->eventFocus(e), labelOr(stage.marker, "WAGEN"), hud::GOLD);
        } else if (goal == EventGoal::Collect) {
            for (size_t i = 0; i < e.items.size(); ++i)
                if (!e.turned[i]) mark(e.items[i], labelOr(stage.marker, "FANG MICH"), hud::GOLD);
        } else if (goal == EventGoal::Work) {
            for (size_t i = 0; i < e.items.size(); ++i) {
                if (e.turned[i]) continue;
                const std::string label = labelOr(stage.marker, "HILF MIT");
                mark(e.items[i], e.work[i] > 0 ? label + " " + std::to_string(int(100.0f * e.work[i] / stage.amount)) + " %" : label, hud::GOLD);
            }
        } else if (goal == EventGoal::Deliver) {
            for (size_t i = 0; i < e.items.size(); ++i)
                if (!e.turned[i] && !e.carriers[i]) mark(e.items[i], labelOr(stage.marker, "AUFNEHMEN"), hud::GOLD);
            mark(sim_->eventFocus(e), "HIERHER BRINGEN", hud::STEAM);
        } else if (goal == EventGoal::Hold) {
            mark(sim_->eventFocus(e), labelOr(stage.marker, "BEWACHEN"), hud::GOLD);
        } else if (goal == EventGoal::Jump) {
            mark(sim_->eventFocus(e), "HUEPF!", hud::GOLD);
        } else if (goal == EventGoal::Chase) {
            for (const int id : e.actors)
                if (const Actor* thief = sim_->find(id); thief && thief->alive()) mark({thief->anim.pos.x, thief->anim.pos.z}, labelOr(stage.marker, "DIEB"), hud::HOSTILE);
        }
    }
    float sx, sy;
    if (const std::string offer = handOffer(); !offer.empty() && camera_.worldToScreen(hero + Vec3{0, 1.2f, 0}, sx, sy))
        K.text("E  " + offer, sx + 60 * u, sy, K.label(14, hud::STEAM).at(Align::Left, VAlign::Middle));
}

std::string Game::handOffer() const {
    const std::optional<EventHandle> handle = sim_->nearbyHandle(sim_->player().anim.pos);
    if (!handle) return {};
    const auto event = std::find_if(sim_->worldEvents().begin(), sim_->worldEvents().end(), [&](const WorldEvent& e) { return e.id == handle->event; });
    const EventStage& stage = sim_->eventDefs()->events[size_t(event->def)].stages[size_t(event->stage)];
    switch (handle->kind) {
        case HandWork::Turn: return labelOr(stage.action, "Ventil schliessen");
        case HandWork::Help: return labelOr(stage.action, "Anpacken");
        case HandWork::Gather: return labelOr(stage.action, "Mitnehmen");
        case HandWork::Lift: return "Aufheben";
        case HandWork::Mend: return "Flicken";
    }
    return {};
}

static std::string trialReport(const HordeTrial& trial) {
    const std::string fallen = trial.falls > 0 ? "   " + std::to_string(trial.falls) + "x gefallen" : "";
    if (trial.wave == 0 || trial.left() == 0) return std::to_string(trial.slain) + " besiegt in " + std::to_string(int(trial.time)) + " s" + fallen + "   Strg+H: naechste Horde";
    return std::to_string(trial.left()) + " uebrig   " + std::to_string(trial.slain) + " besiegt   " + std::to_string(int(std::lround(trial.rate))) + " Schaden/s" + fallen;
}

std::optional<Game::Guidance> Game::guidance() const {
    if (const HordeTrial& trial = sim_->trial(); trial.active) return Guidance{"Testarena, Horde " + std::to_string(trial.wave), {trialReport(trial), "", trial.at}, hud::GOLD, 0};
    const EventCatalog* catalog = sim_->eventDefs();
    const Actor& hero = sim_->player();
    if (!catalog || sim_->run().active || !hero.alive() || hero.anim.diving) return std::nullopt;
    const std::vector<Nearby> events = nearestFirst(*sim_, {hero.anim.pos.x, hero.anim.pos.z});
    const bool titan = colossusHudShown();
    const bool atEvent = !events.empty() && eventTracked(*events.front().event, events.front().distance) && (!titan || events.front().distance < AT_EVENT_METRES);
    if (titan && (!atEvent || sim_->colossus().channel > 0)) return Guidance{"", guideThroughTitanFight(*sim_, hero), hud::GOLD, PART_LABEL_METRES};
    if (events.empty()) return std::nullopt;
    const WorldEvent& e = *events.front().event;
    const std::string& name = catalog->events[size_t(e.def)].name;
    if (atEvent) return Guidance{name, guideThroughEvent(*sim_, e, hero), hud::GOLD, MARKER_METRES};
    if (events.front().distance > ANNOUNCE_RANGE) return std::nullopt;
    return Guidance{"", {"", name, sim_->eventFocus(e)}, hud::STEAM, 0};
}

void Game::drawGuidance(const hud::Kit& K, int w, int h) {
    if (showcase_ >= 0 || heroMenu_.isOpen() || legendaryMenu_.isOpen()) return;
    const std::optional<Guidance> g = guidance();
    if (!g) return;
    if (!g->guide.target.empty()) drawWaypoint(K, *g);
    if (!g->guide.instruction.empty()) drawInstruction(K, *g, w, h);
}

void Game::drawInstruction(const hud::Kit& K, const Guidance& g, int w, int h) {
    const float u = K.u, centre = float(w) / 2, y = colossusHudShown() ? float(h) * ANNOUNCEMENT_HEIGHT + INSTRUCTION_BELOW_ANNOUNCEMENT * u : INSTRUCTION_Y * u;
    const TextStyle words = K.label(16, g.guide.urgent ? hud::HOSTILE : hud::TEXT), name = K.label(12, g.colour);
    const float height = (g.title.empty() ? 30 : 46) * u;
    const float width = std::max(K.measure(g.guide.instruction, words), K.measure(g.title, name)) + 36 * u;
    K.pill(centre - width / 2, y - height / 2, width, height, 1);
    if (!g.title.empty()) K.text(g.title, centre, y - 11 * u, TextStyle(name).at(Align::Center, VAlign::Middle));
    K.text(g.guide.instruction, centre, y + (g.title.empty() ? 0 : 8) * u, TextStyle(words).at(Align::Center, VAlign::Middle));
}

void Game::drawWaypoint(const hud::Kit& K, const Guidance& g) {
    const float u = K.u;
    const Vec3 hero = sim_->player().anim.pos, at{g.guide.at.x, sim_->floorAt(g.guide.at) + MARKER_HEIGHT, g.guide.at.y};
    const float distance = length(g.guide.at - Vec2{hero.x, hero.z});
    float sx, sy;
    const bool inView = camera_.worldToScreen(at, sx, sy) && sx > 0 && sx < float(camera_.width) && sy > 0 && sy < float(camera_.height);
    if (inView && distance < g.labelledWithin && !g.guide.unlabelled) return;
    const Vec2 spot = warningSpot(camera_, at, WAYPOINT_MARGIN * u, PANEL_COLUMN * u);
    K.diamond(spot.x, spot.y, 18 * u, g.colour, packColor(0, 0, 0, 210));
    K.text(g.guide.target, spot.x, spot.y - 17 * u, K.label(13, g.colour).at(Align::Center, VAlign::Baseline));
    K.text(std::to_string(int(std::lround(distance))) + " m", spot.x, spot.y + 20 * u, K.label(12, hud::TEXT).at(Align::Center, VAlign::Middle));
}

float Game::drawEventTracker(const hud::Kit& K, int w, float y) {
    const EventCatalog* catalog = sim_->eventDefs();
    if (!catalog || sim_->run().active) return y;
    const float u = K.u, right = float(w) - 24 * u, width = 250 * u;
    const Vec3 hero = sim_->player().anim.pos;
    int shown = 0;
    for (const Nearby& n : nearestFirst(*sim_, {hero.x, hero.z})) {
        if (shown >= TRACKER_MAX) break;
        if (!eventTracked(*n.event, n.distance)) continue;
        const WorldEvent& e = *n.event;
        const EventDef& def = catalog->events[size_t(e.def)];
        const EventStage& stage = def.stages[size_t(e.stage)];
        const bool bar = e.engaged && losable(stage.goal);
        const float height = (bar ? 90 : 76) * u;
        const std::string instruction = guideThroughEvent(*sim_, e, sim_->player()).instruction;
        K.panel(right - width, y, width, height, hud::HOSTILE, 0.85f);
        K.text(def.name, right - width + 12 * u, y + 9 * u, K.label(13, hud::GOLD));
        K.text(stage.text, right - width + 12 * u, y + 28 * u, K.body(13, hud::TEXT));
        K.text(instruction, right - width + 12 * u, y + 46 * u, K.font.fit(instruction, K.body(12, hud::STEAM), width - 24 * u, 8 * u));
        K.text(progressText(e, stage), right - width + 12 * u, y + 63 * u, K.body(12, hud::DIM));
        char metres[24];
        std::snprintf(metres, sizeof(metres), "%.0f m", double(n.distance));
        K.text(metres, right - 12 * u, y + 63 * u, K.body(12, hud::DIM).at(Align::Right));
        if (bar) K.bar(right - width + 12 * u, y + 80 * u, width - 24 * u, 4 * u, std::max(0.0f, e.integrity / e.maxIntegrity), hud::BarStyle{hud::GOOD});
        y += height + 8 * u;
        ++shown;
    }
    return y;
}

}
