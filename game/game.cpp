#include "game/game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "engine/core/math.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/materials.hpp"
#include "game/content/meshes.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {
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
    startTime_ = t0;
    hf_.seed = opts_.seed;

    // ---- content generation (parallel on the job system)
    const RenderSettings preset = RenderSettings::preset(opts_.quality);
    LoadedTextures tex = loadTextures(preset);  // HIRES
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
    buildCharacterModels();
    boxMesh_ = meshes_->add(makeBox());
    cylMesh_ = meshes_->add(makeCylinder(0.5f, 1.0f, 18));
    obeliskMesh_ = meshes_->add(makeObelisk());
    meshes_->upload();
    // the dungeon of this world: a ruined temple a few hundred metres from the spawn
    dungeon_ = generateDungeon(hf_, {0, 0}, opts_.seed ^ 0x5eedu);
    const Rect clear{dungeon_.bounds.x0 - 4, dungeon_.bounds.z0 - 4, dungeon_.bounds.x1 + 4, dungeon_.bounds.z1 + 4};
    renderer_ = std::make_unique<Renderer>(jobs_, hf_, *meshes_, std::move(tex.terrain), std::move(tex.vegetation), types, placementRules(hf_, clear));
    {  // HIRES: photo-sourced skin detail + relief of the MakeHuman bodies, tileable character relief
        if (tex.skinLayers > 0) renderer_->setSkinDetail(std::move(tex.skin), tex.skinLayers);
        if (tex.skinNormalLayers > 0) renderer_->setSkinNormal(std::move(tex.skinNormal), tex.skinNormalLayers);
        renderer_->setCharacterMaterials(std::move(tex.characters));
    }
    std::printf("%s: Portal bei %.0f, %.0f\n", dungeon_.name.c_str(), double(dungeon_.portal.x), double(dungeon_.portal.y));
    renderer_->settings = preset;
    std::printf("Qualitaet: %s (Renderskalierung %.0f %%, F2 wechselt)\n", qualityName(opts_.quality), double(preset.renderScale) * 100.0);
    std::printf("Inhalte generiert in %.0f ms (%u Worker-Threads)\n",
                std::chrono::duration<double, std::milli>(clock::now() - t0).count(), jobs_.workerCount());

    sim_ = std::make_unique<WorldSim>(hf_, opts_.seed, [this](float x, float z, float r, std::vector<Collider>& out) {
        renderer_->vegetation().colliders(x, z, r, out);
    });
    sim_->setDungeon(&dungeon_);
    const Vec2 spawn = sim_->findSpawn(0, 0);
    // stream vegetation around the spawn before placing actors (needed for collisions)
    renderer_->vegetation().update({spawn.x, 0, spawn.y}, 0);
    sim_->spawnPlayer(opts_.name, spawn);
    camFocus_ = sim_->player().anim.pos;

    batch_ = std::make_unique<SpriteBatch>(renderer_->uiQuad());
    const uint8_t w[4] = {255, 255, 255, 255};
    white_ = std::make_unique<Texture>(1, 1, TexFormat::RGBA8, TexFilter::Nearest, w);

    // looks: slot materials (linear albedo) and body height from each archetype's appearance
    for (int i = 0; i < int(Archetype::Count); ++i) {
        const Appearance look = archetypeAppearance(Archetype(i));
        looks_[size_t(i)] = slotMaterials(look);
        heights_[size_t(i)] = look.heightScale();
    }
}

// ---- HIRES: texture loading. Probes every baked set (headers only), fits them into the preset's VRAM budget by
// dropping top mips, opens them with the mip tail resident and streams the rest (TextureStreamer).
Game::LoadedTextures Game::loadTextures(const RenderSettings& preset) {
    LoadedTextures out;
    streamer_ = std::make_unique<TextureStreamer>(jobs_);
    const GpuMemoryInfo vram = queryGpuMemory();
    const int budgetMB = opts_.textureBudgetMB >= 0 ? opts_.textureBudgetMB : preset.textureBudgetMB;
    const size_t budget = texbudget::effectiveBudget(size_t(budgetMB) << 20, vram.totalKiB);

    // scans (tools/fetch_textures.py) > 4K bake (MM_TEX_ULTRA) > default bake; first match per set wins
    auto probeSet = [&](const char* prefix, int layers, TextureSet& set, std::string& err) {
        if (opts_.assetDir.empty()) return err = "kein Asset-Verzeichnis", false;
        const std::string scan = std::string("scan_") + prefix;
        std::string e;
        return probeMaterialArrays(opts_.assetDir, scan, layers, set, e) || probeMaterialArrays(opts_.assetDir + "/ultra", prefix, layers, set, e) ||
               probeMaterialArrays(opts_.assetDir, prefix, layers, set, err);
    };
    enum { TERRAIN, VEGETATION, CHARACTER, SKIN, SKIN_NORMAL, CITY, SETS };
    std::array<TextureSet, SETS> sets;
    std::array<bool, SETS> found{};
    std::array<std::string, SETS> errors;
    const int priority[SETS] = {3, 2, 3, 4, 4, 1};
    found[TERRAIN] = probeSet("terrain", TERRAIN_LAYERS, sets[TERRAIN], errors[TERRAIN]);
    found[VEGETATION] = probeSet("vegetation", VEGETATION_LAYERS, sets[VEGETATION], errors[VEGETATION]);
    found[CHARACTER] = probeSet("character", CHARACTER_LAYERS, sets[CHARACTER], errors[CHARACTER]);
    found[SKIN] = probeTextureArray(humanAssetDir() + "/skin.dds", false, sets[SKIN], errors[SKIN]);
    found[SKIN_NORMAL] = probeTextureArray(humanAssetDir() + "/skin_normal.dds", true, sets[SKIN_NORMAL], errors[SKIN_NORMAL]);
    found[CITY] = !opts_.assetDir.empty() && probeMaterialArrays(opts_.assetDir, "scan_city", CITY_LAYERS, sets[CITY], errors[CITY]);
    if (!found[TERRAIN] || !found[VEGETATION]) found[TERRAIN] = found[VEGETATION] = false;  // both or neither (one quality level)

    std::vector<texbudget::SetInfo> infos;
    std::vector<int> index;
    for (int i = 0; i < SETS; ++i)
        if (found[size_t(i)]) {
            infos.push_back(sets[size_t(i)].budgetInfo(priority[i]));
            index.push_back(i);
        }
    const std::vector<int> skips = texbudget::chooseSkips(infos, budget);
    std::array<int, SETS> skip{};
    for (size_t k = 0; k < index.size(); ++k) skip[size_t(index[k])] = skips[k];

    auto openSet = [&](int i, MaterialArrays& m) {
        if (!found[size_t(i)]) return false;
        if (openMaterialArrays(*streamer_, sets[size_t(i)], skip[size_t(i)], priority[i], m, errors[size_t(i)])) return true;
        found[size_t(i)] = false;
        return false;
    };
    if (!openSet(TERRAIN, out.terrain) || !openSet(VEGETATION, out.vegetation)) {
        std::printf("Hinweis: keine gebackenen Texturen (%s) - erzeuge Platzhalter zur Laufzeit\n", errors[TERRAIN].c_str());
        out.terrain = uploadMaterialArrays(buildTerrainMaterials(jobs_, 512, opts_.seed));
        out.vegetation = uploadMaterialArrays(buildVegetationMaterials(jobs_, 512, opts_.seed));
    }
    if (!openSet(CHARACTER, out.characters)) {
        std::printf("Hinweis: keine gebackenen Figurenmaterialien (%s) - erzeuge sie zur Laufzeit\n", errors[CHARACTER].c_str());
        out.characters = uploadMaterialArrays(buildCharacterMaterials(jobs_, 256, opts_.seed));
    }
    if (!(found[SKIN] && openTextureArray(*streamer_, sets[SKIN], skip[SKIN], priority[SKIN], out.skin, out.skinLayers, errors[SKIN])))
        std::printf("Hinweis: keine Hautdetails (%s)\n", errors[SKIN].c_str()), out.skinLayers = 0;
    if (!(found[SKIN_NORMAL] && openTextureArray(*streamer_, sets[SKIN_NORMAL], skip[SKIN_NORMAL], priority[SKIN_NORMAL], out.skinNormal,
                                                 out.skinNormalLayers, errors[SKIN_NORMAL])))
        std::printf("Hinweis: kein Hautrelief (%s)\n", errors[SKIN_NORMAL].c_str()), out.skinNormalLayers = 0;
    openSet(CITY, cityTex_);

    const char* names[SETS] = {"Gelaende", "Vegetation", "Figuren", "Haut", "Hautrelief", "Stadt"};
    for (int i = 0; i < SETS; ++i)
        if (found[size_t(i)])
            std::printf("  Texturen %-10s %-22s %4d px (Datei %d px), %6.1f MB\n", names[i], sets[size_t(i)].name.c_str(),
                        sets[size_t(i)].size() >> skip[size_t(i)], sets[size_t(i)].size(),
                        double(texbudget::setBytes(sets[size_t(i)].budgetInfo(0), skip[size_t(i)])) / 1048576.0);
    std::printf("Texturen: %.0f MB VRAM (Budget %.0f MB, %s), davon %.1f MB sofort, %.0f MB werden gestreamt; Anisotropie %.0fx\n",
                double(streamer_->allocatedBytes()) / 1048576.0, double(budget) / 1048576.0,
                vram.totalKiB > 0 ? fmt("GPU %lld MB laut %s", (long long)(vram.totalKiB / 1024), vram.source).c_str() : "GPU-Speicher unbekannt",
                double(streamer_->residentBytes()) / 1048576.0, double(streamer_->queuedBytes()) / 1048576.0, double(materialAnisotropy()));
    return out;
}

void Game::finishTextureStreaming() {
    if (streamer_) streamer_->finish();
}

Archetype Game::archetypeOf(const Actor& a) {
    switch (a.role) {
        case Role::Vanguard: return Archetype::Vanguard;
        case Role::Mender: return Archetype::Mender;
        case Role::Striker: return Archetype::Striker;
        case Role::Hero: return Archetype::Hero;
        default: break;
    }
    return a.kind == EnemyKind::Boss ? Archetype::Boss : a.kind == EnemyKind::Brute ? Archetype::Brute : Archetype::Scrapper;
}

void Game::startDungeon(bool atBoss) {
    Actor& p = sim_->player();
    p.anim.pos = {dungeon_.portal.x, hf_.height(dungeon_.portal.x, dungeon_.portal.y), dungeon_.portal.y};
    sim_->enterInstance();
    if (atBoss) {
        sim_->run().sealed = false;
        sim_->run().trash = sim_->run().trashRequired;
        const Vec2 at = dungeon_.bossPos + Vec2{0, -8.0f};
        float k = 0;
        for (Actor& a : sim_->actors())
            if (a.faction == Faction::Player) {
                a.anim.pos = {at.x + (k - 1.5f) * 1.5f, dungeon_.floorY, at.y - std::abs(k - 1.5f)};
                a.anim.yaw = 0;
                k += 1;
            }
    }
    camFocus_ = sim_->player().anim.pos;
    renderer_->invalidateShadows();
}

Game::~Game() = default;

void Game::buildCharacterModels() {
    // sculpting + simplification takes ~1 s per archetype: build them all in parallel
    std::array<CharacterModel, size_t(Archetype::Count)> built;
    jobs_.parallelFor(int(Archetype::Count), 1, [&](int b, int e) {
        for (int i = b; i < e; ++i) built[size_t(i)] = buildCharacter(Archetype(i));
    });
    for (size_t i = 0; i < built.size(); ++i) {
        for (int lod = 0; lod < CharacterModel::LODS; ++lod)
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const MeshData& md = built[i].lods[size_t(lod)].slots[size_t(s)];
                if (!md.indices.empty()) models_[i].slots[size_t(lod)][size_t(s)] = meshes_->add(md);
            }
        for (const RigidPart& p : built[i].rigid) models_[i].rigid.push_back({p.bone, meshes_->add(p.mesh), p.local, p.slot});
        models_[i].skel = std::move(built[i].skel);
        models_[i].inverseBind = std::move(built[i].inverseBind);
    }
}

void Game::teleport(float x, float z) {
    Actor& p = sim_->player();
    p.anim.pos = {x, sim_->ground().height(x, z), z};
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
    camDist_ = std::clamp(camDist_ - float(in.consumeWheel()) * 0.5f, showcase_ >= 0 ? 0.4f : 2.2f, 10.0f);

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
    pin.interact = in.wasPressed(GLFW_KEY_E);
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

void Game::addCharacter(const Actor& a, const Look& look) {
    static const HumanoidAnimator animator;
    Pose pose;
    Mat4 root;
    CharacterState anim = a.anim;
    anim.scale *= heights_[size_t(archetypeOf(a))];
    animator.evaluate(anim, sim_->ground(), pose, root);
    std::vector<Mat4>& world = boneScratch_;
    const Model& model = models_[size_t(archetypeOf(a))];
    computeWorld(model.skel, pose, root, world);
    // skinning palette
    const auto& inv = model.inverseBind;
    const int boneBase = int(renderer_->bones.size());
    for (size_t i = 0; i < world.size(); ++i) renderer_->bones.push_back(world[i] * inv[i]);
    // detail by screen size: the full mesh close to the camera, lighter ones beyond
    const float lodDist = 9.0f * a.anim.scale * std::max(0.4f, renderer_->settings.vegetationLod);
    const float camDist = length(a.anim.pos - camera_.eye);
    const int lod = camDist < lodDist ? 0 : camDist < lodDist * 2.5f ? 1 : 2;
    const float flash = a.anim.action == Action::Hit && a.anim.actionTime < 0.12f ? 0.4f : 0.0f;  // hit flash
    auto instance = [&](MeshHandle mesh, int slot) {
        const SlotMaterial& s = look[size_t(slot)];
        DynamicInstance d;
        d.mesh = mesh;
        d.albedo = s.albedo;
        d.roughness = s.rough;
        d.metallic = s.metal;
        d.emissive = s.emissive + flash;
        d.material = s.type;
        d.seed = float(a.id % 17);
        d.detailLayer = s.detailLayer;
        d.brows = s.brows;
        d.browColour = s.browColour;
        d.lips = s.lips;
        d.lipColour = s.lipColour;
        d.surfaceLayer = s.relief;
        d.surfaceScale = s.reliefScale;
        d.surfaceDepth = s.reliefDepth;
        return d;
    };
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const MeshHandle& m = model.slots[size_t(lod)][size_t(s)];
        if (m.indexCount == 0) continue;
        DynamicInstance d = instance(m, s);
        d.boneBase = boneBase;
        dynamic_.push_back(d);
    }
    for (const Part& p : model.rigid) {
        DynamicInstance d = instance(p.mesh, p.slot);
        d.model = world[size_t(p.bone)] * p.local;
        d.detailLayer = -1;  // no body UVs
        dynamic_.push_back(d);
    }
}

void Game::addProp(MeshHandle mesh, Vec3 pos, Vec3 size, float yaw, Vec3 albedo, int type, float emissive, float seed, float rough,
                   float metal, int relief, float reliefTile) {
    DynamicInstance d;
    d.mesh = mesh;
    d.model = Mat4::translate(pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::scale(size);
    d.albedo = albedo;
    d.roughness = rough;
    d.metallic = metal;
    d.emissive = emissive;
    d.material = type;
    d.seed = seed;
    d.surfaceLayer = relief;  // tileable character layer (CM_*), sampled triplanar in metres
    d.surfaceScale = 1.0f / reliefTile;
    dynamic_.push_back(d);
}

void Game::addDungeon(const Vec3& cam) {
    const InstanceRun& run = sim_->run();
    const Vec3 stone{0.5f, 0.5f, 0.5f};  // neutral tint of the baked rock layer
    const Vec3 rune = srgb(0.35f, 0.85f, 1.0f);
    auto near = [&](Vec3 p, float r) { return length(Vec2{p.x - cam.x, p.z - cam.z}) < r; };
    for (const Prop& pr : dungeon_.props) {
        if (!near(pr.pos, 200.0f + std::max(pr.size.x, pr.size.z))) continue;
        const float seed = float(pr.seed % 97);
        const float tint = 0.9f + 0.2f * float(pr.seed % 13) / 12.0f;
        switch (pr.kind) {
            case PropKind::Plinth:
            case PropKind::Wall:
            case PropKind::Stairs:
            case PropKind::Broken:
                addProp(boxMesh_, pr.pos, pr.size, pr.yaw, stone * tint, 5, 0, seed);
                break;
            case PropKind::Pillar: {
                const float w = pr.size.x;
                addProp(boxMesh_, pr.pos, {w * 1.35f, 0.45f, w * 1.35f}, 0, stone * tint, 5, 0, seed);  // base
                addProp(cylMesh_, pr.pos + Vec3{0, 0.45f, 0}, {w, pr.size.y - 0.9f, w}, 0, stone * tint, 5, 0, seed);
                if (pr.size.y > 3) addProp(boxMesh_, pr.pos + Vec3{0, pr.size.y - 0.45f, 0}, {w * 1.4f, 0.45f, w * 1.4f}, 0, stone * tint, 5, 0, seed);
                break;
            }
            case PropKind::RuneStone:
                addProp(obeliskMesh_, pr.pos, pr.size, pr.yaw, rune, 6, 3.5f, seed);
                break;
            case PropKind::Brazier: {
                addProp(cylMesh_, pr.pos, {pr.size.x * 0.45f, pr.size.y * 0.7f, pr.size.x * 0.45f}, 0, stone, 5, 0, seed);
                addProp(cylMesh_, pr.pos + Vec3{0, pr.size.y * 0.7f, 0}, {pr.size.x, pr.size.y * 0.3f, pr.size.x}, 0, stone, 5, 0, seed);
                addProp(cylMesh_, pr.pos + Vec3{0, pr.size.y * 0.97f, 0}, {pr.size.x * 0.8f, 0.05f, pr.size.x * 0.8f}, 0, srgb(1.0f, 0.45f, 0.12f), 7,
                        4.0f, seed);
                if (near(pr.pos, 45) && fx_.chance(0.35))  // embers
                    sparks_.push_back({pr.pos + Vec3{float(fx_.range(-0.3, 0.3)), pr.size.y + 0.05f, float(fx_.range(-0.3, 0.3))},
                                       {float(fx_.range(-0.2, 0.2)), float(fx_.range(0.8, 1.8)), float(fx_.range(-0.2, 0.2))},
                                       float(fx_.range(0.6, 1.4)), 0, 0.03f, {1.0f, 0.42f, 0.1f}, true, -0.3f});
                break;
            }
            case PropKind::Portal: {
                // two posts, a lintel and the shimmering veil; the arch faces the open world
                const Vec3 side = Vec3{std::cos(pr.yaw), 0, -std::sin(pr.yaw)};
                for (float sx : {-1.0f, 1.0f})
                    addProp(boxMesh_, pr.pos + side * (sx * (pr.size.x * 0.5f - 0.45f)), {0.9f, pr.size.y, pr.size.z}, pr.yaw, stone, 5, 0, seed);
                addProp(boxMesh_, pr.pos + Vec3{0, pr.size.y, 0}, {pr.size.x + 0.6f, 0.8f, pr.size.z + 0.3f}, pr.yaw, stone, 5, 0, seed);
                addProp(boxMesh_, pr.pos + Vec3{0, 0.3f, 0}, {pr.size.x - 1.8f, pr.size.y - 0.4f, 0.12f}, pr.yaw, srgb(0.45f, 0.6f, 1.0f), 7,
                        run.active ? 0.5f : 1.6f, seed);
                if (!run.active && near(pr.pos, 50) && fx_.chance(0.5))
                    sparks_.push_back({pr.pos + Vec3{float(fx_.range(-1.6, 1.6)), float(fx_.range(0.4, 5.0)), 0}, {0, float(fx_.range(0.1, 0.4)), 0},
                                       float(fx_.range(1.0, 2.0)), 0, 0.04f, {0.4f, 0.75f, 1.0f}, true, -0.05f});
                break;
            }
            case PropKind::Seal:
                if (run.active && (run.sealed || (run.bossEngaged && !run.bossDead)))
                    addProp(boxMesh_, pr.pos, pr.size, pr.yaw, run.sealed ? srgb(1.0f, 0.35f, 0.15f) : srgb(0.7f, 0.3f, 1.0f), 7, 2.2f, seed);
                break;
            case PropKind::RuneCircle:
                addProp(cylMesh_, pr.pos + Vec3{0, 0.01f, 0}, pr.size, 0, rune, 8, run.bossEngaged && !run.bossDead ? 4.0f : 1.6f, seed);
                break;
        }
    }
    // loot chest and the way out once the boss is down
    if (run.active && run.bossDead) {
        const Vec3 c{dungeon_.bossPos.x, dungeon_.floorY, dungeon_.bossPos.y};
        const Vec3 gold = srgb(0.85f, 0.62f, 0.25f);
        addProp(boxMesh_, c, {1.3f, 0.7f, 0.85f}, 0, srgb(0.3f, 0.18f, 0.1f), 3, 0, 3, 0.85f, 0, CM_LEATHER, 0.08f);
        addProp(boxMesh_, c + Vec3{0, run.chestOpened ? 0.95f : 0.7f, run.chestOpened ? 0.35f : 0.0f}, {1.36f, 0.22f, 0.9f}, 0, gold, 2, 0, 3, 0.3f, 1,
                CM_HAMMERED, 0.12f);
        if (!run.chestOpened && fx_.chance(0.6))
            sparks_.push_back({c + Vec3{float(fx_.range(-0.6, 0.6)), 0.9f, float(fx_.range(-0.4, 0.4))}, {0, float(fx_.range(0.3, 0.8)), 0},
                               float(fx_.range(0.6, 1.2)), 0, 0.03f, {1.0f, 0.75f, 0.3f}, true, -0.1f});
        if (run.chestOpened)
            addProp(boxMesh_, c + Vec3{0, 0.0f, 3.0f}, {3.0f, 4.0f, 0.12f}, 0, srgb(0.45f, 0.6f, 1.0f), 7, 2.6f, 5);
    }
    // telegraphs on the ground
    renderer_->markers.clear();
    for (const Telegraph& t : sim_->telegraphs()) {
        GroundMarker m;
        m.center = {t.center.x, sim_->ground().height(t.center.x, t.center.y), t.center.y};
        m.radius = t.radius;
        m.inner = t.inner;
        m.halfAngle = t.halfAngle;
        m.yaw = t.yaw;
        m.shape = t.shape == Telegraph::Ring ? GroundMarker::Ring : t.shape == Telegraph::Cone ? GroundMarker::Cone : GroundMarker::Circle;
        m.color = t.heal ? Vec3{0.25f, 1.6f, 0.5f} : Vec3{2.2f, 0.55f, 0.12f};
        m.progress = t.progress();
        renderer_->markers.push_back(m);
    }
}

void Game::updateCamera(float dt) {
    const Actor& p = sim_->player();
    const bool portrait = showcase_ >= 0 && showcase_ < int(Archetype::Count);  // single figure: centred, head height
    const float tall = portrait ? heights_[size_t(showcase_)] : 1.0f;  // species and height slider
    const Vec3 target = p.anim.pos + Vec3{0, (portrait ? (camDist_ < 1.2f ? 1.72f : 1.62f) : 1.55f) * tall, 0};
    const float k = 1.0f - std::exp(-dt * 12.0f);
    camFocus_ = camFocus_ + (target - camFocus_) * k;
    camDistSmooth_ += (camDist_ - camDistSmooth_) * (1.0f - std::exp(-dt * 8.0f));
    const Vec3 back{std::sin(camYaw_) * std::cos(camPitch_), std::sin(camPitch_), std::cos(camYaw_) * std::cos(camPitch_)};
    const Vec3 right = normalize(cross(back * -1.0f, {0, 1, 0}));
    const Vec3 pivot = camFocus_ + right * (portrait ? 0.0f : 0.45f);  // over-the-shoulder
    // pull in when terrain (or a dungeon wall) blocks the view
    float dist = camDistSmooth_;
    const Ground& ground = sim_->ground();
    const bool inside = sim_->run().active;
    for (float s = 0.3f; s <= 1.0f; s += 0.05f) {
        const Vec3 q = pivot + back * (camDistSmooth_ * s);
        const bool wall = inside && !dungeon_.walkable(q.x, q.z, -0.3f) && q.y < dungeon_.floorY + 4.5f;
        if (wall || ground.height(q.x, q.z) + 0.35f > q.y) {
            dist = std::max(0.8f, camDistSmooth_ * (s - 0.05f));
            break;
        }
    }
    Vec3 eye = pivot + back * dist;
    eye.y = std::max(eye.y, ground.height(eye.x, eye.z) + 0.4f);
    camera_.eye = eye;
    camera_.target = pivot + Vec3{0, -0.1f, 0};
    camera_.fovY = 1.0f;
    camera_.zNear = 0.08f;
}

void Game::render(float dt) {
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    {  // HIRES: stream texture levels (per-frame upload budget), log time to first frame / full residency
        streamer_->update(size_t(std::max(1, renderer_->settings.textureUploadMB)) << 20);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - startTime_).count();
        if (!firstFrameLogged_) {
            firstFrameLogged_ = true;
            std::printf("Erstes Bild nach %.0f ms (Texturen: %zu/%zu Teile gestreamt)\n", ms, streamer_->uploadedChunks(), streamer_->chunkCount());
        }
        if (!residencyLogged_ && streamer_->done()) {
            residencyLogged_ = true;
            std::printf("Texturen vollstaendig nach %.0f ms (%.0f MB)\n", ms, double(streamer_->residentBytes()) / 1048576.0);
        }
    }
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
    renderer_->bones.clear();
    const Vec3 cam = camera_.eye;
    for (const Actor& a : sim_->actors()) {
        if (length(a.anim.pos - cam) > 120 || (showcase_ >= 0 && a.role == Role::Hero)) continue;
        addCharacter(a, lookOf(a));
    }
    if (showcase_ >= 0) {
        const Actor& p = sim_->player();
        const Vec3 right{std::cos(p.anim.yaw), 0, -std::sin(p.anim.yaw)};
        const bool all = showcase_ >= int(Archetype::Count);
        for (int i = 0; i < int(Archetype::Count); ++i) {
            if (!all && i != showcase_) continue;
            Actor a = p;
            a.id = 1000 + i;
            a.role = i <= int(Archetype::Striker) ? std::array{Role::Hero, Role::Vanguard, Role::Mender, Role::Striker}[size_t(i)] : Role::None;
            a.kind = i == int(Archetype::Brute) ? EnemyKind::Brute : i == int(Archetype::Boss) ? EnemyKind::Boss : EnemyKind::Warrior;
            a.anim.scale = 1;
            a.anim.velocity = {};
            a.anim.action = Action::None;
            a.anim.blocking = 0;
            const float x = all ? (float(i) - 3.0f) * 0.95f : 0.0f;
            a.anim.pos = p.anim.pos + right * x;
            a.anim.pos.y = sim_->ground().height(a.anim.pos.x, a.anim.pos.z);
            addCharacter(a, lookOf(a));
        }
    }
    addDungeon(cam);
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
        drawInstanceHud(s, w, h);
        if (focus && !(sim_->run().active && sim_->run().bossEngaged && !sim_->run().bossDead)) {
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

void Game::drawInstanceHud(float s, int w, int h) {
    const InstanceRun& run = sim_->run();
    const Actor& p = sim_->player();
    const UvRect full{0, 0, 1, 1};
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    auto bar = [&](float x, float y, float bw, float bh, float k, uint32_t c, uint32_t back) {
        rect(x - 1, y - 1, bw + 2, bh + 2, packColor(0, 0, 0, 160));
        rect(x, y, bw, bh, back);
        rect(x, y, bw * std::clamp(k, 0.0f, 1.0f), bh, c);
    };
    auto clock = [](float t) { return fmt("%02d:%02d", int(t) / 60, int(t) % 60); };
    const uint32_t text = packColor(235, 228, 210), dim = packColor(170, 165, 150), gold = packColor(240, 190, 90);
    const float cx = float(w) / 2;

    if (!run.active) {
        // waypoint to the portal
        const Vec3 portal{dungeon_.portal.x, sim_->ground().height(dungeon_.portal.x, dungeon_.portal.y) + 6.5f, dungeon_.portal.y};
        const float dist = length(Vec2{portal.x - p.anim.pos.x, portal.z - p.anim.pos.z});
        float sx, sy;
        if (dist > 6 && camera_.worldToScreen(portal, sx, sy)) {
            rect(sx - 3 * s, sy - 3 * s, 6 * s, 6 * s, packColor(110, 190, 255, 220));
            font_.draw(*batch_, fmt("%s · %.0f M", dungeon_.name.c_str(), double(dist)), sx, sy - 12 * s, s, text, Align::Center, packColor(0, 0, 0, 160));
        } else if (dist > 6) {
            font_.draw(*batch_, fmt("%s · %.0f M (HINTER DIR)", dungeon_.name.c_str(), double(dist)), cx, 40 * s, s, dim, Align::Center,
                       packColor(0, 0, 0, 160));
        }
        if (sim_->nearPortal())
            font_.draw(*batch_, fmt("[E] %s BETRETEN · SCHLUESSELSTUFE +%d", dungeon_.name.c_str(), run.keyLevel), cx, float(h) * 0.62f, s, gold,
                       Align::Center, packColor(0, 0, 0, 180));
        return;
    }

    // ---- tracker (top right)
    const float tw = 150 * s, tx = float(w) - tw - 12 * s;
    float ty = 12 * s;
    rect(tx - 6 * s, ty - 5 * s, tw + 12 * s, 70 * s, packColor(8, 10, 14, 170));
    font_.draw(*batch_, fmt("%s +%d", dungeon_.name.c_str(), run.keyLevel - run.keyChange), tx, ty, s, gold);
    ty += 11 * s;
    const bool late = run.elapsed > run.timeLimit;
    font_.draw(*batch_, clock(run.elapsed) + " / " + clock(run.timeLimit), tx, ty, s, late ? packColor(230, 80, 60) : text);
    bar(tx, ty + 9 * s, tw, 2 * s, run.elapsed / run.timeLimit, late ? packColor(200, 60, 40) : packColor(110, 190, 255), packColor(20, 25, 35, 200));
    ty += 15 * s;
    const float trash = std::min(1.0f, float(run.trash) / float(run.trashRequired));
    font_.draw(*batch_, fmt("FEINDE %.0f %%", double(trash) * 100.0), tx, ty, s, trash >= 1 ? packColor(120, 220, 120) : text);
    bar(tx, ty + 9 * s, tw, 2 * s, trash, packColor(200, 150, 70), packColor(30, 25, 15, 200));
    ty += 15 * s;
    font_.draw(*batch_, run.bossDead ? "HRAFNHILD BESIEGT" : run.sealed ? "SIEGEL VERSCHLOSSEN" : "SIEGEL OFFEN · BOSS", tx, ty, s,
               run.bossDead ? packColor(120, 220, 120) : run.sealed ? dim : gold);
    ty += 10 * s;
    font_.draw(*batch_, fmt("TODE %d", run.deaths), tx, ty, s, dim);

    // ---- party frames (left)
    float py = float(h) * 0.38f;
    for (const Actor& a : sim_->actors()) {
        if (a.faction != Faction::Player || !a.instance || a.role == Role::Hero) continue;
        const char* role = a.role == Role::Vanguard ? "VORHUT" : a.role == Role::Mender ? "HEILERIN" : "KLINGE";
        font_.draw(*batch_, fmt("%s · %s", a.name.c_str(), role), 14 * s, py, s, a.alive() ? text : dim);
        bar(14 * s, py + 9 * s, 90 * s, 3 * s, a.hp / a.maxHp, a.role == Role::Mender ? packColor(70, 180, 100) : packColor(170, 40, 34),
            packColor(30, 10, 10, 200));
        py += 19 * s;
    }

    // ---- boss bar
    if (run.bossEngaged && !run.bossDead)
        for (const Actor& a : sim_->actors()) {
            if (a.id != run.bossId) continue;
            const float bw = 240 * s;
            font_.draw(*batch_, a.name, cx, 10 * s, s, packColor(160, 220, 255), Align::Center, packColor(0, 0, 0, 160));
            bar(cx - bw / 2, 21 * s, bw, 5 * s, a.hp / a.maxHp, packColor(150, 30, 40), packColor(25, 8, 10, 220));
            rect(cx - 0.5f * s, 20 * s, 1 * s, 7 * s, packColor(255, 255, 255, 140));  // phase 2 at 50 %
            font_.draw(*batch_, a.phase == 2 ? "PHASE 2" : "", cx + bw / 2 + 6 * s, 20 * s, s, gold);
        }

    // ---- prompts and banners
    if (run.wipeTimer >= 0) font_.draw(*batch_, "GRUPPE BESIEGT", cx, float(h) / 2 - 30 * s, s * 2, packColor(200, 40, 30), Align::Center);
    if (run.completed) {
        const std::string res = fmt("ABGESCHLOSSEN IN %s · %s", clock(run.elapsed).c_str(),
                                    run.inTime ? fmt("SCHLUESSEL +%d", run.keyChange).c_str() : "ZEIT UEBERSCHRITTEN");
        font_.draw(*batch_, res, cx, float(h) * 0.2f, s * 2, run.inTime ? gold : packColor(220, 120, 90), Align::Center, packColor(0, 0, 0, 180));
        if (!run.loot.empty()) font_.draw(*batch_, "BEUTE: " + run.loot, cx, float(h) * 0.2f + 22 * s, s, text, Align::Center, packColor(0, 0, 0, 180));
    }
    if (sim_->nearChest())
        font_.draw(*batch_, run.chestOpened ? "[E] INSTANZ VERLASSEN" : "[E] TRUHE OEFFNEN", cx, float(h) * 0.62f, s, gold, Align::Center,
                   packColor(0, 0, 0, 180));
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
