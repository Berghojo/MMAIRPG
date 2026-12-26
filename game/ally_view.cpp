#include "game/ally_view.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>

#include "game/content/characters.hpp"
#include "engine/core/rng.hpp"
#include "game/content/ally_gear.hpp"
#include "game/content/ally_looks.hpp"
#include "game/content/face_rig.hpp"
#include "game/content/materials.hpp"
#include "game/content/model_asset.hpp"
#include "game/sim/enemy_anim.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float CREASE_DEGREES = 40.0f;
constexpr float SNUG_BLEND = 0.05f, HANGING_BLEND = 0.24f, OVER_SKIRT_BLEND = 0.07f;
constexpr float DRAW_METRES = 120.0f;
constexpr float LABEL_METRES = 32.0f, BARK_METRES = 40.0f, MARK_METRES = 60.0f;
constexpr float BARK_SECONDS = 3.2f;
constexpr float HEAD_METRES = 2.05f;
constexpr float FOLLOW_PER_SECOND = 7.0f, CARRY_LIFT = 0.12f;
constexpr float GLOW_STRENGTH = 3.4f;
constexpr float LINEUP_SPACING = 1.55f;
constexpr float FLOAT_BOB = 0.07f, FLOAT_LEAN = 0.05f, PROPELLER_TURNS = 3.2f, DRUM_TURNS = 1.1f;
constexpr float STRIDE = 0.34f, STEP_SECONDS = 0.26f, QUICKEST_STEP = 0.1f, STEP_HEIGHT = 0.17f, LONGEST_REACH = 0.55f, TELEPORT = 2.5f;
constexpr float SINK_SECONDS = 1.6f;
constexpr Vec3 IRON{0.30f, 0.29f, 0.29f}, BRASS{0.72f, 0.54f, 0.25f}, LAMP{1.0f, 0.72f, 0.36f};
constexpr Vec3 PROPELLER_PIVOT{0.68f, 1.12f, -0.06f}, DRUM_PIVOT{0, 1.1f, 0.2f}, RING_PIVOT{0, 0.72f, 0}, BELL_PIVOT{0.2f, 1.09f, 0.3f};
constexpr float FLOATER_MIDDLE = 1.4f;
constexpr Vec3 HIP{0.47f, 0.84f, 0.42f}, ANKLE{0.82f, 0.22f, 0.74f};
constexpr std::array<const char*, 4> CORNERS{"fl", "fr", "bl", "br"};
constexpr std::array<Vec2, 4> CORNER_SIGNS{Vec2{1, 1}, Vec2{-1, 1}, Vec2{1, -1}, Vec2{-1, -1}};
constexpr uint32_t IVORY = packColor(244, 232, 200);

Vec3 mirrored(Vec3 v, Vec2 sign) { return {v.x * sign.x, v.y, v.z * sign.y}; }

SlotMaterial painted(Vec3 colour, int type, float roughness, float metallic, int relief, float metres, float depth) {
    SlotMaterial m;
    m.albedo = colour, m.type = type, m.rough = roughness, m.metal = metallic;
    m.relief = relief, m.reliefScale = 1.0f / metres, m.reliefDepth = depth;
    return m;
}

std::array<SlotMaterial, SLOT_COUNT> paletteOf(const AllyPalette& p) {
    std::array<SlotMaterial, SLOT_COUNT> out{};
    out[CLOTH] = painted(srgb(p.cloth), 1, 0.88f, 0, CM_TWILL, 0.09f, 0.6f);
    out[CLOTH2] = painted(srgb(p.enamel), 1, 0.84f, 0, CM_CANVAS, 0.09f, 0.6f);
    out[LEATHER] = painted(srgb(p.dark), 3, 0.55f, 0, CM_LEATHER, 0.1f, 0.6f);
    out[METAL] = painted(srgb(IRON), 2, 0.4f, 1, CM_HAMMERED, 0.22f, 0.6f);
    out[TRIM] = painted(srgb(BRASS), 2, 0.3f, 1, CM_HAMMERED, 0.22f, 0.4f);
    out[GLOW] = painted(srgb(LAMP), 0, 0.3f, 0, -1, 1, 0);
    out[GLOW].emissive = GLOW_STRENGTH;
    return out;
}

SlotMaterial enamelOf(Vec3 colour) { return painted(srgb(colour), 0, 0.36f, 0, -1, 1, 0); }

constexpr int ENAMEL_SLOT = SKIN, SECOND_ENAMEL_SLOT = EYES, STRAP_SLOT = HAIR;

int drawnSlot(int slot) { return resolveSlot(slot, {ENAMEL_SLOT, SECOND_ENAMEL_SLOT, STRAP_SLOT}); }

Mat4 uprightFrame(Vec3 at, Vec3 up, Vec3 forward) {
    const Vec3 y = normalize(up), x = normalize(cross(y, forward)), z = cross(x, y);
    Mat4 m;
    for (int r = 0; r < 3; ++r) m(r, 0) = (&x.x)[r], m(r, 1) = (&y.x)[r], m(r, 2) = (&z.x)[r], m(r, 3) = (&at.x)[r];
    return m;
}

Vec3 column(const Mat4& m, int c) { return {m(0, c), m(1, c), m(2, c)}; }

Mat4 about(Vec3 pivot, const Quat& turn) { return Mat4::translate(pivot) * Mat4::rotate(turn) * Mat4::translate(pivot * -1.0f); }

float eased(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/** 0 at rest, 1 when a cast is released, falling back afterwards. */
float castSwell(const CharacterState& s) {
    if (s.action != Action::Skill) return 0;
    const SkillAnimTiming t = skillAnimTiming(s.skillAnim);
    return s.actionTime < t.release ? eased(s.actionTime / std::max(0.05f, t.release)) : 1.0f - eased((s.actionTime - t.release) / std::max(0.05f, t.length - t.release));
}

}  // namespace

void AllyView::load(const AllyCatalog& catalog, CivilianKit* civilians, MeshPool& pool) {
    palettes_.clear();
    for (const AllyForce& force : catalog.forces) {
        std::array<SlotMaterial, SLOT_COUNT> palette = paletteOf(force.palette);
        palette[ENAMEL_SLOT] = enamelOf(force.palette.enamel);
        palette[SECOND_ENAMEL_SLOT] = enamelOf(force.palette.cloth);
        palette[STRAP_SLOT] = painted(srgb(force.palette.strap), 3, 0.5f, 0, CM_LEATHER, 0.1f, 0.7f);
        palettes_.push_back(palette);
    }
    const std::vector<std::string> bones = [] {
        std::vector<std::string> names;
        for (const auto& b : humanoidRig().skel.bones()) names.push_back(b.name);
        return names;
    }();
    gear_.assign(catalog.units.size(), {});
    struct Bending {
        size_t unit, piece, lod, slot;
        float blend;
        MeshData mesh;
    };
    std::vector<Bending> bending;
    for (size_t u = 0; u < catalog.units.size(); ++u) {
        for (const AllyGear& g : catalog.units[u].gear) {
            Piece piece;
            piece.hold = g.hold == AllyHold::Fitted && !civilians ? AllyHold::Worn : g.hold;
            piece.place = g.bone;
            if (const auto at = std::find(bones.begin(), bones.end(), g.bone); at != bones.end()) piece.bone = int(at - bones.begin());
            const std::string file = "allies/" + g.model + ".mmm";
            const std::optional<ModelAsset>& asset = cachedModelAsset(file);
            if (!asset) {
                std::printf("[Verbuendete] Modell %s fehlt\n", g.model.c_str());
                continue;
            }
            for (int lod = 0; lod < LODS; ++lod) {
                const size_t from = size_t(std::min(lod, asset->lodCount - 1));
                std::array<hs::Soup, SLOT_COUNT> soups;
                for (const ModelAssetPart& part : asset->parts) soups[size_t(drawnSlot(part.slot))].append(part.lods[from]);
                for (size_t s = 0; s < soups.size(); ++s)
                    if (soups[s].idx.empty()) continue;
                    else if (piece.hold == AllyHold::Fitted) bending.push_back({u, gear_[u].size(), size_t(lod), s, g.bone == "pelvis" ? HANGING_BLEND : SNUG_BLEND, hs::toMesh(soups[s], CREASE_DEGREES)});
                    else piece.lods[size_t(lod)][s] = pool.add(hs::toMesh(soups[s], CREASE_DEGREES));
            }
            gear_[u].push_back(std::move(piece));
        }
    }
    if (bending.empty()) return;
    std::vector<std::unique_ptr<GearFitting>> fittings(catalog.units.size());
    for (const Bending& b : bending) {
        if (fittings[b.unit]) continue;
        const CivilianLook look = allyLook(catalog.units[b.unit], 1);
        fittings[b.unit] = std::make_unique<GearFitting>(civilians->built(look), look);
    }
    JobSystem jobs(std::max(2u, std::thread::hardware_concurrency()));
    jobs.parallelFor(int(bending.size()), 1, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) fittings[bending[size_t(i)].unit]->fit(bending[size_t(i)].mesh, bending[size_t(i)].blend, OVER_SKIRT_BLEND);
    });
    for (const Bending& b : bending) gear_[b.unit][b.piece].lods[b.lod][b.slot] = pool.add(b.mesh);
}

void AllyView::hear(const WorldSim& sim, float dt) {
    dt_ = dt;
    for (Bark& b : barks_) b.age += dt;
    std::erase_if(barks_, [](const Bark& b) { return b.age > BARK_SECONDS; });
    for (const AllyCue& cue : sim.allyCues()) {
        const Actor* a = cue.kind == AllyCue::Bark ? sim.find(cue.ally) : nullptr;
        const AllyUnit* unit = a ? sim.allyUnit(*a) : nullptr;
        if (!unit) continue;
        std::erase_if(barks_, [&](const Bark& b) { return b.ally == cue.ally; });
        barks_.push_back({cue.ally, unit->barks[size_t(cue.index)], 0});
    }
    std::erase_if(figures_, [&](const auto& kv) { return kv.first >= 0 && !sim.find(kv.first); });
}

void AllyView::place(const Piece& piece, int force, const Mat4& model, int lod, int boneBase, std::vector<DynamicInstance>& out) {
    const std::array<SlotMaterial, SLOT_COUNT>& palette = palettes_[size_t(force)];
    const int shadowLod = std::min(lod + 1, LODS - 1);
    for (size_t s = 0; s < SLOT_COUNT; ++s) {
        const MeshHandle& mesh = piece.lods[size_t(lod)][s];
        if (mesh.indexCount == 0) continue;
        const SlotMaterial& m = palette[s];
        DynamicInstance d;
        d.mesh = mesh;
        d.shadowMesh = piece.lods[size_t(shadowLod)][s];
        d.castsShadow = d.shadowMesh.indexCount > 0 && int(s) != GLOW;
        d.model = model;
        d.boneBase = boneBase;
        d.albedo = m.albedo, d.roughness = m.rough, d.metallic = m.metal, d.emissive = m.emissive, d.material = m.type;
        d.surfaceLayer = m.relief, d.surfaceScale = m.reliefScale, d.surfaceDepth = m.reliefDepth;
        d.standing = Standing::Neutral;
        out.push_back(d);
        triangles_ += mesh.indexCount / 3;
    }
}

void AllyView::drawHumanoid(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const CivilianKit& civilians, const Ground& ground, std::vector<Mat4>& bones,
                            std::vector<DynamicInstance>& out) {
    if (!civilians.ready()) return;
    if (!figure.dressed) {
        const CivilianLook look = allyLook(unit, state.seed);
        figure.outfit = civilians.dress(look);
        const std::array<AllyDye, CIVIL_LAYERS> dyes = allyDyes(unit, look);
        for (size_t layer = 0; layer < dyes.size(); ++layer)
            for (size_t c = 0; dyes[layer].set && c < dyes[layer].colours.size(); ++c) figure.outfit.colours[layer][c] = srgb(dyes[layer].colours[c]);
        figure.dressed = true;
    }
    static const HumanoidAnimator animator;
    thread_local Pose pose;
    thread_local std::vector<Mat4> world;
    const CivilianLook& look = figure.outfit.look;
    const bool gripping = std::any_of(unit.gear.begin(), unit.gear.end(), [](const AllyGear& g) { return g.hold == AllyHold::Grip; });
    CharacterState anim = state;
    anim.species = look.identity.species;
    anim.weapon = uint8_t(gripping ? Weapon::Cleaver : Weapon::None);
    if (!gripping && anim.action != Action::Skill) anim.weaponDrawn = 0;
    Mat4 root;
    animator.evaluate(anim, ground, pose, root);
    root = root * Mat4::scale({figure.outfit.height * figure.outfit.girth, figure.outfit.height, figure.outfit.height * figure.outfit.girth});
    const Skeleton& skeleton = civilians.skeleton(look);
    const std::vector<Mat4>& inverse = civilians.inverseBind(look);
    computeWorld(skeleton, pose, root, world);
    const int base = int(bones.size());
    for (size_t b = 0; b < world.size(); ++b) bones.push_back(world[b] * inverse[b]);
    if (const FaceRig& face = civilians.faceRig(look); face.active()) {
        const FaceMood mood = state.action == Action::Death ? FaceMood::Dead : state.action == Action::Hit ? FaceMood::Pain : FaceMood::Calm;
        appendFaceBones(face, livingFace(state.time, state.seed, mood, false), Mat4(bones[size_t(base + face.headBone)]), bones);
    }
    triangles_ += civilians.append(figure.outfit, {base, figure.lod, float(state.seed % 17u)}, out);

    const bool acting = state.action != Action::None;
    figure.follow += ((acting ? 1.0f : 0.0f) - figure.follow) * (1.0f - std::exp(-dt_ * FOLLOW_PER_SECOND));
    const float size = anim.scale * figure.outfit.height;
    for (const Piece& piece : gear_[size_t(index)]) {
        if (piece.bone < 0) {
            if (state.action == Action::Death) continue;
            const float carried = std::min(1.0f, length(state.velocity) / 2.0f) * CARRY_LIFT;
            place(piece, unit.force, Mat4::translate({0, carried, 0}) * Mat4::translate(state.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, state.yaw)) * Mat4::scale({size, size, size}), figure.lod, -1, out);
            continue;
        }
        const Mat4& bone = world[size_t(piece.bone)];
        if (piece.hold == AllyHold::Fitted) {
            place(piece, unit.force, root, figure.lod, base, out);
        } else if (piece.hold == AllyHold::Worn) {
            place(piece, unit.force, bone * inverse[size_t(piece.bone)], figure.lod, -1, out);
        } else if (piece.hold == AllyHold::Grip) {
            place(piece, unit.force, bone, figure.lod, -1, out);
        } else {
            const Mat4 following = bone * inverse[size_t(piece.bone)];
            const Vec3 upright{0, 1, 0}, ahead{std::sin(state.yaw), 0, std::cos(state.yaw)};
            const Vec3 up = upright + (normalize(column(following, 1)) - upright) * figure.follow;
            const Vec3 forward = ahead + (normalize(column(following, 2)) - ahead) * figure.follow;
            place(piece, unit.force, uprightFrame(bone.transformPoint({0, -0.06f, 0}), up, forward) * Mat4::scale({size, size, size}), figure.lod, -1, out);
        }
    }
}

void AllyView::drawFloater(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, std::vector<DynamicInstance>& out) {
    const float cast = castSwell(state), speed = length(state.velocity);
    const float fallen = state.action == Action::Death ? eased(state.actionTime / SINK_SECONDS) : 0.0f;
    const float bob = std::sin(state.time * 1.3f + float(state.seed % 7u)) * FLOAT_BOB * (1 - fallen);
    figure.spin += dt_ * (PROPELLER_TURNS + speed) * 2 * PI * (1 - fallen);
    const Vec2 ahead{std::sin(state.yaw), std::cos(state.yaw)};
    const float forward = state.velocity.x * ahead.x + state.velocity.y * ahead.y;
    const Quat lean = Quat::axisAngle({1, 0, 0}, forward * FLOAT_LEAN - cast * 0.12f + fallen * 0.35f) * Quat::axisAngle({0, 0, 1}, std::sin(state.time * 0.9f) * 0.03f + fallen * 0.25f);
    const Mat4 body = Mat4::translate(state.pos + Vec3{0, bob - fallen * 0.62f * state.scale, 0}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, state.yaw)) * Mat4::scale({state.scale, state.scale, state.scale}) *
                      about({0, FLOATER_MIDDLE, 0}, lean);
    const float swing = std::sin(state.time * 2.1f) * 0.12f + forward * 0.06f;
    for (const Piece& piece : gear_[size_t(index)]) {
        Mat4 local;
        if (piece.place == "propeller_l") local = about(PROPELLER_PIVOT, Quat::axisAngle({0, 0, 1}, figure.spin));
        else if (piece.place == "propeller_r") local = about({-PROPELLER_PIVOT.x, PROPELLER_PIVOT.y, PROPELLER_PIVOT.z}, Quat::axisAngle({0, 0, 1}, -figure.spin));
        else if (piece.place == "drum") local = about(DRUM_PIVOT, Quat::axisAngle({1, 0, 0}, cast * DRUM_TURNS * 2 * PI));
        else if (piece.place == "ring") local = Mat4::translate({0, -0.22f * cast, 0}) * about(RING_PIVOT, Quat::axisAngle({1, 0, 0}, swing));
        else if (piece.place == "bell") local = about(BELL_PIVOT, Quat::axisAngle({0, 0, 1}, std::sin(state.time * 14.0f) * 0.5f * cast + swing));
        place(piece, unit.force, body * local, figure.lod, -1, out);
    }
}

void AllyView::drawCrawler(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const Ground& ground, std::vector<DynamicInstance>& out) {
    const float cast = castSwell(state), size = state.scale;
    const float fallen = state.action == Action::Death ? eased(state.actionTime / SINK_SECONDS) : 0.0f;
    const Mat4 stand = Mat4::translate(state.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, state.yaw)) * Mat4::scale({size, size, size});
    const float stepSeconds = std::clamp(STRIDE * size / std::max(0.1f, length(state.velocity)), QUICKEST_STEP, STEP_SECONDS);
    const Vec3 drift = Vec3{state.velocity.x, 0, state.velocity.y} * (stepSeconds * 1.6f);
    figure.spin += dt_ * (cast * 1.4f + length(state.velocity) * 0.15f) * 2 * PI;
    for (size_t k = 0; k < figure.legs.size(); ++k) {
        Leg& leg = figure.legs[k];
        Vec3 home = stand.transformPoint(mirrored({ANKLE.x, 0, ANKLE.z}, CORNER_SIGNS[k]));
        home.y = ground.height(home.x, home.z, state.pos.y);
        if (!leg.known || length(home - leg.planted) > TELEPORT) leg = {home, home, home, 1, true};
        const Leg& across = figure.legs[k ^ 1u];
        const Leg& behind = figure.legs[k ^ 2u];
        if (leg.step >= 1 && length(home - leg.planted) > STRIDE * size && across.step >= 1 && behind.step >= 1) leg.from = leg.planted, leg.to = home + drift, leg.step = 0;
        if (leg.step < 1) {
            leg.step = std::min(1.0f, leg.step + dt_ / stepSeconds);
            leg.planted = leg.from + (leg.to - leg.from) * eased(leg.step) + Vec3{0, std::sin(leg.step * PI) * STEP_HEIGHT * size, 0};
        }
        const Vec3 lag{leg.planted.x - home.x, 0, leg.planted.z - home.z};
        if (const float reach = length(lag); reach > LONGEST_REACH * size) leg.planted = leg.planted - lag * (1.0f - LONGEST_REACH * size / reach);
    }
    const float breath = std::sin(state.time * 1.7f) * 0.012f;
    const Mat4 body = stand * Mat4::translate({0, breath - 0.12f * cast - 0.42f * fallen, 0}) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, fallen * 0.16f));
    for (const Piece& piece : gear_[size_t(index)]) {
        if (piece.place == "body") {
            place(piece, unit.force, body, figure.lod, -1, out);
            continue;
        }
        if (piece.place == "wheel") {
            place(piece, unit.force, body * Mat4::rotate(Quat::axisAngle({0, 1, 0}, figure.spin)), figure.lod, -1, out);
            continue;
        }
        const size_t k = size_t(std::find_if(CORNERS.begin(), CORNERS.end(), [&](const char* c) { return piece.place.ends_with(c); }) - CORNERS.begin());
        if (k >= CORNERS.size()) continue;
        const Vec3 foot = figure.legs[k].planted, restFoot = mirrored({ANKLE.x, 0, ANKLE.z}, CORNER_SIGNS[k]);
        const Mat4 footFrame = Mat4::translate(foot) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, state.yaw)) * Mat4::scale({size, size, size});
        if (piece.place.starts_with("foot")) {
            place(piece, unit.force, footFrame * Mat4::translate(restFoot * -1.0f), figure.lod, -1, out);
            continue;
        }
        const Vec3 restHip = mirrored(HIP, CORNER_SIGNS[k]), restAnkle = mirrored(ANKLE, CORNER_SIGNS[k]);
        const Vec3 restOut = normalize(Vec3{CORNER_SIGNS[k].x, 0, CORNER_SIGNS[k].y});
        const Vec3 hip = body.transformPoint(restHip), ankle = footFrame.transformPoint({0, ANKLE.y, 0}), outward = normalize(stand.transformDir(restOut));
        const float stretch = length(ankle - hip) / length(restAnkle - restHip);
        place(piece, unit.force, uprightFrame(hip, ankle - hip, outward) * Mat4::scale({size, stretch, size}) * uprightFrame(restHip, restAnkle - restHip, restOut).inverse(), figure.lod, -1, out);
    }
}

void AllyView::drawFigure(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const CivilianKit& civilians, const Ground& ground, std::vector<Mat4>& bones,
                          std::vector<DynamicInstance>& out) {
    switch (unit.body) {
        case AllyBody::Humanoid: return drawHumanoid(unit, index, state, figure, civilians, ground, bones, out);
        case AllyBody::Floater: return drawFloater(unit, index, state, figure, out);
        case AllyBody::Crawler: return drawCrawler(unit, index, state, figure, ground, out);
    }
}

void AllyView::draw(const WorldSim& sim, const CivilianKit& civilians, const Camera& camera, const CharacterLodPolicy& policy, float pixelScale, std::vector<Mat4>& bones,
                    std::vector<DynamicInstance>& out) {
    triangles_ = 0;
    if (gear_.empty()) return;
    for (const Actor& a : sim.actors()) {
        const AllyUnit* unit = sim.allyUnit(a);
        if (!unit) continue;
        const float distance = length(a.anim.pos - camera.eye);
        if (distance > DRAW_METRES || !camera.frustum.sphereVisible(a.anim.pos + Vec3{0, 1.1f * a.anim.scale, 0}, 1.9f * a.anim.scale)) continue;
        Figure& figure = figures_[a.id];
        CharacterState state = a.anim;
        if (state.seed == 0) state.seed = uint32_t(a.id) * 2654435761u;
        figure.lod = characterLod(projectedPixels(1.75f * a.anim.scale, distance, camera.fovY, float(camera.height)) * pixelScale, figure.lod, policy);
        drawFigure(*unit, a.ally.unit, state, figure, civilians, sim.ground(), bones, out);
    }
}

void AllyView::drawLineup(const AllyForce& force, const CivilianKit& civilians, const Ground& ground, Vec3 at, float time, bool casting, std::vector<Mat4>& bones, std::vector<DynamicInstance>& out) {
    const AllyCatalog& catalog = allyCatalog();
    for (int r = 0; r < ALLY_ROLES; ++r) {
        const AllyUnit& unit = *catalog.unit(force.units[size_t(r)]);
        CharacterState state;
        state.pos = at + Vec3{(float(r) - 1.5f) * LINEUP_SPACING, 0, 0};
        state.time = time;
        state.scale = unit.scale;
        state.seed = hashString(unit.id);
        if (casting) {
            const SkillAnim anim = unit.abilities[2].anim;
            state.action = Action::Skill, state.skillAnim = anim;
            state.actionTime = std::fmod(time, skillAnimTiming(anim).length);
        }
        drawFigure(unit, force.units[size_t(r)], state, figures_[-1000 - r], civilians, ground, bones, out);
    }
}

void AllyView::drawLabels(const WorldSim& sim, const Camera& camera, const hud::Kit& K) const {
    const float u = K.u;
    const auto onScreen = [&](Vec3 at, float most, float& x, float& y) { return length(at - camera.eye) < most && camera.worldToScreen(at, x, y); };
    float x = 0, y = 0;
    for (const Actor& a : sim.actors()) {
        if (const AllyAbility* laid = a.alive() ? sim.allyMarkOf(a) : nullptr; laid && onScreen(a.anim.pos + Vec3{0, (HEAD_METRES + 0.35f) * a.anim.scale + a.enemy.lift, 0}, MARK_METRES, x, y)) {
            const float fade = std::clamp(a.mark.left * 1.5f, 0.0f, 1.0f), wing = 11 * u;
            const float beat = 1.5f * u * std::sin(a.anim.time * 5.0f);
            for (int k = 0; k < 2; ++k) {
                const float top = y - 34 * u + beat + float(k) * 8 * u;
                for (int s = 0; s <= 6; ++s) {
                    const float t = float(s) / 6.0f;
                    K.diamond(x - wing * (1 - t), top + wing * 0.62f * t, 5 * u, hud::withAlpha(IVORY, fade), packColor(20, 16, 10, uint8_t(200 * fade)));
                    K.diamond(x + wing * (1 - t), top + wing * 0.62f * t, 5 * u, hud::withAlpha(IVORY, fade), packColor(20, 16, 10, uint8_t(200 * fade)));
                }
            }
            for (int k = 0; k < a.mark.hits; ++k) K.diamond(x + (float(k) - float(a.mark.hits - 1) * 0.5f) * 9 * u, y - 40 * u + beat, 5 * u, hud::withAlpha(IVORY, fade));
            K.text(laid->name, x, y - 46 * u + beat, K.label(11, hud::withAlpha(IVORY, fade)).outlined(hud::withAlpha(hud::INK, fade), std::max(1.0f, 1.2f * u)).at(Align::Center, VAlign::Baseline));
        }
        const AllyUnit* unit = sim.allyUnit(a);
        if (!unit || !a.alive() || !onScreen(a.anim.pos + Vec3{0, HEAD_METRES * a.anim.scale * (unit->body == AllyBody::Floater ? 1.18f : 1.0f), 0}, LABEL_METRES, x, y)) continue;
        const bool champion = unit->role == AllyRole::Champion;
        const float width = (champion ? 78 : 52) * u, share = a.hp / a.maxHp;
        if (champion) K.text(unit->name, x, y - 5 * u, K.label(12, IVORY).at(Align::Center, VAlign::Baseline));
        if (champion || share < 0.99f) {
            hud::BarStyle bar{packColor(196, 208, 168)};
            bar.radius = 1;
            K.bar(x - width / 2, y, width, 4 * u, share, bar, -1, a.fx.shield / a.maxHp);
        }
    }
    for (const Bark& b : barks_) {
        const Actor* a = sim.find(b.ally);
        if (!a || !onScreen(a->anim.pos + Vec3{0, (HEAD_METRES + 0.15f) * a->anim.scale, 0}, BARK_METRES, x, y)) continue;
        const float fade = std::clamp(std::min(b.age * 6.0f, (BARK_SECONDS - b.age) * 2.0f), 0.0f, 1.0f);
        TextStyle style = K.body(14, hud::withAlpha(IVORY, fade));
        style.shadow = 0;
        const float wide = K.measure(b.text, style) + 22 * u, high = 26 * u, left = x - wide / 2, top = y - high - 14 * u;
        K.diamond(x, top + high, 10 * u, hud::withAlpha(packColor(16, 17, 21, 225), fade));
        K.b.shape(left, top, wide, high, ShapeStyle{hud::withAlpha(packColor(16, 17, 21, 225), fade), hud::withAlpha(hud::PANEL_EDGE, fade), high / 2, std::max(1.0f, u), 1, 0.8f});
        K.text(b.text, x, top + high / 2, style.at(Align::Center, VAlign::Middle));
    }
}

}  // namespace game
