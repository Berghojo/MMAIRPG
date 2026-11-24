// Undercity rendering: the buried pump works are baked once into one merged mesh per material (bricks,
// iron, brass, copper, ...), so the whole static dungeon costs a handful of instances per frame. Only
// pieces that need their local coordinates (gauge dials, furnace doors, flames) or change with the run
// state (steam curtain, turbine grate) are separate instances. Material types 5-8 of DYNAMIC_FS:
// 5 sooty brick / stone flags, 6 riveted metal (grating if seed >= 200), 7 glow / steam (seed = sub-mode),
// 8 brass turbine grate. A negative seed marks the buried interior (no sun, dimmer sky light).
#include <algorithm>
#include <cmath>

#include "game/content/materials.hpp"
#include "game/content/meshes.hpp"
#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {

enum Batch { BRICK, IRON, RUST, BRASS, COPPER, RED, GRATE, S_BRICK, S_IRON, S_BRASS, BATCHES };
struct BatchMat {
    Vec3 albedo;
    float rough, metal;
    int type;
    float seed;  // < 0: interior
};
const BatchMat& batchMat(int b) {
    static const BatchMat m[BATCHES] = {
        {srgb(0.46f, 0.25f, 0.17f), 0.85f, 0.0f, 5, -1},   // brick
        {srgb(0.2f, 0.19f, 0.18f), 0.55f, 0.8f, 6, -2},    // cast / wrought iron
        {srgb(0.3f, 0.2f, 0.14f), 0.75f, 0.45f, 6, -3},    // rusty sheet iron
        {srgb(0.78f, 0.58f, 0.3f), 0.32f, 1.0f, 6, -4},    // brass
        {srgb(0.72f, 0.42f, 0.28f), 0.4f, 1.0f, 6, -5},    // copper pipes
        {srgb(0.42f, 0.07f, 0.05f), 0.5f, 0.2f, 6, -6},    // red paint (valve wheels)
        {srgb(0.18f, 0.17f, 0.16f), 0.6f, 0.8f, 6, -201},  // floor grating
        {srgb(0.46f, 0.25f, 0.17f), 0.85f, 0.0f, 5, 1},    // surface: brick base of the headframe
        {srgb(0.2f, 0.19f, 0.18f), 0.55f, 0.8f, 6, 2},     // surface iron
        {srgb(0.78f, 0.58f, 0.3f), 0.32f, 1.0f, 6, 4},     // surface brass
    };
    return m[b];
}

Mat4 boxXf(Vec3 pos, Vec3 size, float yaw) { return Mat4::translate(pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::scale(size); }
/** Cylinder (unit, along +y) laid along the facing (yaw) tilted up by `pitch`. */
Mat4 axisXf(Vec3 start, float yaw, float pitch, float diam, float len) {
    return Mat4::translate(start) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2 - pitch)) *
           Mat4::scale({diam, len, diam});
}
Vec3 facing(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
}  // namespace

void Game::buildDungeonView() {
    const MeshData box = makeBox(), cyl = makeCylinder(0.5f, 1.0f, 14), vault = makeVault(18), gear = makeGear(14), wheel = makeValveWheel();
    const MeshData dome = makeBlob({0.5f, 0.5f, 0.5f}, 1.0f, 12);
    std::array<MeshData, BATCHES> merged;
    const float fy = dungeon_.floorY;
    dungeonStatic_.clear();
    dungeonSurface_.clear();
    dungeonLive_.clear();
    // pieces with their own instance: glow / fx materials need local coordinates
    auto fx = [&](std::vector<DynamicInstance>& out, MeshHandle mesh, const Mat4& m, Vec3 albedo, int sub, float emissive, bool inside = true) {
        DynamicInstance d;
        d.mesh = mesh;
        d.model = m;
        d.albedo = albedo;
        d.roughness = 0.5f;
        d.material = 7;
        d.emissive = emissive;
        d.seed = (float(sub) + 0.5f) * (inside ? -1.0f : 1.0f);
        out.push_back(d);
    };
    const Vec3 phosphor = srgb(0.62f, 1.0f, 0.42f), fire = srgb(1.0f, 0.42f, 0.1f), flame = srgb(1.0f, 0.62f, 0.25f), lamp = srgb(1.0f, 0.8f, 0.5f);
    const Vec3 reactorGlow = srgb(0.45f, 1.0f, 0.3f), shieldGlow = srgb(0.55f, 0.8f, 1.0f), controlGlow = srgb(0.7f, 0.35f, 1.0f),
               arcGlow = srgb(0.8f, 0.9f, 1.0f);
    auto cage = [&](Vec3 p, Vec3 size, float yaw, int metal, bool inside) {
        const Vec3 f = facing(yaw), side{f.z, 0, -f.x};
        merged[size_t(metal)].append(box, boxXf(p, {size.x, 0.12f, size.z}, yaw));                             // floor plate
        merged[size_t(metal)].append(box, boxXf(p + Vec3{0, size.y, 0}, {size.x, 0.14f, size.z}, yaw));       // roof
        for (float sx : {-0.5f, 0.5f})
            for (float sz : {-0.5f, 0.5f}) merged[size_t(metal)].append(box, boxXf(p + side * (sx * size.x) + f * (sz * size.z), {0.12f, size.y, 0.12f}, yaw));
        for (float t = -0.5f; t <= 0.51f; t += 0.1f) {  // bars on the sides and the back, gate bars at the front
            for (float sx : {-0.5f, 0.5f}) merged[size_t(metal)].append(box, boxXf(p + side * (sx * size.x) + f * (t * size.z), {0.035f, size.y, 0.035f}, yaw));
            merged[size_t(metal)].append(box, boxXf(p + side * (t * size.x) - f * (0.5f * size.z), {0.035f, size.y, 0.035f}, yaw));
            if (std::abs(t) > 0.12f) merged[size_t(metal)].append(box, boxXf(p + side * (t * size.x) + f * (0.5f * size.z), {0.03f, size.y * 0.75f, 0.03f}, yaw));
        }
        for (float y : {0.33f, 0.66f}) merged[size_t(metal)].append(box, boxXf(p + Vec3{0, size.y * y, 0}, {size.x + 0.05f, 0.06f, size.z + 0.05f}, yaw));
        fx(inside ? dungeonStatic_ : dungeonSurface_, boxMesh_, boxXf(p + Vec3{0, size.y - 0.32f, 0}, {0.3f, 0.3f, 0.3f}, yaw), lamp, 4, 3.0f, inside);
    };

    for (size_t i = 0; i < dungeon_.props.size(); ++i) {
        const Prop& pr = dungeon_.props[i];
        const Vec3 f = facing(pr.yaw);
        const bool rusty = pr.seed % 3 == 0;
        switch (pr.kind) {
            case PropKind::Floor:
            case PropKind::Wall:
            case PropKind::Ceiling: merged[BRICK].append(box, boxXf(pr.pos, pr.size, pr.yaw)); break;
            case PropKind::Vault: merged[BRICK].append(vault, boxXf(pr.pos, pr.size, pr.yaw)); break;
            case PropKind::Girder: merged[rusty ? RUST : IRON].append(box, boxXf(pr.pos, pr.size, pr.yaw)); break;
            case PropKind::Scrap: {  // a crate and an iron drum
                merged[RUST].append(box, boxXf(pr.pos, pr.size, pr.yaw));
                const Vec3 drum = pr.pos + facing(pr.yaw + 1.6f) * (pr.size.x * 0.5f + 0.4f);
                merged[pr.seed % 2 ? IRON : RUST].append(cyl, boxXf(drum, {0.6f, 0.9f, 0.6f}, 0));
                break;
            }
            case PropKind::Grating: merged[GRATE].append(box, boxXf(pr.pos, pr.size, pr.yaw)); break;
            case PropKind::Rail: {
                const Vec3 along = f;
                merged[IRON].append(box, boxXf(pr.pos + Vec3{0, pr.size.y, 0}, {0.06f, 0.06f, pr.size.z}, pr.yaw));
                merged[IRON].append(box, boxXf(pr.pos + Vec3{0, pr.size.y * 0.5f, 0}, {0.04f, 0.04f, pr.size.z}, pr.yaw));
                for (float t = -0.5f; t <= 0.5f; t += 1.5f / pr.size.z) merged[IRON].append(box, boxXf(pr.pos + along * (t * pr.size.z), {0.05f, pr.size.y, 0.05f}, pr.yaw));
                break;
            }
            case PropKind::Pillar: {
                const float w = pr.size.x, h = pr.size.y;
                merged[IRON].append(box, boxXf(pr.pos, {w * 1.5f, 0.35f, w * 1.5f}, 0));
                merged[IRON].append(cyl, boxXf(pr.pos + Vec3{0, 0.35f, 0}, {w, h - 0.75f, w}, 0));
                for (float y : {1.4f, h * 0.55f}) merged[BRASS].append(cyl, boxXf(pr.pos + Vec3{0, y, 0}, {w * 1.12f, 0.12f, w * 1.12f}, 0));
                merged[IRON].append(box, boxXf(pr.pos + Vec3{0, h - 0.4f, 0}, {w * 1.6f, 0.4f, w * 1.6f}, 0));
                break;
            }
            case PropKind::Pipe:
                merged[pr.size.x > 0.45f || pr.seed % 4 == 0 ? IRON : pr.size.x < 0.25f ? BRASS : COPPER].append(
                    cyl, axisXf(pr.pos, pr.yaw, pr.pitch, pr.size.x, pr.size.z));
                break;
            case PropKind::Valve: merged[RED].append(wheel, boxXf(pr.pos, Vec3{1, 1, 1} * pr.size.x, pr.yaw)); break;
            case PropKind::Gauge: {
                const float dm = pr.size.x;
                merged[BRASS].append(cyl, axisXf(pr.pos - f * 0.1f, pr.yaw, 0, dm, 0.1f));
                fx(dungeonStatic_, cylMesh_, axisXf(pr.pos + f * 0.004f, pr.yaw, 0, dm * 0.84f, 0.01f), phosphor, 1, 1.6f);
                break;
            }
            case PropKind::Boiler: {
                const float d = pr.size.x, h = pr.size.y;
                merged[rusty ? RUST : IRON].append(cyl, boxXf(pr.pos, {d, h * 0.82f, d}, 0));
                merged[rusty ? RUST : IRON].append(dome, boxXf(pr.pos + Vec3{0, h * 0.82f - d * 0.0f, 0}, {d, d * 0.62f, d}, 0));
                for (float y : {0.12f, 0.45f, 0.78f}) merged[BRASS].append(cyl, boxXf(pr.pos + Vec3{0, h * y, 0}, {d * 1.04f, 0.14f, d * 1.04f}, 0));
                // furnace door: iron frame, glowing grate
                merged[IRON].append(box, boxXf(pr.pos + f * (d * 0.47f) + Vec3{0, 0.35f, 0}, {1.15f, 1.0f, 0.2f}, pr.yaw));
                fx(dungeonStatic_, boxMesh_, boxXf(pr.pos + f * (d * 0.47f + 0.1f) + Vec3{0, 0.45f, 0}, {0.85f, 0.7f, 0.04f}, pr.yaw), fire, 2, 5.0f);
                // pressure gauge and a safety valve on the dome
                merged[BRASS].append(cyl, axisXf(pr.pos + f * (d * 0.5f - 0.05f) + Vec3{0, h * 0.62f, 0}, pr.yaw, 0, 0.55f, 0.12f));
                fx(dungeonStatic_, cylMesh_, axisXf(pr.pos + f * (d * 0.5f + 0.075f) + Vec3{0, h * 0.62f, 0}, pr.yaw, 0, 0.46f, 0.01f), phosphor, 1, 1.6f);
                merged[BRASS].append(cyl, boxXf(pr.pos + Vec3{d * 0.25f, h * 0.82f + d * 0.2f, 0}, {0.18f, 0.6f, 0.18f}, 0));
                break;
            }
            case PropKind::Brazier: {
                merged[IRON].append(cyl, boxXf(pr.pos, {pr.size.x * 0.3f, pr.size.y * 0.75f, pr.size.x * 0.3f}, 0));
                merged[IRON].append(box, boxXf(pr.pos, {pr.size.x * 0.8f, 0.1f, pr.size.x * 0.8f}, 0.4f));
                merged[RUST].append(cyl, boxXf(pr.pos + Vec3{0, pr.size.y * 0.75f, 0}, {pr.size.x, pr.size.y * 0.25f, pr.size.x}, 0));
                merged[BRASS].append(cyl, boxXf(pr.pos + Vec3{0, pr.size.y * 0.97f, 0}, {pr.size.x * 1.06f, 0.06f, pr.size.x * 1.06f}, 0));
                fx(dungeonStatic_, obeliskMesh_, boxXf(pr.pos + Vec3{0, pr.size.y * 0.98f, 0}, {pr.size.x * 0.55f, 0.75f, pr.size.x * 0.55f}, 0.7f), flame, 3, 3.5f);
                dungeonLive_.push_back(i);  // embers (and the gas light) every frame
                break;
            }
            case PropKind::Gear: {
                const float d = pr.size.x;
                merged[pr.seed % 2 ? IRON : RUST].append(gear, boxXf(pr.pos, {d, d, pr.size.z}, pr.yaw));
                merged[IRON].append(cyl, axisXf(pr.pos - f * 0.4f, pr.yaw, 0, d * 0.12f, 0.8f + pr.size.z));  // axle
                break;
            }
            case PropKind::LiftCage: cage(pr.pos, pr.size, pr.yaw, BRASS, true); break;
            case PropKind::Lift: {
                // headframe: brick base, four iron legs with cross frames, sheave wheel on top, cage at the bottom
                const float w = pr.size.x, h = pr.size.y;
                const Vec3 side{f.z, 0, -f.x};
                merged[S_BRICK].append(box, boxXf(pr.pos - Vec3{0, 1.0f, 0}, {w + 1.6f, 1.35f, w + 1.6f}, pr.yaw));
                for (float sx : {-0.5f, 0.5f})
                    for (float sz : {-0.5f, 0.5f}) merged[S_IRON].append(box, boxXf(pr.pos + side * (sx * w) + f * (sz * w), {0.3f, h, 0.3f}, pr.yaw));
                for (float y : {h * 0.45f, h * 0.75f, h}) {
                    merged[S_IRON].append(box, boxXf(pr.pos + Vec3{0, y, 0} + f * (0.5f * w), {w + 0.3f, 0.25f, 0.25f}, pr.yaw));
                    merged[S_IRON].append(box, boxXf(pr.pos + Vec3{0, y, 0} - f * (0.5f * w), {w + 0.3f, 0.25f, 0.25f}, pr.yaw));
                    merged[S_IRON].append(box, boxXf(pr.pos + Vec3{0, y, 0} + side * (0.5f * w), {0.25f, 0.25f, w + 0.3f}, pr.yaw));
                    merged[S_IRON].append(box, boxXf(pr.pos + Vec3{0, y, 0} - side * (0.5f * w), {0.25f, 0.25f, w + 0.3f}, pr.yaw));
                }
                merged[S_IRON].append(gear, boxXf(pr.pos + Vec3{0, h + 1.2f, 0}, {2.6f, 2.6f, 0.3f}, pr.yaw + PI / 2));
                merged[S_BRASS].append(cyl, axisXf(pr.pos + Vec3{0, h + 1.2f, 0} - side * 0.6f, pr.yaw + PI / 2, 0, 0.2f, 1.2f));
                const Vec2 st = liftStackOffset(pr.yaw);
                merged[S_IRON].append(cyl, axisXf(pr.pos + Vec3{st.x, h - 1.5f, st.y}, 0, PI / 2, 0.35f, 1.8f));  // exhaust stack
                cage(pr.pos + Vec3{0, 0.3f, 0}, {2.8f, 3.2f, 2.6f}, pr.yaw, S_BRASS, false);
                // gauge at the gate
                merged[S_BRASS].append(cyl, axisXf(pr.pos + f * (0.5f * w + 0.1f) + side * 1.0f + Vec3{0, 1.9f, 0}, pr.yaw, 0, 0.5f, 0.1f));
                fx(dungeonSurface_, cylMesh_, axisXf(pr.pos + f * (0.5f * w + 0.205f) + side * 1.0f + Vec3{0, 1.9f, 0}, pr.yaw, 0, 0.42f, 0.01f), phosphor, 1,
                   1.6f, false);
                break;
            }
            case PropKind::Seal:
            case PropKind::FloorSeal:
            case PropKind::PlatformTile: dungeonLive_.push_back(i); break;
            case PropKind::IronWall: merged[rusty ? RUST : IRON].append(box, boxXf(pr.pos, pr.size, pr.yaw)); break;
            case PropKind::ReactorColumn: {
                const float d = pr.size.x, h = pr.size.y;
                merged[IRON].append(cyl, boxXf(pr.pos, {d * 1.25f, 1.2f, d * 1.25f}, 0));
                merged[IRON].append(cyl, boxXf(pr.pos + Vec3{0, h - 1.2f, 0}, {d * 1.25f, 1.2f, d * 1.25f}, 0));
                for (float y = 3.0f; y < h - 1.5f; y += 3.5f) merged[BRASS].append(cyl, boxXf(pr.pos + Vec3{0, y, 0}, {d * 1.08f, 0.18f, d * 1.08f}, 0));
                fx(dungeonStatic_, cylMesh_, boxXf(pr.pos + Vec3{0, 1.2f, 0}, {d, h - 2.4f, d}, 0), reactorGlow, 1, 3.0f);
                break;
            }
            case PropKind::ToxicPool: fx(dungeonStatic_, boxMesh_, boxXf(pr.pos, pr.size, pr.yaw), reactorGlow, 1, 0.6f); break;
            case PropKind::Track: {
                const Vec3 side{f.z, 0, -f.x};
                for (float s : {-0.5f, 0.5f}) merged[IRON].append(box, boxXf(pr.pos + side * (s * pr.size.x), {0.12f, pr.size.y, pr.size.z}, pr.yaw));
                for (float t = -0.5f; t <= 0.5f; t += 1.2f / pr.size.z)
                    merged[RUST].append(box, boxXf(pr.pos + f * (t * pr.size.z), {pr.size.x + 0.5f, 0.08f, 0.3f}, pr.yaw));
                break;
            }
            case PropKind::Gallery: {
                const float radius = pr.size.x, depth = pr.size.z;
                constexpr int GALLERY_PIECES = 32;
                const float chord = 2.0f * PI * radius / float(GALLERY_PIECES);
                for (int k = 0; k < GALLERY_PIECES; ++k) {
                    const float a = 2.0f * PI * float(k) / float(GALLERY_PIECES);
                    const Vec3 dir = facing(a);
                    merged[GRATE].append(box, boxXf(pr.pos + dir * (radius - 0.5f * depth), {chord + 0.1f, pr.size.y, depth}, a));
                    merged[IRON].append(box, boxXf(pr.pos + dir * (radius - depth) + Vec3{0, 1.0f, 0}, {chord, 0.06f, 0.06f}, a));
                    merged[IRON].append(box, boxXf(pr.pos + dir * (radius - depth), {0.06f, 1.0f, 0.06f}, a));
                }
                break;
            }
            case PropKind::GasLamp:
                merged[BRASS].append(box, boxXf(pr.pos - f * 0.1f, {pr.size.x, 0.08f, pr.size.z}, pr.yaw));
                fx(dungeonStatic_, boxMesh_, boxXf(pr.pos, {pr.size.x * 0.6f, pr.size.y, pr.size.z * 0.6f}, pr.yaw), lamp, 4, 3.0f);
                break;
            case PropKind::CoolantValve:
                merged[GRATE].append(cyl, boxXf(pr.pos, {pr.size.x, 0.15f, pr.size.z}, 0));
                merged[IRON].append(cyl, boxXf(pr.pos, {0.3f, pr.size.y, 0.3f}, 0));
                merged[RED].append(wheel, boxXf(pr.pos + Vec3{0, pr.size.y, 0}, Vec3{0.9f, 0.9f, 0.9f}, pr.yaw));
                break;
            case PropKind::ShieldZone:
                merged[BRASS].append(cyl, boxXf(pr.pos, {pr.size.x, 0.12f, pr.size.z}, 0));
                fx(dungeonStatic_, cylMesh_, boxXf(pr.pos + Vec3{0, 0.12f, 0}, {pr.size.x * 0.95f, 0.02f, pr.size.z * 0.95f}, 0), shieldGlow, 1, 0.8f);
                break;
            case PropKind::PurgeVent:
                merged[GRATE].append(cyl, boxXf(pr.pos, pr.size, 0));
                merged[BRASS].append(cyl, boxXf(pr.pos, {pr.size.x * 1.1f, 0.1f, pr.size.z * 1.1f}, 0));
                break;
            case PropKind::ControlRing:
                fx(dungeonStatic_, cylMesh_, boxXf(pr.pos + Vec3{0, 0.01f, 0}, pr.size, 0), controlGlow, 1, 1.2f);
                break;
            case PropKind::ArcPylon: {
                const float d = pr.size.x, h = pr.size.y;
                merged[IRON].append(cyl, boxXf(pr.pos, {d, h, d}, 0));
                for (float y = 1.0f; y < h; y += 1.2f) merged[COPPER].append(cyl, boxXf(pr.pos + Vec3{0, y, 0}, {d * 1.6f, 0.15f, d * 1.6f}, 0));
                fx(dungeonStatic_, cylMesh_, boxXf(pr.pos + Vec3{0, h, 0}, {d * 1.2f, d * 1.2f, d * 1.2f}, 0), arcGlow, 1, 4.0f);
                break;
            }
        }
    }
    for (int b = 0; b < BATCHES; ++b) {
        MeshData& m = merged[size_t(b)];
        if (m.indices.empty()) continue;
        // u = height above the floor (soot, wet streaks): the buried floor inside, the ground at the headframe outside
        const BatchMat& bm = batchMat(b);
        const float base = bm.seed < 0 ? fy : hf_.height(dungeon_.portal.x, dungeon_.portal.y);
        for (MeshVertex& v : m.vertices) v.u = v.py - base;
        DynamicInstance d;
        d.mesh = meshes_->add(m);
        d.albedo = bm.albedo;
        d.roughness = bm.rough;
        d.metallic = bm.metal;
        d.material = bm.type;
        d.seed = bm.seed;
        (bm.seed < 0 ? dungeonStatic_ : dungeonSurface_).push_back(d);
    }
}

void Game::addDungeon(const Vec3& cam) {
    const InstanceRun& run = sim_->run();
    auto near = [&](Vec3 p, float r) { return length(Vec2{p.x - cam.x, p.z - cam.z}) < r; };
    if (!run.active) {  // only the lift headframe is above ground
        const Vec3 lift{dungeon_.portal.x, 0, dungeon_.portal.y};
        if (near(lift, 400.0f)) dynamic_.insert(dynamic_.end(), dungeonSurface_.begin(), dungeonSurface_.end());
        if (near(lift, 50.0f) && fx_.chance(0.4)) {  // steam from the exhaust stack
            const Vec2 st = liftStackOffset(dungeon_.portalYaw);
            const Vec3 top{lift.x + st.x, sim_->ground().height(lift.x, lift.z) + 8.9f, lift.z + st.y};
            sparks_.push_back({top, {float(fx_.range(-0.2, 0.2)), float(fx_.range(1.0, 1.8)), float(fx_.range(-0.2, 0.2))}, float(fx_.range(1.5, 2.6)), 0,
                               0.35f, {0.75f, 0.75f, 0.74f}, false, -0.2f});
        }
        renderer_->markers.clear();
        return;
    }
    dynamic_.insert(dynamic_.end(), dungeonStatic_.begin(), dungeonStatic_.end());
    // the halls' gas lamps and furnace glow are lit regardless of the time of day -> dynamic lights
    for (const DungeonLight& l : dungeon_.lights)
        if (l.inside && near(l.pos, 90.0f)) renderer_->dynamicLights.push_back({l.pos, l.radius, l.colour, 0.2f});
    for (size_t i : dungeonLive_) {
        const Prop& pr = dungeon_.props[i];
        const float seed = -(float(pr.seed % 97) + 1.0f);
        switch (pr.kind) {
            case PropKind::Brazier:
                if (near(pr.pos, 150))  // the fire basket lights the hall around it
                    renderer_->dynamicLights.push_back({pr.pos + Vec3{0, pr.size.y + 0.45f, 0}, 9.0f, Vec3{4.2f, 1.9f, 0.55f}, 0.8f});
                if (near(pr.pos, 45) && fx_.chance(0.35))  // embers
                    sparks_.push_back({pr.pos + Vec3{float(fx_.range(-0.3, 0.3)), pr.size.y + 0.15f, float(fx_.range(-0.3, 0.3))},
                                       {float(fx_.range(-0.2, 0.2)), float(fx_.range(0.8, 1.8)), float(fx_.range(-0.2, 0.2))},
                                       float(fx_.range(0.6, 1.4)), 0, 0.03f, {1.0f, 0.42f, 0.1f}, true, -0.3f});
                break;
            case PropKind::Seal:  // scalding steam curtain: hissing while sealed, also while the boss fight runs
                if (run.sealed || (run.bossEngaged && !run.bossDead)) {
                    addProp(boxMesh_, pr.pos, pr.size, pr.yaw, run.sealed ? srgb(0.92f, 0.9f, 0.86f) : srgb(1.0f, 0.75f, 0.5f), 7, run.sealed ? 0.35f : 0.8f,
                            -0.5f);
                    if (near(pr.pos, 40) && fx_.chance(0.6))
                        sparks_.push_back({pr.pos + Vec3{float(fx_.range(-pr.size.x * 0.5, pr.size.x * 0.5)), float(fx_.range(0.1, 1.0)),
                                                         float(fx_.range(-pr.size.z * 0.5, pr.size.z * 0.5))},
                                           {0, float(fx_.range(0.8, 1.6)), 0}, float(fx_.range(1.2, 2.2)), 0, 0.3f, {0.8f, 0.8f, 0.78f}, false, -0.3f});
                }
                break;
            case PropKind::FloorSeal:  // brass turbine grate: the slots glow hot while the boss fight runs
                addProp(cylMesh_, pr.pos + Vec3{0, 0.01f, 0}, pr.size, 0, srgb(0.8f, 0.6f, 0.3f), 8, run.bossEngaged && !run.bossDead ? 0.9f : 0.2f, seed,
                        0.35f, 1.0f);
                break;
            case PropKind::PlatformTile:
                if (pr.tag < 0 || !(run.platformsDown >> pr.tag & 1u))
                    addProp(boxMesh_, pr.pos, pr.size, pr.yaw, srgb(0.18f, 0.17f, 0.16f), 6, 0, seed, 0.6f, 0.8f);
                break;
            default: break;
        }
    }
    // pay chest and the lift back up once the boss is down
    if (run.bossDead) {
        const Vec3 c{dungeon_.bossPos.x, dungeon_.floorY, dungeon_.bossPos.y};
        const Vec3 brass = srgb(0.85f, 0.62f, 0.25f);
        addProp(boxMesh_, c, {1.3f, 0.7f, 0.85f}, 0, srgb(0.2f, 0.19f, 0.18f), 2, 0, 3, 0.5f, 0.8f, CM_BRUSHED, 0.12f);
        addProp(boxMesh_, c + Vec3{0, run.chestOpened ? 0.95f : 0.7f, run.chestOpened ? 0.35f : 0.0f}, {1.36f, 0.22f, 0.9f}, 0, brass, 2, 0, 3, 0.3f, 1,
                CM_HAMMERED, 0.12f);
        if (!run.chestOpened && fx_.chance(0.6))
            sparks_.push_back({c + Vec3{float(fx_.range(-0.6, 0.6)), 0.9f, float(fx_.range(-0.4, 0.4))}, {0, float(fx_.range(0.3, 0.8)), 0},
                               float(fx_.range(0.6, 1.2)), 0, 0.03f, {1.0f, 0.75f, 0.3f}, true, -0.1f});
        if (run.chestOpened)  // the lift light comes on behind the chest
            addProp(boxMesh_, c + Vec3{0, 0.0f, 3.0f}, {2.6f, 3.4f, 0.12f}, 0, srgb(1.0f, 0.8f, 0.5f), 7, 2.0f, -4.5f);
    }
    // telegraphs on the ground: steam white rings, brass cones, hot orange circles
    renderer_->markers.clear();
    for (const Telegraph& t : sim_->telegraphs()) {
        GroundMarker m;
        m.center = {t.center.x, sim_->ground().height(t.center.x, t.center.y), t.center.y};
        m.radius = t.radius;
        m.inner = t.inner;
        m.halfAngle = t.halfAngle;
        m.yaw = t.yaw;
        m.shape = t.shape == Telegraph::Ring ? GroundMarker::Ring : t.shape == Telegraph::Cone ? GroundMarker::Cone : GroundMarker::Circle;
        m.color = t.heal                              ? Vec3{0.25f, 1.6f, 0.5f}
                  : t.from == Faction::Player         ? Vec3{0.35f, 0.9f, 2.2f}  // CLASSES: the party's grenade is steel blue
                  : t.shape == Telegraph::Ring        ? Vec3{2.1f, 0.25f, 0.1f}  // scalding ring: hostile = red/orange; white is decoration only
                  : t.shape == Telegraph::Cone        ? Vec3{2.0f, 0.62f, 0.15f}
                                                      : Vec3{2.2f, 0.55f, 0.12f};
        m.progress = t.progress();
        renderer_->markers.push_back(m);
        // steam builds up where it will erupt
        if (!t.heal && t.shape == Telegraph::Circle && fx_.chance(0.5)) {
            const float a = float(fx_.range(0, 2 * PI)), r = t.radius * std::sqrt(float(fx_.next()));
            sparks_.push_back({m.center + Vec3{std::cos(a) * r, 0.1f, std::sin(a) * r}, {0, float(fx_.range(0.6, 1.4)) * (0.5f + t.progress()), 0},
                               float(fx_.range(0.8, 1.4)), 0, 0.25f + 0.3f * t.progress(), {0.78f, 0.78f, 0.76f}, false, -0.2f});
        }
    }
}

}  // namespace game
