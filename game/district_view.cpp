#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>

#include "game/content/titan_figure.hpp"
#include "game/content/titan_legs.hpp"
#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MODEL_DRAW_METRES = 260.0f, TITANIC_DRAW_METRES = 1200.0f, TITANIC_SCALE = 2.5f, SCAFFOLD_DRAW_METRES = 150.0f, RUBBLE_DRAW_METRES = 220.0f, MODEL_RADIUS = 10.0f;
constexpr float MOOD_SECONDS = 6.0f;
constexpr float VIEWING_PITCH = 0.1f;
constexpr float DUST_METRES = 90.0f;
constexpr int DUST_PUFFS = 26, STONE_CHIPS = 18;
constexpr float SHARD_LIFT = 1.0f, SHARD_SCALE = 1.6f, SHARD_TURN = 1.8f;
constexpr float BURIED_MARGIN = 0.6f;
constexpr float TETHER_METRES = 110.0f;
constexpr double TETHER_WISPS = 0.55;
constexpr float ALARM_MARGIN = 34.0f;
constexpr int SOLDIERS_IN_BATTLE = 26;
constexpr float FALL_ACCELERATION = 7.0f, REBUILD_CLIMB = 1.2f;
constexpr float COLLAPSE_WAVE_SPEED = 75.0f, LATEST_COLLAPSE = 1.5f;
constexpr float COLLAPSE_METRES = 320.0f, COLLAPSE_SHAKE_METRES = 160.0f;
constexpr float COLLAPSE_PUFFS_PER_SECOND = 150.0f;
constexpr int PIECES_PER_COLLAPSE = 9;
constexpr size_t MOST_FALLING_PIECES = 180, MOST_SPARKS = 2600;
constexpr float PIECE_GRAVITY = 11.0f, PIECE_SINK = 2.0f;
constexpr const char* RUBBLE_DRESS = "env/kit/any/prop_wreck_stone";
constexpr float LEAN_WHILE_STANDING = 3.6f, LEAN_AS_STUMP = 1.2f, STUMP = 0.7f, RUIN_RESERVE_METRES = 0.01f;
constexpr float REBUILT_ROUGHNESS = 0.12f, SCAFFOLD_STOREY = 3.6f, SCAFFOLD_AHEAD = 2.0f;
constexpr float BREACH_MARGIN = 1.25f, FOOTPRINT_MARGIN = 1.1f;
constexpr float FOOTFALL_METRES = 170.0f, FOOTFALL_DUST_METRES = 200.0f, FOOTFALL_SHAKE = 0.55f;
constexpr int FOOTFALL_PUFFS = 34;
constexpr float LEG_SPHERE = 3.0f, SWAY = 0.13f, STEP_BOB = 1.1f, TOE_DROP = 0.45f;
constexpr float CHEST_HEIGHT = 0.75f;
constexpr float FADED_HEIGHT = 0.9f;
constexpr int CRASH_PUFFS = 90;
constexpr float HOVER_BOB = 1.3f, HOVER_RATE = 0.7f;
constexpr float FADED_WIDTH = 0.96f, FADED_STRETCH = 0.35f, FADED_TURN = 2.4f;
constexpr float RIFT_SCALE = 2.6f, RIFT_LIFT = 44.0f, RIFT_TURN = 0.5f;
constexpr float SHELL_PEAK = 34.0f, SHELL_SCALE = 3.2f, SHELL_TURN = 3.4f;
constexpr int SHELL_SMOKE = 3;
const char* const SHELL_MODEL = "structures/fallen_wall";
const char* const LEG_PIECES[] = {"_thigh", "_shin", "_foot"};
const char* const FALLING_MODELS[] = {"structures/fallen_wall", "structures/fallen_roof", "structures/fallen_beams"};
const char* const KIT_DIRECTORY = "models/env/kit/any/";
const char* const STRUCTURE_DIRECTORY = "models/structures/";
const char* const STRUCTURE_VARIANTS[] = {"intact", "damaged", "heavy", "destroyed", "scaffold", "frame"};

enum Variant { Intact, Damaged, Heavy, Destroyed, Scaffold, Frame };

Variant variantOf(const StructureStatus& s) {
    switch (s.state()) {
        case StructureState::Damaged: return Damaged;
        case StructureState::Heavy: return Heavy;
        case StructureState::Destroyed: return Destroyed;
        case StructureState::Rebuilding: return s.buildStage() == 0 ? Destroyed : s.buildStage() == 1 ? Scaffold : Frame;
        default: return Intact;
    }
}

Variant mendingVariant(float work) {
    constexpr float SCAFFOLD_FROM = 0.3f, FRAME_FROM = 0.65f;
    return work < SCAFFOLD_FROM ? Destroyed : work < FRAME_FROM ? Scaffold : Frame;
}

std::string structurePath(const std::string& model, Variant variant) {
    return STRUCTURE_DIRECTORY + model + "_" + STRUCTURE_VARIANTS[variant] + ".glb";
}

std::string modelPath(const std::string& model) {
    return (model.find('/') == std::string::npos ? KIT_DIRECTORY : "models/") + model + ".glb";
}

double wallClock() { return double(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()); }

int severity(StructureState s) { return s == StructureState::Damaged ? 1 : s == StructureState::Heavy ? 2 : s == StructureState::Destroyed ? 3 : 0; }

constexpr float LIGHT_CHANGES_WITHIN = 24;

Vec3 blend(Vec3 a, Vec3 b, float k) { return a + (b - a) * k; }
}

void Game::openDistricts() {
    districts_ = std::make_unique<DistrictWorld>(districtCatalog(), std::random_device{}());
    restoreWorld();
    sim_->setDistricts(districts_.get());
}

void Game::restoreWorld() {
    if (!save_.active() || save_.data().world.empty()) return;
    JsonVal stored;
    std::vector<std::string> problems;
    if (parseJson(save_.data().world, stored)) districts_->read(stored, problems);
    for (const std::string& p : problems) std::fprintf(stderr, "Weltzustand: %s\n", p.c_str());
    districts_->advance(float(absence(save_.data(), wallClock())));
}

void Game::storeWorld(SaveGame& save) const {
    if (!districts_) return;
    save.world = districts_->write();
    save.worldTime = wallClock();
    save.events = sim_->writeEvents();
}

void Game::restoreEvents() {
    JsonVal stored;
    if (save_.active() && parseJson(save_.data().events, stored)) sim_->readEvents(stored);
}

/** The first call on a map also plans the rubble of its titan, which takes a moment: it belongs into loading. */
void Game::followBuildings() {
    if (!districts_ || proving_ || !authoredMap_.loaded || !sectors_.outdated(*districts_, map_.id) || !renderer_->bounceField().release()) return;
    sectors_.refresh(authoredMap_.collision, authoredMap_.scene, *districts_, map_.id, map_.spawnY);
    for (const Vec2 place : sectors_.changed()) renderer_->bounceField().forgetAround(place, LIGHT_CHANGES_WITHIN);
    if (sectors_.freshRubble()) sim_->climbOnto(*sectors_.freshRubble());
}

void Game::updateDistricts(float dt) {
    if (!districts_) return;
    districts_->advance(dt);
    followBuildings();
    if (sim_->districtReward() && (!rewardShown_ || rewardAge_ < 0)) {
        rewardShown_ = sim_->districtReward();
        rewardAge_ = 0;
    }
    if (rewardShown_) rewardAge_ += dt;
}

bool Game::showDistrictPhase(const std::string& phase) {
    DistrictPhase wanted;
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def || !parseDistrictPhase(phase, wanted)) return false;
    districts_->enterPhase(map_.id, wanted);
    const BossRouteNode& start = def->colossus.route.nodes[size_t(def->colossus.route.start)];
    viewFrom(wanted == DistrictPhase::Encounter ? start.field : def->heart, start.at);
    return true;
}

void Game::viewFrom(Vec2 place, Vec2 subject) {
    Actor& p = sim_->player();
    const Vec2 spot = sim_->findSpawn(place.x, place.y);
    const Vec2 toward = subject - spot;
    p.anim.pos = {spot.x, sim_->floorAt(spot), spot.y};
    p.anim.yaw = std::atan2(toward.x, toward.y);
    camFocus_ = p.anim.pos;
    camYaw_ = p.anim.yaw + PI;
    camPitch_ = VIEWING_PITCH;
}

void Game::steerDistrictByHand(bool nextPhase) {
    if (proving_) return summonTitan();
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active) return;
    if (nextPhase) {
        districts_->skipPhase(map_.id);
    } else if (!sim_->colossusFights()) {
        showDistrictPhase("encounter");
    } else {
        viewFrom(sim_->colossalField(), sim_->colossus().at);
    }
    const DistrictPhase phase = districts_->status(map_.id).phase;
    rewardToasts_.push_back({"Entwickler: " + def->phases[size_t(phase)].title, hud::STEAM, 0});
}

void Game::setStructureDamage(float share) {
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    for (size_t i = 0; def && i < def->structures.size(); ++i) districts_->strike(map_.id, int(i), share * def->structures[i].integrity);
}

void Game::tendTownMood() {
    townObstacles_ = walkerFeet_;
    const std::vector<Collider>& built = sectors_.obstacles();
    townObstacles_.insert(townObstacles_.end(), built.begin(), built.end());
    npcs_->setMovingObstacles(townObstacles_);
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def) return;
    const DistrictPhaseDef& phase = def->phase(districts_->status(map_.id).phase);
    NpcSim::TownMood mood;
    mood.centre = sim_->colossusFights() ? sim_->colossus().at : def->heart;
    mood.alarm = sim_->colossusFights() ? def->colossus.arena + ALARM_MARGIN : 0.0f;
    mood.gathering = phase.gathering;
    if (sim_->colossusFights()) mood.front = sim_->colossusMarches() ? sim_->colossus().at : sim_->colossalField(), mood.soldiers = allyCatalog().of(map_.id) ? 0 : SOLDIERS_IN_BATTLE;
    mood.residents = std::min(1.0f, phase.townsfolk);
    mood.troubled = sim_->troubledPlaces();
    for (const EventTrace& trace : sim_->eventTraces()) {
        if (trace.kind == TraceKind::Feast) mood.feasts.push_back(trace.at);
        else if (traceHarms(trace.kind) && trace.kind != TraceKind::Camp && trace.kind != TraceKind::Wreck) mood.hazards.insert(mood.hazards.end(), trace.spots.begin(), trace.spots.end());
    }
    npcs_->setMood(mood);
    std::vector<LabourPost> labour;
    for (const EventTrace& trace : sim_->eventTraces())
        for (size_t k = 0; k < trace.posts.size() && (trace.freed || !trace.actors.empty()); ++k) labour.push_back({trace.id * 8 + int(k), trace.posts[k], 1.6f, trace.freed});
    npcs_->setLabour(labour);
    std::vector<int> lost;
    const DistrictStatus& status = districts_->status(map_.id);
    for (size_t i = 0; i < sectors_.buildings().size(); ++i)
        if (sectors_.buildings()[i] >= 0 && status.structures[i].standingShare() < 1) lost.push_back(sectors_.buildings()[i]);
    npcs_->closeBuildings(std::move(lost));
    const Vec3 hero = sim_->player().anim.pos;
    const float outside = phase.townsfolk < 1 ? npcs_->residentsAt({hero.x, hero.z}) : phase.townsfolk;
    const float share = map_.info().townsfolk * outside * float(opts_.npcs) / float(NPC_DEFAULT_COUNT);
    npcs_->bubbleTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_TARGET) * share)));
    npcs_->bubbleNearTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_NEAR_TARGET) * share)));
}

void Game::applyDistrictMood(float dt) {
    const DistrictDef* def = districts_ && !proving_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active) return;
    const DistrictMood& want = def->phase(districts_->status(map_.id).phase).mood;
    const float k = moodKnown_ ? 1.0f - std::exp(-dt * 3.0f / MOOD_SECONDS) : 1.0f;
    moodKnown_ = true;
    mood_.fogTint = blend(mood_.fogTint, want.fogTint, k);
    for (float DistrictMood::*field : {&DistrictMood::fogDensity, &DistrictMood::haze, &DistrictMood::lamps, &DistrictMood::clouds}) mood_.*field += (want.*field - mood_.*field) * k;
    mood_.light = blend(mood_.light, want.light, k);
    env_.lightTint = mood_.light;
    env_.fogTint = env_.fogTint * mood_.fogTint;
    env_.fogDensity *= mood_.fogDensity;
    env_.haze *= mood_.haze;
    env_.lampLevel *= mood_.lamps;
    env_.cloudCoverage = std::clamp(env_.cloudCoverage * mood_.clouds, 0.0f, 1.0f);
}

void Game::submitModel(const std::string& path, Vec3 at, float yaw, float scale, uint32_t flags) {
    submitModel(path, Mat4::translate(at) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::scale({scale, scale, scale}), scale, flags);
}

void Game::submitModel(const std::string& path, const Mat4& xf, float scale, uint32_t flags, Vec3 drift) {
    const Vec3 at = xf.transformPoint({0, 0, 0});
    if (length(at - camera_.eye) > (scale >= TITANIC_SCALE ? TITANIC_DRAW_METRES : MODEL_DRAW_METRES) || !camera_.frustum.sphereVisible(at, MODEL_RADIUS * std::max(1.0f, scale))) return;
    const uint32_t generation = meshes_->generation();
    const UploadedGlb* model = pbrBank_.findOrLoad(path, *meshes_, renderer_->pbrMaterials());
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
    if (!model) return;
    for (const UploadedSubmesh& sub : model->parts) {
        if (sub.mesh.indexCount == 0) continue;
        PbrDrawItem item;
        item.mesh = sub.mesh;
        item.shadowMesh = sub.mesh;
        item.materialId = sub.materialId;
        item.model = xf;
        item.castsShadow = true;
        item.flags |= flags;
        item.drift = drift;
        renderer_->pbrItems.push_back(item);
    }
}

void Game::prepareDistrictModels(const DistrictDef& def) {
    if (dressedMap_ == def.map) return;
    dressedMap_ = def.map;
    shownStructures_.clear();
    const uint32_t generation = meshes_->generation();
    std::vector<std::string> models;
    auto load = [&](const std::string& path) { models.push_back(path); };
    shownHouses_.clear();
    breaches_.clear();
    breachedBody_ = 0;
    for (const char* piece : FALLING_MODELS) load(modelPath(piece));
    for (const char* torn : {"structures/titan_breach", "structures/house_rubble_wall", "structures/house_rubble_roof", RUBBLE_DRESS}) load(modelPath(torn));
    for (const StructureDef& s : def.structures) {
        for (int v = Intact; v <= Frame && !s.house(); ++v) load(structurePath(s.model, Variant(v)));
        for (const auto* pieces : {&s.rubble, &s.scaffold})
            for (const StructurePiece& piece : *pieces) load(modelPath(piece.model));
    }
    for (const ColossalPartDef& p : def.colossus.parts) load(modelPath(p.model));
    load(modelPath(def.colossus.shardModel));
    for (const FigurePiece& piece : def.colossus.figure) load(modelPath(piece.model));
    if (!def.colossus.riftModel.empty()) load(modelPath(def.colossus.riftModel));
    for (const char* piece : LEG_PIECES)
        if (!def.colossus.legs.glides) load(modelPath(def.colossus.legs.model + piece));
    for (const DistrictPhaseDef& phase : def.phases)
        for (const PhaseDressing& d : phase.dressing) load(modelPath(d.model));
    pbrBank_.stock(models, *meshes_, renderer_->pbrMaterials());
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
}

std::string swathName(MapId map, size_t piece) { return "schneise/" + std::to_string(int(map)) + "/" + std::to_string(piece); }

void Game::stockSwath(const DistrictDef& def) {
    if (sectors_.swath().empty() || pbrBank_.find(swathName(def.map, 0))) return;
    const uint32_t generation = meshes_->generation();
    for (size_t i = 0; i < sectors_.swath().size(); ++i) pbrBank_.addShape(swathName(def.map, i), sectors_.swath()[i].mesh, modelPath(RUBBLE_DRESS), "dirt", *meshes_);
    meshes_->upload();
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
}

void Game::submitSwath(const DistrictDef& def) {
    if (proving_ || portraysTitan() || sectors_.swath().empty()) return;
    stockSwath(def);
    for (size_t i = 0; i < sectors_.swath().size(); ++i) {
        if (!sectors_.lies(i)) continue;
        const SwathPiece& piece = sectors_.swath()[i];
        submitModel(swathName(def.map, i), Mat4::translate(piece.middle), 1.0f);
        if (length(piece.middle - camera_.eye) > RUBBLE_DRAW_METRES) continue;
        for (const SwathPiece::Heap& heap : piece.heaps) submitModel(modelPath(heap.roof ? "structures/house_rubble_roof" : "structures/house_rubble_wall"), heap.at, heap.yaw, heap.scale);
    }
}

void Game::throwPieces(const StructureDef& house, float level) {
    const Quat turn = Quat::axisAngle({0, 1, 0}, house.yaw);
    for (int i = 0; i < PIECES_PER_COLLAPSE && fallingPieces_.size() < MOST_FALLING_PIECES; ++i) {
        const float angle = float(fx_.range(0, 2 * PI));
        const Vec3 out = turn.rotate({std::sin(angle), 0, std::cos(angle)});
        FallingPiece piece;
        piece.model = FALLING_MODELS[size_t(i) % std::size(FALLING_MODELS)];
        piece.pos = Vec3{house.at.x, level - float(fx_.range(0.0, 5.0)), house.at.y} + turn.rotate({std::sin(angle) * house.half.x, 0, std::cos(angle) * house.half.y});
        piece.vel = out * float(fx_.range(1.5, 6.5)) + Vec3{0, float(fx_.range(0.5, 5.0)), 0};
        piece.axis = normalize(Vec3{out.z, float(fx_.range(-0.4, 0.4)), -out.x});
        piece.spin = float(fx_.range(0.6, 2.4));
        piece.scale = float(fx_.range(0.8, 1.5));
        piece.floor = house.base;
        fallingPieces_.push_back(piece);
    }
}

/** Only a titan shakes the camera; what falls without one falls quietly. */
void Game::tremble(float force) {
    if (sim_->colossus().body != 0) shake_ = std::min(1.0f, shake_ + force);
}

void Game::updateFallingPieces(float dt) {
    for (FallingPiece& p : fallingPieces_) {
        p.age += dt;
        if (!p.rests) {
            p.vel.y -= PIECE_GRAVITY * dt;
            p.pos = p.pos + p.vel * dt;
            p.turn += p.spin * dt;
            if (p.pos.y <= p.floor && p.vel.y < 0) {
                p.rests = true;
                p.pos.y = p.floor;
                tremble(0.12f * p.heft * std::max(0.0f, 1.0f - length(p.pos - camera_.eye) / DUST_METRES));
                for (int k = 0; k < 5 && p.heft >= 1 && sparks_.size() < MOST_SPARKS; ++k)
                    sparks_.push_back({p.pos + Vec3{float(fx_.range(-1, 1)), 0.4f, float(fx_.range(-1, 1))}, Vec3{float(fx_.range(-2, 2)), float(fx_.range(0.5, 1.6)), float(fx_.range(-2, 2))},
                                       float(fx_.range(1.2, 2.4)), 0, float(fx_.range(0.7, 1.4)), {0.44f, 0.40f, 0.35f}, false, 0.1f});
            }
        }
        const float sunk = std::max(0.0f, p.age - (p.life - PIECE_SINK));
        submitModel(modelPath(p.model), Mat4::translate(p.pos - Vec3{0, sunk * p.scale, 0}) * Mat4::rotate(Quat::axisAngle(p.axis, p.turn)) * Mat4::scale({p.scale, p.scale, p.scale}), p.scale);
    }
    std::erase_if(fallingPieces_, [](const FallingPiece& p) { return p.age > p.life; });
}

void Game::collapse(const StructureDef& house, ShownHouse& shown, float target, float dt) {
    const Vec3 middle{house.at.x, shown.level, house.at.y};
    const float distance = length(middle - camera_.eye);
    if (shown.speed <= 0) {
        if (shown.due < 0) shown.due = sim_->colossusFights() ? std::min(LATEST_COLLAPSE, length(house.at - sim_->colossus().at) / COLLAPSE_WAVE_SPEED) : 0.0f;
        shown.due -= dt;
        if (shown.due > 0) return;
        throwPieces(house, shown.level);
        if (mixer_.enabled()) {
            PlayParams rumble;
            rumble.gain = 1.2f, rumble.pitch = 0.6f, rumble.minDist = 10.0f, rumble.maxDist = COLLAPSE_METRES;
            mixer_.play(int(Sfx::ImpactQuake), middle, rumble);
        }
    }
    shown.speed += FALL_ACCELERATION * dt;
    shown.level = std::max(target, shown.level - shown.speed * dt);
    tremble(dt * 1.6f * std::max(0.0f, 1.0f - distance / COLLAPSE_SHAKE_METRES));
    const Quat turn = Quat::axisAngle({0, 1, 0}, house.yaw);
    const int puffs = distance < COLLAPSE_METRES ? int(COLLAPSE_PUFFS_PER_SECOND * std::min(dt, 0.1f) + float(fx_.range(0, 1))) : 0;
    for (int i = 0; i < puffs && sparks_.size() < MOST_SPARKS; ++i) {
        const float angle = float(fx_.range(0, 2 * PI)), low = float(fx_.range(0, 1));
        const Vec3 rim = turn.rotate({std::clamp(std::sin(angle) * 1.4f, -1.0f, 1.0f) * house.half.x, 0, std::clamp(std::cos(angle) * 1.4f, -1.0f, 1.0f) * house.half.y});
        const float y = low < 0.55f ? house.base + float(fx_.range(0.3, 2.5)) : shown.level + float(fx_.range(-1.5, 1.0));
        const Vec3 away = normalize(rim + Vec3{0.01f, 0, 0});
        sparks_.push_back({Vec3{house.at.x, y, house.at.y} + rim, away * float(fx_.range(1.5, 6.0)) + Vec3{0, float(fx_.range(0.2, 2.2)), 0}, float(fx_.range(2.2, 4.8)), 0,
                           float(fx_.range(2.0, 5.5)), {0.47f, 0.42f, 0.36f}, false, 0.05f});
    }
    if (shown.level <= target) shown.speed = 0, shown.due = -1;
}

float Game::nearestRuins(const DistrictDef& def, Vec2 eye) const {
    std::vector<float> distances;
    for (size_t i = 0; i < def.structures.size() && i < shownHouses_.size(); ++i)
        if (def.structures[i].house() && shownHouses_[i].known && shownHouses_[i].level < def.structures[i].roof) distances.push_back(length(def.structures[i].at - eye));
    if (int(distances.size()) < MAX_RUINS) return std::numeric_limits<float>::max();
    std::nth_element(distances.begin(), distances.begin() + MAX_RUINS - 1, distances.end());
    return distances[size_t(MAX_RUINS - 1)] - RUIN_RESERVE_METRES;
}

void Game::updateRuins(float dt) {
    renderer_->ruins.clear();
    std::vector<int> cut, gone;
    const DistrictDef* def = districts_ && !proving_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active || sectors_.buildings().size() != def->structures.size()) {
        worldStream_.setRuins({}, {});
        return;
    }
    const DistrictStatus& status = districts_->status(map_.id);
    if (shownHouses_.size() != def->structures.size()) shownHouses_.assign(def->structures.size(), {});
    const Vec2 eye{camera_.eye.x, camera_.eye.z};
    const float cutWithin = nearestRuins(*def, eye);
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureDef& house = def->structures[i];
        if (!house.house() || sectors_.buildings()[i] < 0) continue;
        ShownHouse& shown = shownHouses_[i];
        const float target = standingLevel(house, status.structures[i]);
        if (!shown.known || house.id == def->colossus.vessel) shown = {target, 0, true};
        else if (target < shown.level) collapse(house, shown, target, dt);
        else shown = {std::min(target, shown.level + REBUILD_CLIMB * dt), 0, true};
        if (shown.level >= house.roof) continue;
        if (length(house.at - eye) > cutWithin || int(cut.size()) >= MAX_RUINS) {
            gone.push_back(sectors_.buildings()[i]);
            continue;
        }
        const bool rebuilt = status.structures[i].rebuilding && status.structures[i].buildStage() > 0;
        const float standing = std::clamp((shown.level - house.base) / (house.roof - house.base), 0.0f, 1.0f);
        const float tilt = (rebuilt ? 0.0f : LEAN_AS_STUMP + (LEAN_WHILE_STANDING - LEAN_AS_STUMP) * standing), way = house.at.x * 1.7f + house.at.y * 2.3f;
        RuinCut r;
        r.at = house.at, r.half = house.half, r.yaw = house.yaw;
        r.level = shown.level, r.base = house.base;
        r.roughness = rebuilt ? REBUILT_ROUGHNESS : 1.0f;
        r.corners = rebuilt ? 0.0f : 1.0f;
        r.lean = Vec2{std::sin(way), std::cos(way)} * tilt;
        renderer_->ruins.push_back(r);
        cut.push_back(sectors_.buildings()[i]);
    }
    std::sort(gone.begin(), gone.end());
    worldStream_.setRuins(std::move(cut), std::move(gone));
}

void Game::submitHouse(const StructureDef& house, const StructureStatus& status, float level) {
    const StructureState state = status.state();
    auto place = [&](const StructurePiece& piece, float y) {
        const Vec2 at = structurePoint(house, piece.at);
        submitModel(modelPath(piece.model), {at.x, y, at.y}, house.yaw + piece.yaw, piece.scale);
    };
    const bool cleared = state == StructureState::Rebuilding && status.buildStage() > 0;
    if ((state == StructureState::Destroyed && shownHouses_.size() > 0 && level < house.base + STUMP + 2.0f) || (state == StructureState::Rebuilding && !cleared))
        for (const StructurePiece& piece : house.rubble)
            if (length(house.at - Vec2{camera_.eye.x, camera_.eye.z}) < RUBBLE_DRAW_METRES) place(piece, house.base);
    if (!cleared || length(house.at - Vec2{camera_.eye.x, camera_.eye.z}) > SCAFFOLD_DRAW_METRES) return;
    for (const StructurePiece& piece : house.scaffold)
        for (float y = house.base; y < std::min(house.roof, level + SCAFFOLD_AHEAD); y += SCAFFOLD_STOREY * piece.scale) place(piece, y);
}

void Game::crumble(const StructureDef& def, float floor, StructureState now) {
    const Vec3 at{def.at.x, floor, def.at.y};
    const float distance = length(at - camera_.eye);
    if (distance > DUST_METRES) return;
    const float force = now == StructureState::Destroyed ? 1.0f : 0.55f;
    for (int i = 0; i < int(float(DUST_PUFFS) * force); ++i) {
        const float angle = float(fx_.range(0, 2 * PI)), reach = float(fx_.range(0.3, 1.0)) * def.reach;
        const Vec3 out{std::sin(angle), 0, std::cos(angle)};
        sparks_.push_back({at + out * reach + Vec3{0, float(fx_.range(0.2, 2.6)), 0}, out * float(fx_.range(0.8, 2.6)) + Vec3{0, float(fx_.range(0.3, 1.6)), 0},
                           float(fx_.range(1.2, 2.6)), 0, float(fx_.range(0.35, 0.8)), {0.46f, 0.42f, 0.36f}, false, 0.2f});
    }
    for (int i = 0; i < int(float(STONE_CHIPS) * force); ++i) {
        const float angle = float(fx_.range(0, 2 * PI));
        sparks_.push_back({at + Vec3{0, float(fx_.range(0.8, 3.0)), 0}, Vec3{std::sin(angle) * 3.4f, float(fx_.range(1.5, 5.0)), std::cos(angle) * 3.4f},
                           float(fx_.range(0.7, 1.3)), 0, float(fx_.range(0.06, 0.16)), {0.34f, 0.31f, 0.27f}, false, 9.0f});
    }
    tremble(0.7f * force * (1.0f - distance / DUST_METRES));
}

void Game::submitSetPieces(const DistrictDef& def, float dt) {
    dressingClock_ += dt;
    const DistrictStatus& status = districts_->status(def.map);
    const bool known = shownStructures_.size() == def.structures.size();
    shownStructures_.resize(def.structures.size(), StructureState::Intact);
    for (size_t i = 0; i < def.structures.size(); ++i) {
        const StructureDef& s = def.structures[i];
        const StructureState now = status.structures[i].state();
        if (s.house()) {
            shownStructures_[i] = now;
            if (i < shownHouses_.size()) submitHouse(s, status.structures[i], shownHouses_[i].level);
            continue;
        }
        if (known && severity(now) > severity(shownStructures_[i])) crumble(s, sectors_.floors()[i], now);
        shownStructures_[i] = now;
        submitModel(structurePath(s.model, brokenMarketGood(i) ? mendingVariant(brokenMarketGood(i)->work) : variantOf(status.structures[i])), {s.at.x, sectors_.floors()[i], s.at.y}, s.yaw, 1.0f);
    }
    for (const PhaseDressing& d : def.phase(status.phase).dressing)
        for (size_t i = 0; i < d.at.size(); ++i) {
            const float drift = d.sway * std::sin(dressingClock_ * 0.8f + float(i) * 1.9f);
            submitModel(modelPath(d.model), {d.at[i].x, sim_->floorAt(d.at[i]) + d.lift + drift, d.at[i].y}, d.yaw + float(i) * 1.3f + d.spin * dressingClock_, d.scale, PBR_LOOMING);
        }
}

void Game::submitDistrict(float dt) {
    const DistrictDef* def = districts_ ? districts_->def(stageMap()) : nullptr;
    if (!def || sim_->run().active || (!proving_ && sectors_.floors().size() != def->structures.size())) return;
    prepareDistrictModels(*def);
    if (!proving_) submitSetPieces(*def, dt);
    const DistrictStatus& status = districts_->status(def->map);
    if (status.phase != DistrictPhase::Encounter && status.phase != DistrictPhase::Aftermath) breaches_.clear(), breachedBody_ = 0;
    if (portraysTitan()) breaches_.clear();
    for (const Breach& b : breaches_) submitModel(modelPath(b.model), {b.at.x, sim_->floorAt(b.at), b.at.y}, b.at.x, b.size);
    submitSwath(*def);
    updateFallingPieces(dt);
    submitColossus(*def, dt);
}

void Game::tendFootfalls(const ColossalDef& c, const ColossalFight& fight) {
    if (breachedBody_ != fight.body) {
        breachedBody_ = fight.body;
        breaches_.push_back({fight.at, c.girth * BREACH_MARGIN});
        feetPlanted_.assign(fight.feet.size(), 1);
    }
    feetPlanted_.resize(fight.feet.size(), 1);
    for (size_t i = 0; i < fight.feet.size(); ++i) {
        const ColossalFoot& foot = fight.feet[i];
        const bool lands = foot.planted() && !feetPlanted_[i];
        feetPlanted_[i] = foot.planted() ? 1 : 0;
        if (!lands) continue;
        if (breaches_.size() >= MOST_BREACHES) breaches_.erase(breaches_.begin());
        breaches_.push_back({foot.at, c.legs.foot * FOOTPRINT_MARGIN});
        const Vec3 at{foot.at.x, foot.floor, foot.at.y};
        const float distance = length(at - camera_.eye);
        tremble(FOOTFALL_SHAKE * std::max(0.0f, 1.0f - distance / FOOTFALL_METRES));
        playTitan(Sfx::TitanStep, at, 0.9f, 1.0f);
        for (int k = 0; k < FOOTFALL_PUFFS && distance < FOOTFALL_DUST_METRES && sparks_.size() < MOST_SPARKS; ++k) {
            const float angle = 2 * PI * (float(k) + float(fx_.range(0, 1))) / float(FOOTFALL_PUFFS);
            const Vec3 out{std::sin(angle), 0, std::cos(angle)};
            sparks_.push_back({at + out * c.legs.foot + Vec3{0, 0.6f, 0}, out * float(fx_.range(3.0, 9.0)) + Vec3{0, float(fx_.range(0.4, 2.4)), 0}, float(fx_.range(1.6, 3.2)), 0,
                               float(fx_.range(1.0, 2.4)), {0.47f, 0.42f, 0.36f}, false, 0.15f});
        }
    }
}

void Game::submitTitanLegs(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, const std::vector<Vec3>& hips) {
    const Vec3 ahead{std::sin(boss.anim.yaw), 0, std::cos(boss.anim.yaw)};
    const bool spider = fight.feet.size() > 2;
    const float buried = c.vessel.empty() ? fight.sunk : 0.0f;
    for (size_t i = 0; i < fight.feet.size() && i < hips.size(); ++i) {
        const ColossalFoot& foot = fight.feet[i];
        TitanLegStance stance;
        stance.hip = hips[i];
        stance.ground = {foot.at.x, foot.floor + foot.lift - buried, foot.at.y};
        stance.thigh = c.legs.thigh, stance.shin = c.legs.shin, stance.ankle = c.legs.ankle;
        const Vec3 out{foot.at.x - fight.at.x, 0, foot.at.y - fight.at.y};
        stance.yaw = spider ? std::atan2(out.x, out.z) : boss.anim.yaw;
        stance.kneeTowards = spider ? normalize(out) + Vec3{0, 1.4f, 0} : ahead;
        stance.toeDrop = foot.planted() ? 0.0f : TOE_DROP * std::sin(2 * PI * foot.progress);
        const TitanLeg leg = bendTitanLeg(stance);
        const Mat4 placed[] = {leg.thigh, leg.shin, leg.foot};
        for (size_t k = 0; k < std::size(LEG_PIECES); ++k) submitModel(modelPath(c.legs.model + LEG_PIECES[k]), placed[k], LEG_SPHERE, PBR_LOOMING);
    }
}

FigurePose Game::titanPose(const ColossalDef& c, const ColossalFight& fight, const Actor& boss) const {
    FigurePose pose;
    pose.time = dressingClock_;
    const bool acts = !titanStage_.clips.clips.empty();
    if (fight.strikeIn > 0 && !acts) pose.windup = 1.0f - fight.strikeIn / std::max(0.1f, fight.strikeOf);
    pose.raised = fight.channel > 0 && !acts ? 1.0f : 0.0f;
    pose.pace = std::min(1.0f, length(fight.pace) / std::max(1.0f, c.legs.speed));
    for (size_t i = 0; i < fight.feet.size(); ++i) {
        const ColossalFoot& foot = fight.feet[i];
        if (!foot.planted()) pose.gait += (i % 2 == 0 ? 1.0f : -1.0f) * std::sin(PI * foot.progress);
    }
    pose.gait = std::clamp(pose.gait, -1.0f, 1.0f) * (boss.alive() ? 1.0f : 0.0f);
    return pose;
}

/** The moment the dead titan hits the ground: the city shakes and dust rolls out from under it. */
void Game::titanCrashes(const ColossalDef& c, const Actor& boss) {
    const float crash = titanStage_.death.crash, before = titanStage_.crashedAt;
    titanStage_.crashedAt = titanStage_.dying;
    if (before >= crash || titanStage_.dying < crash) return;
    const Vec3 at = boss.anim.pos;
    shake_ = 1.0f;
    playTitan(Sfx::TitanStep, at, 1.0f, 0.6f);
    for (int k = 0; k < CRASH_PUFFS && sparks_.size() < MOST_SPARKS; ++k) {
        const float angle = 2 * PI * (float(k) + float(fx_.range(0, 1))) / float(CRASH_PUFFS);
        const Vec3 out{std::sin(angle), 0, std::cos(angle)};
        sparks_.push_back({at + out * (c.girth * float(fx_.range(0.4, 1.3))) + Vec3{0, 1.0f, 0}, out * float(fx_.range(8.0, 24.0)) + Vec3{0, float(fx_.range(1.0, 7.0)), 0},
                           float(fx_.range(2.6, 5.2)), 0, float(fx_.range(2.4, 6.0)), {0.47f, 0.42f, 0.36f}, false, 0.12f});
    }
}

void Game::submitTitanBody(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, float dt) {
    Vec2 sway;
    float raised = 0;
    for (const ColossalFoot& foot : fight.feet) {
        if (foot.planted() || c.legs.glides) continue;
        const float share = std::sin(PI * foot.progress);
        sway = sway + (fight.at - foot.at) * (SWAY * share / float(fight.feet.size()) * 2.0f);
        raised = std::max(raised, share);
    }
    const float hover = c.legs.glides ? HOVER_BOB * std::sin(dressingClock_ * HOVER_RATE) : STEP_BOB * (raised - 0.5f);
    const float dying = titanStage_.dying, fallen = titanStage_.death.heightAt(dying), dissolved = titanStage_.death.fadedAt(dying);
    titanCrashes(c, boss);
    const Vec3 base = boss.anim.pos + Vec3{sway.x, hover + c.legs.hip + fallen, sway.y};
    const float width = 1.0f - std::max(fight.faded, dissolved) * FADED_WIDTH;
    const Mat4 leaning = shifted(titanStage_.motion.body());
    const Mat4 root = Mat4::translate(base) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, boss.anim.yaw + fight.faded * FADED_TURN)) * leaning *
                      Mat4::scale({width, (1.0f + fight.faded * FADED_STRETCH) * (1.0f - dissolved * FADED_HEIGHT), width});
    const std::vector<Mat4> placed = poseFigure(c.figure, root, titanPose(c, fight, boss), titanStage_.motion.shown());
    titanStage_.hems.resize(placed.size());
    for (size_t i = 0; i < placed.size(); ++i) {
        titanStage_.hems[i].follow(placed[i].transformPoint(middleOf(c.figure[i].model)), dt);
        submitModel(modelPath(c.figure[i].model), placed[i], TITANIC_SCALE * 4.0f, PBR_LOOMING, titanStage_.hems[i].drift());
    }
    titanStage_.root = root;
    titanStage_.placed = placed;
    if (c.legs.glides) return;
    const Mat4 pelvis = Mat4::translate(base) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, boss.anim.yaw)) * leaning;
    std::vector<Vec3> hips;
    for (const Vec2 mount : c.legs.mounts) hips.push_back(pelvis.transformPoint({mount.x, 0, mount.y}));
    ColossalFight standing = fight;
    standing.sunk += std::max(0.0f, -fallen - c.legs.hip);
    submitTitanLegs(c, standing, boss, hips);
}

void Game::submitRifts(const ColossalDef& c) {
    if (c.riftModel.empty()) return;
    for (const auto& [from, to] : sim_->colossalRifts())
        for (const Vec2 gate : {from, to}) {
            const Vec3 at{gate.x, sim_->floorAt(gate), gate.y};
            submitModel(modelPath(c.riftModel), at + Vec3{0, RIFT_LIFT, 0}, dressingClock_ * RIFT_TURN, RIFT_SCALE, PBR_LOOMING);
            renderer_->dynamicLights.push_back({at + Vec3{0, 3, 0}, 9.0f, Vec3{1.2f, 0.7f, 2.2f}, 0.0f});
        }
}

void Game::submitShell(const DistrictDef& def, const ColossalFight& fight, Vec3 from) {
    const float since = def.colossus.bombardGap - fight.bombardIn;
    if (fight.bombarded < 0 || since < 0 || since > COLOSSAL_SHELL_SECONDS) return;
    const StructureDef& house = def.structures[size_t(fight.bombarded)];
    const float t = since / COLOSSAL_SHELL_SECONDS;
    const Vec3 to{house.at.x, house.roof, house.at.y};
    const Vec3 at = from + (to - from) * t + Vec3{0, 4.0f * SHELL_PEAK * t * (1.0f - t), 0};
    submitModel(modelPath(SHELL_MODEL), Mat4::translate(at) * Mat4::rotate(Quat::axisAngle(normalize(Vec3{1, 0.4f, 0.2f}), since * SHELL_TURN)) * Mat4::scale({SHELL_SCALE, SHELL_SCALE, SHELL_SCALE}), SHELL_SCALE);
    for (int k = 0; k < SHELL_SMOKE && sparks_.size() < MOST_SPARKS; ++k)
        sparks_.push_back({at + Vec3{float(fx_.range(-2, 2)), float(fx_.range(-2, 2)), float(fx_.range(-2, 2))}, Vec3{0, 0.4f, 0}, float(fx_.range(1.4, 2.6)), 0, float(fx_.range(1.0, 2.2)), {0.3f, 0.27f, 0.25f}, false, 0.05f});
}

void Game::submitColossus(const DistrictDef& def, float dt) {
    const ColossalFight& fight = sim_->colossus();
    const Actor* boss = sim_->find(fight.body);
    if (!boss) return;
    const ColossalDef& c = def.colossus;
    tendFootfalls(c, fight);
    moveTitan(c, fight, *boss, dt);
    if (fight.rising > 0) {
        Actor climbing = *boss;
        ColossalFight raised = fight;
        raised.sunk = -entranceHeight(fight);
        climbing.anim.pos.y = fight.footing - raised.sunk;
        submitTitanBody(c, raised, climbing, dt);
    } else {
        submitTitanBody(c, fight, *boss, dt);
    }
    if (portraysTitan()) return;
    showTitanStrikes(c, fight, dt);
    showTitanDeath(c, fight);
    showEntranceMoments(c, fight, dt);
    if (!sim_->colossusFights()) return;
    const EncounterStatus& e = districts_->status(stageMap()).encounter;
    const Vec3 chest = boss->anim.pos + Vec3{0, c.legs.hip + CHEST_HEIGHT * c.scale, 0};
    submitShell(def, fight, chest);
    submitRifts(c);
    const Vec3 glow = c.enemy >= 0 ? enemyCatalog().factions[size_t(enemyCatalog().enemies[size_t(c.enemy)].faction)].sparks : Vec3{0.4f, 1.6f, 1.8f};
    for (size_t i = 0; i < c.parts.size(); ++i) {
        const ColossalPartDef& p = c.parts[i];
        if (e.parts[i].health <= 0 && p.role != PartRole::Device) continue;
        const Vec2 spot = sim_->colossalPartAt(i);
        const float grown = sim_->colossalPartGrown(i);
        const Vec3 foot{spot.x, sim_->floorAt(spot) - (1.0f - grown) * (p.height + BURIED_MARGIN), spot.y};
        submitModel(modelPath(p.model), foot, float(i) * 1.7f, p.role == PartRole::Device ? 1.0f : 1.35f, PBR_LOOMING);
        const bool tethered = (p.role == PartRole::Shield || p.role == PartRole::Mender) && fight.stagger <= 0 && grown >= 1;
        if (tethered && length(foot - camera_.eye) < TETHER_METRES && fx_.range(0, 1) < TETHER_WISPS * double(std::min(1.0f, dt * 60.0f))) {
            const Vec3 from = foot + Vec3{0, p.height, 0};
            sparks_.push_back({from, (chest - from) * 0.9f, 1.1f, 0, 0.16f, glow, true, 0});
        }
    }
    for (const Vec2 shard : fight.shards) {
        const Vec3 at{shard.x, sim_->floorAt(shard) + SHARD_LIFT + 0.15f * std::sin(dressingClock_ * 3.0f + shard.x), shard.y};
        submitModel(modelPath(c.shardModel), at, dressingClock_ * SHARD_TURN, SHARD_SCALE);
        renderer_->dynamicLights.push_back({at, 3.0f, glow * 0.8f, 0.0f});
    }
}

}
