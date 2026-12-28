#include "game/crowd.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "engine/core/math.hpp"
#include "game/sim/character.hpp"
#include "game/sim/npc_anim.hpp"

namespace game {
using namespace mm;

namespace {
FaceMood townMood(const Npc& n, bool speaking) {
    if (n.activity == NpcActivity::Repair) return FaceMood::Fighting;
    return speaking ? FaceMood::Friendly : FaceMood::Calm;
}
}

Crowd::Crowd(JobSystem& jobs, CivilianKit& civilians, const CharacterLodPolicy& policy) : policy_(policy), civilians_(civilians), jobs_(jobs) {
    cache_.setPolicy(policy);
}

Crowd::~Crowd() {
    if (builder_.joinable()) builder_.join();
}

void Crowd::startBuild() {
    if (started_) return;
    started_ = true;
    for (int v = 0; v < npcLookVariants(NpcRole::Guard); ++v) cache_.add(npcVariantLook(NpcRole::Guard, v));
    // sculpting costs ~1.5 s of CPU per model: build on a separate pool while the rest of the content generates
    builder_ = std::thread([this] {
        // built models persist in ~/.cache/mmairpg, keyed by mesh + format + executable + body asset:
        // a warm start loads them in milliseconds (MMAIRPG_NO_MODEL_CACHE=1 forces a fresh sculpt)
        const char* off = std::getenv("MMAIRPG_NO_MODEL_CACHE");
        if (!off || !*off || *off == '0') cache_.setDiskCache(defaultModelCacheDir(), characterBuildStamp(currentExecutablePath()));
        JobSystem pool(std::max(2u, std::thread::hardware_concurrency() / 2));
        cache_.build(&pool);
    });
}

void Crowd::upload(MeshPool& meshes) {
    startBuild();
    const auto t0 = std::chrono::steady_clock::now();
    if (builder_.joinable()) builder_.join();
    std::printf("Wachen: %zu Modellvarianten (%d aus dem Cache, %d neu modelliert) in %.0f ms (parallel, %.0f ms gewartet)\n",
                cache_.size(), cache_.loaded(), cache_.sculpted(), cache_.buildMs(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    for (size_t i = models_.size(); i < cache_.size(); ++i) {
        const CharacterModel& cm = cache_.model(int(i));
        Model m;
        for (int lod = 0; lod < cm.lodCount; ++lod)
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const MeshData& md = cm.lods[size_t(lod)].slots[size_t(s)];
                if (!md.indices.empty()) m.slots[size_t(lod)][size_t(s)] = meshes.add(md);
            }
        for (const RigidPart& p : cm.rigid) {
            std::array<MeshHandle, CharacterModel::LODS> lods{};
            for (int lod = 0; lod < cm.lodCount; ++lod)
                if (!p.lods[size_t(lod)].indices.empty()) lods[size_t(lod)] = meshes.add(p.lods[size_t(lod)]);
            m.rigid.push_back({p.bone, lods, p.local, p.slot});
        }
        m.skel = cm.skel;
        m.inverseBind = cm.inverseBind;
        m.face = cm.face;
        m.height = cache_.appearance(int(i)).heightScale();
        models_.push_back(std::move(m));
    }
}

bool Crowd::isSpeaking(int npc) const {
    return std::any_of(shown_.begin(), shown_.end(), [&](const Shown& s) { return s.npc == npc && s.age < s.duration * SPEAKING_SHARE; });
}

std::optional<CrowdVoice> Crowd::voiceOf(const NpcSim& sim, int npc) const {
    const std::vector<Npc>& npcs = sim.npcs();
    const auto at = std::find_if(npcs.begin(), npcs.end(), [&](const Npc& n) { return n.id == npc; });
    const size_t place = size_t(at - npcs.begin());
    if (at == npcs.end() || at->hidden || at->role == NpcRole::Urchin || place >= views_.size()) return std::nullopt;
    const View& view = views_[place];
    if (view.species == Species::Automaton) return std::nullopt;
    constexpr int ELDER_FROM = 176;
    return CrowdVoice{view.sex, view.species, view.civilian && view.outfit.look.identity.age >= ELDER_FROM};
}

CivilianLook Crowd::civilianLook(const Npc& n) const {
    static const NPCAppearanceGenerator generator(civilCatalog());
    NpcAppearanceRequest request;
    request.seed = n.seed;
    request.district = district_;
    request.role = n.role;
    request.phase = phase_;
    request.environment = environment_;
    if (n.role == NpcRole::Porter) request.species = Species::Automaton;
    return generator.generate(request);
}

void Crowd::dressCivilian(View& v, const Npc& n) const {
    v.outfit = civilians_.dress(civilianLook(n));
    v.species = v.outfit.look.identity.species;
    v.sex = v.outfit.look.identity.sex;
    v.scale = v.outfit.height * npcBodyScale(n.role);
}

void Crowd::prepare(const NpcSim& sim) {
    if (!ready() || !civilians_.ready()) return;
    const auto& npcs = sim.npcs();
    if (redress_) {
        for (size_t i = 0; i < std::min(views_.size(), npcs.size()); ++i)
            if (views_[i].civilian) dressCivilian(views_[i], npcs[i]);
        redress_ = false;
    }
    for (size_t i = views_.size(); i < npcs.size(); ++i) {
        const Npc& n = npcs[i];
        View v;
        v.civilian = n.role != NpcRole::Guard;
        v.appearance = npcLook(n.role, n.seed);
        v.cls = v.civilian ? ClassId::Schuetze : ClassId::Bollwerk;
        if (v.civilian) {
            dressCivilian(v, n);
        } else {
            v.model = cache_.find(v.appearance);
            v.look = slotMaterials(v.appearance);
            v.sex = v.appearance.s(SL_BUILD) >= 0.5f ? Sex::Female : Sex::Male;
            v.scale = v.appearance.heightScale() * npcBodyScale(n.role);
            v.weapon = uint8_t(v.appearance.weapon());
            v.species = v.appearance.species;
            v.offhand = uint8_t(v.appearance.offhand());
        }
        views_.push_back(std::move(v));
    }
}

void Crowd::setConditions(WorldPhase phase, CivilEnvironment environment) {
    if (phase == phase_ && environment.rain == environment_.rain && environment.night == environment_.night) return;
    phase_ = phase;
    environment_ = environment;
    redress_ = true;
}

void Crowd::restart(MapId district) {
    district_ = district;
    views_.clear();
    shown_.clear();
}

void Crowd::update(const NpcSim& sim, float dt) {
    time_ += dt;
    for (Shown& s : shown_) s.age += dt;
    std::erase_if(shown_, [](const Shown& s) { return s.age > s.duration; });
    for (const NpcBark& b : sim.barks()) {
        std::erase_if(shown_, [&](const Shown& s) { return s.npc == b.npc; });  // one line per speaker
        shown_.push_back({b.npc, b.text, 0, b.duration});
    }
}

const Skeleton& Crowd::skeletonOf(const View& v) const { return v.civilian ? civilians_.skeleton(v.outfit.look) : models_[size_t(v.model)].skel; }

const std::vector<Mat4>& Crowd::inverseBindOf(const View& v) const {
    return v.civilian ? civilians_.inverseBind(v.outfit.look) : models_[size_t(v.model)].inverseBind;
}

const FaceRig& Crowd::faceOf(const View& v) const { return v.civilian ? civilians_.faceRig(v.outfit.look) : models_[size_t(v.model)].face; }

void Crowd::draw(const NpcSim& sim, WorldSim& world, const Camera& cam, float pixelScale, std::vector<Mat4>& bones,
                 std::vector<DynamicInstance>& out, MeshHandle crate) {
    const auto t0 = std::chrono::steady_clock::now();
    ++frame_;
    stats_ = {};
    if (redress_ || views_.size() < sim.npcs().size()) prepare(sim);
    if (views_.size() < sim.npcs().size()) return;
    const auto& npcs = sim.npcs();
    const Ground& ground = world.ground();
    static const HumanoidAnimator animator;
    draws_.clear();
    constexpr float CHARACTER_HEIGHT = 1.75f;
    auto lodOf = [&](View& v, float distance) {
        const float pixels = projectedPixels(CHARACTER_HEIGHT * v.scale, distance, cam.fovY, float(cam.height)) * pixelScale;
        v.lod = characterLod(pixels, v.lod, policy_);
        return v.lod;
    };
    auto pushInstances = [&](size_t i, const Model& m, int boneBase, int lod, const Mat4& root, const Mat4* boneWorld,
                             bool worldIsLocal) {
        const View& v = views_[i];
        auto inst = [&](const MeshHandle& mesh, int slot) {
            const SlotMaterial& s = v.look[size_t(slot)];
            DynamicInstance d;
            d.mesh = mesh;
            d.albedo = s.albedo;
            d.roughness = s.rough;
            d.metallic = s.metal;
            d.emissive = s.emissive;
            d.material = s.type;
            d.standing = Standing::Calm;
            d.seed = float(npcs[i].seed % 17);
            d.detailLayer = s.detailLayer;
            d.hideUnderwear = s.hideUnderwear;
            d.muscleRelief = s.muscleRelief;
            d.brows = s.brows;
            d.browColour = s.browColour;
            d.lips = s.lips;
            d.lipColour = s.lipColour;
            d.pieceColours = s.piece;  // per NPC on the shared variant mesh
            d.pieceMask = s.pieceMask;
            return d;
        };
        const int shadowLod = std::min(lod + 1, CharacterModel::LODS - 1);
        for (int s = 0; s < SLOT_COUNT; ++s) {
            const MeshHandle& mh = m.slots[size_t(lod)][size_t(s)];
            if (mh.indexCount == 0) continue;
            DynamicInstance d = inst(mh, s);
            d.boneBase = boneBase;
            d.shadowMesh = m.slots[size_t(shadowLod)][size_t(s)];
            d.castsShadow = d.shadowMesh.indexCount > 0;
            out.push_back(d);
            stats_.triangles += mh.indexCount / 3;
            ++stats_.instances;
        }
        for (const Part& p : m.rigid) {
            const MeshHandle& mh = p.mesh[size_t(lod)];
            if (mh.indexCount == 0) continue;
            DynamicInstance d = inst(mh, p.slot);
            d.model = (worldIsLocal ? root * boneWorld[p.bone] : boneWorld[p.bone]) * p.local;
            d.detailLayer = -1;
            d.shadowMesh = p.mesh[size_t(shadowLod)];
            d.castsShadow = d.shadowMesh.indexCount > 0;
            out.push_back(d);
            stats_.triangles += mh.indexCount / 3;
            ++stats_.instances;
        }
        ++stats_.perLod[size_t(lod)];
    };

    std::vector<Mat4>& scratch = guardBoneScratch_;
    for (size_t i = 0; i < npcs.size(); ++i) {
        const Npc& n = npcs[i];
        View& v = views_[i];
        if (n.hidden || (!v.civilian && v.model < 0)) continue;
        if (Actor* a = n.actorId && !v.civilian ? world.find(n.actorId) : nullptr) {
            const Model& m = models_[size_t(v.model)];
            a->anim.weapon = v.weapon;  // visual only: the guard's weapon profile and species style in the springs
            a->anim.species = v.species;
            a->anim.offhand = v.offhand;
            const float dist = length(a->anim.pos - cam.eye);
            if (dist > maxDistance || !cam.frustum.sphereVisible(a->anim.pos + Vec3{0, 1, 0}, 1.6f)) {
                ++stats_.culled;
                continue;
            }
            thread_local Pose pose;
            Mat4 root;
            CharacterState anim = a->anim;
            anim.scale *= v.scale;
            animator.evaluate(anim, ground, pose, root);
            computeWorld(m.skel, pose, root, scratch);
            const int base = int(bones.size());
            for (size_t b = 0; b < scratch.size(); ++b) bones.push_back(scratch[b] * m.inverseBind[b]);
            if (m.face.active())
                appendFaceBones(m.face, livingFace(time_, n.seed, a->alive() ? FaceMood::Fighting : FaceMood::Dead, false), bones[size_t(base + m.face.headBone)], bones);
            pushInstances(i, m, base, lodOf(v, dist), root, scratch.data(), false);
            v.evaluatedFrame = -1000;
            ++stats_.drawn, ++stats_.evaluated;
            continue;
        }
        // extrapolate the AI-LOD movement step to this frame
        const float since = std::min(n.sinceMove, 0.12f);
        const Vec2 p2 = n.anchored ? n.pos : n.pos + n.vel * since;
        const Vec3 pos{p2.x, n.y, p2.y};
        const float dist = length(pos - cam.eye);
        if (dist > maxDistance) {
            ++stats_.culled;
            continue;
        }
        const bool visible = cam.frustum.sphereVisible(pos + Vec3{0, 0.9f * v.scale, 0}, 1.3f * v.scale + 0.5f);
        if (!visible && dist > 14) {  // close ones stay for their shadows (frozen)
            ++stats_.culled;
            continue;
        }
        const int every = dist < fullRate ? 1 : dist < halfRate ? 2 : 4;
        const bool evaluate = visible && (v.evaluatedFrame < frame_ - every || (frame_ + int(i)) % every == 0);
        if (!evaluate && v.local.empty()) continue;
        Draw d;
        d.npc = int(i);
        d.pos = pos;
        const float girth = v.civilian ? v.outfit.girth : 1.0f;
        d.root = Mat4::translate(pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, n.yaw)) * Mat4::scale({v.scale * girth, v.scale, v.scale * girth});
        d.boneBase = int(bones.size());
        d.evaluate = evaluate;
        d.lod = lodOf(v, dist);
        bones.resize(bones.size() + skeletonOf(v).size() + faceOf(v).bones());
        draws_.push_back(d);
        ++stats_.drawn;
        if (evaluate) ++stats_.evaluated;
        else ++stats_.frozen;
    }

    // pose evaluation + palettes in parallel (each NPC writes only its own view and bone range)
    auto work = [&](int b, int e) {
        thread_local Pose pose;
        thread_local std::vector<Mat4> mats;
        for (int k = b; k < e; ++k) {
            const Draw& d = draws_[size_t(k)];
            const Npc& n = npcs[size_t(d.npc)];
            View& v = views_[size_t(d.npc)];
            const Skeleton& skel = skeletonOf(v);
            const std::vector<Mat4>& inverse = inverseBindOf(v);
            const FaceRig& rig = faceOf(v);
            if (d.evaluate) {
                NpcPoseInput in;
                const float since = std::min(n.sinceMove, 0.12f);
                in.pos = d.pos;
                in.yaw = n.yaw;
                in.speed = n.speed;
                in.walkPhase = std::fmod(n.walkPhase + n.speed * since / (2.0f * npcStepLength(n.speed)), 1.0f);
                in.headYaw = n.headYaw;
                in.time = time_;
                in.scale = v.scale;
                in.posture = n.posture;
                in.postureTime = n.postureTime;
                in.seed = n.seed;
                in.species = v.species;
                in.ground = d.lod == 0 ? &ground : nullptr;
                Mat4 root;
                evaluateNpcPose(in, pose, root);
                computeWorld(skel, pose, Mat4{}, mats);
                v.bonesLocal = mats;
                v.local.resize(mats.size());
                for (size_t j = 0; j < mats.size(); ++j) v.local[j] = mats[j] * inverse[j];
                if (rig.active()) {
                    const bool speaking = isSpeaking(d.npc);
                    const FacePose face = livingFace(time_, n.seed, townMood(n, speaking), speaking);
                    appendFaceBones(rig, face, Mat4(v.local[size_t(rig.headBone)]), v.local);
                }
                v.evaluatedFrame = frame_;
            }
            for (size_t j = 0; j < v.local.size(); ++j) bones[size_t(d.boneBase) + j] = d.root * v.local[j];
        }
    };
    if (draws_.size() > 48) jobs_.parallelFor(int(draws_.size()), 16, work);
    else work(0, int(draws_.size()));

    hammerHands_.clear();
    for (const Draw& d : draws_) {
        const View& v = views_[size_t(d.npc)];
        const Npc& n = npcs[size_t(d.npc)];
        if (v.civilian) {
            const size_t first = out.size();
            stats_.triangles += civilians_.append(v.outfit, {d.boneBase, d.lod, float(n.seed % 17)}, out);
            stats_.instances += int(out.size() - first);
            ++stats_.perLod[size_t(d.lod)];
        } else {
            pushInstances(size_t(d.npc), models_[size_t(v.model)], d.boneBase, d.lod, d.root, v.bonesLocal.data(), true);
        }
        if (n.posture == NpcPosture::Hammer && v.civilian)
            if (const int hand = skeletonOf(v).find("hand_r"); hand >= 0) hammerHands_.push_back(d.root * v.bonesLocal[size_t(hand)]);
        if (n.loaded && n.posture == NpcPosture::Carry && crate.indexCount) {  // the porter's crate between the hands
            DynamicInstance c;
            c.mesh = crate;
            c.model = d.root * Mat4::translate({0, 0.9f, 0.42f}) * Mat4::scale({0.5f, 0.36f, 0.4f});
            c.albedo = {0.32f, 0.2f, 0.1f};
            c.roughness = 0.8f;
            c.material = 3;
            c.seed = float(n.seed % 13);
            out.push_back(c);
        }
    }
    stats_.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    drawMs_ = drawMs_ * 0.9 + stats_.ms * 0.1;
}

void Crowd::drawPbr(const NpcSim& sim, WorldSim& world, const Camera& cam, float pixelScale, std::vector<Mat4>& bones,
                    std::vector<PbrDrawItem>& out, const PbrAssetBank& bank) {
    const auto t0 = std::chrono::steady_clock::now();
    ++frame_;
    stats_ = {};
    if (views_.size() < sim.npcs().size()) prepare(sim);
    if (views_.size() < sim.npcs().size()) return;
    const auto& npcs = sim.npcs();
    const Ground& ground = world.ground();
    const Skeleton& skel = bank.skeleton();
    const std::vector<Mat4>& invBind = bank.inverseBind();
    static const HumanoidAnimator animator;
    draws_.clear();
    constexpr float CHARACTER_HEIGHT = 1.75f;
    auto lodOf = [&](View& v, float distance) {
        const float pixels = projectedPixels(CHARACTER_HEIGHT * v.scale, distance, cam.fovY, float(cam.height)) * pixelScale;
        v.lod = characterLod(pixels, v.lod, policy_);
        return v.lod;
    };

    std::vector<Mat4>& scratch = guardBoneScratch_;
    for (size_t i = 0; i < npcs.size(); ++i) {
        const Npc& n = npcs[i];
        View& v = views_[i];
        if (n.hidden) continue;
        if (Actor* a = n.actorId ? world.find(n.actorId) : nullptr) {
            a->anim.weapon = v.weapon;
            a->anim.species = v.species;
            a->anim.offhand = v.offhand;
            const float dist = length(a->anim.pos - cam.eye);
            if (dist > maxDistance || !cam.frustum.sphereVisible(a->anim.pos + Vec3{0, 1, 0}, 1.6f)) {
                ++stats_.culled;
                continue;
            }
            thread_local Pose pose;
            Mat4 root;
            CharacterState anim = a->anim;
            anim.scale *= v.scale;
            animator.evaluate(anim, ground, pose, root);
            pose.rotation.resize(skel.size());
            computeWorld(skel, pose, root, scratch);
            const int base = int(bones.size());
            for (size_t b = 0; b < scratch.size(); ++b) bones.push_back(scratch[b] * invBind[b]);
            const int64_t before = stats_.triangles;
            bank.appendCharacterPbr(v.appearance, v.cls, v.sex, base, scratch, anim.weaponDrawn, false, out, &stats_.triangles);
            if (stats_.triangles > before) ++stats_.instances;
            ++stats_.perLod[size_t(lodOf(v, dist))];
            v.evaluatedFrame = -1000;
            ++stats_.drawn, ++stats_.evaluated;
            continue;
        }
        const float since = std::min(n.sinceMove, 0.12f);
        const Vec2 p2 = n.anchored ? n.pos : n.pos + n.vel * since;
        const Vec3 pos{p2.x, n.y, p2.y};
        const float dist = length(pos - cam.eye);
        if (dist > maxDistance) {
            ++stats_.culled;
            continue;
        }
        const bool visible = cam.frustum.sphereVisible(pos + Vec3{0, 0.9f * v.scale, 0}, 1.3f * v.scale + 0.5f);
        if (!visible && dist > 14) {
            ++stats_.culled;
            continue;
        }
        const int every = dist < fullRate ? 1 : dist < halfRate ? 2 : 4;
        const bool evaluate = visible && (v.evaluatedFrame < frame_ - every || (frame_ + int(i)) % every == 0);
        if (!evaluate && v.local.empty()) continue;
        Draw d;
        d.npc = int(i);
        d.pos = pos;
        d.root = Mat4::translate(pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, n.yaw)) * Mat4::scale({v.scale, v.scale, v.scale});
        d.boneBase = int(bones.size());
        d.evaluate = evaluate;
        d.lod = lodOf(v, dist);
        bones.resize(bones.size() + skel.size());
        draws_.push_back(d);
        ++stats_.drawn;
        if (evaluate) ++stats_.evaluated;
        else ++stats_.frozen;
    }

    auto work = [&](int b, int e) {
        thread_local Pose pose;
        thread_local std::vector<Mat4> mats;
        for (int k = b; k < e; ++k) {
            const Draw& d = draws_[size_t(k)];
            const Npc& n = npcs[size_t(d.npc)];
            View& v = views_[size_t(d.npc)];
            if (d.evaluate) {
                NpcPoseInput in;
                const float since = std::min(n.sinceMove, 0.12f);
                in.pos = d.pos;
                in.yaw = n.yaw;
                in.speed = n.speed;
                in.walkPhase = std::fmod(n.walkPhase + n.speed * since / (2.0f * npcStepLength(n.speed)), 1.0f);
                in.headYaw = n.headYaw;
                in.time = time_;
                in.scale = v.scale;
                in.posture = n.posture;
                in.postureTime = n.postureTime;
                in.seed = n.seed;
                in.species = v.species;
                in.ground = d.lod == 0 ? &ground : nullptr;
                Mat4 root;
                evaluateNpcPose(in, pose, root);
                pose.rotation.resize(skel.size());
                computeWorld(skel, pose, Mat4{}, mats);
                v.bonesLocal = mats;
                v.local.resize(mats.size());
                for (size_t j = 0; j < mats.size(); ++j) v.local[j] = mats[j] * invBind[j];
                v.evaluatedFrame = frame_;
            }
            for (size_t j = 0; j < v.local.size(); ++j) bones[size_t(d.boneBase) + j] = d.root * v.local[j];
        }
    };
    if (draws_.size() > 48) jobs_.parallelFor(int(draws_.size()), 16, work);
    else work(0, int(draws_.size()));

    scratch.resize(skel.size());
    for (const Draw& d : draws_) {
        const View& v = views_[size_t(d.npc)];
        for (size_t j = 0; j < skel.size() && j < v.bonesLocal.size(); ++j) scratch[j] = d.root * v.bonesLocal[j];
        const int64_t before = stats_.triangles;
        bank.appendCharacterPbr(v.appearance, v.cls, v.sex, d.boneBase, scratch, 0.0f, true, out, &stats_.triangles);
        if (stats_.triangles > before) ++stats_.instances;
        ++stats_.perLod[size_t(d.lod)];
    }
    stats_.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    drawMs_ = drawMs_ * 0.9 + stats_.ms * 0.1;
}

void Crowd::drawBarks(const NpcSim& sim, const Camera& cam, const hud::Kit& K) const {
    const auto& npcs = sim.npcs();
    for (const Shown& s : shown_) {
        const Npc* n = nullptr;
        for (const Npc& c : npcs)  // ids are indices + 1 in spawn order; fall back to a search
            if (c.id == s.npc) {
                n = &c;
                break;
            }
        if (!n || n->hidden) continue;
        const size_t i = size_t(n - npcs.data());
        const float h = 2.15f * (i < views_.size() ? views_[i].scale : 1.0f);
        const Vec3 head{n->pos.x, n->y + h, n->pos.y};
        const float dist = length(head - cam.eye);
        if (dist > 30) continue;
        float sx, sy;
        if (!cam.worldToScreen(head, sx, sy)) continue;
        const float a = std::clamp(std::min(s.age * 6.0f, (s.duration - s.age) * 2.0f), 0.0f, 1.0f);
        const float k = std::clamp(1.25f - dist / 30.0f, 0.75f, 1.0f);
        K.speechBubble(s.text, sx, sy - 8 * K.u * k, a, k);
    }
}

}  // namespace game
