#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>

#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MODEL_DRAW_METRES = 260.0f, SCAFFOLD_DRAW_METRES = 150.0f, MODEL_RADIUS = 10.0f;
constexpr float MOOD_SECONDS = 6.0f;
constexpr float VIEWING_PITCH = 0.1f;
constexpr float DUST_METRES = 90.0f;
constexpr int DUST_PUFFS = 26, STONE_CHIPS = 18;
constexpr float SHARD_LIFT = 1.0f, SHARD_SCALE = 1.6f, SHARD_TURN = 1.8f;
constexpr float TETHER_METRES = 110.0f;
constexpr double TETHER_WISPS = 0.55;
constexpr float ALARM_MARGIN = 14.0f;
constexpr int NPC_DEFAULT_COUNT = 1000;
constexpr float FALL_ACCELERATION = 7.0f, REBUILD_CLIMB = 1.2f;
constexpr float COLLAPSE_METRES = 320.0f, COLLAPSE_SHAKE_METRES = 160.0f;
constexpr float COLLAPSE_PUFFS_PER_SECOND = 150.0f;
constexpr int PIECES_PER_COLLAPSE = 9;
constexpr size_t MOST_FALLING_PIECES = 60, MOST_SPARKS = 2600;
constexpr float PIECE_GRAVITY = 11.0f, PIECE_LIFE = 14.0f, PIECE_SINK = 2.0f;
constexpr float LEAN_WHILE_STANDING = 3.6f, LEAN_AS_STUMP = 1.2f, STUMP = 0.7f;
constexpr float REBUILT_ROUGHNESS = 0.12f, SCAFFOLD_STOREY = 3.6f, SCAFFOLD_AHEAD = 2.0f;
constexpr float BREACH_MARGIN = 1.25f;
const char* const FALLING_MODELS[] = {"structures/fallen_wall", "structures/fallen_roof", "structures/fallen_beams"};
const char* const BREACH_MODEL = "structures/titan_breach";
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

std::string structurePath(const std::string& model, Variant variant) {
    return STRUCTURE_DIRECTORY + model + "_" + STRUCTURE_VARIANTS[variant] + ".glb";
}

std::string modelPath(const std::string& model) {
    return (model.find('/') == std::string::npos ? KIT_DIRECTORY : "models/") + model + ".glb";
}

double wallClock() { return double(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()); }

float levelOf(const StructureDef& house, const StructureStatus& status) {
    return house.base + std::max(STUMP, status.standingShare() * (house.roof - house.base));
}

int severity(StructureState s) { return s == StructureState::Damaged ? 1 : s == StructureState::Heavy ? 2 : s == StructureState::Destroyed ? 3 : 0; }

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
}

void Game::updateDistricts(float dt) {
    if (!districts_) return;
    districts_->advance(dt);
    if (authoredMap_.loaded) sectors_.refresh(authoredMap_.collision, authoredMap_.scene, *districts_, map_.id, map_.spawnY);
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
    Actor& p = sim_->player();
    const Vec2 spot = sim_->findSpawn(def->heart.x, def->heart.y);
    const Vec2 toward = def->colossus.anchors.front() - spot;
    p.anim.pos = {spot.x, sim_->floorAt(spot), spot.y};
    p.anim.yaw = std::atan2(toward.x, toward.y);
    camFocus_ = p.anim.pos;
    camYaw_ = p.anim.yaw + PI;
    camPitch_ = VIEWING_PITCH;
    return true;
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
    mood.centre = def->heart;
    mood.alarm = sim_->colossusFights() ? def->colossus.arena + ALARM_MARGIN : 0.0f;
    mood.gathering = phase.gathering;
    npcs_->setMood(mood);
    std::vector<int> lost;
    const DistrictStatus& status = districts_->status(map_.id);
    for (size_t i = 0; i < sectors_.buildings().size(); ++i)
        if (sectors_.buildings()[i] >= 0 && status.structures[i].standingShare() < 1) lost.push_back(sectors_.buildings()[i]);
    npcs_->closeBuildings(std::move(lost));
    const float share = map_.info().townsfolk * phase.townsfolk * float(opts_.npcs) / float(NPC_DEFAULT_COUNT);
    npcs_->bubbleTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_TARGET) * share)));
    npcs_->bubbleNearTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_NEAR_TARGET) * share)));
}

void Game::applyDistrictMood(float dt) {
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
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

void Game::submitModel(const std::string& path, const Mat4& xf, float scale, uint32_t flags) {
    const Vec3 at = xf.transformPoint({0, 0, 0});
    if (length(at - camera_.eye) > MODEL_DRAW_METRES || !camera_.frustum.sphereVisible(at, MODEL_RADIUS * std::max(1.0f, scale))) return;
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
        renderer_->pbrItems.push_back(item);
    }
}

void Game::prepareDistrictModels(const DistrictDef& def) {
    if (dressedMap_ == def.map) return;
    dressedMap_ = def.map;
    shownStructures_.clear();
    const uint32_t generation = meshes_->generation();
    auto load = [&](const std::string& path) { pbrBank_.findOrLoad(path, *meshes_, renderer_->pbrMaterials()); };
    shownHouses_.clear();
    fallingPieces_.clear();
    breaches_.clear();
    for (const char* piece : FALLING_MODELS) load(modelPath(piece));
    load(modelPath(BREACH_MODEL));
    for (const StructureDef& s : def.structures) {
        for (int v = Intact; v <= Frame && !s.house(); ++v) load(structurePath(s.model, Variant(v)));
        for (const auto* pieces : {&s.rubble, &s.scaffold})
            for (const StructurePiece& piece : *pieces) load(modelPath(piece.model));
    }
    for (const ColossalPartDef& p : def.colossus.parts) load(modelPath(p.model));
    load(modelPath(def.colossus.shardModel));
    if (!def.colossus.model.empty()) load(modelPath(def.colossus.model));
    for (const DistrictPhaseDef& phase : def.phases)
        for (const PhaseDressing& d : phase.dressing) load(modelPath(d.model));
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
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
                shake_ = std::min(1.0f, shake_ + 0.12f * std::max(0.0f, 1.0f - length(p.pos - camera_.eye) / DUST_METRES));
                for (int k = 0; k < 5 && sparks_.size() < MOST_SPARKS; ++k)
                    sparks_.push_back({p.pos + Vec3{float(fx_.range(-1, 1)), 0.4f, float(fx_.range(-1, 1))}, Vec3{float(fx_.range(-2, 2)), float(fx_.range(0.5, 1.6)), float(fx_.range(-2, 2))},
                                       float(fx_.range(1.2, 2.4)), 0, float(fx_.range(0.7, 1.4)), {0.44f, 0.40f, 0.35f}, false, 0.1f});
            }
        }
        const float sunk = std::max(0.0f, p.age - (PIECE_LIFE - PIECE_SINK));
        submitModel(modelPath(p.model), Mat4::translate(p.pos - Vec3{0, sunk * p.scale, 0}) * Mat4::rotate(Quat::axisAngle(p.axis, p.turn)) * Mat4::scale({p.scale, p.scale, p.scale}), p.scale);
    }
    std::erase_if(fallingPieces_, [](const FallingPiece& p) { return p.age > PIECE_LIFE; });
}

void Game::collapse(const StructureDef& house, ShownHouse& shown, float target, float dt) {
    const Vec3 middle{house.at.x, shown.level, house.at.y};
    const float distance = length(middle - camera_.eye);
    if (shown.speed <= 0) {
        throwPieces(house, shown.level);
        if (mixer_.enabled()) {
            PlayParams rumble;
            rumble.gain = 1.4f, rumble.pitch = 0.45f, rumble.maxDist = COLLAPSE_METRES;
            mixer_.play(int(Sfx::GrenadeBlast), middle, rumble);
        }
    }
    shown.speed += FALL_ACCELERATION * dt;
    shown.level = std::max(target, shown.level - shown.speed * dt);
    shake_ = std::min(1.0f, shake_ + dt * 1.6f * std::max(0.0f, 1.0f - distance / COLLAPSE_SHAKE_METRES));
    const Quat turn = Quat::axisAngle({0, 1, 0}, house.yaw);
    const int puffs = distance < COLLAPSE_METRES ? int(COLLAPSE_PUFFS_PER_SECOND * std::min(dt, 0.1f) + float(fx_.range(0, 1))) : 0;
    for (int i = 0; i < puffs && sparks_.size() < MOST_SPARKS; ++i) {
        const float angle = float(fx_.range(0, 2 * PI)), low = float(fx_.range(0, 1));
        const Vec3 rim = turn.rotate({std::clamp(std::sin(angle) * 1.4f, -1.0f, 1.0f) * house.half.x, 0, std::clamp(std::cos(angle) * 1.4f, -1.0f, 1.0f) * house.half.y});
        const float y = low < 0.55f ? house.base + float(fx_.range(0.3, 2.5)) : shown.level + float(fx_.range(-1.5, 1.0));
        const Vec3 away = normalize(rim + Vec3{0.01f, 0, 0});
        sparks_.push_back({Vec3{house.at.x, y, house.at.y} + rim, away * float(fx_.range(1.5, 6.0)) + Vec3{0, float(fx_.range(0.2, 2.2)), 0}, float(fx_.range(2.2, 4.8)), 0,
                           float(fx_.range(1.2, 2.8)), {0.47f, 0.42f, 0.36f}, false, 0.05f});
    }
    if (shown.level <= target) shown.speed = 0;
}

void Game::updateRuins(float dt) {
    renderer_->ruins.clear();
    std::vector<int> cut;
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active || sectors_.buildings().size() != def->structures.size()) {
        worldStream_.setRuins({});
        return;
    }
    const DistrictStatus& status = districts_->status(map_.id);
    if (shownHouses_.size() != def->structures.size()) shownHouses_.assign(def->structures.size(), {});
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureDef& house = def->structures[i];
        if (!house.house() || sectors_.buildings()[i] < 0) continue;
        ShownHouse& shown = shownHouses_[i];
        const float target = levelOf(house, status.structures[i]);
        if (!shown.known) shown = {target, 0, true};
        else if (target < shown.level) collapse(house, shown, target, dt);
        else shown = {std::min(target, shown.level + REBUILD_CLIMB * dt), 0, true};
        if (shown.level >= house.roof || int(cut.size()) >= MAX_RUINS) continue;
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
    worldStream_.setRuins(std::move(cut));
}

void Game::submitHouse(const StructureDef& house, const StructureStatus& status, float level) {
    const StructureState state = status.state();
    auto place = [&](const StructurePiece& piece, float y) {
        const Vec2 at = structurePoint(house, piece.at);
        submitModel(modelPath(piece.model), {at.x, y, at.y}, house.yaw + piece.yaw, piece.scale);
    };
    const bool cleared = state == StructureState::Rebuilding && status.buildStage() > 0;
    if ((state == StructureState::Destroyed && shownHouses_.size() > 0 && level < house.base + STUMP + 2.0f) || (state == StructureState::Rebuilding && !cleared))
        for (const StructurePiece& piece : house.rubble) place(piece, house.base);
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
    shake_ = std::min(1.0f, shake_ + 0.7f * force * (1.0f - distance / DUST_METRES));
}

void Game::submitDistrict(float dt) {
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active || sectors_.floors().size() != def->structures.size()) return;
    prepareDistrictModels(*def);
    dressingClock_ += dt;
    const DistrictStatus& status = districts_->status(map_.id);
    const bool known = shownStructures_.size() == def->structures.size();
    shownStructures_.resize(def->structures.size(), StructureState::Intact);
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureDef& s = def->structures[i];
        const StructureState now = status.structures[i].state();
        if (s.house()) {
            shownStructures_[i] = now;
            if (i < shownHouses_.size()) submitHouse(s, status.structures[i], shownHouses_[i].level);
            continue;
        }
        if (known && severity(now) > severity(shownStructures_[i])) crumble(s, sectors_.floors()[i], now);
        shownStructures_[i] = now;
        submitModel(structurePath(s.model, variantOf(status.structures[i])), {s.at.x, sectors_.floors()[i], s.at.y}, s.yaw, 1.0f);
    }
    for (const PhaseDressing& d : def->phase(status.phase).dressing)
        for (size_t i = 0; i < d.at.size(); ++i) {
            const float drift = d.sway * std::sin(dressingClock_ * 0.8f + float(i) * 1.9f);
            submitModel(modelPath(d.model), {d.at[i].x, sim_->floorAt(d.at[i]) + d.lift + drift, d.at[i].y}, d.yaw + float(i) * 1.3f + d.spin * dressingClock_, d.scale, PBR_LOOMING);
        }
    if (status.phase != DistrictPhase::Encounter && status.phase != DistrictPhase::Aftermath) breaches_.clear();
    for (const Vec2 at : breaches_) submitModel(modelPath(BREACH_MODEL), {at.x, sim_->floorAt(at), at.y}, at.x, def->colossus.girth * BREACH_MARGIN);
    updateFallingPieces(dt);
    submitColossus(*def, dt);
}

void Game::submitColossus(const DistrictDef& def, float dt) {
    const ColossalFight& fight = sim_->colossus();
    const Actor* boss = sim_->find(fight.body);
    if (!boss) return;
    const ColossalDef& c = def.colossus;
    if (c.enemy >= 0 && std::none_of(breaches_.begin(), breaches_.end(), [&](Vec2 b) { return length(b - fight.at) < c.girth; })) breaches_.push_back(fight.at);
    if (c.enemy >= 0) {
        Actor figure = *boss;
        figure.enemy.def = c.enemy;
        addCharacter(figure, lookOf(figure));
    } else if (!c.model.empty()) {
        submitModel(modelPath(c.model), boss->anim.pos, c.yaw, 1.0f);
    }
    if (!sim_->colossusFights()) return;
    const EncounterStatus& e = districts_->status(map_.id).encounter;
    const Vec3 chest = boss->anim.pos + Vec3{0, 1.35f * c.scale, 0};
    const Vec3 glow = c.enemy >= 0 ? enemyCatalog().factions[size_t(enemyCatalog().enemies[size_t(c.enemy)].faction)].sparks : Vec3{0.4f, 1.6f, 1.8f};
    for (size_t i = 0; i < c.parts.size(); ++i) {
        const ColossalPartDef& p = c.parts[i];
        if (e.parts[i].health <= 0 && p.role != PartRole::Device) continue;
        const Vec3 foot{p.at.x, sim_->floorAt(p.at), p.at.y};
        submitModel(modelPath(p.model), foot, float(i) * 1.7f, p.role == PartRole::Device ? 1.0f : 1.35f, PBR_LOOMING);
        const bool tethered = (p.role == PartRole::Shield || p.role == PartRole::Mender) && fight.stagger <= 0;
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
