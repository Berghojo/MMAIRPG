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
constexpr float STACKED_REACH = 1.7f;
constexpr float WAYPOINT_MARGIN = 95.0f, AT_EVENT_METRES = 30.0f;
constexpr float RING_METRES = 45.0f, RING_LIFT = 0.15f;
constexpr int RING_DOTS = 40;
constexpr float TARGET_ARROW = 30.0f, LESSER_ARROW = 0.6f, ARROW_BOB = 5.0f, ARROW_BOBS_PER_SECOND = 1.4f, ARROW_OVER_LABEL = 34.0f;
constexpr float STRIKE_METRES = 90.0f;
constexpr float INSTRUCTION_Y = 104.0f, INSTRUCTION_BELOW_ANNOUNCEMENT = 60.0f;
constexpr const char* PROP_DIRECTORY = "models/env/kit/any/";
constexpr const char* MODEL_DIRECTORY = "models/";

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

std::string propPath(const std::string& prop) {
    const bool elsewhere = prop.find('/') != std::string::npos;
    return (elsewhere ? MODEL_DIRECTORY : PROP_DIRECTORY) + prop + ".glb";
}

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

void drawChevron(const hud::Kit& K, float x, float tip, float width, float thickness, uint32_t colour) {
    const float arm = width / std::sqrt(2.0f) + thickness, middle = width / 4;
    for (const float side : {-1.0f, 1.0f})
        K.b.shape(x + side * middle - arm / 2, tip - middle - thickness / 2, arm, thickness, ShapeStyle{colour, 0, thickness * 0.3f, 0}, -side * PI / 4);
}

void drawTargetArrow(const hud::Kit& K, float x, float tip, float size, uint32_t colour) {
    const float thickness = size * 0.24f, rim = 3 * K.u;
    for (const float above : {0.0f, size * 0.42f}) {
        drawChevron(K, x, tip - above, size + rim, thickness + 2 * rim, packColor(0, 0, 0, 200));
        drawChevron(K, x, tip - above, size, thickness, colour);
    }
}

bool losable(EventGoal goal) { return goal == EventGoal::Defend || goal == EventGoal::Escort; }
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
    const Vec2 spot = sim_->findSpawn(at.x, at.y - VIEWING_DISTANCE);
    p.anim.pos = {spot.x, sim_->floorAt(spot), spot.y};
    p.anim.yaw = 0;
    camFocus_ = p.anim.pos;
    camYaw_ = p.anim.yaw + PI;
    return sim_->startEvent(def, site) != 0;
}

void Game::submitEventProps() {
    const EventCatalog* catalog = sim_->eventDefs();
    if (!catalog || sim_->run().active) return;
    for (const WorldEvent& e : sim_->worldEvents()) {
        const EventDef& def = catalog->events[size_t(e.def)];
        if (def.prop.empty()) continue;
        const EventSite& site = sim_->eventSite(e);
        const std::string path = propPath(def.prop);
        auto place = [&](Vec2 at, float yaw) { submitModel(path, {at.x, sim_->floorAt(at), at.y}, yaw, 1.0f); };
        const EventGoal goal = def.stages[size_t(e.stage)].goal;
        if (goal == EventGoal::Chase || goal == EventGoal::Hunt) continue;
        if (goal == EventGoal::Collect || goal == EventGoal::Work || goal == EventGoal::Deliver) {
            for (size_t i = 0; i < e.items.size(); ++i)
                if (!e.turned[i]) place(e.items[i], float(i));
                else if (goal == EventGoal::Deliver) place(sim_->eventFocus(e) + Vec2{std::sin(float(i) * 2.1f), std::cos(float(i) * 2.1f)} * STACKED_REACH, float(i));
        } else if (goal == EventGoal::Hold || goal == EventGoal::Jump) {
            place(sim_->eventFocus(e), 0);
        } else if (!site.path.empty()) {
            const Vec2 at = sim_->eventFocus(e);
            const Vec2 heading = site.at + site.path.back() - at;
            place(at, std::atan2(heading.x, heading.y));
        } else {
            for (size_t i = 0; i < site.objectives.size(); ++i) place(sim_->eventObjective(e, i), 0);
        }
    }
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
    if (const int valve = sim_->nearbyValve(hero)) {
        const auto event = std::find_if(sim_->worldEvents().begin(), sim_->worldEvents().end(), [&](const WorldEvent& e) { return e.id == valve; });
        const EventStage& stage = catalog->events[size_t(event->def)].stages[size_t(event->stage)];
        float sx, sy;
        if (camera_.worldToScreen(hero + Vec3{0, 1.2f, 0}, sx, sy))
            K.text(std::string("E  ") + labelOr(stage.action, "Ventil schliessen"), sx + 60 * u, sy, K.label(14, hud::STEAM).at(Align::Left, VAlign::Middle));
    }
}

std::optional<Game::Guidance> Game::guidance() const {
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
    if (g->guide.ring > 0) drawGroundRing(K, g->guide.at, g->guide.ring, g->guide.urgent ? hud::HOSTILE : hud::STEAM);
    if (!g->guide.target.empty()) drawWaypoint(K, *g);
    drawTargetArrows(K, *g);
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
    if (inView && distance < g.labelledWithin && (!g.guide.unlabelled || !g.guide.strikes.empty())) return;
    const Vec2 spot = warningSpot(camera_, at, WAYPOINT_MARGIN * u, PANEL_COLUMN * u);
    K.diamond(spot.x, spot.y, 18 * u, g.colour, packColor(0, 0, 0, 210));
    K.text(g.guide.target, spot.x, spot.y - 17 * u, K.label(13, g.colour).at(Align::Center, VAlign::Baseline));
    K.text(std::to_string(int(std::lround(distance))) + " m", spot.x, spot.y + 20 * u, K.label(12, hud::TEXT).at(Align::Center, VAlign::Middle));
}

void Game::drawTargetArrows(const hud::Kit& K, const Guidance& g) {
    if (g.labelledWithin <= 0) return;
    const float u = K.u, bob = ARROW_BOB * u * std::sin(2 * PI * ARROW_BOBS_PER_SECOND * sim_->player().anim.time);
    const Vec3 hero = sim_->player().anim.pos;
    const auto point = [&](Vec3 over, float range, float size, uint32_t colour, const std::string& words) {
        float sx, sy;
        if (length(over - hero) > range || !camera_.worldToScreen(over, sx, sy)) return;
        const float tip = sy - ARROW_OVER_LABEL * u + bob;
        drawTargetArrow(K, sx, tip, size * u, colour);
        if (!words.empty()) K.text(words, sx, tip - 1.6f * size * u, K.label(14, colour).at(Align::Center, VAlign::Baseline));
    };
    if (g.guide.strikes.empty()) {
        if (!g.guide.target.empty()) point({g.guide.at.x, sim_->floorAt(g.guide.at) + MARKER_HEIGHT, g.guide.at.y}, g.labelledWithin, TARGET_ARROW, hud::GOLD, "");
        return;
    }
    const auto nearest = std::min_element(g.guide.strikes.begin(), g.guide.strikes.end(), [&](Vec3 a, Vec3 b) { return length(a - hero) < length(b - hero); });
    for (auto over = g.guide.strikes.begin(); over != g.guide.strikes.end(); ++over) {
        const bool first = over == nearest;
        point(*over, STRIKE_METRES, first ? TARGET_ARROW : TARGET_ARROW * LESSER_ARROW, hud::HOSTILE, first && g.title.empty() ? "ANGREIFEN" : "");
    }
}

void Game::drawGroundRing(const hud::Kit& K, Vec2 at, float radius, uint32_t colour) {
    const Vec3 hero = sim_->player().anim.pos;
    if (length(at - Vec2{hero.x, hero.z}) > RING_METRES) return;
    const float floor = sim_->floorAt(at);
    for (int k = 0; k < RING_DOTS; ++k) {
        const float angle = 2 * PI * float(k) / float(RING_DOTS);
        float sx, sy;
        if (camera_.worldToScreen({at.x + radius * std::sin(angle), floor + RING_LIFT, at.y + radius * std::cos(angle)}, sx, sy)) K.diamond(sx, sy, 10 * K.u, colour, packColor(0, 0, 0, 160));
    }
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
