#include "game/game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "engine/core/math.hpp"
#include "game/content/materials.hpp"
#include "game/content/meshes.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {
enum Slot { SKIN = 0, CLOTH, LEATHER, METAL, EYES, TRIM };

std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}
Vec3 srgb(float r, float g, float b) { return {std::pow(r, 2.2f), std::pow(g, 2.2f), std::pow(b, 2.2f)}; }
}  // namespace

Game::Game(Window& window, GameOptions opts) : window_(window), opts_(std::move(opts)) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    hf_.seed = opts_.seed;

    // ---- content generation (parallel on the job system)
    const RenderSettings preset = RenderSettings::preset(opts_.quality);
    const int skipMips = opts_.textureSkipMips >= 0 ? opts_.textureSkipMips : preset.textureSkipMips;
    MaterialArrays terrainTex, vegTex;
    std::string texError = "kein Asset-Verzeichnis";
    const bool baked = !opts_.assetDir.empty() &&
                       loadMaterialArrays(opts_.assetDir, "terrain", TERRAIN_LAYERS, skipMips, terrainTex, texError) &&
                       loadMaterialArrays(opts_.assetDir, "vegetation", VEGETATION_LAYERS, skipMips, vegTex, texError);
    if (!baked) {
        std::printf("Hinweis: keine gebackenen Texturen (%s) - erzeuge Platzhalter zur Laufzeit\n", texError.c_str());
        terrainTex = uploadMaterialArrays(buildTerrainMaterials(jobs_, 512, opts_.seed));
        vegTex = uploadMaterialArrays(buildVegetationMaterials(jobs_, 512, opts_.seed));
    }
    std::printf("Texturen: %s, %d px, %.1f MB\n", terrainTex.compressed ? "gebacken, BC7/BC5" : "Laufzeit, unkomprimiert", terrainTex.size,
                double(terrainTex.bytes + vegTex.bytes) / (1024.0 * 1024.0));
    const auto vegMeshes = buildVegetationMeshes(opts_.seed);
    meshes_ = std::make_unique<MeshPool>();
    std::vector<VegetationType> types;
    for (const VegetationMeshes& v : vegMeshes) {
        VegetationType t;
        t.lod0 = meshes_->add(v.lod0);
        t.lod1 = meshes_->add(v.lod1);
        t.lodDistance = v.lodDistance;
        t.maxDistance = v.maxDistance;
        t.collisionRadius = v.collisionRadius;
        types.push_back(t);
    }
    buildCharacterParts();
    meshes_->upload();
    renderer_ = std::make_unique<Renderer>(jobs_, hf_, *meshes_, std::move(terrainTex), std::move(vegTex), types, placementRules(hf_));
    renderer_->settings = preset;
    std::printf("Qualitaet: %s (Renderskalierung %.0f %%, F2 wechselt)\n", qualityName(opts_.quality), double(preset.renderScale) * 100.0);
    std::printf("Inhalte generiert in %.0f ms (%u Worker-Threads)\n",
                std::chrono::duration<double, std::milli>(clock::now() - t0).count(), jobs_.workerCount());

    sim_ = std::make_unique<WorldSim>(hf_, opts_.seed, [this](float x, float z, float r, std::vector<Collider>& out) {
        renderer_->vegetation().colliders(x, z, r, out);
    });
    const Vec2 spawn = sim_->findSpawn(0, 0);
    // stream vegetation around the spawn before placing actors (needed for collisions)
    renderer_->vegetation().update({spawn.x, 0, spawn.y}, 0);
    sim_->spawnPlayer(opts_.name, spawn);
    camFocus_ = sim_->player().anim.pos;

    batch_ = std::make_unique<SpriteBatch>(renderer_->uiQuad());
    const uint8_t w[4] = {255, 255, 255, 255};
    white_ = std::make_unique<Texture>(1, 1, TexFormat::RGBA8, TexFilter::Nearest, w);

    // looks (linear albedo)
    hero_.slots[SKIN] = {srgb(0.78f, 0.6f, 0.5f), 0.5f, 0, 0, 4};
    hero_.slots[CLOTH] = {srgb(0.16f, 0.2f, 0.3f), 0.85f, 0, 0, 1};
    hero_.slots[LEATHER] = {srgb(0.3f, 0.2f, 0.13f), 0.6f, 0, 0, 3};
    hero_.slots[METAL] = {srgb(0.78f, 0.78f, 0.8f), 0.28f, 1, 0, 2};
    hero_.slots[EYES] = {srgb(0.1f, 0.08f, 0.06f), 0.3f, 0, 0, 0};
    hero_.slots[TRIM] = {srgb(0.75f, 0.55f, 0.22f), 0.35f, 1, 0, 2};
    draugr_.slots[SKIN] = {srgb(0.32f, 0.33f, 0.28f), 0.8f, 0, 0, 4};
    draugr_.slots[CLOTH] = {srgb(0.18f, 0.16f, 0.13f), 0.95f, 0, 0, 1};
    draugr_.slots[LEATHER] = {srgb(0.16f, 0.12f, 0.09f), 0.8f, 0, 0, 3};
    draugr_.slots[METAL] = {srgb(0.36f, 0.27f, 0.2f), 0.7f, 0.6f, 0, 2};
    draugr_.slots[EYES] = {srgb(0.45f, 0.75f, 1.0f), 0.3f, 0, 7.0f, 0};
    draugr_.slots[TRIM] = {srgb(0.3f, 0.25f, 0.15f), 0.6f, 0.7f, 0, 2};
}

Game::~Game() = default;

void Game::buildCharacterParts() {
    const HumanoidRig& r = humanoidRig();
    MeshPool& p = *meshes_;
    auto add = [&](int bone, const MeshData& m, Mat4 local, int slot) { parts_.push_back({bone, p.add(m), local, slot}); };
    auto T = [](float x, float y, float z) { return Mat4::translate({x, y, z}); };
    const Mat4 up = Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI));  // limb pointing up

    // head + helmet
    add(r.head, makeBlob({0.092f, 0.112f, 0.102f}, 0.95f, 20), T(0, 0.1f, 0.012f), SKIN);
    add(r.head, makeBlob({0.12f, 0.1f, 0.128f}, 0.72f, 20), T(0, 0.155f, -0.005f), METAL);
    add(r.head, makeBlob({0.124f, 0.02f, 0.132f}, 0.6f, 16), T(0, 0.1f, -0.005f), TRIM);
    add(r.head, makeBlob({0.012f, 0.055f, 0.014f}, 0.8f, 8), T(0, 0.085f, 0.122f), METAL);
    for (float sx : {0.034f, -0.034f}) add(r.head, makeBlob({0.013f, 0.009f, 0.006f}, 1.0f, 8), T(sx, 0.105f, 0.104f), EYES);
    add(r.neck, makeLimb(0.05f, 0.055f, 0.1f, 10), up, CLOTH);
    // torso
    add(r.chest, makeBlob({0.19f, 0.2f, 0.125f}, 0.7f, 20), T(0, 0.08f, 0), CLOTH);
    add(r.chest, makeBlob({0.2f, 0.165f, 0.137f}, 0.5f, 20), T(0, 0.1f, 0.012f), METAL);
    add(r.chest, makeBlob({0.205f, 0.02f, 0.14f}, 0.5f, 16), T(0, -0.05f, 0.012f), TRIM);
    add(r.spine, makeBlob({0.165f, 0.13f, 0.112f}, 0.8f, 16), T(0, 0.03f, 0), CLOTH);
    add(r.spine, makeCylinder(0.172f, 0.07f, 20), T(0, -0.11f, 0), LEATHER);
    add(r.spine, makeBlob({0.035f, 0.028f, 0.012f}, 0.6f, 8), T(0, -0.075f, 0.172f), TRIM);
    add(r.pelvis, makeBlob({0.17f, 0.11f, 0.115f}, 0.8f, 16), T(0, -0.03f, 0), CLOTH);
    add(r.pelvis, makeBlob({0.13f, 0.22f, 0.022f}, 0.45f, 12), T(0, -0.22f, 0.105f), CLOTH);
    add(r.pelvis, makeBlob({0.15f, 0.22f, 0.022f}, 0.45f, 12), T(0, -0.22f, -0.11f), CLOTH);
    // arms
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        add(r.upperArm[size_t(s)], makeBlob({0.11f, 0.08f, 0.105f}, 0.7f, 16), T(0.02f * sx, 0.0f, 0), METAL);
        add(r.upperArm[size_t(s)], makeLimb(0.058f, 0.047f, 0.29f), Mat4{}, CLOTH);
        add(r.foreArm[size_t(s)], makeLimb(0.05f, 0.043f, 0.26f), Mat4{}, LEATHER);
        add(r.foreArm[size_t(s)], makeBlob({0.054f, 0.09f, 0.054f}, 0.8f, 12), T(0, -0.15f, 0), METAL);
        add(r.hand[size_t(s)], makeBlob({0.042f, 0.052f, 0.03f}, 0.9f, 12), T(0, -0.05f, 0), LEATHER);
        // legs
        add(r.thigh[size_t(s)], makeLimb(0.088f, 0.062f, 0.44f), Mat4{}, CLOTH);
        add(r.shin[size_t(s)], makeLimb(0.062f, 0.05f, 0.43f), Mat4{}, LEATHER);
        add(r.shin[size_t(s)], makeBlob({0.05f, 0.14f, 0.035f}, 0.6f, 12), T(0, -0.21f, 0.04f), METAL);
        add(r.shin[size_t(s)], makeBlob({0.05f, 0.04f, 0.04f}, 0.8f, 10), T(0, 0.0f, 0.045f), METAL);  // knee cop
        add(r.foot[size_t(s)], makeBlob({0.055f, 0.045f, 0.125f}, 0.7f, 12), T(0, -0.035f, 0.05f), LEATHER);
    }
    // longsword in the right hand (along the hand's +Z)
    const int h = r.hand[1];
    add(h, makeCylinder(0.017f, 0.2f, 10), T(0, -0.06f, -0.12f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2)), LEATHER);
    add(h, makeBlob({0.11f, 0.018f, 0.022f}, 0.6f, 12), T(0, -0.06f, 0.09f), TRIM);
    add(h, makeBlob({0.026f, 0.026f, 0.026f}, 0.9f, 10), T(0, -0.06f, -0.135f), TRIM);
    add(h, makeBlade(0.88f, 0.052f), T(0, -0.06f, 0.1f), METAL);
}

void Game::teleport(float x, float z) {
    Actor& p = sim_->player();
    p.anim.pos = {x, hf_.height(x, z), z};
    camFocus_ = p.anim.pos;
    renderer_->vegetation().update(p.anim.pos, 0);
    renderer_->invalidateShadows();
}

void Game::setTimeOfDay(float hours) { hours_ = hours; }

void Game::setCamera(float yawDeg, float pitchDeg, float distance) {
    camYaw_ = yawDeg * PI / 180;
    camPitch_ = pitchDeg * PI / 180;
    camDist_ = camDistSmooth_ = distance;
}

void Game::update(float dt) {
    Input& in = window_.input();
    if (in.wasPressed(GLFW_KEY_ESCAPE)) {
        if (window_.mouseCaptured()) window_.captureMouse(false);
        else window_.close();
    }
    if (in.mousePressed(GLFW_MOUSE_BUTTON_LEFT) && !window_.mouseCaptured()) {
        window_.captureMouse(true);
        in.endFrame();
        return;
    }
    if (in.wasPressed(GLFW_KEY_F1)) hudVisible_ = !hudVisible_;
    if (in.wasPressed(GLFW_KEY_F3)) profiler_ = !profiler_;
    if (in.wasPressed(GLFW_KEY_F2)) {  // cycle quality presets (textures keep their load-time resolution)
        opts_.quality = Quality((int(opts_.quality) + 1) % 5);
        renderer_->settings = RenderSettings::preset(opts_.quality);
        std::printf("Qualitaet: %s\n", qualityName(opts_.quality));
    }
    RenderSettings& rs = renderer_->settings;
    if (in.wasPressed(GLFW_KEY_1)) rs.shadows = !rs.shadows;
    if (in.wasPressed(GLFW_KEY_2)) rs.ssao = !rs.ssao;
    if (in.wasPressed(GLFW_KEY_3)) rs.bloom = !rs.bloom;
    if (in.wasPressed(GLFW_KEY_4)) rs.fxaa = !rs.fxaa;
    if (in.wasPressed(GLFW_KEY_5)) rs.grass = !rs.grass;
    if (in.wasPressed(GLFW_KEY_6)) rs.vegetation = !rs.vegetation;
    if (in.wasPressed(GLFW_KEY_T)) timeScale_ = timeScale_ == 1 ? 120 : 1;
    hours_ = std::fmod(hours_ + dt * timeScale_ / 60.0f * (24.0f / 40.0f), 24.0f);  // 40 real minutes per day

    // mouse look
    double mdx = 0, mdy = 0;
    in.consumeMouseDelta(mdx, mdy);
    if (window_.mouseCaptured()) {
        camYaw_ -= float(mdx) * 0.0032f;
        camPitch_ = std::clamp(camPitch_ + float(mdy) * 0.0028f, -0.5f, 1.25f);
    }
    if (in.isDown(GLFW_KEY_LEFT)) camYaw_ += dt * 2;
    if (in.isDown(GLFW_KEY_RIGHT)) camYaw_ -= dt * 2;
    camDist_ = std::clamp(camDist_ - float(in.consumeWheel()) * 0.5f, 2.2f, 10.0f);

    // camera-relative movement
    const Vec2 fwd{-std::sin(camYaw_), -std::cos(camYaw_)};
    const Vec2 right{-fwd.y, fwd.x};
    Vec2 mv{0, 0};
    if (in.isDown(GLFW_KEY_W)) mv = mv + fwd;
    if (in.isDown(GLFW_KEY_S)) mv = mv - fwd;
    if (in.isDown(GLFW_KEY_D)) mv = mv + right;
    if (in.isDown(GLFW_KEY_A)) mv = mv - right;
    if (length(mv) > 1) mv = mv * (1.0f / length(mv));
    PlayerInput pin;
    pin.move = mv;
    pin.sprint = in.anyDown(GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT);
    pin.attack = in.mousePressed(GLFW_MOUSE_BUTTON_LEFT) || in.wasPressed(GLFW_KEY_J);
    pin.block = in.mouseDown(GLFW_MOUSE_BUTTON_RIGHT) || in.isDown(GLFW_KEY_K);
    pin.dodge = in.wasPressed(GLFW_KEY_SPACE);
    if (debugCombat_) {
        ++frame_;
        Actor& p = sim_->player();
        for (const Actor& a : sim_->actors()) {
            if (a.faction == Faction::Player || !a.alive()) continue;
            auto& e = const_cast<Actor&>(a);
            if (frame_ < 3) {  // place the first enemies in a half circle in front of the player
                static int k = 0;
                const float ang = p.anim.yaw + float(k++ % 3 - 1) * 0.6f;
                const float d = 2.0f + float(k % 3) * 1.3f;
                e.anim.pos = p.anim.pos + Vec3{std::sin(ang) * d, 0, std::cos(ang) * d};
                e.anim.pos.y = hf_.height(e.anim.pos.x, e.anim.pos.z);
            }
        }
        pin.attack = frame_ % 22 == 5;
    }
    sim_->update(dt, pin);
    spawnEffects();
    in.endFrame();
}

void Game::spawnEffects() {
    for (const CombatEvent& e : sim_->events()) {
        if (e.type == CombatEvent::Swing) continue;
        const bool blocked = e.type == CombatEvent::Blocked;
        const int n = blocked ? 26 : 16;
        for (int i = 0; i < n; ++i) {
            const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)), float(fx_.range(-1, 1))});
            const float sp = float(fx_.range(1.5, blocked ? 6.0 : 3.5));
            if (blocked || i % 2 == 0)  // metal sparks
                sparks_.push_back({e.where, dir * sp, float(fx_.range(0.25, 0.6)), 0, 0.035f, {1.0f, 0.55f, 0.18f}, true, 9.0f});
            else  // dust / bone chips
                sparks_.push_back({e.where, dir * sp * 0.5f, float(fx_.range(0.4, 0.9)), 0, 0.12f, {0.22f, 0.2f, 0.17f}, false, 2.0f});
        }
        const uint32_t col = e.type == CombatEvent::Kill ? packColor(255, 120, 80) : blocked ? packColor(180, 200, 255) : packColor(255, 230, 160);
        texts_.push_back({e.where + Vec3{0, 0.5f, 0}, blocked ? "GEBLOCKT" : fmt("%.0f", e.damage), col, 0});
    }
}

void Game::addCharacter(const Actor& a, const Appearance& look) {
    static const HumanoidAnimator animator;
    Pose pose;
    Mat4 root;
    animator.evaluate(a.anim, sim_->ground(), pose, root);
    std::vector<Mat4> world;
    computeWorld(humanoidRig().skel, pose, root, world);
    for (const Part& p : parts_) {
        const auto& s = look.slots[size_t(p.slot)];
        DynamicInstance d;
        d.mesh = p.mesh;
        d.model = world[size_t(p.bone)] * p.local;
        d.albedo = s.albedo;
        d.roughness = s.rough;
        d.metallic = s.metal;
        d.emissive = s.emissive;
        d.material = s.type;
        d.seed = float(a.id % 17);
        if (a.anim.action == Action::Hit && a.anim.actionTime < 0.12f) d.emissive += 0.4f;  // hit flash
        dynamic_.push_back(d);
    }
}

void Game::updateCamera(float dt) {
    const Actor& p = sim_->player();
    const Vec3 target = p.anim.pos + Vec3{0, 1.55f, 0};
    const float k = 1.0f - std::exp(-dt * 12.0f);
    camFocus_ = camFocus_ + (target - camFocus_) * k;
    camDistSmooth_ += (camDist_ - camDistSmooth_) * (1.0f - std::exp(-dt * 8.0f));
    const Vec3 back{std::sin(camYaw_) * std::cos(camPitch_), std::sin(camPitch_), std::cos(camYaw_) * std::cos(camPitch_)};
    const Vec3 right = normalize(cross(back * -1.0f, {0, 1, 0}));
    const Vec3 pivot = camFocus_ + right * 0.45f;  // over-the-shoulder
    // pull in when terrain blocks the view
    float dist = camDistSmooth_;
    for (float s = 0.3f; s <= 1.0f; s += 0.05f) {
        const Vec3 q = pivot + back * (camDistSmooth_ * s);
        if (hf_.height(q.x, q.z, 6) + 0.35f > q.y) {
            dist = std::max(0.8f, camDistSmooth_ * (s - 0.05f));
            break;
        }
    }
    Vec3 eye = pivot + back * dist;
    eye.y = std::max(eye.y, hf_.height(eye.x, eye.z) + 0.4f);
    camera_.eye = eye;
    camera_.target = pivot + Vec3{0, -0.1f, 0};
    camera_.fovY = 1.0f;
    camera_.zNear = 0.08f;
}

void Game::render(float dt) {
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    {  // real wall-clock frame rate (dt is clamped by the main loop)
        static auto last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const float real = std::chrono::duration<float>(now - last).count();
        last = now;
        if (real > 0) fpsSmooth_ = fpsSmooth_ == 0 ? 1.0f / real : fpsSmooth_ * 0.9f + 0.1f / real;
    }

    // sun position from the time of day
    const float dayAngle = (hours_ - 6.0f) / 24.0f * 2 * PI;  // 6:00 sunrise in the east (+X)
    env_.sunDir = normalize(Vec3{std::cos(dayAngle), std::sin(dayAngle) * 0.92f, 0.38f});
    env_.windDir = normalize(Vec2{0.8f, 0.45f});
    env_.windStrength = 0.9f + 0.4f * std::sin(sim_->player().anim.time * 0.13f);
    env_.cloudCoverage = 0.22f;

    updateCamera(dt);

    // characters
    dynamic_.clear();
    const Vec3 cam = camera_.eye;
    for (const Actor& a : sim_->actors()) {
        if (length(a.anim.pos - cam) > 120) continue;
        addCharacter(a, a.faction == Faction::Player ? hero_ : draugr_);
    }
    // particles
    for (Spark& s : sparks_) {
        s.age += dt;
        s.vel.y -= s.gravity * dt;
        s.vel = s.vel * std::exp(-dt * 1.5f);
        s.pos += s.vel * dt;
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.age >= s.life; });
    particles_.clear();
    for (const Spark& s : sparks_) {
        const float t = s.age / s.life;
        particles_.push_back({s.pos, s.size * (s.additive ? 1.0f : 1.0f + t * 2), s.additive ? s.color * (6.0f * (1 - t)) : s.color,
                              s.additive ? 1.0f : 0.6f * (1 - t), s.additive});
    }

    renderer_->focus = sim_->player().anim.pos;
    renderer_->render(camera_, env_, dt, dynamic_, particles_, w, h);
    drawHud(w, h);
}

void Game::drawHud(int w, int h) {
    for (FloatText& t : texts_) {
        t.age += 1.0f / 60.0f;
        t.pos.y += 0.012f;
    }
    std::erase_if(texts_, [](const FloatText& t) { return t.age > 1.2f; });

    ui_.zoom = 1;
    ui_.x = w / 2.0;
    ui_.y = h / 2.0;
    ui_.prepare(w, h);
    batch_->begin(ui_);
    const UvRect full{0, 0, 1, 1};
    const float s = float(std::max(2, int(std::lround(2 * window_.pixelRatio()))));
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    auto bar = [&](float x, float y, float bw, float bh, float k, uint32_t c, uint32_t back) {
        rect(x - 2, y - 2, bw + 4, bh + 4, packColor(0, 0, 0, 150));
        rect(x, y, bw, bh, back);
        rect(x, y, bw * std::clamp(k, 0.0f, 1.0f), bh, c);
    };

    if (hudVisible_) {
        const Actor& p = sim_->player();
        // health + stamina (bottom left)
        const float bx = 14 * s, by = float(h) - 30 * s;
        bar(bx, by, 110 * s, 5 * s, p.hp / p.maxHp, packColor(170, 32, 28), packColor(40, 10, 10, 200));
        bar(bx, by + 9 * s, 110 * s, 3 * s, p.stamina / p.maxStamina, packColor(70, 160, 70), packColor(10, 30, 10, 200));
        font_.draw(*batch_, p.name, bx, by - 11 * s, s, packColor(235, 225, 200));

        // nearest enemy in front: name + health above the head; boss-style bar at the top
        const Actor* focus = nullptr;
        float best = 1e9f;
        for (const Actor& a : sim_->actors()) {
            if (a.faction == Faction::Player || !a.alive()) continue;
            const Vec3 d = a.anim.pos - p.anim.pos;
            const float dist = length(d);
            if (dist < 14 && dist < best) {
                best = dist;
                focus = &a;
            }
            float sx, sy;
            if (dist < 22 && camera_.worldToScreen(a.anim.pos + Vec3{0, 2.05f, 0}, sx, sy)) {
                const float k = a.hp / a.maxHp;
                if (k < 1) bar(sx - 20 * s, sy, 40 * s, 2 * s, k, packColor(180, 40, 30), packColor(30, 10, 10, 180));
            }
        }
        if (focus) {
            const float bw = 160 * s;
            font_.draw(*batch_, focus->name, float(w) / 2, 12 * s, s, packColor(230, 220, 200), Align::Center);
            bar(float(w) / 2 - bw / 2, 23 * s, bw, 3 * s, focus->hp / focus->maxHp, packColor(170, 32, 28), packColor(30, 8, 8, 200));
        }
        for (const FloatText& t : texts_) {
            float sx, sy;
            if (!camera_.worldToScreen(t.pos, sx, sy)) continue;
            const float a = std::clamp(1.4f - t.age * 1.2f, 0.0f, 1.0f);
            font_.draw(*batch_, t.text, sx, sy, s, (t.color & 0x00ffffffu) | (uint32_t(a * 255) << 24), Align::Center,
                       packColor(0, 0, 0, uint32_t(a * 200)));
        }
        if (!p.alive()) font_.draw(*batch_, "IHR SEID GEFALLEN", float(w) / 2, float(h) / 2 - 20 * s, s * 2, packColor(200, 40, 30), Align::Center);
        if (!window_.mouseCaptured())
            font_.draw(*batch_, "KLICKEN ZUM SPIELEN · WASD LAUFEN · MAUS KAMERA · LMB ANGRIFF · RMB BLOCK · LEERTASTE AUSWEICHEN · SHIFT SPRINT · F3 PROFILER",
                       float(w) / 2, float(h) - 10 * s, std::max(1.0f, s - 1), packColor(230, 225, 210, 200), Align::Center);
    }
    if (profiler_) {
        std::vector<std::string> lines;
        const RenderStats& st = renderer_->stats();
        lines.push_back(fmt("%.0f FPS · %d DRAW CALLS · %d DISPATCHES · %.2f MIO DREIECKE", fpsSmooth_, gpuStats.drawCalls, gpuStats.dispatches,
                            double(gpuStats.triangles) / 1e6));
        lines.push_back(fmt("TERRAIN %zu KNOTEN · VEGETATION %zu INSTANZEN / %zu ZELLEN · %zu DYN", st.terrainNodes, st.vegetationInstances,
                            st.vegetationCells, st.dynamicInstances));
        lines.push_back(fmt("GPU GESAMT %.2f MS", renderer_->gpuTimers().totalMs()));
        for (const auto& r : renderer_->gpuTimers().results()) lines.push_back(fmt("  GPU %-26s %6.2f MS", r.first.c_str(), r.second));
        for (const auto& c : renderer_->cpuProfiler().sections()) lines.push_back(fmt("  CPU %-26s %6.2f MS", c.name.c_str(), c.smoothMs));
        float mw = 0;
        for (const auto& l : lines) mw = std::max(mw, font_.measure(l, s));
        rect(8 * s, 8 * s, mw + 8 * s, float(lines.size()) * 9 * s + 6 * s, packColor(6, 8, 12, 190));
        for (size_t i = 0; i < lines.size(); ++i) font_.draw(*batch_, lines[i], 12 * s, 11 * s + float(i) * 9 * s, s, packColor(220, 230, 220));
    }
    batch_->end();
}

std::string Game::profileReport() const {
    std::string r = fmt("GPU gesamt %.2f ms\n", renderer_->gpuTimers().totalMs());
    for (const auto& p : renderer_->gpuTimers().results()) r += fmt("  GPU %-26s %7.2f ms\n", p.first.c_str(), p.second);
    for (const auto& c : renderer_->cpuProfiler().sections()) r += fmt("  CPU %-26s %7.2f ms\n", c.name.c_str(), c.smoothMs);
    const RenderStats& st = renderer_->stats();
    r += fmt("Draw Calls %d, Dispatches %d, Dreiecke %.2f Mio, Terrain-Knoten %zu, Vegetation %zu Instanzen\n", gpuStats.drawCalls,
             gpuStats.dispatches, double(gpuStats.triangles) / 1e6, st.terrainNodes, st.vegetationInstances);
    return r;
}

}  // namespace game
