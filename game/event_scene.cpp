#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/content/asset_paths.hpp"
#include "game/content/npc_appearance.hpp"
#include "game/game.hpp"
#include "game/sim/event_reach.hpp"
#include "game/sim/npc_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr const char* KIT_DIRECTORY = "models/env/kit/any/";
constexpr const char* HAMMER = "prop_repair_hammer";
constexpr Vec3 PALM{0, -0.085f, 0.02f};
constexpr float RAD = PI / 180.0f;
constexpr float CIRCLE_METRES = 90.0f, CREW_METRES = 48.0f, TRACE_METRES = 45.0f;
constexpr float SETTLES_PER_SECOND = 1.1f, WALKING_SPEED = 1.6f;
constexpr float STACKED_REACH = 0.75f, STACKED_LIFT = 0.19f, CARRIED_LIFT = 0.95f;
constexpr float CROUCH_RANGE = 14.0f, WAVE_PAUSE = 4.5f;
constexpr float WORKING_TRACES = 5.0f, LEAKING_TRACES = 9.0f, BATTERED_TRACES = 6.0f, FIXTURE_TRACE_HEIGHT = 1.3f;
constexpr size_t MOST_TRACES = 1800;
constexpr int THINGS_PER_EVENT = 64;
constexpr Vec3 CIRCLE_CALM{0.30f, 0.78f, 0.72f}, CIRCLE_CONTESTED{0.95f, 0.16f, 0.12f}, LANTERN_LIGHT{2.6f, 1.7f, 0.8f};

std::string pathOf(const std::string& model) { return "models/" + model + ".glb"; }
std::string ownPropPath(const std::string& prop) { return prop.find('/') != std::string::npos ? pathOf(prop) : KIT_DIRECTORY + prop + ".glb"; }
Mat4 turnedBy(Vec3 axis, float degrees) { return Mat4::rotate(Quat::axisAngle(normalize(axis), degrees * RAD)); }

Sfx soundOf(WorkTrace trace) {
    switch (trace) {
        case WorkTrace::Sparks: return Sfx::HitMetal;
        case WorkTrace::Steam: return Sfx::SteamMark;
        case WorkTrace::Stone: return Sfx::HitStone;
        case WorkTrace::Wood: return Sfx::HitWood;
        case WorkTrace::Dust:
        case WorkTrace::Earth: break;
    }
    return Sfx::HitEarth;
}

const EventPropLook& onlyTheRealThing() {
    static const EventPropLook look = [] {
        EventPropLook bare;
        bare.trace = WorkTrace::Sparks;
        return bare;
    }();
    return look;
}

/** A haul lists one real thing per load and then its goal, a trip its start and its end. */
bool endsAtRealThing(const EventStage& stage, const EventSite& site) {
    const size_t before = stage.goal == EventGoal::Escort ? 1 : site.objectives.size();
    return site.fixtures.size() > before;
}

float yawTowards(Vec2 from, Vec2 to) {
    const Vec2 way = to - from;
    return length(way) < 0.5f ? 0.0f : std::atan2(way.x, way.y);
}
}

/** Everything of a running event that stands, lies or rolls about, with how far it has come. */
std::vector<Game::EventThing> Game::eventThings(const WorldEvent& e) const {
    const EventStage& stage = sim_->eventDefs()->events[size_t(e.def)].stages[size_t(e.stage)];
    const EventSite& site = sim_->eventSite(e);
    const Vec2 focus = sim_->eventFocus(e);
    const float amount = std::max(0.01f, stage.amount);
    std::vector<EventThing> out;
    auto stand = [&](Vec2 at, float progress, bool done) {
        const std::optional<Vec2> fixture = out.size() < site.fixtures.size() ? std::optional(site.at + site.fixtures[out.size()]) : std::nullopt;
        out.push_back({at, fixture ? yawTowards(*fixture, at) : yawTowards(at, focus), progress, done, 0, fixture});
    };
    switch (stage.goal) {
        case EventGoal::Valves:
            for (size_t i = 0; i < site.objectives.size(); ++i) stand(sim_->eventObjective(e, i), e.turned[i] ? 1.0f : 0.0f, e.turned[i]);
            break;
        case EventGoal::Work:
        case EventGoal::Collect:
            for (size_t i = 0; i < e.items.size(); ++i) stand(e.items[i], e.turned[i] ? 1.0f : e.work.empty() ? 0.0f : std::min(1.0f, e.work[i] / amount), e.turned[i]);
            break;
        case EventGoal::Deliver:
            for (size_t i = 0; i < e.items.size(); ++i) {
                const float around = float(i) * 2.1f;
                if (e.turned[i]) out.push_back({focus + Vec2{std::sin(around), std::cos(around)} * STACKED_REACH, around, 1, true, STACKED_LIFT, std::nullopt});
                else out.push_back({e.items[i], around, 0, false, e.carriers[i] ? CARRIED_LIFT : 0.0f, std::nullopt});
            }
            break;
        case EventGoal::Escort: {
            const Vec2 end = site.at + site.path.back();
            out.push_back({focus, yawTowards(focus, end), std::clamp(e.integrity / std::max(1.0f, e.maxIntegrity), 0.0f, 1.0f), false, 0, std::nullopt});
            break;
        }
        case EventGoal::Defend:
            for (size_t i = 0; i < site.objectives.size(); ++i) stand(sim_->eventObjective(e, i), e.integrity / std::max(1.0f, e.maxIntegrity), e.integrity >= e.maxIntegrity);
            break;
        case EventGoal::Hold:
        case EventGoal::Jump: stand(focus, std::min(1.0f, e.count / amount), false); break;
        case EventGoal::Hunt:
        case EventGoal::Chase: stand(site.at, 0, false); break;
    }
    return out;
}

void Game::leaveWorkTrace(WorkTrace trace, Vec3 at, int count) {
    if (length(at - camera_.eye) > TRACE_METRES) return;
    for (int k = 0; k < count && sparks_.size() < MOST_TRACES; ++k) {
        const Vec3 out{float(fx_.range(-1, 1)), float(fx_.range(0.3, 1.5)), float(fx_.range(-1, 1))};
        const Vec3 from = at + Vec3{out.x * 0.35f, 0.2f * out.y, out.z * 0.35f};
        switch (trace) {
            case WorkTrace::Sparks: sparks_.push_back({from, out * 2.6f, float(fx_.range(0.25, 0.6)), 0, 0.022f, {1.0f, 0.62f, 0.22f}, true, 7.0f, 0.05f}); break;
            case WorkTrace::Steam: sparks_.push_back({from, out * 0.9f, float(fx_.range(0.6, 1.3)), 0, 0.13f, {0.80f, 0.82f, 0.82f}, false, -0.9f}); break;
            case WorkTrace::Dust: sparks_.push_back({from, out * 0.8f, float(fx_.range(0.6, 1.2)), 0, 0.12f, {0.46f, 0.41f, 0.35f}, false, 0.2f}); break;
            case WorkTrace::Wood: sparks_.push_back({from, out * 1.6f, 0.6f, 0, 0.028f, {0.42f, 0.28f, 0.15f}, false, 8.0f}); break;
            case WorkTrace::Stone: sparks_.push_back({from, out * 1.5f, 0.55f, 0, 0.035f, {0.52f, 0.49f, 0.44f}, false, 9.0f}); break;
            case WorkTrace::Earth: sparks_.push_back({from, out * 1.4f, 0.6f, 0, 0.045f, {0.26f, 0.20f, 0.13f}, false, 8.0f}); break;
        }
    }
}

void Game::showEventCrew(const EventPropLook& look, const EventThing& thing, uint32_t seed, bool threatened, bool moving) {
    const EventPropCrew& crew = look.crew;
    if (crew.count == 0 || (crew.onlyAfterwards && !thing.done) || !civilians_ || !civilians_->ready() || useCustomPbrCharacters_) return;
    if (length(Vec3{thing.at.x, camera_.eye.y, thing.at.y} - camera_.eye) > CREW_METRES) return;
    static const NPCAppearanceGenerator generator(civilCatalog());
    for (int k = 0; k < crew.count; ++k) {
        const uint32_t person = hash2(seed, uint32_t(k), 77);
        const auto [known, isNew] = eventShow_.crew.try_emplace(person);
        if (isNew) {
            NpcAppearanceRequest request;
            request.seed = person;
            request.district = map_.id;
            request.role = crew.guards ? NpcRole::Guard : NpcRole::Worker;
            request.phase = sim_->worldPhase();
            request.environment = civilEnvironment();
            known->second = generator.generate(request);
        }
        const float around = thing.yaw + (crew.walks ? 0.5f + 0.9f * float(k) : 2 * PI * (float(k) + 0.5f) / float(crew.count));
        const Vec2 at = thing.at + Vec2{std::sin(around), std::cos(around)} * crew.distance;
        NpcPoseInput in;
        in.pos = {at.x, sim_->floorAt(at), at.y};
        if (!camera_.frustum.sphereVisible(in.pos + Vec3{0, 1, 0}, 1.6f)) continue;
        in.yaw = crew.walks ? thing.yaw : crew.posture == NpcPosture::Hammer ? around + PI : around;
        in.species = known->second.identity.species;
        in.feminine = known->second.identity.sex == Sex::Female;
        in.seed = person;
        in.time = eventShow_.clock + float(k) * 1.7f;
        in.ground = &sim_->ground();
        in.speed = crew.walks && moving ? WALKING_SPEED : 0.0f;
        in.walkPhase = std::fmod(eventShow_.clock * WALKING_SPEED / (2.0f * npcStepLength(WALKING_SPEED)) + 0.37f * float(k), 1.0f);
        const bool crouches = threatened && !crew.walks && !crew.onlyAfterwards;
        in.posture = crouches ? NpcPosture::Cower : crew.posture == NpcPosture::Cower ? NpcPosture::Look : crew.posture;
        in.postureTime = in.posture == NpcPosture::Wave ? std::fmod(in.time, WAVE_PAUSE) : in.time;
        Pose pose;
        Mat4 root;
        evaluateNpcPose(in, pose, root);
        const size_t base = renderer_->bones.size();
        const int lod = characterLod(characterPixels(1.0f, length(in.pos - camera_.eye)), -1, opts_.characterLod);
        charStats_.triangles += civilians_->preview(known->second, pose, root, lod, renderer_->bones, dynamic_);
        const int hand = civilians_->skeleton(known->second).find("hand_r");
        if (in.posture != NpcPosture::Hammer || hand < 0) continue;
        const Mat4 grip = renderer_->bones[base + size_t(hand)] * civilians_->inverseBind(known->second)[size_t(hand)].inverse();
        submitModel(std::string(KIT_DIRECTORY) + HAMMER + ".glb", grip * Mat4::translate(PALM) * turnedBy({1, 0, 0}, 90), 1.0f);
    }
}

void Game::showEventThing(const WorldEvent& e, const EventPropLook& look, const EventThing& thing, int key, bool shownByMap, float dt) {
    const auto [memory, isNew] = eventShow_.things.try_emplace(key);
    EventMemory& seen = memory->second;
    if (isNew) seen = {thing.progress, thing.progress, thing.done};
    const Vec3 at{thing.at.x, sim_->floorAt(thing.at) + thing.lift, thing.at.y};
    const Vec2 body = shownByMap ? *thing.fixture : thing.at;
    const Vec3 middle = Vec3{body.x, at.y + (shownByMap ? FIXTURE_TRACE_HEIGHT : 0.9f), body.y};
    if (shownByMap && e.maxIntegrity > 0 && fx_.range(0, 1) < double(BATTERED_TRACES * (1 - thing.progress) * dt)) leaveWorkTrace(WorkTrace::Dust, middle, 3);
    if (thing.done && !seen.done) leaveWorkTrace(look.trace, middle, 26), playAt(soundOf(look.trace), middle, 0.8f, 0.85f, TRACE_METRES);
    if (thing.progress > seen.known + 1e-5f && fx_.range(0, 1) < double(WORKING_TRACES * dt)) leaveWorkTrace(look.trace, middle, 4);
    if (!thing.done && look.trace == WorkTrace::Steam && fx_.range(0, 1) < double(LEAKING_TRACES * dt)) leaveWorkTrace(look.trace, middle + Vec3{0, 0.4f, 0}, 1);
    seen.known = thing.progress;
    seen.done = thing.done;
    seen.shown += std::clamp(thing.progress - seen.shown, -SETTLES_PER_SECOND * dt, SETTLES_PER_SECOND * dt);
    if (thing.done && look.leaves) return;
    const bool moving = e.travelled > eventShow_.travelled[e.id];
    showEventCrew(look, thing, uint32_t(key) * 31u + uint32_t(e.def), sim_->raidersWithin(e, thing.at, CROUCH_RANGE), moving);
    if (look.model.empty() || shownByMap) return;
    const Mat4 stand = Mat4::translate(at) * turnedBy({0, 1, 0}, thing.yaw / RAD + look.across);
    submitModel(pathOf(look.modelAt(seen.shown, thing.done)), stand, 1.0f);
    for (const EventPropPart& part : look.parts)
        submitModel(pathOf(part.model), stand * Mat4::translate(part.at) * turnedBy({0, 1, 0}, part.across) * turnedBy(part.axis, part.angle(seen.shown, thing.done, eventShow_.clock, e.travelled)), 1.0f);
    if (look.lit && thing.done) renderer_->dynamicLights.push_back({stand.transformPoint({0.5f, 2.0f, 0}), 8.0f, LANTERN_LIGHT, 0.0f});
}

void Game::addEventCircle(Vec2 at, float radius, float progress, bool contested) {
    if (length(Vec2{camera_.eye.x, camera_.eye.z} - at) > CIRCLE_METRES) return;
    GroundMarker m;
    m.center = {at.x, sim_->floorAt(at), at.y};
    m.radius = radius;
    m.pattern = GroundMarker::Workplace;
    m.color = contested ? CIRCLE_CONTESTED : CIRCLE_CALM;
    m.progress = std::clamp(progress, 0.0f, 1.0f);
    renderer_->markers.push_back(m);
}

/** The circles heroes stand in. They fill up along the rim and turn red while enemies are inside. */
void Game::addEventCircles(const WorldEvent& e, const std::vector<EventThing>& things) {
    const EventStage& stage = sim_->eventDefs()->events[size_t(e.def)].stages[size_t(e.stage)];
    const Vec2 focus = sim_->eventFocus(e);
    auto draw = [&](Vec2 at, float radius, float progress) { addEventCircle(at, radius, progress, sim_->raidersWithin(e, at, radius)); };
    switch (stage.goal) {
        case EventGoal::Work:
            for (const EventThing& thing : things)
                if (!thing.done) draw(thing.at, workReach(stage), thing.progress);
            break;
        case EventGoal::Hold: draw(focus, HOLD_RADIUS, sim_->stageShare(e)); break;
        case EventGoal::Jump: addEventCircle(focus, JUMP_RANGE, sim_->stageShare(e), false); break;
        case EventGoal::Escort: draw(focus, ESCORT_REACH, sim_->stageShare(e)); break;
        case EventGoal::Deliver: addEventCircle(focus, DROP_OFF_REACH, sim_->stageShare(e), false); break;
        default: break;
    }
}

void Game::showHelpingHand(const WorldEvent& e, const EventPropLook* look) {
    const auto [known, isNew] = eventShow_.handled.try_emplace(e.id, e.handled);
    if (known->second == e.handled) return;
    known->second = e.handled;
    const WorkTrace trace = look ? look->trace : WorkTrace::Dust;
    const Vec3 at{e.handledAt.x, sim_->floorAt(e.handledAt) + 0.9f, e.handledAt.y};
    leaveWorkTrace(trace, at, 14);
    playAt(soundOf(trace), at, 0.7f, float(fx_.range(0.94, 1.08)), TRACE_METRES);
}

void Game::stockStage() {
    if (opts_.studio) return;
    if (sim_->eventDefs()) {
        if (!eventShow_.loaded) loadEventLooks();
        if (eventShow_.stockedMap != map_.id) preloadEventModels();
    }
    if (foeStage_.looks.empty()) loadFoeLooks();
    if (const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr) {
        prepareDistrictModels(*def);
        followBuildings();
        stockSwath(*def);
        prepareTitanLook(def->colossus);
    }
}

void Game::loadEventLooks() {
    eventShow_.loaded = true;
    std::vector<std::string> problems;
    eventShow_.book = readEventProps(resolveAssetDir("effects") + "/event_props.json", problems);
    for (const std::string& problem : problems) std::fprintf(stderr, "Ereignisdinge: %s\n", problem.c_str());
}

void Game::preloadEventModels() {
    eventShow_.stockedMap = map_.id;
    const uint32_t generation = meshes_->generation();
    std::vector<std::string> models;
    auto load = [&](const std::string& path) { models.push_back(path); };
    for (const EventPropLook& look : eventShow_.book.looks) {
        for (const std::string& model : look.models()) load(pathOf(model));
        for (const EventPropPart& part : look.parts) load(pathOf(part.model));
    }
    load(pathOf(eventShow_.book.destination));
    for (const EnemyFaction& faction : enemyCatalog().factions)
        for (const char* piece : FACTION_SIGNS) load("models/" + factionSign(faction.id, piece));
    for (const char* piece : FACTION_SIGNS) load("models/" + factionSign("city", piece));
    load(std::string(KIT_DIRECTORY) + HAMMER + ".glb");
    for (const EventDef& def : sim_->eventDefs()->events)
        if (!def.prop.empty() && !eventShow_.book.named(def.prop)) load(ownPropPath(def.prop));
    pbrBank_.stock(models, *meshes_, renderer_->pbrMaterials());
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
}

void Game::showEvents(float dt) {
    const EventCatalog* catalog = sim_->eventDefs();
    if (!catalog || sim_->run().active) return;
    if (!eventShow_.loaded) loadEventLooks();
    if (eventShow_.stockedMap != map_.id) preloadEventModels();
    eventShow_.clock += dt;
    for (const WorldEvent& e : sim_->worldEvents()) {
        const EventDef& def = catalog->events[size_t(e.def)];
        const EventStage& stage = def.stages[size_t(e.stage)];
        const EventPropLook* look = eventShow_.book.lookOf(def, stage);
        const std::vector<EventThing> things = eventThings(e);
        addEventCircles(e, things);
        showHelpingHand(e, look);
        for (size_t i = 0; i < things.size(); ++i) {
            const EventThing& thing = things[i];
            const bool shownByMap = thing.fixture && mapShowsIt(def, stage, look);
            if (look || shownByMap) showEventThing(e, look ? *look : onlyTheRealThing(), thing, (e.id * int(def.stages.size()) + e.stage) * THINGS_PER_EVENT + int(i), shownByMap, dt);
            else if (!def.prop.empty() && !(thing.done && stage.goal != EventGoal::Valves && stage.goal != EventGoal::Deliver && stage.goal != EventGoal::Defend))
                submitModel(ownPropPath(def.prop), {thing.at.x, sim_->floorAt(thing.at) + thing.lift, thing.at.y}, thing.yaw, 1.0f);
        }
        const std::optional<Vec2> destination = stage.goal == EventGoal::Deliver ? std::optional(sim_->eventFocus(e))
                                                : stage.goal == EventGoal::Escort ? std::optional(sim_->eventSite(e).at + sim_->eventSite(e).path.back())
                                                                                  : std::nullopt;
        if (destination && !endsAtRealThing(stage, sim_->eventSite(e))) submitModel(pathOf(eventShow_.book.destination), {destination->x, sim_->floorAt(*destination), destination->y}, 0.0f, 1.0f);
        eventShow_.travelled[e.id] = e.travelled;
    }
    showEventTraces(dt);
}

}
