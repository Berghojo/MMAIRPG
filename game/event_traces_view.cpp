#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <utility>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"
#include "game/game.hpp"

using namespace mm;

namespace game {

namespace {
constexpr float SEEN_METRES = 130.0f, GROWS_SECONDS = 2.5f, FADES_SECONDS = 4.0f, LIGHT_REACH = 9.0f, LIGHT_HEIGHT = 1.8f;
constexpr float WRECKED_METRES = 12.0f, SINGED_METRES = 5.0f, TIDIED_METRES = 20.0f, FRESH_SECONDS = 1.0f, SMASHES_ANYTHING = 100.0f;
constexpr float CIRCLE_SHARE = 0.35f, STAGED_METRES = 10.0f;
constexpr size_t MOST_SHAPES = 420;
constexpr Vec2 SIGN_CORNERS[] = {{-1, 0}, {1, 0}, {-1, 0.5f}, {1, 0.5f}, {0, 0.85f}};

float shownShareOf(const EventTrace& trace) { return std::clamp(std::min(trace.age / GROWS_SECONDS, (trace.life - trace.age) / FADES_SECONDS), 0.0f, 1.0f); }
constexpr float SIGN_METRES = 62.0f, SIGNS_APART = 6.5f, SIGN_HALF = 0.95f, SIGN_DROP = 4.4f, FLUSH = 0.22f, UPRIGHT_WALL = 0.12f, CLEAR_BEFORE_WALL = 0.03f, SIGN_EVERY = 0.35f, SIGN_GROWS = 0.8f;
constexpr float HELD_METRES = 58.0f, LOOKS_FROM = 14.0f, SPREADS_SECONDS = 9.0f, STANDARD_ASIDE = 3.2f;
struct Hanger {
    float height, size;
};
constexpr Hanger HANGERS[] = {{11.5f, 1.75f}, {9.0f, 1.4f}, {7.4f, 1.2f}, {6.0f, 1.0f}, {5.0f, 0.95f}};
constexpr int LOOKS_AROUND = 40, LOOKOUTS = 5, LOOKS_PER_FRAME = 8;
constexpr const char* LABOUR_MODEL = "models/events/workbench.glb";
constexpr float PAINT_STRENGTH = 1.25f;
constexpr size_t MOST_SIGNS = 26, MOST_CITY_SIGNS = 14;
constexpr const char* CITY = "city";
/** The order of the motifs in `bandMotif` and `takenOver` (shaders_pbr.hpp). */
constexpr const char* MOTIFS[] = {"rustjack", "ashcoil", "blacksteam", "chronophage", "mirebound", "skybrass"};
/** House paint is deeper than the colour a faction has on the map, or it would vanish on sandstone. */
Vec3 paintOf(Vec3 colour) { return Vec3{colour.x * colour.x, colour.y * colour.y, colour.z * colour.z} * PAINT_STRENGTH; }
int motifOf(const std::string& faction) {
    for (int k = 0; k < int(std::size(MOTIFS)); ++k)
        if (faction == MOTIFS[k]) return k;
    return 0;
}
bool standsInTheMiddle(TraceKind kind) { return kind == TraceKind::Camp || kind == TraceKind::Feast || kind == TraceKind::Guarded; }
}

void Game::loadTraceLooks() {
    traceStage_.loaded = true;
    std::vector<std::string> problems;
    const std::string where = resolveAssetDir("effects") + "/event_traces.json";
    std::ifstream in(where, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    JsonVal root;
    if (!parseJson(text, root)) problems.push_back(where + ": kein gueltiges JSON");
    for (size_t k = 1; k < size_t(TraceKind::Count); ++k) {
        const char* name = traceName(TraceKind(k));
        const JsonVal* value = root.get(name);
        if (!value) {
            problems.push_back(where + ": '" + name + "' fehlt");
            continue;
        }
        const JsonReader r(*value, std::string("event_traces.") + name, problems);
        TraceStage::Look& look = traceStage_.looks[k];
        readLayerTones(r, look.tones);
        readEffectLayers(value->get("schichten"), look.tones.element, std::string(name) + ".schichten", look.layers, problems);
        look.thing = r.text("ding"), look.crew = r.text("leute");
        r.colour("licht", look.light);
        r.number("funken", look.sparks, 0, 60);
        r.flag("bleibt", look.keepsTheThing);
        for (const std::string& wanted : {look.thing, look.crew})
            if (!wanted.empty() && !eventShow_.book.named(wanted)) r.complain("unbekanntes Ding '" + wanted + "'");
    }
    for (const std::string& problem : problems) std::fprintf(stderr, "Ereignisspuren: %s\n", problem.c_str());
}

bool Game::leaveTraceNearby(const std::string& name) {
    TraceKind kind = TraceKind::None;
    if (!parseTraceKind(name, kind) || !sim_->eventDefs()) return false;
    const Vec3 hero = sim_->player().anim.pos;
    const float yaw = sim_->player().anim.yaw;
    for (size_t k = 0; k < sim_->eventDefs()->events.size(); ++k) {
        const EventDef& def = sim_->eventDefs()->events[k];
        const bool hasBand = std::any_of(def.stages.begin(), def.stages.end(), [](const EventStage& s) { return !s.waves.empty(); });
        const bool keepsRunning = def.stages.back().goal == EventGoal::Valves || def.stages.back().goal == EventGoal::Work;
        if (def.map != map_.info().key || (kind == TraceKind::Camp && !hasBand) || (kind == TraceKind::Repaired && !keepsRunning)) continue;
        return sim_->layTrace(int(k), kind, {hero.x + std::sin(yaw) * STAGED_METRES, hero.z + std::cos(yaw) * STAGED_METRES}), true;
    }
    return false;
}

void Game::markStreetAfterEvent(const EventTrace& trace) {
    if (trace.id <= traceStage_.lastMarked) return;
    traceStage_.lastMarked = trace.id;
    if (trace.age > FRESH_SECONDS) return;
    const float height = sim_->floorAt(trace.at);
    if (traceHarms(trace.kind)) {
        const float reach = trace.kind == TraceKind::Wreck ? WRECKED_METRES : SINGED_METRES;
        orderedBlows_.push_back({{trace.at.x, height, trace.at.y}, {0, 1}, reach, PI * 1.1f, SMASHES_ANYTHING});
        return;
    }
    for (const int index : std::vector<int>(goods_.broken()))
        if (const StreetGood& good = goods_.all()[size_t(index)]; good.structure < 0 && length(Vec2{good.at.x, good.at.z} - trace.at) < TIDIED_METRES) goods_.restore(index);
}

void Game::showTraceSpot(const EventTrace& trace, Vec2 spot, size_t index, float dt) {
    const TraceStage::Look& look = traceStage_.looks[size_t(trace.kind)];
    const EventDef& def = sim_->eventDefs()->events[size_t(trace.def)];
    const float shown = shownShareOf(trace), floor = sim_->floorAt(spot);
    const Vec3 at{spot.x, floor, spot.y};
    StrikeArea area;
    area.centre = spot, area.radius = standsInTheMiddle(trace.kind) || trace.kind == TraceKind::Repaired ? 1.6f : traceReach(trace.kind);
    LayerMoment now;
    now.age = eventShow_.clock, now.seed = float(trace.id % 17) + 0.31f * float(index), now.strength = shown;
    const size_t before = renderer_->effects.size();
    for (const EffectLayer& layer : look.layers) {
        layOut(layer, area, traceStage_.spots);
        for (StrikeSpot& s : traceStage_.spots) s.at.y = floor;
        now.standing = layer.period <= 0;
        appendLayer(layer, look.tones, traceStage_.spots.data(), int(traceStage_.spots.size()), area.radius, now, renderer_->effects);
    }
    if (renderer_->effects.size() > before + MOST_SHAPES) renderer_->effects.resize(before + MOST_SHAPES);
    const EventStage& stage = def.stages.back();
    const EventPropLook* own = eventShow_.book.lookOf(def, stage);
    const bool keeps = look.keepsTheThing && own && !own->leaves && !mapShowsIt(def, stage, own);
    const EventPropLook* thing = keeps ? own : look.thing.empty() ? nullptr : eventShow_.book.named(look.thing);
    const float yaw = std::atan2(trace.at.x - spot.x, trace.at.y - spot.y) + 0.4f * float(index);
    if (thing && !thing->model.empty()) {
        const bool done = !traceHarms(trace.kind);
        const Vec3 aside = trace.kind == TraceKind::Guarded ? Vec3{std::sin(yaw + 1.6f), 0, std::cos(yaw + 1.6f)} * 2.4f : Vec3{};
        submitModel("models/" + thing->modelAt(done ? 1.0f : 0.0f, done) + ".glb", at + aside, yaw + thing->across * PI / 180.0f, std::max(0.05f, std::min(1.0f, 1.6f * shown)));
        const Mat4 stand = Mat4::translate(at + aside) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw + thing->across * PI / 180.0f));
        for (const EventPropPart& part : thing->parts)
            submitModel("models/" + part.model + ".glb", stand * Mat4::translate(part.at) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, part.across * PI / 180.0f)) *
                                                             Mat4::rotate(Quat::axisAngle(normalize(part.axis), part.angle(done ? 1.0f : 0.0f, done, eventShow_.clock, 0) * PI / 180.0f)), 1.0f);
    }
    if (!look.crew.empty())
        if (const EventPropLook* crew = eventShow_.book.named(look.crew)) showEventCrew(*crew, {spot, yaw, 1, true, 0, std::nullopt}, uint32_t(trace.id) * 97u + uint32_t(index), false, false);
    if (look.sparks > 0 && fx_.range(0, 1) < double(look.sparks * shown * dt)) leaveWorkTrace(WorkTrace::Sparks, at + Vec3{0, 0.6f, 0}, 1);
    if (dot(look.light, look.light) <= 0) return;
    const float flicker = traceHarms(trace.kind) ? 0.85f + 0.15f * std::sin(eventShow_.clock * 11.0f + 3.0f * float(index)) : 1.0f;
    renderer_->dynamicLights.push_back({at + Vec3{0, LIGHT_HEIGHT, 0}, LIGHT_REACH, look.light * (flicker * shown), 0.0f});
}

/** Looks for flat pieces of house wall around the place, nearest first, and hangs banners and fixtures on them in turn. */
void Game::hangSigns(const EventTrace& trace) {
    if (traceStage_.searches.contains(trace.id) && traceStage_.searches[trace.id].next >= LOOKS_AROUND * LOOKOUTS) return;
    const auto over = [&](const auto& known) { return std::none_of(sim_->eventTraces().begin(), sim_->eventTraces().end(), [&](const EventTrace& t) { return t.id == known.first; }); };
    std::erase_if(traceStage_.signs, over);
    std::erase_if(traceStage_.searches, over);
    std::vector<TraceStage::Sign>& signs = traceStage_.signs[trace.id];
    const size_t most = traceHarms(trace.kind) ? MOST_SIGNS : MOST_CITY_SIGNS;
    if (!authoredMap_.loaded || authoredMap_.collision.empty()) return;
    const MeshCollisionBvh& town = authoredMap_.collision;
    const float floor = sim_->floorAt(trace.at);
    TraceStage::Search& search = traceStage_.searches[trace.id];
    std::vector<TraceStage::Wall>& walls = search.walls;
    const int until = std::min(search.next + LOOKS_PER_FRAME, LOOKS_AROUND * LOOKOUTS);
    for (int k = std::exchange(search.next, until); k < until; ++k)
        for (const auto [height, size] : HANGERS) {
            const int lookout = k / LOOKS_AROUND;
            const float around = 2 * PI * float(k) / float(LOOKS_AROUND), aside = 2 * PI * float(lookout) / float(LOOKOUTS - 1);
            const Vec2 from = trace.at + (lookout > 0 ? Vec2{std::sin(aside), std::cos(aside)} * LOOKS_FROM : Vec2{});
            const Vec3 eye{from.x, floor + height, from.y}, way{std::sin(around), 0, std::cos(around)};
            float metres = 0;
            Vec3 out;
            if (!town.raycast(eye, way, SIGN_METRES, metres, &out) || std::abs(out.y) > UPRIGHT_WALL) continue;
            out = normalize(Vec3{out.x, 0, out.z});
            if (dot(out, way) > 0) out = out * -1.0f;
            const Vec3 at = eye + way * metres, side{out.z, 0, -out.x};
            const bool flat = std::all_of(std::begin(SIGN_CORNERS), std::end(SIGN_CORNERS), [&](Vec2 corner) {
                const Vec3 before = at + side * (corner.x * SIGN_HALF * size) - Vec3{0, corner.y * SIGN_DROP * size, 0} + out;
                float reach = 0;
                return town.raycast(before, out * -1.0f, 1.0f + FLUSH, reach) && reach > 1.0f - FLUSH;
            });
            if (!flat) continue;
            walls.push_back({at + out * CLEAR_BEFORE_WALL, out, length(Vec2{at.x, at.z} - trace.at), size});
            break;
        }
    if (until < LOOKS_AROUND * LOOKOUTS) return;
    std::sort(walls.begin(), walls.end(), [](const TraceStage::Wall& a, const TraceStage::Wall& b) { return a.away < b.away; });
    for (const TraceStage::Wall& wall : walls) {
        const bool crowded = std::any_of(signs.begin(), signs.end(), [&](const TraceStage::Sign& s) { return length(s.at - wall.at) < SIGNS_APART; });
        if (crowded || signs.size() >= most) continue;
        const bool fixture = signs.size() % 3 == 1;
        signs.push_back({wall.at - Vec3{0, fixture ? 1.6f * wall.size : 0.0f, 0}, std::atan2(wall.out.x, wall.out.z), GROWS_SECONDS + SIGN_EVERY * float(signs.size()), wall.size, fixture ? "fixture" : "banner"});
    }
}

/** A place the enemy has overrun: their paint creeps over the houses, their signs hang on the walls, their standard stands in the middle. */
void Game::showHeldGround(const EventTrace& trace) {
    const EnemyFaction& faction = enemyCatalog().factions[size_t(trace.faction)];
    const float leaving = std::clamp((trace.life - trace.age) / FADES_SECONDS, 0.0f, 1.0f), spread = std::clamp(trace.age / SPREADS_SECONDS, 0.0f, 1.0f);
    renderer_->heldGrounds.push_back({trace.at, HELD_METRES, std::min(spread * (2 - spread), leaving), paintOf(faction.colour), motifOf(faction.id)});
    showSigns(trace, faction.id);
    for (const Vec2 post : trace.posts) submitModel(LABOUR_MODEL, {post.x, sim_->floorAt(post), post.y}, 1.3f * post.x, std::max(0.05f, shownShareOf(trace)));
}

/** Banners unroll one after the other: those of the occupiers, or after a success the city's own. */
void Game::showSigns(const EventTrace& trace, const std::string& owner) {
    hangSigns(trace);
    const float leaving = std::clamp((trace.life - trace.age) / FADES_SECONDS, 0.0f, 1.0f), turned = 0.7f * float(trace.id);
    const Vec2 pole = trace.at + Vec2{std::sin(turned), std::cos(turned)} * STANDARD_ASIDE;
    submitModel("models/" + factionSign(owner, "standard"), {pole.x, sim_->floorAt(pole), pole.y}, turned, std::max(0.05f, shownShareOf(trace)));
    for (const TraceStage::Sign& sign : traceStage_.signs[trace.id]) {
        const float grown = std::min(std::clamp((trace.age - sign.begins) / SIGN_GROWS, 0.0f, 1.0f), leaving);
        if (grown > 0) submitModel("models/" + factionSign(owner, sign.piece), sign.at, sign.yaw, sign.size * std::max(0.05f, grown * (2 - grown)));
    }
}

void Game::showEventTraces(float dt) {
    renderer_->heldGrounds.clear();
    if (!eventShow_.loaded || !sim_->eventDefs()) return;
    if (!traceStage_.loaded) loadTraceLooks();
    if (sim_->eventTraces().empty()) traceStage_.signs.clear(), traceStage_.searches.clear(), traceStage_.lastMarked = 0;
    for (const EventTrace& trace : sim_->eventTraces()) {
        markStreetAfterEvent(trace);
        if (length(Vec2{camera_.eye.x, camera_.eye.z} - trace.at) > SEEN_METRES) continue;
        if (trace.faction >= 0) showHeldGround(trace);
        else if (!traceHarms(trace.kind)) showSigns(trace, CITY);
        if (standsInTheMiddle(trace.kind) || trace.spots.empty()) showTraceSpot(trace, trace.at, 0, dt);
        else
            for (size_t k = 0; k < trace.spots.size(); ++k) showTraceSpot(trace, trace.spots[k], k, dt);
        if (trace.kind != TraceKind::Feast && trace.kind != TraceKind::Repaired) continue;
        GroundMarker circle;
        circle.center = {trace.at.x, sim_->floorAt(trace.at), trace.at.y};
        circle.radius = traceReach(trace.kind);
        circle.pattern = GroundMarker::Blessing;
        const Vec3 tone = traceStage_.looks[size_t(trace.kind)].tones.main;
        circle.color = tone * (CIRCLE_SHARE * shownShareOf(trace));
        renderer_->markers.push_back(circle);
    }
}

}
