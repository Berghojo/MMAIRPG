#include <algorithm>
#include <cmath>

#include "game/crowd.hpp"
#include "game/game.hpp"
#include "game/sim/npc_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MENDED_NEAR = 80.0f, SEEN_FROM = 60.0f, MENDS_UNSEEN_AFTER = 120.0f;
constexpr float IN_THE_WAY = 0.45f, OUT_OF_THE_WAY = 2.5f;
constexpr float HEARD_FROM = 45.0f, HAMMER_HEARD_FROM = 28.0f, HAMMER_GAIN = 0.38f, SMASH_GAIN = 1.0f, SMASH_PITCH = 0.78f, MENDED_PITCH = 1.12f;
constexpr float SHARD_LIFE = 5.0f, SHARD_HEFT = 0.12f;
constexpr int SHARDS_LEAST = 4, SHARDS_MOST = 10;
constexpr size_t MOST_SHARDS = 90, MOST_GOODS_SPARKS = 2600;
constexpr float LEAST_WRECK = 0.6f, WRECK_CLEARED_AT = 0.85f;
constexpr float PART_DROP = 0.4f, PART_DROP_SECONDS = 0.28f, LONE_PART_LEAST = 0.15f;
constexpr float LAMP_OF_GOOD = 1.6f;
constexpr Vec3 PALM{0, -0.085f, 0.02f};
constexpr const char* HAMMER_MODEL = "models/env/kit/any/prop_repair_hammer.glb";

struct Matter {
    const char *wreck, *shard;
    Vec3 dust;
};

Matter remainsOf(FloorKind kind) {
    switch (kind) {
        case FloorKind::Stone: return {"models/env/kit/any/prop_wreck_stone.glb", "prop_shard_stone", {0.55f, 0.51f, 0.45f}};
        case FloorKind::Metal: return {"models/env/kit/any/prop_wreck_metal.glb", "prop_shard_plate", {0.36f, 0.31f, 0.27f}};
        default: return {"models/env/kit/any/prop_wreck_wood.glb", "prop_shard_plank", {0.47f, 0.39f, 0.29f}};
    }
}

Mat4 placeOf(const AuthoredProp& prop) {
    return Mat4::translate(prop.pos) * Mat4::rotate(Quat::euler(prop.rotEuler.x, prop.rotEuler.y, prop.rotEuler.z)) * Mat4::scale(prop.scale);
}

bool calm(DistrictPhase phase) { return phase == DistrictPhase::Normal || phase == DistrictPhase::Restored || phase == DistrictPhase::Escalation; }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
}

void Game::openStreetGoods() {
    goods_.clear();
    blows_ = {};
    goodOfStructure_.clear();
    hammerBeats_.clear();
    goodsRevision_ = 0;
    unsettledGoods_.clear();
    worldStream_.setHidden({});
    std::fill(gasLightBroken_.begin(), gasLightBroken_.end(), uint8_t(0));
    goodsMap_ = map_.id;
    if (!authoredMap_.loaded || opts_.studio) return;
    goods_.addFrom(authoredMap_.scene);
    if (const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr) addMarketGoods(*def);
    const uint32_t generation = meshes_->generation();
    for (const FloorKind kind : {FloorKind::Wood, FloorKind::Stone, FloorKind::Metal}) {
        const Matter matter = remainsOf(kind);
        pbrBank_.findOrLoad(matter.wreck, *meshes_, renderer_->pbrMaterials());
        pbrBank_.findOrLoad(std::string("models/env/kit/any/") + matter.shard + ".glb", *meshes_, renderer_->pbrMaterials());
    }
    pbrBank_.findOrLoad(HAMMER_MODEL, *meshes_, renderer_->pbrMaterials());
    if (meshes_->generation() != generation) renderer_->rebindMeshPool();
    std::printf("Strasseninventar: %zu Stueck zerstoerbar\n", goods_.all().size());
}

void Game::addMarketGoods(const DistrictDef& def) {
    constexpr float MARKET_TOUGHNESS = 5, MARKET_HEIGHT = 2.6f, LEAST_RADIUS = 0.8f, MOST_RADIUS = 2.4f;
    goodOfStructure_.assign(def.structures.size(), -1);
    for (size_t i = 0; i < def.structures.size(); ++i) {
        const StructureDef& s = def.structures[i];
        if (!s.furnishing) continue;
        StreetGood good;
        good.at = {s.at.x, i < sectors_.floors().size() ? sectors_.floors()[i] : sim_->floorAt(s.at), s.at.y};
        for (const SolidBox& box : s.solid[size_t(StructureState::Intact)]) good.radius = std::max(good.radius, length(box.at) + std::max(box.half.x, box.half.y));
        good.radius = std::clamp(good.radius, LEAST_RADIUS, MOST_RADIUS);
        good.height = MARKET_HEIGHT;
        good.toughness = MARKET_TOUGHNESS;
        good.structure = int(i);
        goodOfStructure_[i] = goods_.add(good);
    }
}

/** The colossus breaks market goods too and the reconstruction rebuilds them; both are taken over silently. */
void Game::matchMarketGoods() {
    if (goodOfStructure_.empty()) return;
    const DistrictStatus& status = districts_->status(map_.id);
    for (size_t i = 0; i < goodOfStructure_.size(); ++i) {
        const int good = goodOfStructure_[i];
        if (good < 0) continue;
        const bool whole = goods_.all()[size_t(good)].whole();
        const StructureState state = status.structures[i].state();
        if (whole && state == StructureState::Destroyed) goods_.smash(good, {0, 1});
        if (!whole && state == StructureState::Intact) goods_.restore(good);
    }
    goods_.forgetNews();
}

/** The light jobs read the collision, so a smashed prop leaves it as soon as they have let go; nobody waits for them. */
void Game::settleGoodsCollision() {
    if (unsettledGoods_.empty() || !renderer_->bounceField().release()) return;
    for (const int index : unsettledGoods_) {
        const StreetGood& good = goods_.all()[size_t(index)];
        authoredMap_.collision.setPresent(good.prop, good.whole());
    }
    unsettledGoods_.clear();
}

void Game::updateStreetGoods(float dt) {
    if (proving_) return;
    if (goodsMap_ != map_.id) openStreetGoods();
    settleGoodsCollision();
    if (goods_.all().empty() || sim_->run().active) return;
    matchMarketGoods();
    blowScratch_ = std::move(orderedBlows_);
    orderedBlows_.clear();
    blows_.read(*sim_, dt, blowScratch_);
    for (const Blow& blow : blowScratch_) goods_.strike(blow);
    goods_.update(dt);
    for (const StreetGoods::Hit& hit : goods_.hits()) showGoodsHit(hit);
    mendStreetGoods();
    if (goodsRevision_ != goods_.revision()) applyGoodsChange();
    goods_.forgetNews();
}

void Game::showGoodsHit(const StreetGoods::Hit& hit) {
    const StreetGood& good = goods_.all()[size_t(hit.good)];
    const Vec3 middle = good.at + Vec3{0, std::min(good.height * 0.5f, 1.1f), 0};
    const WallCue cue = wallHit(good.matter, false);
    const float reach = length(middle - sim_->player().anim.pos);
    if (reach > MENDED_NEAR) return;
    playAt(cue.sfx, middle, cue.gain * (hit.smashed ? SMASH_GAIN : 0.7f), hit.smashed ? SMASH_PITCH : 1.0f, HEARD_FROM);
    puffGoods(good, hit.smashed ? 14 : 4, hit.smashed ? 2.4f : 1.3f);
    if (!hit.smashed) return;
    playAt(good.matter == FloorKind::Wood ? Sfx::HitWood : Sfx::HitStone, middle, 0.8f, 0.62f, HEARD_FROM);
    throwShards(good, hit.away);
    if (npcs_) npcs_->witnessSmash(flat(good.at), good.radius, hours_);
}

void Game::puffGoods(const StreetGood& good, int puffs, float speed) {
    const Vec3 dust = remainsOf(good.matter).dust;
    for (int i = 0; i < puffs && sparks_.size() < MOST_GOODS_SPARKS; ++i) {
        const float angle = float(fx_.range(0, 2 * PI));
        const Vec3 out{std::sin(angle), 0, std::cos(angle)};
        const Vec3 from = good.at + out * (good.radius * float(fx_.range(0.2, 0.9))) + Vec3{0, float(fx_.range(0.1, 0.6)) * std::min(good.height, 2.0f), 0};
        const bool chip = i % 3 == 0;
        sparks_.push_back({from, out * float(fx_.range(0.3, 1.0)) * speed + Vec3{0, float(fx_.range(0.3, chip ? 3.2 : 0.9)), 0}, float(fx_.range(0.5, 1.1)), 0,
                           chip ? float(fx_.range(0.03, 0.07)) : float(fx_.range(0.25, 0.5)), chip ? dust * 0.7f : dust, false, chip ? 9.0f : -0.2f});
    }
}

void Game::throwShards(const StreetGood& good, Vec2 away) {
    const Matter matter = remainsOf(good.matter);
    const int count = std::clamp(int(good.radius * good.height * 3.0f), SHARDS_LEAST, SHARDS_MOST);
    for (int i = 0; i < count && fallingPieces_.size() < MOST_SHARDS; ++i) {
        const float angle = float(i) * 2 * PI / float(count) + float(fx_.range(-0.3, 0.3));
        const Vec3 out{std::sin(angle), 0, std::cos(angle)};
        FallingPiece piece;
        piece.model = matter.shard;
        piece.pos = good.at + out * (good.radius * 0.4f) + Vec3{0, float(fx_.range(0.3, 0.9)) * std::min(good.height, 2.5f), 0};
        piece.vel = out * float(fx_.range(1.0, 2.8)) + Vec3{away.x, 0, away.y} * float(fx_.range(1.0, 3.6)) + Vec3{0, float(fx_.range(1.6, 4.4)), 0};
        piece.axis = normalize(Vec3{out.z, float(fx_.range(-0.4, 0.4)), -out.x});
        piece.spin = float(fx_.range(3.0, 9.0));
        piece.scale = float(fx_.range(0.7, 1.25));
        piece.floor = good.at.y + 0.03f;
        piece.life = SHARD_LIFE;
        piece.heft = SHARD_HEFT;
        fallingPieces_.push_back(piece);
    }
}

bool Game::standsInTheWay(const StreetGood& good) const {
    for (const Actor& a : sim_->actors())
        if (a.alive() && !a.external && length(flat(a.anim.pos) - flat(good.at)) < good.radius + IN_THE_WAY && std::abs(a.anim.pos.y - good.at.y) < OUT_OF_THE_WAY) return true;
    return false;
}

void Game::mendStreetGoods() {
    const Vec3 hero = sim_->player().anim.pos;
    const bool peaceful = !sim_->colossusFights() && (!districts_ || !districts_->def(map_.id) || calm(districts_->status(map_.id).phase));
    repairSites_.clear();
    if (npcs_)
        for (const int done : npcs_->repaired()) finishRepair(done);
    const std::vector<int> broken = goods_.broken();
    for (const int index : broken) {
        const StreetGood& good = goods_.all()[size_t(index)];
        const float distance = length(good.at - hero);
        if (good.structure >= 0 && !peaceful) continue;
        if (good.brokenFor > MENDS_UNSEEN_AFTER && distance > SEEN_FROM && !standsInTheWay(good)) {
            goods_.restore(index);
            continue;
        }
        if (!npcs_ || !peaceful || good.brokenFor < StreetGoods::LIES_BEFORE_REPAIR || distance > MENDED_NEAR) continue;
        repairSites_.push_back({index, flat(good.at), good.radius, standsInTheWay(good)});
        goods_.work(index, std::max(0.0f, std::min(npcs_->repairShare(index), 0.99f) - good.work));
    }
    if (npcs_) npcs_->setRepairs(repairSites_), soundHammers();
}

void Game::finishRepair(int index) {
    if (size_t(index) >= goods_.all().size() || goods_.all()[size_t(index)].whole()) return;
    goods_.restore(index);
    const StreetGood& good = goods_.all()[size_t(index)];
    puffGoods(good, 6, 1.0f);
    playAt(wallHit(good.matter, false).sfx, good.at + Vec3{0, 1, 0}, HAMMER_GAIN, MENDED_PITCH, HAMMER_HEARD_FROM);
}

void Game::soundHammers() {
    const std::vector<Npc>& people = npcs_->npcs();
    hammerBeats_.resize(people.size(), 0);
    for (size_t i = 0; i < people.size(); ++i) {
        const int beats = people[i].posture == NpcPosture::Hammer ? hammerBlows(people[i].postureTime) : 0;
        const bool lands = beats > hammerBeats_[i];
        hammerBeats_[i] = beats;
        if (!lands) continue;
        const Vec3 at = Vec3{people[i].pos.x, people[i].y, people[i].pos.y} + Vec3{std::sin(people[i].yaw), 0.8f, std::cos(people[i].yaw)} * 0.7f;
        playAt(beats % 3 == 0 ? Sfx::HitMetal : Sfx::HitWood, at, HAMMER_GAIN, 1.05f + 0.06f * float(beats % 4), HAMMER_HEARD_FROM);
        for (int k = 0; k < 3 && sparks_.size() < MOST_GOODS_SPARKS; ++k)
            sparks_.push_back({at, Vec3{float(fx_.range(-1, 1)), float(fx_.range(0.4, 1.6)), float(fx_.range(-1, 1))}, 0.4f, 0, 0.03f, {0.5f, 0.42f, 0.32f}, false, 8.0f});
    }
}

/** Collision, picture, shadows and lamps follow what is broken and what stands. */
void Game::applyGoodsChange() {
    goodsRevision_ = goods_.revision();
    for (const StreetGoods::Hit& hit : goods_.hits()) {
        const StreetGood& good = goods_.all()[size_t(hit.good)];
        if (!hit.smashed) continue;
        if (good.prop >= 0) unsettledGoods_.push_back(hit.good);
        else districts_->strike(map_.id, good.structure, districts_->def(map_.id)->structures[size_t(good.structure)].integrity);
    }
    for (const int index : goods_.mended()) {
        const StreetGood& good = goods_.all()[size_t(index)];
        if (good.prop >= 0) unsettledGoods_.push_back(index);
        else districts_->restore(map_.id, good.structure);
    }
    settleGoodsCollision();
    std::vector<int> hidden;
    for (const int index : goods_.broken())
        if (goods_.all()[size_t(index)].prop >= 0) hidden.push_back(goods_.all()[size_t(index)].prop);
    std::sort(hidden.begin(), hidden.end());
    worldStream_.setHidden(std::move(hidden));
    renderer_->invalidateShadows();
    gasLightBroken_.assign(gasLights_.size(), 0);
    for (const int index : goods_.broken())
        for (size_t i = 0; i < gasLights_.size(); ++i) {
            const StreetGood& good = goods_.all()[size_t(index)];
            const Vec3 lamp = gasLights_[i].pos;
            if (length(flat(lamp) - flat(good.at)) < LAMP_OF_GOOD && lamp.y > good.at.y && lamp.y < good.at.y + good.height + 1.0f) gasLightBroken_[i] = 1;
        }
}

/** Puts the piece together again material by material, each dropping into its place. */
void Game::submitAssembled(const std::string& path, const Mat4& place, float work) {
    const UploadedGlb* model = pbrBank_.find(path);
    if (!model || work <= 0 || !camera_.frustum.sphereVisible(place.transformPoint({0, 0, 0}), 6.0f)) return;
    const size_t count = model->parts.size();
    for (size_t k = 0; k < count; ++k) {
        const UploadedSubmesh& sub = model->parts[k];
        const float since = (work - (float(k) + 0.5f) / float(count + 1)) * NpcSim::REPAIR_SECONDS;
        if (sub.mesh.indexCount == 0 || (count > 1 && since < 0)) continue;
        const float lift = PART_DROP * std::max(0.0f, 1.0f - since / PART_DROP_SECONDS);
        PbrDrawItem item;
        item.mesh = item.shadowMesh = sub.mesh;
        item.materialId = sub.materialId;
        item.model = count > 1 ? Mat4::translate({0, lift, 0}) * place : place * Mat4::scale({1, std::max(LONE_PART_LEAST, work), 1});
        item.castsShadow = true;
        renderer_->pbrItems.push_back(item);
    }
}

void Game::submitStreetGoods() {
    if (sim_->run().active) return;
    for (const int index : goods_.broken()) {
        const StreetGood& good = goods_.all()[size_t(index)];
        if (good.prop < 0) continue;
        const AuthoredProp& prop = authoredMap_.scene.props[size_t(good.prop)];
        const Quat turn = Quat::euler(prop.rotEuler.x, prop.rotEuler.y, prop.rotEuler.z);
        const float left = 1.0f - good.work / WRECK_CLEARED_AT, size = std::max(LEAST_WRECK, good.radius);
        if (left > 0)
            submitModel(remainsOf(good.matter).wreck, Mat4::translate(good.at) * Mat4::rotate(turn) * Mat4::scale(Vec3{1, 1, 1} * (size * std::sqrt(left))), size);
        submitAssembled(prop.glb, placeOf(prop), good.work);
    }
    if (crowd_)
        for (const Mat4& hand : crowd_->hammerHands()) submitModel(HAMMER_MODEL, hand * Mat4::translate(PALM) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI * 0.5f)), 1.0f);
}

const StreetGood* Game::brokenMarketGood(size_t structure) const {
    if (structure >= goodOfStructure_.size() || goodOfStructure_[structure] < 0) return nullptr;
    const StreetGood& good = goods_.all()[size_t(goodOfStructure_[structure])];
    return good.whole() || good.work <= 0 ? nullptr : &good;
}

void Game::smashGoodsAround(float metres) {
    constexpr float SMASHES_ANYTHING = 100.0f;
    orderedBlows_.push_back({sim_->player().anim.pos, {0, 1}, metres, PI * 1.1f, SMASHES_ANYTHING});
}

}  // namespace game
