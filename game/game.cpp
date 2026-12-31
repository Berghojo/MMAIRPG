#include "game/game.hpp"
#include "game/sim/enemy_motion.hpp"
#include "game/ui/loading_screen.hpp"
#include "game/ui/control_input.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <cstdio>
#include <future>
#include <random>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>

#include "engine/audio/sounds.hpp"  // AUDIO
#include "engine/core/math.hpp"
#include "game/content/movement_trail.hpp"
#include "game/content/clear_view.hpp"
#include "game/content/spark_budget.hpp"
#include "game/content/companion_bodies.hpp"
#include "game/content/current_effects.hpp"
#include "game/content/model_asset.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/buildings.hpp"
#include "game/crowd.hpp"               // NPC
#include "game/minimap.hpp"             // MINIMAP
#include "game/content/ground_cover.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/materials.hpp"
#include "game/content/meshes.hpp"
#include "game/content/weapons.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/character.hpp"
#include "game/ui/controls.hpp"  // MENU

#ifndef MM_FONT_DIR  // set by CMake to the source tree's assets/fonts
#define MM_FONT_DIR "assets/fonts"
#endif
#ifndef MM_AUDIO_DIR  // set by CMake to the source tree's assets/audio
#define MM_AUDIO_DIR "assets/audio"
#endif

namespace game {
using namespace mm;

/** Showcase figures are copies outside the simulation: negative ids (sim ids are positive) name their archetype. */
constexpr int SHOWCASE_ID = -100;
constexpr float PAINTED_SKY_CLOUD_COVERAGE = 0.0f;
constexpr float PAINTED_SUN_SIDE = 0.75f;
constexpr float SUN_ARCH = 0.92f;
constexpr float STUDIO_EXPOSURE = 0.25f;
constexpr int LIGHTING_MODE_KEY = GLFW_KEY_F12;
constexpr int DISTRICT_KEY = GLFW_KEY_B, HORDE_KEY = GLFW_KEY_H;
constexpr float TRANSIT_DRAW_DISTANCE = 260.0f;
constexpr float TRAIN_PLATFORM_HEIGHT = 0.95f;
constexpr float TRAIN_DOOR_TRAVEL = 1.1f;
constexpr float TRAIN_CAR_PITCH = 13.4f;
constexpr float TRAIN_CAR_LENGTH = 12.8f;
constexpr const char* TRAIN_MODEL = "models/env/transit/train.glb";
constexpr const char* TRAIN_DOOR_MODEL = "models/env/transit/train_doors.glb";
constexpr float PLAYTEST_AMBIENT_SURFACE = 1.0f;
constexpr float PLAYTEST_AMBIENT_UNDERGROUND = 0.8f;
constexpr float STUDIO_KEY_FRONT = 0.7f;
constexpr float STUDIO_KEY_SIDE = 0.5f;
constexpr float STUDIO_KEY_HEIGHT = 0.8f;

// ---- MENU: the controls table (game/ui/controls.*) uses GLFW's key codes without including GLFW
static_assert(key::SPACE == GLFW_KEY_SPACE && key::MINUS == GLFW_KEY_MINUS && key::SLASH == GLFW_KEY_SLASH && key::EQUAL == GLFW_KEY_EQUAL);
static_assert(key::NUM_1 == GLFW_KEY_1 && key::NUM_2 == GLFW_KEY_2 && key::NUM_3 == GLFW_KEY_3 && key::NUM_4 == GLFW_KEY_4);
static_assert(key::NUM_5 == GLFW_KEY_5 && key::NUM_6 == GLFW_KEY_6 && key::NUM_7 == GLFW_KEY_7 && key::NUM_8 == GLFW_KEY_8);
static_assert(key::A == GLFW_KEY_A && key::C == GLFW_KEY_C && key::D == GLFW_KEY_D && key::E == GLFW_KEY_E && key::F == GLFW_KEY_F && key::J == GLFW_KEY_J);
static_assert(key::L == GLFW_KEY_L && key::M == GLFW_KEY_M && key::N == GLFW_KEY_N && key::P == GLFW_KEY_P && key::S == GLFW_KEY_S && key::T == GLFW_KEY_T);
static_assert(key::V == GLFW_KEY_V && key::W == GLFW_KEY_W && key::X == GLFW_KEY_X && key::Y == GLFW_KEY_Y && key::Z == GLFW_KEY_Z);
static_assert(key::RIGHT_BRACKET == GLFW_KEY_RIGHT_BRACKET && key::ESCAPE == GLFW_KEY_ESCAPE && key::ENTER == GLFW_KEY_ENTER);
static_assert(key::DELETE_KEY == GLFW_KEY_DELETE && key::RIGHT == GLFW_KEY_RIGHT && key::LEFT == GLFW_KEY_LEFT && key::DOWN == GLFW_KEY_DOWN && key::UP == GLFW_KEY_UP);
static_assert(key::F1 == GLFW_KEY_F1 && key::F2 == GLFW_KEY_F2 && key::F3 == GLFW_KEY_F3 && key::F4 == GLFW_KEY_F4 && key::F5 == GLFW_KEY_F5 && key::F6 == GLFW_KEY_F6);
static_assert(key::F7 == GLFW_KEY_F7 && key::F8 == GLFW_KEY_F8 && key::F9 == GLFW_KEY_F9 && key::F10 == GLFW_KEY_F10 && key::F11 == GLFW_KEY_F11);
static_assert(key::KP_SUBTRACT == GLFW_KEY_KP_SUBTRACT && key::KP_ADD == GLFW_KEY_KP_ADD && key::KP_ENTER == GLFW_KEY_KP_ENTER);
static_assert(key::LEFT_SHIFT == GLFW_KEY_LEFT_SHIFT && key::RIGHT_SHIFT == GLFW_KEY_RIGHT_SHIFT);
static_assert(key::MOUSE_LEFT == GLFW_MOUSE_BUTTON_LEFT && key::MOUSE_RIGHT == GLFW_MOUSE_BUTTON_RIGHT);

// ---- /MENU

namespace {
/** Rigid blend of two transforms (translation lerp, rotation slerp, per-axis scale lerp). */
Mat4 blendRigid(const Mat4& a, const Mat4& b, float t) {
    auto split = [](const Mat4& m, Vec3& tr, Quat& q, Vec3& sc) {
        const Vec3 c0{m.m[0], m.m[1], m.m[2]}, c1{m.m[4], m.m[5], m.m[6]}, c2{m.m[8], m.m[9], m.m[10]};
        sc = {length(c0), length(c1), length(c2)};
        const Vec3 x = c0 / std::max(sc.x, 1e-6f), y = c1 / std::max(sc.y, 1e-6f), z = c2 / std::max(sc.z, 1e-6f);
        const float tr3 = x.x + y.y + z.z;
        if (tr3 > 0) {
            const float k = 0.5f / std::sqrt(tr3 + 1.0f);
            q = {(y.z - z.y) * k, (z.x - x.z) * k, (x.y - y.x) * k, 0.25f / k};
        } else if (x.x > y.y && x.x > z.z) {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + x.x - y.y - z.z));
            q = {0.25f * k, (y.x + x.y) / k, (z.x + x.z) / k, (y.z - z.y) / k};
        } else if (y.y > z.z) {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + y.y - x.x - z.z));
            q = {(y.x + x.y) / k, 0.25f * k, (z.y + y.z) / k, (z.x - x.z) / k};
        } else {
            const float k = 2.0f * std::sqrt(std::max(1e-9f, 1.0f + z.z - x.x - y.y));
            q = {(z.x + x.z) / k, (z.y + y.z) / k, 0.25f * k, (x.y - y.x) / k};
        }
        tr = {m.m[12], m.m[13], m.m[14]};
    };
    Vec3 ta, tb, sa, sb;
    Quat qa, qb;
    split(a, ta, qa, sa);
    split(b, tb, qb, sb);
    return Mat4::trs(lerp3(ta, tb, t), Quat::slerp(qa, qb, t), lerp3(sa, sb, t));
}
std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}
}  // namespace

namespace {
std::string fontDirectory() {
    std::error_code ec;
    if (const char* env = std::getenv("MM_ASSETS"); env && *env && std::filesystem::is_directory(std::string(env) + "/fonts", ec)) return std::string(env) + "/fonts";
    return std::filesystem::is_directory(MM_FONT_DIR, ec) ? MM_FONT_DIR : "assets/fonts";
}
}  // namespace

Game::Game(Window& window, GameOptions opts) : window_(window), opts_(std::move(opts)) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    startTime_ = t0;
    pbrBank_.workWith(jobs_);
    font_ = std::make_unique<Font>(fontDirectory(), &jobs_);
    LoadingScreen loading(window_, *font_, opts_.startMap, opts_.loadingPicture);
    loading.step("Stadtplan", 0.03f);
    auto undercity = std::async(std::launch::async, [seed = opts_.seed] {
        MapPlan above = planMap(MapId::Industriebezirk, seed);
        DungeonLayout below = planUndercity(above, seed);
        return std::pair{std::move(above), std::move(below)};
    });
    if (!loadAuthoredMap(opts_.startMap, opts_.seed, map_, authoredMap_))
        throw std::runtime_error(fmt("Bearbeitete Bezirkskarte fehlt fuer %s", mapInfo(opts_.startMap).name));
    city_ = map_.city;
    hf_ = map_.hf;
    hasDungeon_ = map_.undercityLift() >= 0;
    openSave();

    if (!opts_.studio || opts_.civilianShowcase) civilians_ = std::make_unique<CivilianKit>();
    if (civilians_) civilians_->startBuild();
    if (opts_.npcs > 0 && !opts_.studio) crowd_ = std::make_unique<Crowd>(jobs_, *civilians_, opts_.characterLod);
    const RenderSettings preset = RenderSettings::preset(opts_.quality);
    loading.step("Texturen", 0.07f);
    LoadedTextures tex = loadTextures(preset);
    meshes_ = std::make_unique<MeshPool>();
    boxMesh_ = meshes_->add(makeBox());
    cylMesh_ = meshes_->add(makeCylinder(0.5f, 1.0f, 18));
    obeliskMesh_ = meshes_->add(makeObelisk());
    std::vector<VegetationType> types(1);
    types[0].lod0 = boxMesh_;
    types[0].lod1 = boxMesh_;
    types[0].lodDistance = 1.0f;
    types[0].maxDistance = 1.0f;
    loading.step("Gebaeude", 0.40f);
    pbrBank_.preloadAllCharacterAssets(*meshes_, opts_.glbCharacters);
    if (!opts_.studio) pbrBank_.preloadAllEnvAssets(*meshes_, loading.listener());
    loading.step("Gegner", 0.42f);
    loadEnemies();
    useCustomPbrCharacters_ = opts_.glbCharacters && pbrBank_.find("models/bodies/human_m.glb") != nullptr;
    if (!useCustomPbrCharacters_) {
        if (crowd_) crowd_->startBuild();
        loading.step("Helden", 0.61f);
        buildCharacterModels();
    }
    std::vector<StaticPropType> cityTypes(1);
    cityTypes[0].lod[0] = boxMesh_;
    cityTypes[0].lodDistance[0] = 1.0f;
    cityTypes[0].lodDistance[1] = 1.0f;
    cityTypes[0].maxDistance = 1.0f;
    std::vector<StaticInstance> cityInst;
    MaterialArrays cityTex = std::move(tex.city);
    loading.step("Stadtbewohner", 0.65f);
    projectileModels_.load(*meshes_);
    allyView_.load(allyCatalog(), civilians_ && !useCustomPbrCharacters_ ? civilians_.get() : nullptr, *meshes_);
    if (civilians_ && !useCustomPbrCharacters_) civilians_->upload(*meshes_);
    if (crowd_ && !useCustomPbrCharacters_) crowd_->upload(*meshes_);
    buildWalkerMeshes();
    buildRaidBossMeshes();
    if (!useCustomPbrCharacters_) reserveHeroBanks();
    {
        auto [above, below] = undercity.get();
        hf_ = above.hf;
        dungeon_ = std::move(below);
        buildDungeonView();
        hf_ = map_.hf;
        anchorDungeon();
    }
    vegTypes_ = types;
    loading.step("Licht und Farben", 0.82f);
    meshes_->upload();
    renderer_ = std::make_unique<Renderer>(jobs_, hf_, *meshes_, std::move(tex.terrain), std::move(tex.vegetation), types,
                                           std::vector<PlacementRule>{});
    pbrBank_.registerMaterials(renderer_->pbrMaterials());
    renderer_->setCity(std::move(cityTypes), cityInst, std::move(cityTex));
    renderer_->setDistrictTheme(int(map_.id));
    {
        if (tex.skinLayers > 0) renderer_->setSkinDetail(std::move(tex.skin), tex.skinLayers);
        if (tex.skinNormalLayers > 0) renderer_->setSkinNormal(std::move(tex.skinNormal), tex.skinNormalLayers);
        if (tex.skinMuscleLayers > 0) renderer_->setSkinMuscle(std::move(tex.skinMuscle), tex.skinMuscleLayers);
        if (tex.skinUnderwearLayers > 0) renderer_->setSkinUnderwear(std::move(tex.skinUnderwear), std::move(tex.skinUnderwearNormal), tex.skinUnderwearLayers);
        if (tex.facePaintLayers > 0) renderer_->setFacePaint(std::move(tex.facePaint), tex.facePaintLayers);
        if (tex.headPaintLayers > 0) renderer_->setHeadPaint(std::move(tex.headPaint), tex.headPaintLayers);
        renderer_->setEffectTakes(std::move(tex.effectTakes));
        renderer_->setLensFrost(std::move(tex.lensFrost));
        if (tex.faceReliefLayers > 0) renderer_->setFaceRelief(std::move(tex.faceRelief), tex.faceReliefLayers);
        rememberScannedCharacterTiles(tex.characters);
        renderer_->setCharacterMaterials(std::move(tex.characters));
        renderer_->setUndercityMaterials(std::move(tex.undercity));
    }
    applyRenderSettings(preset);
    std::printf("Qualitaet: %s (Renderskalierung %.0f %%, F2 wechselt)\n", qualityName(opts_.quality), double(preset.renderScale) * 100.0);
    std::printf("Assets geladen in %.0f ms (%u Worker-Threads)\n",
                std::chrono::duration<double, std::milli>(clock::now() - t0).count(), jobs_.workerCount());

    loading.step("Bezirk", 0.96f);
    sim_ = std::make_unique<WorldSim>(hf_, opts_.seed, [](float, float, float, std::vector<Collider>&) {});
    sim_->setMap(&map_);
    sim_->forceWorldPhase(opts_.forcedPhase);
    if (!opts_.studio) sim_->setEnemies(&enemyCatalog());
    if (!opts_.studio) sim_->setEvents(&eventCatalog(), std::random_device{}());
    if (!opts_.studio) sim_->setAllies(&allyCatalog());
    if (!opts_.studio) openDistricts();
    if (save_.active()) sim_->restoreProgress(save_.data());
    sim_->raiseLevel(opts_.startLevel);
    sim_->setAuthoredCollision(&authoredMap_.collision);
    sim_->setDungeon(hasDungeon_ ? &dungeon_ : nullptr);
    applyAuthoredMap();
    if (opts_.walkerStartSeconds >= 0) sim_->setWalkerTime(opts_.walkerStartSeconds);
    if (const StreetWalker* w = sim_->walker())
        std::printf("Laeufer: Runde %.0f m, bei %.1f, %.1f, Blick %.2f\n", double(w->routeLength()), double(w->pose().body.x), double(w->pose().body.z), double(w->pose().yaw));
    const Vec2 spawn = sim_->findSpawn(map_.spawn.x, map_.spawn.y);
    sim_->spawnPlayer(opts_.name, spawn, opts_.playerClass, opts_.playerSex);
    sim_->player().breath = opts_.startBreath;
    restoreEvents();
    sim_->fillParty(opts_.partySize);
    grantLoot();
    camFocus_ = sim_->player().anim.pos;
    rebuildNpcsForMap();
    installMapLighting();
    stockStage();
    Shader::proveAll();
    std::printf("Bezirk: %s (%zu Objekte, %zu Aufzuege)\n", map_.info().name,
                authoredMap_.scene.props.size(), map_.elevators.size());

    batch_ = std::make_unique<SpriteBatch>(renderer_->uiQuad());
    {  // HUD: fonts (distance-field atlas) and icons
        const auto hudStart = std::chrono::steady_clock::now();
        loading.step("Karte und Ton", 1.0f);
        hudIconAtlas_ = bakeHudIcons(96);
        hudIcons_ = std::make_unique<Texture>(hudIconAtlas_.width, hudIconAtlas_.height, TexFormat::RGBA8, TexFilter::Linear, hudIconAtlas_.rgba.data());
        std::printf("HUD: Schriftatlas %dx%d, %d Symbole, %.0f ms\n", font_->atlas().width(), font_->atlas().height(), HUD_ICONS,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - hudStart).count());
    }
    minimap_ = std::make_unique<Minimap>(jobs_, hf_, city_, dungeon_, renderer_->uiQuad(),
                                         authoredMap_.loaded ? &authoredMap_.collision : nullptr, districtExtent());

    // looks: slot materials (linear albedo) and body height from each archetype's appearance
    for (int i = 0; i < int(Archetype::Count); ++i) {
        const Appearance look = appearanceOf(Archetype(i));
        looks_[size_t(i)] = slotMaterials(look);
        heights_[size_t(i)] = i <= int(Archetype::Duellist) ? look.heroicScale() : look.heightScale();
        weapons_[size_t(i)] = uint8_t(look.weapon());
        species_[size_t(i)] = look.species;
        feminine_[size_t(i)] = feminineSkin(look);
        offhands_[size_t(i)] = uint8_t(look.offhand());
    }
    for (int i = 0; i < CLASS_LOOKS; ++i) heroLoadouts_.setBase(i, styledBase(i));
    headwearShown_ = opts_.headwear.value_or(save_.data().headwearShown);
    lensEffects_ = save_.data().lensEffects;
    applySavedOutfit();
    chooseDrama(opts_.drama.value_or(save_.data().drama));
    mix_ = save_.data().mix;
    voiceTone_ = save_.data().tone;
    // ---- AUDIO: CC0 recordings where assets/audio has them, procedural for the rest; then the output device
    //      (none or --no-audio: silent, one line)
    if (opts_.volume) mix_.set(MixGroup::Master, int(std::lround(*opts_.volume * 100.0f)));
    if (opts_.audio) {
        const auto a0 = clock::now();
        std::error_code ec;
        const std::string recordings = std::filesystem::is_directory(MM_AUDIO_DIR, ec) ? MM_AUDIO_DIR : "assets/audio";
        sounds_ = std::make_unique<SoundBank>(buildSoundBank(opts_.seed, recordings));
        loadVoices();
        mixer_.setBank(sounds_.get());
        loadMusic();
        std::string err;
        audioDevice_ = AudioDevice::open(mixer_, err);
        std::printf("Ton: %s (%zu Klaenge, davon %d aufgenommen, %.1f MB, %.0f ms)\n",
                    audioDevice_ ? audioDevice_->name().c_str() : ("aus - " + err).c_str(), sounds_->sounds.size(),
                    sounds_->recordedCount(), double(sounds_->bytes()) / 1e6,
                    std::chrono::duration<double, std::milli>(clock::now() - a0).count());
        mixer_.setMasterVolume(mix_.gain(MixGroup::Master));
        applyMix();
    } else {
        std::printf("Ton: aus (--no-audio)\n");
    }
    std::printf("%s\n", loading.report().c_str());
    // ---- /AUDIO
}

// texture loading. Probes every baked set (headers only), fits them into the preset's VRAM budget by
// dropping top mips, opens them with the mip tail resident and streams the rest (TextureStreamer).
Game::LoadedTextures Game::loadTextures(const RenderSettings& preset) {
    LoadedTextures out;
    streamer_ = std::make_unique<TextureStreamer>(jobs_);
    const GpuMemoryInfo vram = queryGpuMemory();
    const int budgetMB = opts_.textureBudgetMB >= 0 ? opts_.textureBudgetMB : preset.textureBudgetMB;
    const size_t budget = texbudget::effectiveBudget(size_t(budgetMB) << 20, vram.totalKiB);

    const std::string fallbackScanDir = resolveAssetDir("textures/scans");
    auto probeSet = [&](const char* prefix, int layers, TextureSet& set, std::string& err) {
        const std::string scan = std::string("scan_") + prefix;
        std::string e;
        if (!opts_.assetDir.empty() && probeMaterialArrays(opts_.assetDir, scan, layers, set, e)) return true;
        if (!fallbackScanDir.empty() && fallbackScanDir != opts_.assetDir &&
            probeMaterialArrays(fallbackScanDir, scan, layers, set, e))
            return true;
        err = e.empty() ? "keine CC0-Fotoscans gefunden" : e;
        return false;
    };
    enum { TERRAIN, VEGETATION, CHARACTER, SKIN_DETAIL, SKIN_NORMAL, SKIN_MUSCLE, SKIN_UNDERWEAR, SKIN_UNDERWEAR_NORMAL, FACE_PAINT, FACE_RELIEF, HEAD_PAINT, CITY, UNDERCITY, EFFECT_TAKES, LENS_FROST, SETS };
    std::array<TextureSet, SETS> sets;
    std::array<bool, SETS> found{};
    std::array<std::string, SETS> errors;
    const int priority[SETS] = {3, 2, 3, 4, 4, 4, 1, 4, 4, 4, 4, 2, 2, 4, 4};
    found[TERRAIN] = probeSet("terrain", TERRAIN_LAYERS, sets[TERRAIN], errors[TERRAIN]);
    found[VEGETATION] = probeSet("vegetation", VEGETATION_LAYERS, sets[VEGETATION], errors[VEGETATION]);
    found[CHARACTER] = probeSet("character", CHARACTER_LAYERS, sets[CHARACTER], errors[CHARACTER]);
    found[SKIN_DETAIL] = probeTextureArray(humanAssetDir() + "/skin.dds", false, sets[SKIN_DETAIL], errors[SKIN_DETAIL]);
    found[SKIN_NORMAL] = probeTextureArray(humanAssetDir() + "/skin_normal.dds", true, sets[SKIN_NORMAL], errors[SKIN_NORMAL]);
    found[SKIN_MUSCLE] = probeTextureArray(humanAssetDir() + "/skin_muscle.dds", true, sets[SKIN_MUSCLE], errors[SKIN_MUSCLE]);
    found[SKIN_UNDERWEAR] = probeTextureArray(humanAssetDir() + "/skin_underwear.dds", true, sets[SKIN_UNDERWEAR], errors[SKIN_UNDERWEAR]);
    found[SKIN_UNDERWEAR_NORMAL] = probeTextureArray(humanAssetDir() + "/skin_underwear_normal.dds", true, sets[SKIN_UNDERWEAR_NORMAL], errors[SKIN_UNDERWEAR_NORMAL]);
    found[FACE_PAINT] = probeTextureArray(humanAssetDir() + "/face_paint.dds", false, sets[FACE_PAINT], errors[FACE_PAINT]);
    found[FACE_RELIEF] = probeTextureArray(humanAssetDir() + "/face_relief.dds", true, sets[FACE_RELIEF], errors[FACE_RELIEF]);
    found[HEAD_PAINT] = probeTextureArray(modelAssetDir() + "/heads/head_paint.dds", false, sets[HEAD_PAINT], errors[HEAD_PAINT]);
    found[CITY] = probeSet("city", CITY_LAYERS, sets[CITY], errors[CITY]);
    found[EFFECT_TAKES] = probeTextureArray(resolveAssetDir("effects") + "/flipbooks.dds", false, sets[EFFECT_TAKES], errors[EFFECT_TAKES]);
    found[LENS_FROST] = probeTextureArray(resolveAssetDir("effects") + "/lens_frost.dds", false, sets[LENS_FROST], errors[LENS_FROST]);
    found[UNDERCITY] = probeSet("undercity", UNDERCITY_LAYERS, sets[UNDERCITY], errors[UNDERCITY]);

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
    if (!openSet(TERRAIN, out.terrain) || !openSet(VEGETATION, out.vegetation))
        throw std::runtime_error(fmt("CC0-Fotoscans fuer Gelaende/Vegetation fehlen (%s)", errors[TERRAIN].c_str()));
    if (!openSet(CHARACTER, out.characters))
        throw std::runtime_error(fmt("CC0-Fotoscans fuer Figuren fehlen (%s)", errors[CHARACTER].c_str()));
    if (!(found[SKIN_DETAIL] && openTextureArray(*streamer_, sets[SKIN_DETAIL], skip[SKIN_DETAIL], priority[SKIN_DETAIL], out.skin, out.skinLayers, errors[SKIN_DETAIL])))
        std::printf("Hinweis: keine Hautdetails (%s)\n", errors[SKIN_DETAIL].c_str()), out.skinLayers = 0;
    if (!(found[SKIN_NORMAL] && openTextureArray(*streamer_, sets[SKIN_NORMAL], skip[SKIN_NORMAL], priority[SKIN_NORMAL], out.skinNormal,
                                                 out.skinNormalLayers, errors[SKIN_NORMAL])))
        std::printf("Hinweis: kein Hautrelief (%s)\n", errors[SKIN_NORMAL].c_str()), out.skinNormalLayers = 0;
    if (!(found[SKIN_MUSCLE] && openTextureArray(*streamer_, sets[SKIN_MUSCLE], skip[SKIN_MUSCLE], priority[SKIN_MUSCLE], out.skinMuscle,
                                                 out.skinMuscleLayers, errors[SKIN_MUSCLE])))
        std::printf("Hinweis: kein Muskelrelief (%s)\n", errors[SKIN_MUSCLE].c_str()), out.skinMuscleLayers = 0;
    int underwearNormalLayers = 0;
    const bool underwearOpen = found[SKIN_UNDERWEAR] && found[SKIN_UNDERWEAR_NORMAL] &&
                               openTextureArray(*streamer_, sets[SKIN_UNDERWEAR], skip[SKIN_UNDERWEAR], priority[SKIN_UNDERWEAR], out.skinUnderwear,
                                                out.skinUnderwearLayers, errors[SKIN_UNDERWEAR]) &&
                               openTextureArray(*streamer_, sets[SKIN_UNDERWEAR_NORMAL], skip[SKIN_UNDERWEAR_NORMAL], priority[SKIN_UNDERWEAR_NORMAL],
                                                out.skinUnderwearNormal, underwearNormalLayers, errors[SKIN_UNDERWEAR_NORMAL]);
    if (!underwearOpen || underwearNormalLayers != out.skinUnderwearLayers) {
        const std::string& reason = errors[SKIN_UNDERWEAR].empty() ? errors[SKIN_UNDERWEAR_NORMAL] : errors[SKIN_UNDERWEAR];
        std::printf("Hinweis: keine Unterwaesche-Textur, einfache Maske aus der Haut (%s)\n", reason.c_str());
        out.skinUnderwearLayers = 0;
    }
    if (!(found[FACE_PAINT] && openTextureArray(*streamer_, sets[FACE_PAINT], skip[FACE_PAINT], priority[FACE_PAINT], out.facePaint,
                                                out.facePaintLayers, errors[FACE_PAINT])))
        std::printf("Hinweis: keine Gesichtsbemalung (%s)\n", errors[FACE_PAINT].c_str()), out.facePaintLayers = 0;
    if (!(found[FACE_RELIEF] && openTextureArray(*streamer_, sets[FACE_RELIEF], skip[FACE_RELIEF], priority[FACE_RELIEF], out.faceRelief,
                                                 out.faceReliefLayers, errors[FACE_RELIEF])))
        std::printf("Hinweis: kein Gesichtsrelief (%s)\n", errors[FACE_RELIEF].c_str()), out.faceReliefLayers = 0;
    if (!(found[HEAD_PAINT] && openTextureArray(*streamer_, sets[HEAD_PAINT], skip[HEAD_PAINT], priority[HEAD_PAINT], out.headPaint,
                                                out.headPaintLayers, errors[HEAD_PAINT])))
        std::printf("Hinweis: keine Kopfbemalung (%s)\n", errors[HEAD_PAINT].c_str()), out.headPaintLayers = 0;
    int frames = 0, panes = 0;
    if (!found[EFFECT_TAKES] || !openTextureArray(*streamer_, sets[EFFECT_TAKES], skip[EFFECT_TAKES], priority[EFFECT_TAKES], out.effectTakes, frames, errors[EFFECT_TAKES]))
        throw std::runtime_error(fmt("Bildfolgen der Effekte fehlen (%s)", errors[EFFECT_TAKES].c_str()));
    if (!found[LENS_FROST] || !openTextureArray(*streamer_, sets[LENS_FROST], skip[LENS_FROST], priority[LENS_FROST], out.lensFrost, panes, errors[LENS_FROST]))
        throw std::runtime_error(fmt("Linsenfrost fehlt (%s)", errors[LENS_FROST].c_str()));
    if (!openSet(CITY, out.city))
        throw std::runtime_error(fmt("CC0-Fotoscans fuer Stadttexturen fehlen (%s)", errors[CITY].c_str()));
    if (!openSet(UNDERCITY, out.undercity))
        throw std::runtime_error(fmt("CC0-Fotoscans fuer Unterstadt fehlen (%s)", errors[UNDERCITY].c_str()));

    constexpr std::array<const char*, SETS> names = {"Gelaende", "Vegetation", "Figuren", "Haut", "Hautrelief", "Muskelrelief", "Waesche", "Waescherelief",
                                                     "Gesicht",  "Gesichtsrelief", "Kopf",    "Stadt", "Unterstadt", "Effekte", "Linsenfrost"};
    for (int i = 0; i < SETS; ++i)
        if (found[size_t(i)])
            std::printf("  Texturen %-10s %-22s %4d px (Datei %d px), %6.1f MB\n", names[size_t(i)], sets[size_t(i)].name.c_str(),
                        int(sets[size_t(i)].size() >> skip[size_t(i)]), int(sets[size_t(i)].size()),
                        double(texbudget::setBytes(sets[size_t(i)].budgetInfo(0), skip[size_t(i)])) / 1048576.0);
    std::printf("Texturen: %.0f MB VRAM (Budget %.0f MB, %s), davon %.1f MB sofort, %.0f MB werden gestreamt; Anisotropie %.0fx\n",
                double(streamer_->allocatedBytes()) / 1048576.0, double(budget) / 1048576.0,
                vram.totalKiB > 0 ? fmt("GPU %lld MB laut %s", (long long)(vram.totalKiB / 1024), vram.source).c_str() : "GPU-Speicher unbekannt",
                double(streamer_->residentBytes()) / 1048576.0, double(streamer_->queuedBytes()) / 1048576.0, double(materialAnisotropy()));
    return out;
}

void Game::finishTextureStreaming() {
    if (streamer_) streamer_->finish();
    if (renderer_ && renderer_->settings.bounceLight) renderer_->bounceField().complete();
}

Appearance Game::appearanceOf(Archetype a) const {
    Appearance look;
    if (a == Archetype::Default && !opts_.showcaseLook.empty() && parseLook(opts_.showcaseLook, look)) return look;
    look = archetypeAppearance(a);
    if (Appearance people; int(a) < CLASS_LOOKS && parseLook(opts_.showcasePeople, people)) look = dressedAs(people, look);
    wearClassSet(look, opts_.classSet);
    if (opts_.relicCollection >= 0) wearRelicSet(look, opts_.relicCollection, opts_.relicOrnaments);
    if (opts_.showcaseNaked) look.equipment = {};
    if (opts_.studio && !opts_.headwear.value_or(true)) look.takeOffHeadwear();
    return look;
}

bool Game::isShowcaseFigure(const Actor& a) { return a.id <= SHOWCASE_ID && a.id > SHOWCASE_ID - int(Archetype::Count); }

namespace {
/** The ability behind an evolved effect; armour lent to another class keeps answering with its own. */
bool namesAbility(const CombatEvent& e) { return e.ability != AbilityId::None || (e.skill >= 0 && e.skill < SKILL_SLOTS); }
const SkillDef& evolvedFrom(const CombatEvent& e, const Actor& by) { return abilityDef(e.ability != AbilityId::None ? e.ability : classDef(by.cls).skills[size_t(e.skill)].id, e.build); }
}  // namespace

Archetype Game::archetypeOf(const Actor& a) {
    if (isShowcaseFigure(a)) return Archetype(SHOWCASE_ID - a.id);
    if (a.rival || (a.faction == Faction::Player && (a.slot >= 0 || a.decoy.active()))) return Archetype(std::clamp(a.look, 0, CLASS_LOOKS - 1));
    if (a.kind == EnemyKind::Boss) return Archetype::Boss;
    if (a.kind == EnemyKind::Brute) return Archetype::Brute;
    // Undercity trash looks (Actor::look); open-world street gangs keep the scavenger look
    return a.instance && a.look == 0 ? Archetype::Rustbot : a.instance && a.look == 1 ? Archetype::Ganger : Archetype::Scrapper;
}

namespace {
constexpr float STEEPLY_DOWN = 0.75f;
constexpr float MOUSE_YAW_SPEED = 0.0032f, MOUSE_PITCH_SPEED = 0.0028f, CAMERA_PITCH_MIN = -1.05f, CAMERA_PITCH_MAX = 1.25f;
constexpr float CAMERA_FOV = 1.0f;
constexpr float LOCK_RANGE = 40.0f, LOCK_RELEASE_MARGIN = 8.0f, LOCK_MAX_ANGLE = 0.6f, LOCK_TURN_RATE = 10.0f;
constexpr float CROSSHAIR_REACH = 90.0f, CROSSHAIR_STEP = 0.4f, CROSSHAIR_FAR_AIM = 40.0f, CROSSHAIR_MIN_AIM = 1.5f;
int heldSkillKey(const mm::Input& in) {
    const int k = heldIndex(in, Control::Skills);
    return k < SKILL_SLOTS ? k : -1;
}

float shotThickness(const Projectile& shot) { return shot.charge > 0 ? 1.0f + (abilityDef(shot.ability, shot.build).charge.size - 1.0f) * shot.charge : 1.0f; }
const SkillDef& waveLook(const Projectile& wave) { return wave.ability != AbilityId::None ? abilityDef(wave.ability, wave.build) : abilityDef(AbilityId::GreatArc); }

constexpr Archetype CLASS_LINEUP[] = {Archetype::Hero,    Archetype::Gunslinger, Archetype::Vanguard, Archetype::Shieldmaiden,
                                      Archetype::Surgeon, Archetype::Mender,     Archetype::Reaver,   Archetype::Striker,
                                      Archetype::Wanderer, Archetype::Duellist};
constexpr float LINEUP_SPACING = 0.85f;
constexpr float CLASS_LINEUP_SPACING = 1.3f;
constexpr float FAST_TRAVEL_METRES = 3.0f;

/** Ornaments of the relics never stop: gears turn, needles swing, pistons pump, valves breathe steam. */
SteamDrive idlingOrnament(float time) {
    constexpr float SWING_RATE = 1.6f, PUMP_RATE = 4.5f;
    SteamDrive drive;
    drive.spin = time;
    drive.piston = 0.5f + 0.5f * std::sin(time * PUMP_RATE);
    drive.pressure = std::sin(time * SWING_RATE);
    return drive;
}

ClassId classOfLook(int look) {
    for (int c = 0; c < int(ClassId::Count); ++c)
        if (classLook(ClassId(c), Sex::Male) == look || classLook(ClassId(c), Sex::Female) == look) return ClassId(c);
    return ClassId::Bollwerk;
}

Vec2 frozenDirection(const SkillDef& sk, float yaw) {
    const Vec2 facing{std::sin(yaw), std::cos(yaw)};
    if (sk.motion.mode == MotionMode::Strafe) return {-facing.y, facing.x};
    return sk.motion.mode == MotionMode::Backstep ? facing * -1.0f : facing;
}
void freezeInSkill(Actor& a, int slot, float sec, const AbilityBuild& build) {
    a.cls = classOfLook(a.look);
    const SkillDef& sk = abilityDef(classDef(a.cls).skills[size_t(slot)].id, build);
    a.anim.build = build;
    a.anim.action = Action::Skill;
    a.anim.ability = sk.id;
    a.anim.abilitySide = 1;
    a.anim.actionTime = sec >= 0 ? sec : sk.impact + 0.12f;
    a.anim.attackStyle = classDef(a.cls).attackStyle;
    a.anim.weaponDrawn = 1;
}
}  // namespace

float Game::characterPixels(float scale, float distance) const {
    constexpr float CHARACTER_HEIGHT = 1.75f;
    const float quality = std::clamp(renderer_->settings.vegetationLod, 0.4f, 1.0f);  // lighter presets switch sooner
    return projectedPixels(CHARACTER_HEIGHT * scale, distance, camera_.fovY, float(camera_.height)) * quality;
}

void Game::applyRenderSettings(const RenderSettings& preset) {
    RenderSettings& rs = renderer_->settings;
    rs = preset;
    rs.style = mm::artStyle(opts_.artStyle);
    rs.fixedExposure = opts_.fixedExposure;
    applyLightingMode(rs);
    rs.authoredScene = authoredMap_.loaded && !opts_.studio;
    applyWorldDetail();
    if (!opts_.studio) return;
    rs.studio = true;
    rs.city = rs.vegetation = rs.grass = rs.bloom = rs.ssao = false;
    if (rs.fixedExposure <= 0) rs.fixedExposure = STUDIO_EXPOSURE;
}

void Game::applyWorldDetail() {
    RenderSettings& rs = renderer_->settings;
    worldStream_.ranges = WorldStreamRanges::scaled(rs.worldDetail, rs.smallestPixels);
    rs.glassInteriorDistance = worldStream_.ranges.interior;
}

void Game::applyLightingMode(RenderSettings& rs) const {
    rs.playtestLighting = opts_.playtestLighting && !opts_.studio;
    rs.playtestAmbient = map_.id == MapId::Atoxic ? PLAYTEST_AMBIENT_UNDERGROUND : PLAYTEST_AMBIENT_SURFACE;
}

void Game::toggleLightingMode() {
    opts_.playtestLighting = !opts_.playtestLighting;
    applyLightingMode(renderer_->settings);
    renderer_->invalidateShadows();
    std::printf("Licht: %s\n", opts_.playtestLighting ? "Spieltest (Umgebungslicht)" : "voll");
}

void Game::cycleArtStyle() {
    constexpr float LABEL_SECONDS = 2.5f;
    opts_.artStyle = (opts_.artStyle + 1) % mm::artStyleCount();
    const mm::ArtStyle& style = mm::artStyle(opts_.artStyle);
    renderer_->settings.style = style;
    artStyleShown_ = LABEL_SECONDS;
    std::printf("Bildstil %s: %s\n", style.key, style.name);
}

void Game::applyStudioEnvironment(float cameraYaw) {
    const Vec3 towardsCamera{std::sin(cameraYaw), 0, std::cos(cameraYaw)};
    const Vec3 cameraLeft{-towardsCamera.z, 0, towardsCamera.x};
    env_.sunDir = normalize(towardsCamera * STUDIO_KEY_FRONT + cameraLeft * STUDIO_KEY_SIDE + Vec3{0, STUDIO_KEY_HEIGHT, 0});
    env_.cloudCoverage = 0;
    env_.wetness = env_.haze = env_.fogDensity = env_.lampLevel = env_.rain = env_.overcast = 0;
    env_.sunlight = 1;
    env_.lightTint = env_.wallTint = {1, 1, 1};
    env_.fogTint = {1, 1, 1};
}

Appearance Game::actorAppearance(const Actor& a, ClassId& outCls, Sex& outSex) const {
    const Archetype arch = archetypeOf(a);
    outCls = a.rival ? a.cls : a.faction == Faction::Player ? (a.slot >= 0 ? a.cls : classOfLook(a.look)) : ClassId::Klinge;
    outSex = Sex::Male;
    switch (arch) {
        case Archetype::Hero: outCls = ClassId::Schuetze; outSex = Sex::Male; break;
        case Archetype::Gunslinger: outCls = ClassId::Schuetze; outSex = Sex::Female; break;
        case Archetype::Vanguard: outCls = ClassId::Bollwerk; outSex = Sex::Male; break;
        case Archetype::Shieldmaiden: outCls = ClassId::Bollwerk; outSex = Sex::Female; break;
        case Archetype::Surgeon: outCls = ClassId::Feldscher; outSex = Sex::Male; break;
        case Archetype::Mender: outCls = ClassId::Feldscher; outSex = Sex::Female; break;
        case Archetype::Reaver: outCls = ClassId::Klinge; outSex = Sex::Male; break;
        case Archetype::Striker: outCls = ClassId::Klinge; outSex = Sex::Female; break;
        case Archetype::Wanderer: outCls = ClassId::Ronin; outSex = Sex::Male; break;
        case Archetype::Duellist: outCls = ClassId::Ronin; outSex = Sex::Female; break;
        case Archetype::Boss: outCls = ClassId::Klinge; outSex = Sex::Female; break;
        default: outSex = lookSex(a.look); break;
    }
    if (a.id == shownSim().player().id) {
        outCls = opts_.playerClass;
        outSex = opts_.playerSex;
        return heroLook(playerLook());
    }
    return appearanceOf(arch);
}

void Game::addShowcase() {
    if (showcase_ < 0 || opts_.showcaseHidden) return;
    if (showcase_ == SHOWCASE_ENEMIES) {
        addEnemyPreview();
        return;
    }
    if (showcase_ == SHOWCASE_CIVILIANS) {
        addCivilianShowcase();
        return;
    }
    if (showcase_ == SHOWCASE_ALLIES) {
        if (const AllyForce* force = civilians_ ? allyCatalog().of(map_.id) : nullptr)
            allyView_.drawLineup(*force, *civilians_, sim_->ground(), sim_->player().anim.pos, sim_->player().anim.time, opts_.alliesCasting, renderer_->bones, dynamic_);
        return;
    }
    const bool classes = showcase_ == SHOWCASE_CLASSES;
    const bool all = showcase_ == SHOWCASE_ALL;
    std::array<Archetype, size_t(Archetype::Count)> lineup{};
    size_t count = 0;
    if (classes)
        for (Archetype c : CLASS_LINEUP) lineup[count++] = c;
    else if (all)
        for (int i = 0; i < int(Archetype::Count); ++i) lineup[count++] = Archetype(i);
    else if (showcase_ < int(Archetype::Count))
        lineup[count++] = Archetype(showcase_);
    const Actor& p = sim_->player();
    constexpr float SHOWCASE_FACING = 0;  // the figures face +Z: camera yaw 0 sees them from the front, 90 / 180 side and back
    const Vec3 right{std::cos(SHOWCASE_FACING), 0, -std::sin(SHOWCASE_FACING)};
    const float spacing = classes ? CLASS_LINEUP_SPACING : LINEUP_SPACING;
    for (size_t k = 0; k < count; ++k) {
        const int i = int(lineup[k]);
        const bool party = i < CLASS_LOOKS;
        Actor a = p;
        a.id = SHOWCASE_ID - i;
        a.slot = party ? 0 : -1;
        a.bot = i > 0;
        a.look = party ? i : i == int(Archetype::Ganger) ? 1 : 0;
        a.faction = party ? Faction::Player : Faction::Hostile;
        a.kind = i == int(Archetype::Brute) ? EnemyKind::Brute : i == int(Archetype::Boss) ? EnemyKind::Boss : EnemyKind::Warrior;
        a.instance = i >= int(Archetype::Rustbot);
        a.anim.yaw = SHOWCASE_FACING;
        a.anim.scale = i == int(Archetype::Vanguard) ? 1.10f : 1.0f;
        a.anim.velocity = {};
        a.anim.action = Action::None;
        a.anim.weaponDrawn = classes || opts_.showcaseDrawn ? 1.0f : 0.0f;
        a.anim.lookW = 0;
        a.anim.dyn.init = false;
        a.anim.weapon = weapons_[size_t(i)];
        a.anim.species = species_[size_t(i)];
        a.anim.feminine = feminine_[size_t(i)];
        a.anim.offhand = offhands_[size_t(i)];
        a.anim.seed = uint32_t(a.id) * 2654435761u;
        if (party && opts_.showcaseSkill >= 0) freezeInSkill(a, opts_.showcaseSkill, opts_.showcaseSkillTime, opts_.evolution);
        if (party && opts_.abilityStoryboard) return showStoryboard(a);
        const float x = count > 1 ? (float(k) - float(count - 1) * 0.5f) * spacing : 0.0f;
        a.anim.pos = p.anim.pos + right * x;
        a.anim.pos.y = opts_.studio ? p.anim.pos.y : sim_->ground().height(a.anim.pos.x, a.anim.pos.z);
        addCharacter(a, lookOf(a));
        if (a.anim.action == Action::Skill) showFrozenAbility(a);
        if (const int collection = wholeRelicLook(appearanceOf(archetypeOf(a))); collection >= 0 && opts_.studio) addFullLook(a, collection);
    }
}

/** Animation looks (visual only): weapon profile, species style and holster of every actor the client draws. */
void Game::dressForAnimation(WorldSim& stage) const {
    for (Actor& a : stage.actors()) {
        if (a.external) continue;
        const size_t arch = size_t(archetypeOf(a));
        a.anim.weapon = weapons_[arch];
        a.anim.species = speciesOf(a);
        a.anim.feminine = movesLikeAWoman(a);
        a.anim.offhand = offhands_[arch];
        a.anim.stunned = a.fx.stunTime > 0 && !heldInIce(a);
        a.anim.stowReach = useCustomPbrCharacters_ ? int(pbrBank_.characterStowReach(appearanceOf(Archetype(arch)))) : int(modelOf(a).reach);
    }
}

void Game::showStoryboard(const Actor& performer) {
    constexpr float COLUMN = 6.6f, ROW = 3.7f, FACING_RIGHT = PI / 2;
    constexpr int PHASES = 4;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        for (int phase = 0; phase < PHASES; ++phase) {
            Actor a = performer;
            a.id = performer.id - 100 - slot * PHASES - phase;
            a.anim.yaw = FACING_RIGHT;
            const SkillDef& sk = abilityDef(classDef(classOfLook(a.look)).skills[size_t(slot)].id, opts_.evolution);
            const std::array<float, PHASES> moments{sk.motion.start * 0.7f, (sk.motion.start + sk.motion.end) * 0.5f, sk.impact + 0.12f, (std::max(sk.recovery, sk.impact) + sk.length) * 0.5f};
            freezeInSkill(a, slot, moments[size_t(phase)], opts_.evolution);
            const float along = travelFraction(sk.motion, a.anim.actionTime);
            const Vec2 travelled = pathOffset(sk.motion, along, frozenDirection(sk, a.anim.yaw), 1);
            a.anim.pos = a.anim.pos + Vec3{(float(phase) - 1.5f) * COLUMN - 1.2f + travelled.x, (2 - float(slot)) * ROW + leapHeight(sk.motion, along), travelled.y};
            addCharacter(a, lookOf(a));
            showFrozenAbility(a);
        }
}

void Game::showFrozenAbility(const Actor& a) {
    const SkillDef& sk = abilityDef(a.anim.ability, a.anim.build);
    const float time = a.anim.actionTime;
    const Vec2 facing{std::sin(a.anim.yaw), std::cos(a.anim.yaw)};
    const Vec2 direction = frozenDirection(sk, a.anim.yaw);
    const EffectAnchor here = effectAnchor(a);
    const size_t first = renderer_->effects.size();
    appendBodyEffect(sk, time, here, direction, renderer_->effects);
    const auto placedAt = [&](float when) {
        const Vec2 since = pathOffset(sk.motion, travelFraction(sk.motion, time), direction, 1) - pathOffset(sk.motion, travelFraction(sk.motion, when), direction, 1);
        EffectAnchor there = here;
        there.pos = there.pos - Vec3{since.x, 0, since.y};
        return there;
    };
    for (int k = 0; k < sk.markerCount; ++k) {
        const AbilityMarker& m = sk.markers[size_t(k)];
        if (m.time > time) break;
        appendMarkerEffect(sk, k, placedAt(m.time), time - m.time, renderer_->effects);
        if (m.cue == AbilityCue::Shot) {
            EffectAnchor shot = placedAt(m.time);
            const float flown = 0.9f + sk.projectileSpeed * (time - m.time) * 0.25f;
            appendProjectileEffect(sk, 0, shot.pos + Vec3{facing.x * flown, 1.12f * a.anim.scale, facing.y * flown}, a.anim.yaw, renderer_->effects);
        }
        const float waveFlown = 0.9f + sk.projectileSpeed * (time - m.time);
        if (sk.waveRange > waveFlown && (m.cue == AbilityCue::Strike || m.cue == AbilityCue::Wave)) {
            constexpr float SHOWN_WIDTH = 1.1f, SHOWN_TILT = 0.3f;
            appendBladeWave(sk, placedAt(m.time).pos + Vec3{facing.x * waveFlown, 1.12f * a.anim.scale, facing.y * waveFlown}, a.anim.yaw, SHOWN_WIDTH, SHOWN_TILT, sk.waveRange - waveFlown, renderer_->effects);
        }
        if (m.cue != AbilityCue::Deploy) continue;
        AbilityZone zone;
        zone.kind = sk.zone.kind, zone.ability = sk.id, zone.build = sk.build;
        zone.time = zone.sinceTick = time - m.time;
        zone.yaw = a.anim.yaw;
        EffectAnchor spot = sk.zone.atStart ? placedAt(0) : sk.zone.follows ? here : placedAt(m.time);
        spot.pos = spot.pos + Vec3{facing.x * sk.zone.ahead, 0, facing.y * sk.zone.ahead};
        zone.pos = spot.pos;
        appendZoneEffect(zone, spot, renderer_->effects);
        projectileModels_.appendZone(zone, camera_.eye, dynamic_);
    }
    embodyCircles(renderer_->effects, first, abilityElement(sk), circledBody(a), float(window_.time()));
    addElementAura(a, sk);
}

EffectAnchor Game::effectAnchor(const Actor& a) const {
    EffectAnchor anchor;
    anchor.pos = a.anim.pos;
    if (!opts_.studio) anchor.up = groundUp(a.anim.pos);
    anchor.yaw = a.anim.yaw;
    anchor.side = a.anim.abilitySide;
    anchor.scale = a.anim.scale;
    return anchor;
}

void Game::addFullLook(const Actor& a, int collection) {
    appendFullLook(collection, float(window_.time()), effectAnchor(a), actorFx_[a.id].chest, renderer_->effects);
}

Vec3 Game::groundUp(const Vec3& pos) const {
    constexpr float REACH = 0.6f;
    const Ground& ground = shownSim().ground();
    const float dx = ground.height(pos.x + REACH, pos.z, pos.y) - ground.height(pos.x - REACH, pos.z, pos.y);
    const float dz = ground.height(pos.x, pos.z + REACH, pos.y) - ground.height(pos.x, pos.z - REACH, pos.y);
    constexpr float STEEPEST = 1.0f;
    if (std::abs(dx) > STEEPEST || std::abs(dz) > STEEPEST) return {0, 1, 0};
    return normalize(Vec3{-dx, 2 * REACH, -dz});
}

void Game::addBodyConditions(const Actor& a) {
    if (a.id == shownSim().player().id) appendElementalAura(renderer_->elementalGlass, float(window_.time()), effectAnchor(a), renderer_->effects);
    if (const BodyCondition condition = bodyCondition(a); condition.any()) appendCondition(condition, float(window_.time()) + float(a.id % 7) * 0.31f, effectAnchor(a), renderer_->effects);
}

void Game::addFlourishes(float dt) {
    for (LiveFlourish& f : flourishes_) f.age += dt;
    std::erase_if(flourishes_, [](const LiveFlourish& f) { return f.age >= flourishLife(f.kind); });
    for (LiveFlourish& f : flourishes_) {
        if (const Actor* by = shownSim().find(f.by); by && f.kind != BodyFlourish::Flashed && f.kind != BodyFlourish::Clash && f.kind != BodyFlourish::Ripple) f.from = by->anim.pos;
        if (const Actor* target = shownSim().find(f.target); target && f.kind != BodyFlourish::Finisher && f.kind != BodyFlourish::Flashed) f.anchor.pos = target->anim.pos;
        appendFlourish(f.kind, f.anchor, f.from, f.age, renderer_->effects);
    }
}

void Game::addAbilityEffects(float dt) {
    const WorldSim& shown = shownSim();
    constexpr float EFFECT_DISTANCE = 90.0f;
    std::vector<EffectShape>& out = renderer_->effects;
    for (LiveEffect& e : liveEffects_) e.age += impactShow_.pictureTime(dt);
    std::erase_if(liveEffects_, [](const LiveEffect& e) {
        const SkillDef& sk = abilityDef(e.ability, e.build);
        return e.age >= markerEffectLife(e.trigger >= 0 ? sk.triggers[size_t(e.trigger)].vfx : sk.markers[size_t(e.marker)].vfx);
    });
    for (const LiveEffect& e : liveEffects_) {
        std::optional<SkillDef> charged;
        if (e.charge > 0) charged = chargedSkill(abilityDef(e.ability, e.build), e.charge);
        const SkillDef& sk = charged ? *charged : abilityDef(e.ability, e.build);
        const size_t first = out.size();
        if (e.trigger >= 0) AbilityVisualController::appendTrigger(sk, e.trigger, sk.triggers[size_t(e.trigger)].vfx, e.anchor, e.from, e.age, out);
        else appendMarkerEffect(sk, e.marker, e.anchor, e.age, out);
        if (e.own && drama_.drawsBrush()) exaggerate(out, first);
        const Actor* maker = shown.find(e.by);
        embodyCircles(out, first, abilityElement(sk, e.trigger >= 0 ? sk.triggers[size_t(e.trigger)].source : -1), maker ? circledBody(*maker) : CircledBody{e.anchor.pos, e.anchor.scale}, float(window_.time()));
    }
    addStrokes(dt);
    addElementBursts(dt);
    addFlourishes(dt);
    addCurrents(dt);
    addThreads();
    for (const Actor& a : shown.actors()) {
        if (!showsMagic(a)) continue;
        if (length(a.anim.pos - camera_.eye) < EFFECT_DISTANCE) addBodyConditions(a);
        if (a.alive() && a.fullLook >= 0 && length(a.anim.pos - camera_.eye) < EFFECT_DISTANCE) addFullLook(a, a.fullLook);
        const SkillDef* sk = runningAbility(a);
        if (!sk || length(a.anim.pos - camera_.eye) > EFFECT_DISTANCE) continue;
        const size_t first = out.size();
        appendBodyEffect(*sk, a.ability.time, effectAnchor(a), a.ability.direction, out);
        if (charging(a)) appendChargeEffect(*sk, std::min(a.ability.held / sk->charge.seconds, 1.0f), float(window_.time()), effectAnchor(a), out);
        embodyCircles(out, first, abilityElement(*sk), circledBody(a), float(window_.time()));
        if (dramatic(a)) addElementAura(a, *sk);
        if (opts_.abilityDebug) appendAbilityDebug(a, out);
    }
    scatterShapeMotes(dt);
    scatterBodyMotes(shown.player(), dt);
    for (const AbilityZone& z : shown.zones()) {
        if (length(z.pos - camera_.eye) > EFFECT_DISTANCE) continue;
        EffectAnchor anchor;
        anchor.pos = z.pos, anchor.yaw = z.yaw, anchor.up = groundUp(z.pos);
        const Actor* maker = shown.find(z.owner);
        const size_t first = out.size();
        if (!maker || showsMagic(*maker)) {
            appendZoneEffect(z, anchor, out);
            scatterZoneMotes(z, dt);
        }
        embodyCircles(out, first, zoneElement(z), {z.pos, 1.0f}, float(window_.time()));
        if (opts_.abilityDebug) appendZoneDebug(z, out);
        projectileModels_.appendZone(z, camera_.eye, dynamic_);
        if ((z.kind == ZoneKind::Fire || z.kind == ZoneKind::Rift) && (!maker || showsMagic(*maker)))
            renderer_->dynamicLights.push_back({z.pos + Vec3{0, 0.7f, 0}, 3.0f + zoneReach(z), Vec3{2.6f, 0.75f, 0.12f} * (0.85f + 0.15f * std::sin(float(window_.time()) * 5.0f + float(z.serial))), 0.0f});
        if ((z.kind == ZoneKind::Sanctum || z.kind == ZoneKind::Judgement) && (!maker || showsMagic(*maker))) {
            const float blazing = z.kind == ZoneKind::Judgement && z.blasted ? 2.5f : 1.0f;
            renderer_->dynamicLights.push_back({z.pos + Vec3{0, 1.4f, 0}, 4.0f + zoneReach(z), Vec3{2.4f, 1.7f, 0.8f} * blazing, 0.0f});
        }
        if ((z.kind == ZoneKind::Coil || z.kind == ZoneKind::Medic) && (!maker || showsMagic(*maker)))
            renderer_->dynamicLights.push_back({z.pos + Vec3{0, 1.7f, 0}, 5.0f, Vec3{0.4f, 1.6f, 2.2f} * (0.8f + 0.2f * std::sin(float(window_.time()) * 23.0f + float(z.serial))), 0.0f});
        if (z.kind == ZoneKind::Beacon || z.kind == ZoneKind::Drone || z.kind == ZoneKind::Relay)
            renderer_->dynamicLights.push_back({z.pos + Vec3{0, 1.2f, 0}, 6.0f, AbilityVisualController::palette(abilityDef(z.ability, z.build)).tone * 3.2f, 0.0f});
    }
    for (const Projectile& pr : shown.projectiles()) {
        const Actor* owner = shown.find(pr.owner);
        if (pr.blade() && length(pr.pos - camera_.eye) <= EFFECT_DISTANCE) appendBladeWave(waveLook(pr), pr.pos, std::atan2(pr.dir.x, pr.dir.y), pr.width, pr.tilt, pr.left, out, pr.climb);
        if (pr.blade() && owner && dramatic(*owner)) scatterWaveMotes(pr, dt);
        if (pr.blade() || !owner || owner->slot < 0 || pr.skill < 0 || pr.skill >= SKILL_SLOTS || length(pr.pos - camera_.eye) > EFFECT_DISTANCE) continue;
        if (pr.petal) {
            appendPetal(pr.pos, std::atan2(pr.dir.x, pr.dir.y), pr.flown, out);
            continue;
        }
        appendProjectileEffect(abilityDef(pr.ability, pr.build), pr.generation, pr.pos, std::atan2(pr.dir.x, pr.dir.y), out, shotThickness(pr), pr.climb);
        if (opts_.abilityDebug) appendProjectileDebug(pr, out);
    }
}

void Game::startDungeon(bool atBoss, int raidBoss) {
    if (!hasDungeon_) switchMap(MapId::Industriebezirk, 0);
    Actor& p = sim_->player();
    if (!hasDungeon_) throw std::runtime_error("Der Lift in die Unterstadt fehlt auf der Karte");
    p.anim.pos = {dungeon_.portal.x, dungeon_.portalY, dungeon_.portal.y};
    sim_->enterInstance();
    if (atBoss && !dungeon_.bossSites.empty()) {
        const int site = raidBoss >= 0 && raidBoss < int(dungeon_.bossSites.size()) ? raidBoss : int(dungeon_.bossSites.size()) - 1;
        sim_->skipToRaidBoss(site);
        const Vec2 at = dungeon_.bossSites[size_t(site)].pos + Vec2{0, -8.0f};
        float k = 0;
        for (Actor& a : sim_->actors())
            if (a.faction == Faction::Player) {
                a.anim.pos = {at.x + (std::fmod(k, 5.0f) - 2.0f) * 1.5f, dungeon_.floorY, at.y - std::floor(k / 5.0f) * 1.5f};
                a.anim.yaw = 0;
                k += 1;
            }
    }
    camFocus_ = sim_->player().anim.pos;
    renderer_->invalidateShadows();
}

void Game::rebuildNpcsForMap() {
    npcsPopulated_ = false;
    if (opts_.studio) {
        npcs_.reset();
        return;
    }
    if (opts_.npcs > 0 && map_.info().townsfolk > 0.0f && authoredMap_.loaded && !authoredMap_.cityNav.nodes.empty()) {
        NpcWorld nw;
        nw.colliders = [](float, float, float, std::vector<Collider>&) {};
        nw.blocked = [this](float x, float z) {
            float hy = 0.0f;
            return !authoredMap_.collision.groundHeight(x, z, NO_HEIGHT, 0.0f, hy);
        };
        nw.reachable = [](float, float) { return true; };
        nw.height = [this](float x, float z) {
            float hy = authoredMap_.scene.groundY;
            authoredMap_.collision.groundHeight(x, z, NO_HEIGHT, 0.0f, hy);
            return hy;
        };
        nw.city = city_.interiors.empty() ? nullptr : &city_;
        npcs_ = std::make_unique<NpcSim>(authoredMap_.cityNav, opts_.seed ^ 0x6e7063u ^ map_.info().salt, std::move(nw));
    } else if (opts_.npcs > 0 && map_.info().townsfolk > 0.0f && !city_.buildings.empty()) {
        NpcWorld nw;
        nw.colliders = [this](float x, float z, float r, std::vector<Collider>& out) { city_.colliders(x, z, r, out); };
        nw.blocked = [this](float x, float z) { return city_.blocked(x, z, 0.3f); };
        nw.reachable = [this](float x, float z) { return city_.reachable(x, z); };
        nw.height = [this](float x, float z) { return city_.floorHeight(x, z, hf_.height(x, z)); };
        nw.city = &city_;
        npcs_ = std::make_unique<NpcSim>(cityNav(city_), opts_.seed ^ 0x6e7063u ^ map_.info().salt, std::move(nw));
    } else {
        npcs_.reset();
    }
}

void Game::applyAuthoredMap() {
    doors_.clear();
    if (sim_) sim_->setDoors(nullptr);
    if (!renderer_) return;
    renderer_->staticPbrScene.clear();
    renderer_->settings.authoredScene = authoredMap_.loaded && !opts_.studio;
    if (!authoredMap_.loaded || opts_.studio) {
        worldStream_.clear();
        renderer_->grass().setGround(nullptr, {});
        renderer_->clearCustomSkyTexture();
        renderer_->setReflectionProbes({});
        renderer_->groundHeightFn = nullptr;
        return;
    }
    const AuthoredScene& sc = authoredMap_.scene;
    goodsMap_ = MapId::Count;
    fallingPieces_.clear();
    eventShow_.stockedMap.reset();
    worldStream_.load(sc, authoredMap_.terrain.get(), *meshes_, pbrBank_, *renderer_);
    renderer_->grass().setGround(
        [cover = GroundCover(authoredMap_.terrain, sc.terrain.materials, authoredMap_.collision, map_.water, map_.id)](float x, float z) { return cover.at(x, z); },
        plantLooks());
    doors_.build(sc);
    if (sim_) sim_->setDoors(&doors_);
    applyWorldDetail();
    std::vector<ReflectionProbe> probes;
    probes.reserve(sc.probes.size());
    for (const AuthoredProbe& ap : sc.probes) {
        ReflectionProbe rp;
        rp.center = ap.pos;
        rp.fadeRadius = ap.radius;
        rp.boxMin = ap.pos - Vec3{ap.radius, ap.radius, ap.radius};
        rp.boxMax = ap.pos + Vec3{ap.radius, ap.radius, ap.radius};
        rp.tint = ap.tint;
        rp.intensity = sc.iblIntensity;
        probes.push_back(rp);
    }
    renderer_->setReflectionProbes(probes);
    renderer_->setIblConfig(sc.ambientBounce, sc.iblIntensity);
    renderer_->setCustomSkyGain(map_.id == MapId::Atoxic ? 1.8f : 2.6f);
    const std::string skyFull = sc.skybox.empty() ? std::string{} : resolveAssetPath(sc.skybox);
    if (!skyFull.empty()) renderer_->setCustomSkyTexture(skyFull);
    else renderer_->clearCustomSkyTexture();
    renderer_->groundHeightFn = [this](float x, float z, float refY) {
        float h = authoredMap_.scene.groundY;
        authoredMap_.collision.groundHeight(x, z, refY, 2.0f, h);
        return h;
    };
}

void Game::installBounceLight() {
    BounceField& field = renderer_->bounceField();
    std::array<Vec3, BOUNCE_SUNS> suns{};
    if (map_.id != MapId::Atoxic)
        for (int k = 0; k < BOUNCE_SUNS; ++k) {
            const float angle = PI * (float(k) + 0.5f) / float(BOUNCE_SUNS);
            suns[size_t(k)] = normalize(Vec3{std::cos(angle), std::sin(angle) * SUN_ARCH, 0.38f});
            suns[size_t(k)] = normalize(Vec3{suns[size_t(k)].x, suns[size_t(k)].y, std::copysign(PAINTED_SUN_SIDE, authoredMap_.scene.sunDir.z)});
        }
    const bool traced = authoredMap_.loaded && !opts_.studio;
    field.setWorld(traced ? &authoredMap_.collision : nullptr, gasLights_, suns, authoredMap_.scene.groundY);
}

void Game::updateBounceLight() {
    const float angle = std::atan2(env_.sunDir.y / SUN_ARCH, env_.sunDir.x);
    renderer_->bounceSlice = std::clamp(angle / PI * float(BOUNCE_SUNS) - 0.5f, 0.0f, float(BOUNCE_SUNS - 1));
    if (renderer_->settings.bounceLight) renderer_->bounceField().follow(camFocus_);
}

void Game::installMapLighting() {
    std::vector<PointLight> lamps;
    std::vector<SteamEmitter> vents;
    for (const CityLight& l : map_.lights) lamps.push_back({l.pos, l.radius, l.colour, l.flicker});
    for (const CitySteam& s : map_.steam) vents.push_back({s.pos, s.dir, 12.0f * s.strength, 0.3f + 0.15f * s.strength});
    if (hasDungeon_) {
        for (const DungeonLight& l : dungeon_.lights)
            if (!l.inside) lamps.push_back({l.pos, l.radius, l.colour, 0.15f});
        for (const SteamVent& v : dungeon_.vents) vents.push_back({v.pos, v.dir, 14.0f * v.radius, 0.45f * v.radius});
    }
    if (opts_.lightsDemo > 0 && sim_) buildLightsDemo(map_.spawn, lamps, vents);
    renderer_->setPointLights(lamps);
    renderer_->setSteamEmitters(vents);
    gasLights_ = std::move(lamps);
    installBounceLight();
    gasLightPoi_.assign(gasLights_.size(), -1);
    gasLightLit_.assign(gasLights_.size(), 1);
    if (npcs_) {
        const auto& pois = npcs_->nav().data().pois;
        for (size_t i = 0; i < map_.lights.size() && i < gasLightPoi_.size(); ++i) {
            if (map_.lights[i].kind != CityLight::GasLamp) continue;
            float bd = 0.8f;
            for (size_t k = 0; k < pois.size(); ++k) {
                if (pois[k].kind != CityNav::PoiKind::LampPost) continue;
                const float d = length(pois[k].pos - Vec2{map_.lights[i].pos.x, map_.lights[i].pos.z});
                if (d < bd) bd = d, gasLightPoi_[i] = int(k);
            }
        }
    }
    ventsBuilt_ = false;
    ventPos_[0].clear();
    ventGain_[0].clear();
    ventPos_[1].clear();
    ventGain_[1].clear();
}

void Game::anchorDungeon() {
    if (!hasDungeon_) return;
    anchorUndercity(dungeon_, map_.elevators[size_t(map_.undercityLift())]);
    std::printf("%s: Lift bei %.0f, %.0f\n", dungeon_.name.c_str(), double(dungeon_.portal.x), double(dungeon_.portal.y));
}

void Game::switchMap(MapId target, int arrivalElevator) {
    if (evolutionMenu_.isOpen()) closeEvolution();
    LoadingScreen loading(window_, *font_, target, opts_.loadingPicture);
    loading.step("Stadtplan", 0.25f);
    renderer_->bounceField().setWorld(nullptr, {}, {}, 0.0f);
    if (!loadAuthoredMap(target, opts_.seed, map_, authoredMap_))
        throw std::runtime_error(fmt("Bearbeitete Bezirkskarte fehlt fuer %s", mapInfo(target).name));
    city_ = map_.city;
    hf_ = map_.hf;
    hasDungeon_ = map_.undercityLift() >= 0;
    anchorDungeon();
    renderer_->setDistrictTheme(int(map_.id));
    applyLightingMode(renderer_->settings);
    sim_->setAuthoredCollision(&authoredMap_.collision);
    loading.step("Bezirk", 0.85f);
    applyAuthoredMap();
    loading.step("Stadtbewohner", 1.0f);
    Vec2 arrival = map_.spawn;
    float yaw = map_.spawnYaw;
    float arrivalY = map_.spawnY;
    if (arrivalElevator >= 0 && arrivalElevator < int(map_.elevators.size())) {
        arrival = map_.elevators[size_t(arrivalElevator)].arrival;
        yaw = map_.elevators[size_t(arrivalElevator)].yaw;
        arrivalY = map_.elevators[size_t(arrivalElevator)].floorY;
    }
    sectors_ = {};
    sim_->changeMap(&map_, hasDungeon_ ? &dungeon_ : nullptr, arrival, yaw, arrivalY);
    rebuildNpcsForMap();
    installMapLighting();
    stockStage();
    minimap_ = std::make_unique<Minimap>(jobs_, hf_, city_, dungeon_, renderer_->uiQuad(), &authoredMap_.collision, districtExtent());
    camFocus_ = sim_->player().anim.pos + Vec3{0, 1.55f, 0};
    camYaw_ = yaw + PI;
    sparks_.clear();
    flashLights_.clear();
    texts_.clear();
    renderer_->invalidateShadows();
    std::printf("Bezirk gewechselt: %s (%zu Objekte)\n", map_.info().name, authoredMap_.scene.props.size());
    std::printf("%s\n", loading.report().c_str());
}

bool Game::triggerElevator(int index) {
    int count = 0;
    for (size_t i = 0; i < map_.elevators.size(); ++i) {
        const ElevatorSite& e = map_.elevators[i];
        if (e.kind != ElevatorSite::Kind::MapLift) continue;
        if (count++ != index) continue;
        sim_->changeMap(&map_, hasDungeon_ ? &dungeon_ : nullptr, e.arrival, e.yaw, e.floorY);
        camFocus_ = sim_->player().anim.pos + Vec3{0, 1.55f, 0};
        camYaw_ = e.yaw;
        return travel_.start(map_.id, int(i), e.to, e.toElevator, e.mode);
    }
    return false;
}

bool Game::teleportInsideBuilding(int index) {
    if (authoredMap_.loaded && !authoredMap_.scene.buildings.empty()) {
        int chosen = -1;
        if (index >= 0 && index < int(authoredMap_.scene.buildings.size()) && !authoredMap_.scene.buildings[size_t(index)].doors.empty()) {
            chosen = index;
        } else {
            for (size_t i = 0; i < authoredMap_.scene.buildings.size(); ++i)
                if (!authoredMap_.scene.buildings[i].doors.empty()) {
                    chosen = int(i);
                    break;
                }
        }
        if (chosen < 0) return false;
        const AuthoredBuilding& ab = authoredMap_.scene.buildings[size_t(chosen)];
        const AuthoredDoor& d = ab.doors[0];
        const Vec2 inward = normalize(Vec2{d.inside.x - d.outside.x, d.inside.z - d.outside.z});
        Vec3 pos = {d.inside.x + inward.x * 0.8f, d.inside.y, d.inside.z + inward.y * 0.8f};
        float fy = pos.y;
        if (authoredMap_.collision.groundHeight(pos.x, pos.z, pos.y, 1.0f, fy)) pos.y = fy;
        Actor& p = sim_->player();
        p.anim.pos = pos;
        p.anim.yaw = std::atan2(inward.x, inward.y);
        p.anim.velocity = {0, 0};
        camFocus_ = p.anim.pos + Vec3{0, 1.55f, 0};
        camYaw_ = std::atan2(-inward.x, -inward.y);
        renderer_->invalidateShadows();
        return true;
    }
    if (city_.interiors.empty()) return false;
    int chosen = -1;
    if (index >= 0 && index < int(city_.interiors.size()) && city_.interiors[size_t(index)].walkable() &&
        !city_.interiors[size_t(index)].doors.empty()) {
        chosen = index;
    } else {
        for (size_t i = 0; i < city_.interiors.size(); ++i)
            if (city_.interiors[i].walkable() && !city_.interiors[i].doors.empty()) {
                chosen = int(i);
                break;
            }
    }
    if (chosen < 0) return false;
    const BuildingInterior& in = city_.interiors[size_t(chosen)];
    const InteriorDoor& d = in.doors[0];
    const Vec2 farAt = d.pos - d.normal * 2.4f;
    const Vec2 nearAt = d.pos - d.normal * 1.4f;
    const Vec2 at = (in.inner.contains(farAt.x, farAt.y, -0.35f) && !in.blocked(farAt.x, farAt.y, 0.35f)) ? farAt : nearAt;
    Actor& p = sim_->player();
    p.anim.pos = {at.x, city_.buildings[size_t(chosen)].baseY + in.floorY, at.y};
    p.anim.yaw = std::atan2(-d.normal.x, -d.normal.y);
    p.anim.velocity = {0, 0};
    camFocus_ = p.anim.pos + Vec3{0, 1.55f, 0};
    camYaw_ = std::atan2(d.normal.x, d.normal.y);
    renderer_->invalidateShadows();
    return true;
}

bool Game::teleportUpstairs(int index) {
    if (city_.interiors.empty()) return false;
    int chosen = -1;
    if (index >= 0 && index < int(city_.interiors.size()) && city_.interiors[size_t(index)].hasUpperFloor &&
        !city_.interiors[size_t(index)].stairs.empty()) {
        chosen = index;
    } else {
        for (size_t i = 0; i < city_.interiors.size(); ++i)
            if (city_.interiors[i].hasUpperFloor && !city_.interiors[i].stairs.empty()) {
                chosen = int(i);
                break;
            }
    }
    if (chosen < 0) return false;
    const BuildingInterior& in = city_.interiors[size_t(chosen)];
    const StairFlight& sf = in.stairs[0];
    const Vec2 dir = normalize(sf.top - sf.bottom);
    const Vec2 land = sf.top + dir * 0.65f;
    const Vec2 uc = in.inner.center();
    const Vec2 at = !in.blockedAt(land.x, land.y, in.upperFloorY + 0.1f, 0.38f) ? land : uc;
    Actor& p = sim_->player();
    p.anim.pos = {at.x, city_.buildings[size_t(chosen)].baseY + in.upperFloorY, at.y};
    const Vec2 look = uc - at;
    p.anim.yaw = length(look) > 0.05f ? std::atan2(look.x, look.y) : 0.0f;
    p.anim.velocity = {0, 0};
    camFocus_ = p.anim.pos + Vec3{0, 1.55f, 0};
    camYaw_ = p.anim.yaw + PI;
    renderer_->invalidateShadows();
    return true;
}

Game::~Game() {
    leaveArena();
    storeSave();
    if (renderer_) renderer_->bounceField().setWorld(nullptr, {}, {}, 0.0f);
}

namespace {
constexpr float SAVE_INTERVAL = 2.0f;
}

void Game::openSave() {
    if (opts_.savePath.empty()) return;
    std::vector<std::string> problems;
    const SaveFile::Opened opened = save_.open(opts_.savePath, problems);
    const std::string path = opts_.savePath.string();
    if (opened == SaveFile::Opened::Refused) {
        std::fprintf(stderr, "Spielstand %s ist nicht lesbar und bleibt unveraendert; diese Sitzung wird nicht gespeichert.\n", path.c_str());
        for (const std::string& problem : problems) std::fprintf(stderr, "  %s\n", problem.c_str());
        return;
    }
    const SaveGame& saved = save_.data();
    restorePins(saved, mapPins_);
    if (opened == SaveFile::Opened::Loaded) std::printf("Spielstand geladen: Stufe %d, %d Kronen (%s)\n", saved.level, saved.coins, path.c_str());
    else std::printf("Neuer Spielstand: %s\n", path.c_str());
    heroStyle_ = saved.appearance;
    if (opened == SaveFile::Opened::Loaded && saved.cls && !opts_.playerChosen) {
        opts_.playerClass = *saved.cls;
        opts_.playerSex = saved.sex;
    }
}

void Game::applySavedOutfit() {
    if (!save_.active() && headwearShown_) return;
    if (save_.active()) restoreOutfit(save_.data(), heroLoadouts_);
    refreshHeroModel(playerLook());
    settleHeroModel();
}

void Game::storeSave() {
    if (!save_.active() || !sim_ || proving_) return;
    SaveGame& save = save_.data();
    sim_->saveProgress(save);
    storeWorld(save);
    save.cls = opts_.playerClass;
    save.sex = opts_.playerSex;
    save.drama = drama_.level();
    save.mix = mix_;
    save.tone = voiceTone_;
    save.headwearShown = headwearShown_;
    save.lensEffects = lensEffects_;
    save.appearance = heroStyle_;
    storeOutfit(heroLoadouts_, save);
    storePins(mapPins_, save);
    if (!save_.store()) std::fprintf(stderr, "Spielstand konnte nicht geschrieben werden: %s\n", save_.path().string().c_str());
}

// ---- AUDIO: everything here only queues mixer commands (no-ops without a device)
void Game::updateAudio(float dt) {
    Input& in = window_.input();
    const bool keys = !menu_.open() && !heroMenu_.isOpen() && !evolutionMenu_.isOpen() && !legendaryMenu_.isOpen();
    if (keys && pressed(in, Control::Mute)) muted_ = !muted_;
    const bool up = keys && pressed(in, Control::VolumeUp);      // "+" on US and QWERTZ
    const bool down = keys && pressed(in, Control::VolumeDown);  // "-" on US and QWERTZ
    if (up || down) {
        mix_.step(MixGroup::Master, up ? 1 : -1);
        volumeShown_ = 1.5f;
    }
    volumeShown_ = std::max(0.0f, volumeShown_ - dt);
    if (!mixer_.enabled()) return;
    GLFWwindow* win = glfwGetCurrentContext();
    const bool focused = !win || glfwGetWindowAttrib(win, GLFW_FOCUSED);
    static float lastMaster = -1;
    const float master = muted_ ? 0.0f : mix_.gain(MixGroup::Master) * (focused ? 1.0f : 0.25f);  // quieter in the background
    if (master != lastMaster) mixer_.setMasterVolume(master), lastMaster = master;
    mixer_.setListener(camera_.eye, normalize(camera_.target - camera_.eye), {0, 1, 0}, sim_->player().anim.pos + Vec3{0, 1.2f, 0});

    auto play = [&](Sfx s, Vec3 at, float gain = 1, float pitch = 1, float maxDist = 40, float priority = 1) {
        PlayParams p;
        p.gain = gain;
        p.pitch = pitch;  // the mixer varies pitch, level and brightness a little on every play
        p.maxDist = maxDist;
        p.priority = priority;
        return mixer_.play(int(s), at, p);
    };
    auto species = [&](const Actor& a) { return archetypeAppearance(archetypeOf(a)).species; };
    const WorldSim& shown = shownSim();
    const int playerId = shown.player().id;
    constexpr float OTHERS_GAIN = 0.6f, TARGET_TICK_GAIN = 0.2f, TARGET_TICK_PAUSE = 1.5f;
    auto nearness = [&](int actor) { return actor == playerId ? 1.0f : OTHERS_GAIN; };
    auto playBlow = [&](const CombatEvent& e, bool ours) {
        PlayParams p;
        const bool kill = e.type == CombatEvent::Kill;
        p.gain = ours ? 1.0f : OTHERS_GAIN;
        p.priority = 3;
        p.duck = ours ? blowDuck(e.critical, kill) : 0.0f;
        if (e.critical) mixer_.play(int(Sfx::HitCritical), e.where, p);
        if (kill) mixer_.play(int(Sfx::Kill), e.where, p);
    };
    bool skillUsed = false;
    voiceGate_.update(dt);
    updateSpeech(dt);
    updateBattleSpeech(dt);
    rewardGate_.update(dt);
    for (auto& g : healGate_) g.second -= dt;
    std::erase_if(healGate_, [](const auto& g) { return g.second <= 0; });
    staffHitByScratch_.clear();
    auto& staffHitBy = staffHitByScratch_;
    soundWallBlow(dt);
    for (const CombatEvent& e : shown.events()) {
        const Actor* att = shown.find(e.attacker);
        const Actor* tgt = shown.find(e.target);
        voiceEvent(e);
        switch (e.type) {
            case CombatEvent::Swing: {  // the weapon through air (game/sim/sound_cues.hpp swingCue)
                if (att && e.attacker == playerId) wallBlow_.left = std::max(animStrikeTime(att->anim), 0.0f) + WALL_BLOW_DELAY;
                const SwingCue c = swingCue(e.style, e.step, e.form);
                if (c.silent) break;
                Vec3 at = e.where + Vec3{0, 1.2f, 0};
                if (c.side != 0 && att) {  // the hand that swings: a little to the attacker's left or right
                    const float yaw = att->anim.yaw;
                    at = at + Vec3{std::cos(yaw), 0, -std::sin(yaw)} * (0.6f * c.side);
                }
                play(c.sfx, at, c.gain * nearness(e.attacker), c.pitch);
                break;
            }
            case CombatEvent::Hit:
            case CombatEvent::Kill: {
                const StruckBody struck = tgt ? struckBody(*tgt) : StruckBody{};
                const bool ours = e.attacker == playerId || e.target == playerId;
                const float level = std::clamp(0.5f + e.damage / 40, 0.5f, 1.0f) * (ours ? 1.0f : OTHERS_GAIN);
                // a melee basic attack in progress may change the hit: shield bash, the cleavers' double chop
                const bool basic = att && (att->anim.action == Action::Attack1 || att->anim.action == Action::Attack2 || att->anim.action == Action::Attack3);
                const HitCue cue = basic ? hitCue(att->anim.attackStyle, att->anim.attackStep, att->anim.attackForm) : HitCue::Material;
                const bool blade = basic && cutsWithBlade(att->anim.attackStyle, att->anim.attackStep, att->anim.attackForm);
                if (cue == HitCue::ShieldBash) play(Sfx::ShieldBash, e.where, std::max(level, 0.9f));
                else play(materialHit(struck, blade), e.where, level, hitPitch(struck.scale));
                if (e.attacker == playerId) wallBlow_.left = 0;
                if (e.critical || e.type == CombatEvent::Kill) playBlow(e, ours);
                if (cue == HitCue::MaterialPlusSecondChop) play(Sfx::CleaverSecondHit, e.where, level * 0.9f);
                if (basic && att->anim.attackStyle == AttackStyle::LanternStaff) staffHitBy.push_back(att->id);
                break;
            }
            case CombatEvent::Absorb: play(Sfx::ShieldAbsorb, e.where, 0.8f); break;
            case CombatEvent::Skill: {
                if (e.attacker == playerId) skillUsed = true;
                Sfx sfx;
                if (att && skillEventSound(att->cls, e.skill, sfx)) play(sfx, e.where, e.attacker == playerId ? 1.0f : 0.75f, 1.0f, 45, 2);
                break;
            }
            case CombatEvent::AbilityMark: {
                Sfx sfx;
                float gain = 0;
                if (att && e.skill >= 0 && e.skill < SKILL_SLOTS && abilityMarkSound(abilityDef(classDef(att->cls).skills[size_t(e.skill)].id, e.build), e.step, sfx, gain)) play(sfx, e.where, gain);
                break;
            }
            case CombatEvent::Evolved:
            case CombatEvent::EchoBlast: {
                constexpr float MIGHTY_GAIN = 0.9f;
                Sfx sfx;
                float gain = 0;
                if (!att || !namesAbility(e) || !evolvedSound(evolvedFrom(e, *att), e.step, sfx, gain, e.type == CombatEvent::EchoBlast)) break;
                play(sfx, e.where, gain, 1.0f, 45, gain >= MIGHTY_GAIN ? 4 : 1);
                if (sfx == Sfx::ParryWave) shoutAfterParry(*att);
                break;
            }
            case CombatEvent::AbilityBroken: play(Sfx::Interrupt, e.where, 0.8f, 0.8f, 45, 4); break;
            case CombatEvent::ZoneTick: play(Sfx::ZoneTick, e.where, 0.6f); break;
            case CombatEvent::SkillRelease:
            case CombatEvent::SkillImpact: break;
            case CombatEvent::Heal: {  // a soft sigh on the healed, at most every 0.4 s per target (heal mist ticks)
                // Funkenglut: the staff's hit (emitted just before, same frame, same healer) heals: a soft crackle
                if (std::find(staffHitBy.begin(), staffHitBy.end(), e.attacker) != staffHitBy.end()) {
                    play(Sfx::SparkHeal, e.where, 0.6f, 1.0f, 30);
                    break;
                }
                auto gate = std::find_if(healGate_.begin(), healGate_.end(), [&](const auto& g) { return g.first == e.target; });
                if (gate != healGate_.end()) break;
                healGate_.push_back({e.target, 0.4f});
                play(Sfx::HealTick, e.where, std::clamp(0.3f + e.damage / 60, 0.3f, 0.8f));
                break;
            }
            case CombatEvent::Telegraph: {  // enemy wind-up: loud, far-reaching and never stolen
                if (att && att->enemy.active()) break;
                const bool boss = att && att->kind == EnemyKind::Boss;
                PlayParams p;
                p.gain = boss ? 0.8f : 0.5f;
                p.minDist = boss ? 12.0f : 6.0f;  // stays loud across the arena: it is a warning
                p.maxDist = boss ? 80.0f : 45.0f;
                p.priority = 8;
                mixer_.play(int(boss ? Sfx::TelegraphBoss : Sfx::TelegraphWarn), e.where + Vec3{0, 1.5f, 0}, p);
                break;
            }
            case CombatEvent::Impact: soundImpact(e, att); break;
            case CombatEvent::Shot:  // basic rifle shot (every 0.42 s): its own light report, kept below the skill shot
                play(Sfx::RifleShot, e.where, e.attacker == playerId ? 0.6f : 0.4f, 1.0f, 45, 1);
                break;
            case CombatEvent::Interrupt: play(Sfx::Interrupt, e.where, 1.0f, 1.0f, 45, 4); break;
            case CombatEvent::SkyBolt: play(Sfx::SkyBolt, e.where, std::min(1.0f, 0.55f + 0.2f * e.damage), e.damage > 2 ? 0.75f : 1.0f, 70, 2); break;
            case CombatEvent::DroneHook: play(Sfx::HookThrow, e.where, 0.55f * nearness(e.attacker), 1.35f, 60, 1); break;
            case CombatEvent::FenceShock: play(Sfx::PoleClash, e.where, 0.5f * nearness(e.attacker), 1.1f, 60, 1); break;
            case CombatEvent::Beam: play(Sfx::LiveRope, e.where, 0.45f * nearness(e.attacker), 1.3f, 60, 1); break;
            case CombatEvent::FieldCollapse:
                play(Sfx::Suction, e.where, nearness(e.attacker), 0.8f, 60, 3);
                play(Sfx::ElectricArc, e.where, 0.8f * nearness(e.attacker), 0.8f, 60, 2);
                break;
            case CombatEvent::RopeRide: {
                const bool live = e.skill >= 0 && abilityDef(e.ability, e.build).surgeTime > 0;
                play(Sfx::HookThrow, e.where, 0.7f * nearness(e.attacker), 1.2f, 60, 1);
                if (live) play(Sfx::LiveRope, e.where, 0.8f * nearness(e.attacker), 1.0f, 60, 1);
                break;
            }
            case CombatEvent::Crash: play(Sfx::HitMetal, e.where, 0.7f, 0.7f, 40, 1); break;
            case CombatEvent::Blast:
                if (e.skill >= 0 && ZoneKind(e.step) == ZoneKind::Golem) {
                    play(Sfx::GolemSlam, e.where, 1.0f, 1.0f, 70, 3);
                    break;
                }
                play(Sfx::GrenadeBlast, e.where, e.skill >= 0 ? 0.85f : 0.5f, e.skill >= 0 ? 1.0f : 1.25f, e.skill >= 0 ? 70.0f : 50.0f, 2); break;
            case CombatEvent::PerfectDodge: play(Sfx::PerfectDodge, e.where, 1.0f, 1.0f, 35, 4); break;
            case CombatEvent::Cracked: play(Sfx::IceFreeze, e.where, 0.45f, 1.5f); break;
            case CombatEvent::CloneStrike: play(Sfx::BladeLaunch, e.where, 0.35f, 1.3f); break;
            case CombatEvent::Flourish:
                shoutAtFlourish(e);
                if (BodyFlourish(e.step) == BodyFlourish::Shattered) play(Sfx::IceShatter, e.where, 0.85f, 1.0f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::Frozen) play(Sfx::IceFreeze, e.where, 0.6f);
                if (BodyFlourish(e.step) == BodyFlourish::Slammed) play(Sfx::FoeSlam, e.where, 0.9f, 1.0f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::Swapped) play(Sfx::IceSwap, e.where, 0.9f, 1.0f, 45, 3);
                if (Sfx healer; remedySound(BodyFlourish(e.step), healer)) play(healer, e.where, BodyFlourish(e.step) == BodyFlourish::Saved ? 0.9f : 0.4f, 1.0f, 40, 1);
                if (BodyFlourish(e.step) == BodyFlourish::Ruptured) play(Sfx::CleaverFinisher, e.where, 0.8f, 1.2f, 40, 3);
                if (BodyFlourish(e.step) == BodyFlourish::Collapsed) play(Sfx::NatureBurst, e.where, 0.8f, 0.8f, 40, 3);
                if (BodyFlourish(e.step) == BodyFlourish::CutsOpen) play(Sfx::ShadowBurst, e.where, 0.85f, 1.1f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::PetalGone) play(Sfx::NatureBurst, e.where, 0.3f, 1.4f, 30, 2);
                if (BodyFlourish(e.step) == BodyFlourish::PreyFull) play(Sfx::StormCut, e.where, 0.8f, 1.1f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::ToxinSpent) play(Sfx::NatureBurst, e.where, 0.4f, 0.9f, 35, 2);
                if (BodyFlourish(e.step) == BodyFlourish::Quaked) play(Sfx::ImpactQuake, e.where, 0.85f, 1.0f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::Clash) play(Sfx::StormBurst, e.where, 0.8f, 1.0f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::Ripple) play(Sfx::Suction, e.where, 0.25f, 1.5f, 30, 2);
                if (BodyFlourish(e.step) == BodyFlourish::Undertow) play(Sfx::Suction, e.where, 0.9f, 0.8f, 45, 3);
                if (BodyFlourish(e.step) == BodyFlourish::ThornStrike) play(Sfx::HitBlade, e.where, 0.45f, 1.3f, 30, 2);
                if (BodyFlourish(e.step) == BodyFlourish::Flashed) play(Sfx::PerfectDodge, e.where, 0.35f, 1.35f, 35, 2);
                if (BodyFlourish(e.step) == BodyFlourish::ShadeStrikes) play(Sfx::ShadowBurst, e.where, 0.35f, 1.35f, 30, 2);
                if (BodyFlourish(e.step) == BodyFlourish::ThreadSnaps) play(Sfx::IceShatter, e.where, 0.3f, 1.6f, 30, 2);
                if (BodyFlourish(e.step) == BodyFlourish::BurntOut) play(Sfx::FireIgnite, e.where, 0.9f, 0.8f, 40, 3);
                break;
        }
    }
    // telegraph starts / ends: the grenade's fuse loop and blast, the release of enemy area attacks
    telegraphWatch_.update(
        sim_->telegraphs(),
        [&](const Telegraph& t) -> uint32_t {
            if (t.from != Faction::Player || t.heal || t.tick > 0) return 0;  // the barrage's shells are Blast events
            PlayParams p;
            p.loop = true;
            p.gain = 0.55f;
            p.maxDist = 30;
            p.priority = 4;
            return mixer_.play(int(Sfx::GrenadeFuse), {t.center.x, sim_->ground().height(t.center.x, t.center.y) + 0.3f, t.center.y}, p);
        },
        [&](const TelegraphWatch::Item& it) {
            mixer_.stop(it.voice);
            soundLanding(it);
        },
        [&](const Telegraph& t) {
            const Actor* owner = sim_->find(t.owner);
            const EnemyDef* def = owner && owner->enemy.ability >= 0 ? sim_->enemyDef(*owner) : nullptr;
            return def ? std::optional(def->abilities[size_t(owner->enemy.ability)].kind) : std::nullopt;
        });
    // interface: skill click / "not ready", target switch, group panel
    if (audioSkillPressed_ >= 0 && sim_->player().alive()) playInterface(skillUsed ? Sfx::UiSkill : Sfx::UiDenied, skillUsed ? 0.3f : 0.6f);
    audioSkillPressed_ = -1;
    {
        const Actor& p = sim_->player();
        int focus = 0;
        float best = 14;  // same pick as the HUD's focus frame
        for (const Actor& a : sim_->actors())
            if (a.faction != Faction::Player && a.alive())
                if (const float d = length(a.anim.pos - p.anim.pos); d < best) best = d, focus = a.id;
        targetTickGate_ -= dt;
        if (focus != audioFocus_ && focus && targetTickGate_ <= 0) playInterface(Sfx::UiTarget, TARGET_TICK_GAIN), targetTickGate_ = TARGET_TICK_PAUSE;
        audioFocus_ = focus;
    }
    if (partyPanel_ != audioPanel_) playInterface(partyPanel_ ? Sfx::UiPanelOpen : Sfx::UiPanelClose, 0.6f);
    audioPanel_ = partyPanel_;
    updateMenuSounds();
    updateChestSound();
    updateAmbience(dt);
    updateRain(dt);
    updateWorldSounds(dt);
    updateMusic(dt);
    updateTitanVoice();
    audioTrackScratch_.clear();
    audioTrackScratch_.reserve(sim_->actors().size());
    for (const Actor& a : sim_->actors()) {
        const CharacterState& s = a.anim;
        AudioTrack t{a.id, s.walkPhase, 0, s.airborne, s.action, a.enemy.ability};
        auto it = std::find_if(audioTrack_.begin(), audioTrack_.end(), [&](const AudioTrack& o) { return o.id == a.id; });
        const bool near = length(s.pos - sim_->player().anim.pos) < 35;
        if (it != audioTrack_.end()) warnOfAbility(a, it->ability);
        if (it != audioTrack_.end() && near && a.alive()) {
            const Species sp = species(a);
            const float lightK = sp == Species::Ratfolk ? 0.6f : 1.0f;
            if (!s.airborne && !it->airborne && a.speed > 0.3f && footfalls(it->phase, s.walkPhase)) {
                const float gain = std::clamp(0.35f + a.speed * 0.08f, 0.3f, 0.9f) * lightK;
                stepSounds(a, gain, sp == Species::Ratfolk ? 1.25f : 1.0f);
            }
            t.fall = s.airborne ? std::min(it->fall, s.vertVel) : 0;
            if (it->airborne && !s.airborne) play(Sfx::Land, s.pos, std::clamp(-it->fall / 8, 0.25f, 1.2f) * lightK);
            if (s.action == Action::Dodge && it->action != Action::Dodge) play(sp == Species::Automaton ? Sfx::DodgeAutomaton : Sfx::Dodge, s.pos + Vec3{0, 0.8f, 0}, 0.9f);
        }
        audioTrackScratch_.push_back(t);
    }
    audioTrack_.swap(audioTrackScratch_);
}

void Game::updateAmbience(float dt) {
    const Actor& pl = sim_->player();
    const bool under = sim_->run().active;
    // beds: one non-spatial loop each, always running; their gains crossfade by place
    constexpr Sfx bedSfx[BEDS] = {Sfx::LoopWorld, Sfx::LoopCity, Sfx::LoopUndercity};
    const float surfaceMask = map_.info().ambience == MapAmbience::Streets ? 1.0f : hf_.plateauMask(pl.anim.pos.x, pl.anim.pos.z);
    const BedWeights target = bedTargets(under, under ? 0.0f : surfaceMask);
    if (!bedsSnapped_) beds_.snap(target), bedsSnapped_ = true;
    beds_.update(target, dt);
    for (size_t b = 0; b < BEDS; ++b) {
        if (!bedVoice_[b]) {
            PlayParams p;
            p.bus = Bus::Ambience;
            p.spatial = false;
            p.loop = true;
            p.gain = 0;
            p.reverb = 0;
            p.priority = NEVER_STEAL;
            bedVoice_[b] = mixer_.play(int(bedSfx[b]), {}, p);
            bedGainSent_[b] = -1;
        }
        const float g = beds_.gain(Bed(b)) * bedLevel(Bed(b));
        if (std::abs(g - bedGainSent_[b]) > 0.002f) mixer_.setGain(bedVoice_[b], g), bedGainSent_[b] = g;
    }
    const ReverbSetting rv = environmentReverb(beds_.weights());
    if (std::abs(rv.wet - reverbSent_.wet) + std::abs(rv.room - reverbSent_.room) > 0.002f) {
        mixer_.setReverb(rv.wet, rv.room, rv.damp);
        reverbSent_ = rv;
    }
    // steam vents near the listener: a few looping hisses, started / stopped by distance
    if (!ventsBuilt_) {
        ventsBuilt_ = true;
        for (const CitySteam& c : city_.steam)
            if (c.strength <= 1.2f) ventPos_[0].push_back(c.pos), ventGain_[0].push_back(std::clamp(c.strength, 0.35f, 1.0f));
        if (hasDungeon_)
            for (const SteamVent& v : dungeon_.vents) {
                ventPos_[v.inside ? 1 : 0].push_back(v.pos);
                ventGain_[v.inside ? 1 : 0].push_back(std::clamp(v.radius, 0.5f, 1.2f));
            }
    }
    const int list = under ? 1 : 0;
    ventPool_.update(
        camera_.eye, ventPos_[size_t(list)], list,
        [&](int i) -> uint32_t {
            PlayParams p;
            p.bus = Bus::Ambience;
            p.loop = true;
            p.gain = 0.3f * ventGain_[size_t(list)][size_t(i)];
            p.pitch = 0.85f + 0.3f * float(hashToFloat(hash2(77, i, list)));
            p.minDist = 1.5f;
            p.maxDist = ventPool_.stopDist;
            p.priority = 2;
            p.reverb = 0.4f;
            return mixer_.play(int(Sfx::LoopVent), ventPos_[size_t(list)][size_t(i)], p);
        },
        [&](uint32_t h) { mixer_.stop(h); });
    // scattered one-shots around the listener: clanks in the streets, drips and groaning pipes below,
    // now and then a clank of the far-off city out on the moor
    auto accent = [&](size_t k, float weight, Sfx s, float minGap, float maxGap, float rMin, float rMax, float gain) {
        if (weight < 0.3f) return;
        if ((accentTimer_[k] -= dt) > 0) return;
        accentTimer_[k] = float(fx_.range(minGap, maxGap));
        const float ang = float(fx_.range(0, 2 * PI)), r = float(fx_.range(rMin, rMax));
        PlayParams p;
        p.bus = Bus::Ambience;
        p.gain = gain * weight;
        p.pitch = float(fx_.range(0.85, 1.15));
        p.maxDist = rMax + 15;
        p.minDist = 3;
        p.reverb = 0.8f;
        p.priority = 0.5f;
        mixer_.play(int(s), camera_.eye + Vec3{std::sin(ang) * r, float(fx_.range(-1.0, 5.0)), std::cos(ang) * r}, p);
    };
    accent(0, beds_.weight(Bed::City), Sfx::AmbClank, 8, 20, 10, 28, 0.5f);
    accent(1, beds_.weight(Bed::Undercity), Sfx::AmbDrip, 0.8f, 3.5f, 3, 14, 0.45f);
    accent(2, beds_.weight(Bed::Undercity), Sfx::AmbGroan, 9, 20, 8, 25, 0.7f);
    accent(3, beds_.weight(Bed::World), Sfx::AmbClank, 8, 16, 30, 40, 0.35f);
}
// ---- /AUDIO

namespace {
constexpr float SMALLEST_SHOWN_HEAL = 0.5f;
}

void Game::glowBreathLamps(const Model& model, int breath) {
    constexpr float FIRST_LAMP = 0.166f, LAMP_STEP = 0.0624f, LAMP_HEIGHT = -0.07f, LAMP_SIZE = 0.05f, SHOWN_SECONDS = 0.04f;
    const Vec3 teal{0.16f, 0.95f, 0.88f};
    for (size_t k = 0; k < std::min(partScratch_.size(), model.rigid.size()); ++k) {
        const Part& part = model.rigid[k];
        if (part.hand != 1 || part.motion != 0) continue;
        for (int lamp = 0; lamp < breath; ++lamp)
            for (const float side : {-0.012f, 0.012f})
                sparks_.push_back({partScratch_[k].transformPoint({side, LAMP_HEIGHT, FIRST_LAMP + LAMP_STEP * float(lamp)}), {}, SHOWN_SECONDS, 0.01f, LAMP_SIZE, teal, true, 0});
        return;
    }
}

void Game::addRigidPart(Model& model, const Appearance& look, const RigidPart& p, const std::array<MeshHandle, CharacterModel::LODS>& lods) {
    model.rigid.push_back({p.bone, lods, p.local, p.slot, p.stowBone, p.stowLocal, p.motion, p.hand, p.pivot, p.axis, p.amount});
    if (Vec3 own; partAlbedo(look, p.hand, CharSlot(p.slot), own)) model.rigid.back().ownColour = own;
    if (model.reach == StowReach::None && p.bone == humanoidRig().hand[1]) model.reach = p.reach;
}

void Game::buildCharacterModels() {
    // sculpting + simplification takes ~1 s per archetype: build them all in parallel
    std::array<CharacterModel, size_t(Archetype::Count)> built;
    jobs_.parallelFor(int(Archetype::Count), 1, [&](int b, int e) {
        BuildOptions options;
        options.policy = opts_.characterLod;
        for (int i = b; i < e; ++i) built[size_t(i)] = buildCharacter(appearanceOf(Archetype(i)), options);
    });
    for (size_t i = 0; i < built.size(); ++i) {
        for (int lod = 0; lod < CharacterModel::LODS; ++lod)
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const MeshData& md = built[i].lods[size_t(lod)].slots[size_t(s)];
                if (!md.indices.empty()) models_[i].slots[size_t(lod)][size_t(s)] = meshes_->add(md);
            }
        for (const RigidPart& p : built[i].rigid) {
            std::array<MeshHandle, CharacterModel::LODS> lods{};
            for (int lod = 0; lod < CharacterModel::LODS; ++lod)
                if (!p.lods[size_t(lod)].indices.empty()) lods[size_t(lod)] = meshes_->add(p.lods[size_t(lod)]);
            addRigidPart(models_[i], appearanceOf(Archetype(i)), p, lods);
        }
        models_[i].vents = std::move(built[i].vents);
        models_[i].skel = std::move(built[i].skel);
        models_[i].inverseBind = std::move(built[i].inverseBind);
        models_[i].face = built[i].face;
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
    camDistMax_ = std::max(FARTHEST_ZOOM, distance);
    camColState_ = {};
}

void Game::setFlyCamera(float dx, float altitude, float dz, float yawDeg, float pitchDeg, float fovDeg) {
    flyCam_ = true;
    flyDx_ = dx;
    flyAlt_ = altitude;
    flyDz_ = dz;
    flyYaw_ = yawDeg * PI / 180.0f;
    flyPitch_ = std::clamp(pitchDeg, -85.0f, 85.0f) * PI / 180.0f;
    flyFov_ = std::clamp(fovDeg, 25.0f, 110.0f) * PI / 180.0f;
}

bool Game::updateDistrictMap(Input& in) {
    if (menu_.open()) return false;
    const bool elsewhere = sim_->run().active || travel_.active();
    const bool toggled = pressed(in, Control::DistrictMap);
    if (!districtMap_) return districtMap_ = toggled && !elsewhere;
    if (toggled || elsewhere || pressed(in, Control::Menu)) districtMap_ = false;
    else readMapMouse(in);
    return true;
}

void Game::readMapMouse(Input& in) {
    constexpr float PIN_REACH = 14.0f;  // 1080p px
    const bool left = in.mousePressed(key::MOUSE_LEFT), right = in.mousePressed(key::MOUSE_RIGHT);
    if (window_.mouseCaptured() || (!left && !right)) return;
    const float ratio = float(window_.pixelRatio()), u = hudScale() / 2;
    Vec2 at;
    float metresPerPx = 1;
    if (!minimap_->districtPoint(window_.framebufferWidth(), window_.framebufferHeight(), u, {float(in.mouseX) * ratio, float(in.mouseY) * ratio}, at, metresPerPx)) return;
    if (left) pins().click(at, PIN_REACH * u * metresPerPx);
    else pins().remove(at, PIN_REACH * u * metresPerPx);
}

/** The built-up part of the map: streets, stations and lifts with some land around them. */
Rect Game::districtExtent() const {
    constexpr float SURROUNDINGS = 140.0f;
    if (!authoredMap_.loaded || authoredMap_.cityNav.nodes.empty()) return city_.bounds;
    const Vec2 first = authoredMap_.cityNav.nodes.front().pos;
    Rect r{first.x, first.y, first.x, first.y};
    auto include = [&](Vec2 p) { r = {std::min(r.x0, p.x), std::min(r.z0, p.y), std::max(r.x1, p.x), std::max(r.z1, p.y)}; };
    for (const CityNav::Node& n : authoredMap_.cityNav.nodes) include(n.pos);
    for (const ElevatorSite& e : map_.elevators) include(e.pos);
    return {r.x0 - SURROUNDINGS, r.z0 - SURROUNDINGS, r.x1 + SURROUNDINGS, r.z1 + SURROUNDINGS};
}

void Game::updateMouseLook(Input& in, double mouseDx, double mouseDy) {
    if (!window_.mouseCaptured()) {  // action camera: a click into the game catches the mouse (Esc frees it)
        if (pressed(in, Control::Attack) || pressed(in, Control::LockOn)) {
            window_.captureMouse(true);
            attackSwallowed_ = true;
        }
        return;
    }
    if (!lockTarget_) camYaw_ -= float(mouseDx) * MOUSE_YAW_SPEED;
    camPitch_ = std::clamp(camPitch_ + float(mouseDy) * MOUSE_PITCH_SPEED, CAMERA_PITCH_MIN, CAMERA_PITCH_MAX);
}

int Game::pickLockTarget() {
    const Actor& p = sim_->player();
    const Vec2 fwd{-std::sin(camYaw_), -std::cos(camYaw_)};
    int best = 0;
    float bestScore = 1e9f;
    for (const Actor& o : sim_->actors()) {
        if (o.faction == p.faction || !o.alive() || o.instance != p.instance) continue;
        const Vec2 d{o.anim.pos.x - p.anim.pos.x, o.anim.pos.z - p.anim.pos.z};
        const float dist = length(d);
        if (dist > LOCK_RANGE || dist < 0.3f) continue;
        const float off = std::abs(std::remainder(std::atan2(d.x, d.y) - std::atan2(fwd.x, fwd.y), 2 * PI));
        if (off > LOCK_MAX_ANGLE) continue;
        const float score = off + dist / LOCK_RANGE;
        if (score < bestScore) bestScore = score, best = o.id;
    }
    return best;
}

void Game::updateLockOn(const Input& in, float dt) {
    if (!held(in, Control::LockOn) || !window_.mouseCaptured()) {  // released: back to the free camera
        lockTarget_ = 0;
        return;
    }
    if (pressed(in, Control::LockOn) || !lockTarget_) lockTarget_ = pickLockTarget();  // holding on empty air keeps looking
    if (!lockTarget_) return;
    const Actor& p = sim_->player();
    const Actor* t = sim_->find(lockTarget_);
    const Vec2 d = t ? Vec2{t->anim.pos.x - p.anim.pos.x, t->anim.pos.z - p.anim.pos.z} : Vec2{0, 0};
    if (!t || !t->alive() || t->instance != p.instance || length(d) > LOCK_RANGE + LOCK_RELEASE_MARGIN || !p.alive()) {
        lockTarget_ = 0;
        return;
    }
    if (length(d) < 0.5f) return;
    const float want = std::atan2(-d.x, -d.y);  // the camera looks along -back: from behind the player onto the target
    camYaw_ += std::remainder(want - camYaw_, 2 * PI) * (1.0f - std::exp(-dt * LOCK_TURN_RATE));
}

bool Game::crosshairPoint(Vec3& out) const {
    const Vec3 dir = normalize(camera_.target - camera_.eye);
    const Ground& ground = sim_->ground();
    const float start = length(camera_.target - camera_.eye);
    for (float t = start; t <= CROSSHAIR_REACH; t += CROSSHAIR_STEP) {
        const Vec3 q = camera_.eye + dir * t;
        if (q.y <= ground.height(q.x, q.z)) {
            out = q;
            return true;
        }
    }
    out = camera_.eye + dir * CROSSHAIR_FAR_AIM;
    return false;
}

void Game::update(float dt) {
    Input& in = window_.input();
    artStyleShown_ = std::max(0.0f, artStyleShown_ - dt);
    if (!held(in, Control::Attack)) attackSwallowed_ = false;
    // ---- MENU: Escape opens the pause menu; while it is open (or was at the start of this frame, so the click or
    // key that closed it does not act too) the player's character, the camera and the game hotkeys ignore input.
    // The world keeps running.
    const bool heroMenuActive = updateHeroMenu(in);
    const bool menuOpen = heroMenuActive || updateEvolution(in) || updateLegendary(in) || updateDistrictMap(in) || updateMenu(in);
    if (heroMenu_.isOpen() || evolutionMenu_.isOpen() || legendaryMenu_.isOpen() || menu_.open()) districtMap_ = mapTookMouse_ = false;
    double mdx = 0, mdy = 0;
    in.consumeMouseDelta(mdx, mdy);
    if (heroMenu_.isOpen()) {
        updateHeroCamera(in, mdx, mdy, dt);
    } else if (menuOpen) {
        const float wheel = float(in.consumeWheel());
        if (legendaryMenu_.isOpen()) lookAroundHero(in, float(mdx), wheel);
        if (window_.mouseCaptured()) {  // free cursor for the menu
            mapTookMouse_ = districtMap_;
            window_.captureMouse(false);
        }
        if (mapTookMouse_ && !districtMap_) {
            window_.captureMouse(true);
            mapTookMouse_ = false;
        }
    } else {
        if (pressed(in, Control::Hud)) hudVisible_ = !hudVisible_;
        if (pressed(in, Control::Profiler)) profiler_ = !profiler_;
        if (pressed(in, Control::Fullscreen)) window_.setFullscreen(!window_.fullscreen());
        if (pressed(in, Control::Quality)) {  // cycle quality presets (textures keep their load-time resolution)
            opts_.quality = Quality((int(opts_.quality) + 1) % 5);
            applyRenderSettings(RenderSettings::preset(opts_.quality));
            std::printf("Qualitaet: %s\n", qualityName(opts_.quality));
        }
        RenderSettings& rs = renderer_->settings;
        if (pressed(in, Control::Style)) cycleArtStyle();
        if (in.wasPressed(LIGHTING_MODE_KEY)) toggleLightingMode();
        const bool control = in.isDown(GLFW_KEY_LEFT_CONTROL) || in.isDown(GLFW_KEY_RIGHT_CONTROL);
        if (control && in.wasPressed(DISTRICT_KEY)) steerDistrictByHand(in.isDown(GLFW_KEY_LEFT_SHIFT) || in.isDown(GLFW_KEY_RIGHT_SHIFT));
        if (control && in.wasPressed(HORDE_KEY)) summonHorde();
        if (in.wasPressed(GLFW_KEY_F7)) {
            opts_.armorTier = (opts_.armorTier + 1) % 3;
            opts_.showcaseLegendaryWeapons = opts_.armorTier == 2;
            if (opts_.armorTier == 2) {
                const Actor& pl = sim_->player();
                const Sfx sfx = pl.cls == ClassId::Bollwerk    ? Sfx::LegBollwerkChime
                                : pl.cls == ClassId::Feldscher ? Sfx::LegFeldscherResonance
                                : pl.cls == ClassId::Klinge    ? Sfx::LegKlingeWhisper
                                                               : Sfx::LegSchuetzeHum;
                PlayParams pp;
                pp.gain = 0.85f;
                mixer_.play(int(sfx), pl.anim.pos + Vec3{0, 1.3f, 0}, pp);
            }
        }
        if (pressed(in, Control::Shadows)) rs.shadows = !rs.shadows;  // the number keys are the class skills
        if (pressed(in, Control::Ssao)) rs.ssao = !rs.ssao;
        if (pressed(in, Control::Bloom)) rs.bloom = !rs.bloom;
        if (pressed(in, Control::Fxaa)) rs.fxaa = !rs.fxaa;
        if (pressed(in, Control::Grass)) rs.grass = !rs.grass;
        if (pressed(in, Control::Vegetation)) rs.vegetation = !rs.vegetation;
        // group panel: fill the empty seats with bots / send the last bot away
        if (pressed(in, Control::PartyPanel)) partyPanel_ = !partyPanel_;
        if (pressed(in, Control::WorldPanel)) worldPanel_ = !worldPanel_;
        if (partyPanel_ && pressed(in, Control::PartyFill)) sim_->fillParty(PARTY_SIZE);
        if (partyPanel_ && pressed(in, Control::PartyRemove)) sim_->removeBot();
        if (pressed(in, Control::MinimapNorth)) minimap_->toggleNorthUp();  // MINIMAP: north-up / turn with the camera
        if (pressed(in, Control::TimeLapse)) timeScale_ = timeScale_ == 1 ? 120 : 1;

        updateMouseLook(in, mdx, mdy);
        updateLockOn(in, dt);
        if (held(in, Control::TurnLeft)) camYaw_ += dt * 2;
        if (held(in, Control::TurnRight)) camYaw_ -= dt * 2;
        zoomBy(float(in.consumeWheel()));
    }
    // ---- /MENU
    if (menuOpen && held(in, Control::Attack)) attackSwallowed_ = true;
    hours_ = std::fmod(hours_ + dt * timeScale_ / 60.0f * (24.0f / 40.0f), 24.0f);  // 40 real minutes per day

    // camera-relative movement
    const Vec2 fwd{-std::sin(camYaw_), -std::cos(camYaw_)};
    const Vec2 right{-fwd.y, fwd.x};
    Vec2 mv{0, 0};
    if (held(in, Control::MoveForward)) mv = mv + fwd;
    if (held(in, Control::MoveBack)) mv = mv - fwd;
    if (held(in, Control::MoveRight)) mv = mv + right;
    if (held(in, Control::MoveLeft)) mv = mv - right;
    if (length(mv) > 1) mv = mv * (1.0f / length(mv));
    PlayerInput pin;
    pin.move = mv;
    pin.aim = fwd;
    if (Vec3 aimAt; showcase_ < 0) {  // aim along the crosshair ray: from the player to where it meets the world
        pin.hasAimPoint = crosshairPoint(aimAt);
        pin.aimPoint = {aimAt.x, aimAt.z};
        const Vec2 toCrosshair = pin.aimPoint - Vec2{sim_->player().anim.pos.x, sim_->player().anim.pos.z};
        if (length(toCrosshair) > CROSSHAIR_MIN_AIM) pin.aim = toCrosshair * (1.0f / length(toCrosshair));
    }
    pin.target = lockTarget_;
    pin.aimsDown = camPitch_ > STEEPLY_DOWN;
    pin.aimRise = std::tan(-camPitch_);
    pin.sprint = held(in, Control::Sprint);
    pin.attack = (held(in, Control::Attack) || pressed(in, Control::Attack)) && !attackSwallowed_;
    pin.dodge = pressed(in, Control::Dodge);
    pin.jump = pressed(in, Control::Jump);
    pin.jumpHeld = held(in, Control::Jump);
    pin.toggleWeapon = pressed(in, Control::ToggleWeapon);  // US key names Z and Y: also the Z key of QWERTZ layouts
    pin.interact = pressed(in, Control::Interact);
    if (const int k = pressedIndex(in, Control::Skills); k >= 0 && k < SKILL_SLOTS) pin.skill = k;
    pin.heldSkill = pin.skill >= 0 ? pin.skill : heldSkillKey(in);
    if (filmShown() && (menuOpen || pin.jump)) endFilm(), pin.jump = pin.jumpHeld = false;
    if (menuOpen || filmShown()) {
        const float facing = sim_->player().anim.yaw;
        pin = PlayerInput{};
        pin.aim = heroMenuActive ? Vec2{std::sin(facing), std::cos(facing)} : fwd;
    }
    if (autoplay_ && !menuOpen && sim_->player().alive()) {  // headless demo: the player's seat is driven like a bot's
        const bool interact = pin.interact;
        pin = sim_->botIntent(sim_->player(), dt);
        pin.interact = interact;
    }
    audioSkillPressed_ = autoplay_ ? -1 : pin.skill;  // AUDIO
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
    if (flyingAutoplay_) {
        constexpr float FIGHTING_HEIGHT = 8.0f;
        const Vec3 at = sim_->player().anim.pos;
        const float height = at.y - sim_->ground().height(at.x, at.z, at.y);
        pin.jump = !sim_->player().anim.airborne;
        pin.jumpHeld = height < FIGHTING_HEIGHT;
    }
    if (debugFlight_) {
        ++frame_;
        pin.jump = frame_ == 1;
        pin.jumpHeld = true;
        constexpr int DEBUG_FLIGHT_TURN_START = 40;
        constexpr float DEBUG_FLIGHT_TURN_RATE = 0.025f;
        constexpr int DEBUG_DODGE_EVERY = 60;
        pin.dodge = frame_ % DEBUG_DODGE_EVERY == DEBUG_DODGE_EVERY / 2;
        if (frame_ > DEBUG_FLIGHT_TURN_START) {
            const float heading = float(frame_ - DEBUG_FLIGHT_TURN_START) * DEBUG_FLIGHT_TURN_RATE;
            pin.move = {std::sin(heading), std::cos(heading)};
        }
    }
    dressForAnimation(*sim_);
    {  // HUD feedback: a refused key flashes its slot / the Energie bar, a returning charge flashes once
        const Actor& p = sim_->player();
        for (int k = 0; k < SKILL_SLOTS; ++k) {
            const size_t i = size_t(k);
            skillDenied_[i] = std::max(0.0f, skillDenied_[i] - dt);
            skillReadyFlash_[i] = std::max(0.0f, skillReadyFlash_[i] - dt);
            const bool ready = skillReady(p, k);
            if (readyKnown_ && ready && !lastReady_[i]) skillReadyFlash_[i] = 0.35f;
            lastReady_[i] = ready;
        }
        readyKnown_ = true;
        if (pin.skill >= 0 && pin.skill < SKILL_SLOTS && !skillReady(p, pin.skill) && !sim_->canSwap(p, pin.skill) && !sim_->fieldToCollapse(p, pin.skill)) skillDenied_[size_t(pin.skill)] = 0.45f;
        dodgeDenied_ = std::max(0.0f, dodgeDenied_ - dt);
        if (pin.dodge && p.alive() && p.energy < WorldSim::movesOf(p).dodge.energy) dodgeDenied_ = 0.45f;
    }
    travel_.update(dt);
    if (travel_.swapNow()) {
        switchMap(travel_.to(), travel_.elevator());
        travel_.loaded();
    }
    if (travel_.active()) {
        pin = PlayerInput{};
    } else if (!menuOpen && pin.interact) {
        if (const int lift = sim_->nearElevator(); lift >= 0) {
            const ElevatorSite& e = map_.elevators[size_t(lift)];
            travel_.start(map_.id, lift, e.to, e.toElevator, e.mode);
            pin.interact = false;
        } else if (const int door = doors_.nearestDoor(sim_->player().anim.pos); door >= 0 && !sim_->run().active) {
            doors_.toggle(door);
            pin.interact = false;
        }
    }
    doors_.update(dt);
    updateDistricts(dt);
    continueFoeRehearsal(dt);
    sim_->update(dt, pin);
    updateStreetGoods(dt);
    updateArena(dt);
    collectRewards(dt);
    saveTimer_ += dt;
    if (saveTimer_ >= SAVE_INTERVAL) {
        saveTimer_ = 0;
        storeSave();
    }
    // ---- undercity: the lift jumps between the surface and the buried works: cut, don't swoop through the earth
    if (sim_->run().active != wasInside_) {
        wasInside_ = sim_->run().active;
        camFocus_ = sim_->player().anim.pos + Vec3{0, 1.55f, 0};
        renderer_->invalidateShadows();
    }
    // ---- end undercity
    allyView_.hear(*sim_, dt);
    updateNpcs(dt);  // NPC
    updateWalkerEffects(dt);
    spawnEffects();
    updateImpactShow(dt);
    updateAudio(dt);  // AUDIO
    in.endFrame();
}

// ---- NPC: townsfolk
namespace {
constexpr float FARTHEST_TITAN_ZOOM = 45.0f, ZOOM_STEP = 0.5f, ZOOM_SHARE = 0.1f;
constexpr float COLOSSUS_CAMERA_DISTANCE = 16.0f, COLOSSUS_LOOK_UP = 0.34f, COLOSSUS_WIDER = 11.0f, COLOSSUS_VIEW_RATE = 1.6f;
}

void Game::updateNpcs(float dt) {
    if (!npcs_ || !crowd_ || proving_) return;
    if (!npcsPopulated_) {
        const int count = std::max(1, int(std::lround(float(opts_.npcs) * map_.info().townsfolk)));
        npcs_->populate(count, hours_, districtRoleMix(map_.id));
        npcs_->bubbleTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_TARGET) * map_.info().townsfolk * float(opts_.npcs) / float(NPC_DEFAULT_COUNT))));
        npcs_->bubbleNearTarget = std::max(1, int(std::lround(float(NPC_BUBBLE_NEAR_TARGET) * map_.info().townsfolk * float(opts_.npcs) / float(NPC_DEFAULT_COUNT))));
        crowd_->restart(map_.id);
        crowd_->prepare(*npcs_);
        npcsPopulated_ = true;
    }
    if (townFight_ == 1) {  // a hostile on the plaza, a few metres in front of the player
        const Actor& p = sim_->player();
        const Vec2 at = sim_->findSpawn(p.anim.pos.x + std::sin(p.anim.yaw) * 9.0f, p.anim.pos.z + std::cos(p.anim.yaw) * 9.0f);
        Actor e;
        e.id = 90000;
        e.faction = Faction::Draugr;
        e.name = "Kesselbrecher";
        e.hp = e.maxHp = 400;
        e.home = at;
        e.anim.pos = {at.x, hf_.height(at.x, at.y), at.y};
        e.anim.yaw = p.anim.yaw + PI;
        sim_->actors().push_back(e);
        // a watch patrol crossing the square behind the player
        for (int k = 0; k < 2; ++k) {
            const float side = k ? 1.5f : -1.5f;
            const Vec2 g = sim_->findSpawn(p.anim.pos.x - std::sin(p.anim.yaw) * 14.0f + std::cos(p.anim.yaw) * side,
                                           p.anim.pos.z - std::cos(p.anim.yaw) * 14.0f - std::sin(p.anim.yaw) * side);
            npcs_->spawn(NpcRole::Guard, g, hours_);
        }
        townFight_ = 2;
    }
    const auto t0 = std::chrono::steady_clock::now();
    walkerFeet_.clear();
    if (const StreetWalker* walker = sim_->walker()) walker->footColliders(walkerFeet_);
    tendTownMood();
    npcs_->update(dt, hours_, sim_.get(), &jobs_);
    crowd_->setConditions(sim_->worldPhase(), civilEnvironment());
    crowd_->noteSimMs(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    crowd_->update(dt);
    speakInTown();
    syncLampLights();
}

// lamps the lamplighters have not lit (or have put out) drop out of the static light list.
// The list only changes when a lamp flips, a few times a minute at dusk and dawn.
void Game::syncLampLights() {
    bool changed = false;
    for (size_t i = 0; i < gasLightPoi_.size(); ++i) {
        const bool broken = i < gasLightBroken_.size() && gasLightBroken_[i];
        const uint8_t lit = !broken && (gasLightPoi_[i] < 0 || npcs_->lampLit(gasLightPoi_[i])) ? 1 : 0;
        changed |= lit != gasLightLit_[i];
        gasLightLit_[i] = lit;
    }
    if (!changed) return;
    std::vector<PointLight> lit;
    lit.reserve(gasLights_.size());
    for (size_t i = 0; i < gasLights_.size(); ++i)
        if (gasLightLit_[i]) lit.push_back(gasLights_[i]);
    renderer_->setPointLights(lit);
}

void Game::townFight() { townFight_ = 1; }
void Game::dropFromSky() {
    Actor& p = sim_->player();
    if (const AirDrop* drop = sim_->airDropFor({p.anim.pos.x, p.anim.pos.z})) sim_->airDrop(p, *drop);
}
// ---- /NPC

void Game::spawnEffects() {
    const WorldSim& shown = shownSim();
    auto burst = [&](Vec3 at, int n, Vec3 color, bool additive, float speed, float size, float gravity, float up = 1.0f, float lifeMin = 0.35f,
                     float lifeMax = 0.8f) {
        for (int i = 0; i < n; ++i) {
            const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)) * up, float(fx_.range(-1, 1))});
            sparks_.push_back({at, dir * float(fx_.range(0.4, 1.0)) * speed, float(fx_.range(lifeMin, lifeMax)), 0, size, color, additive, gravity});
        }
    };
    auto ring = [&](Vec3 at, int n, Vec3 color, bool additive, float speed, float size, float gravity, float life = 0.42f, float lift = 0.35f) {
        for (int i = 0; i < n; ++i) {
            const float ang = (float(i) + float(fx_.range(-0.3, 0.3))) * (2.0f * PI / float(std::max(n, 1)));
            const Vec3 dir{std::cos(ang), lift * float(fx_.range(0.2, 1.0)), std::sin(ang)};
            sparks_.push_back({at, dir * float(fx_.range(0.75, 1.15)) * speed, life * float(fx_.range(0.75, 1.2)), 0, size, color, additive, gravity});
        }
    };
    auto cone = [&](Vec3 at, Vec3 axis, int n, Vec3 color, bool additive, float speed, float spread, float size, float gravity, float life = 0.35f) {
        const Vec3 fwd = length(axis) > 1e-4f ? normalize(axis) : Vec3{0, 0, 1};
        const Vec3 side = length(Vec3{fwd.z, 0, -fwd.x}) > 1e-4f ? normalize(Vec3{fwd.z, 0, -fwd.x}) : Vec3{1, 0, 0};
        for (int i = 0; i < n; ++i) {
            const Vec3 jitter = side * float(fx_.range(-spread, spread)) + Vec3{0, float(fx_.range(-spread * 0.6f, spread * 0.9f)), 0};
            const Vec3 dir = normalize(fwd + jitter);
            sparks_.push_back({at, dir * float(fx_.range(0.55, 1.15)) * speed, life * float(fx_.range(0.65, 1.25)), 0, size, color, additive, gravity});
        }
    };
    auto flash = [&](Vec3 at, float radius, Vec3 color, float life) {
        if (flashLights_.size() < 24) flashLights_.push_back({at, radius, color, 0, life});
    };
    const auto fireball = [&](Vec3 where, float reach) {
        ring(where + Vec3{0, 0.3f, 0}, 22, {1.0f, 0.5f, 0.14f}, true, 3.2f * reach, 0.075f, 6.0f, 0.42f, 0.7f);
        burst(where + Vec3{0, 0.4f, 0}, 20, {1.0f, 0.72f, 0.3f}, true, 2.8f * reach, 0.07f, 11.0f, 2.2f, 0.4f, 0.9f);
        burst(where + Vec3{0, 0.5f, 0}, 16, {1.0f, 0.36f, 0.07f}, true, 1.5f * reach, 0.42f, -1.0f, 1.3f, 0.16f, 0.36f);
        burst(where + Vec3{0, 0.5f, 0}, 6, {1.0f, 0.8f, 0.42f}, true, 0.7f * reach, 0.6f, 0.0f, 1.0f, 0.1f, 0.2f);
        burst(where + Vec3{0, 0.4f, 0}, 8, {0.46f, 0.41f, 0.37f}, false, 1.5f * reach, 0.24f, -1.6f, 1.5f, 0.5f, 1.0f);
        burst(where + Vec3{0, 0.2f, 0}, 9, {0.36f, 0.31f, 0.26f}, false, 2.2f * reach, 0.09f, 14.0f, 2.6f, 0.6f, 1.1f);
        flash(where + Vec3{0, 1.0f, 0}, 3.6f * reach, {11.0f, 5.2f, 1.4f}, 0.2f);
        noteScorch(where, 0.75f * reach);
    };
    constexpr float EVOLVED_BLAST = 0.7f;
    const auto explodes = [](const SkillDef& sk, const AbilityTrigger& t, bool late) {
        return (late || t.effect == TriggerEffect::Burst) && t.vfx != AbilityVfx::SkyBolt && classOfAbility(sk.look) == ClassId::Schuetze && blastNature(sk, t) == BlastNature::Plain;
    };
    const auto noteBolt = [&](const CombatEvent& e) {
        constexpr size_t MOST_BOLTS = 32;
        const Actor* by = shown.find(e.attacker);
        if ((by && !showsMagic(*by)) || bolts_.size() >= MOST_BOLTS) return;
        bolts_.push_back({e.where, e.damage, 0.0f});
        burst(e.where + Vec3{0, 0.2f, 0}, 8, CURRENT_LIGHT, true, 4.5f * e.damage, 0.045f, 6.0f, 1.2f);
        flash(e.where + Vec3{0, 1.5f, 0}, 7.0f * e.damage, CURRENT_LIGHT * 6.0f, 0.14f);
    };
    const auto noteLanding = [&](const CombatEvent& e) {
        const Actor* by = shown.find(e.attacker);
        if (by && !showsMagic(*by)) return;
        const bool body = e.type == CombatEvent::Crash;
        const float reach = body ? 1.0f : std::max(e.damage, 1.0f);
        burst(e.where + Vec3{0, body ? 1.0f : 0.25f, 0}, body ? 7 : 22, {0.5f, 0.45f, 0.39f}, false, 1.7f * reach, body ? 0.16f : 0.3f, -0.8f, 1.2f, 0.4f, 0.9f);
        burst(e.where + Vec3{0, body ? 1.0f : 0.3f, 0}, body ? 8 : 14, {1.0f, 0.7f, 0.32f}, true, 3.2f * reach, 0.045f, 9.0f, 1.8f);
        if (body) return;
        ring(e.where + Vec3{0, 0.2f, 0}, 24, {0.55f, 0.5f, 0.44f}, false, 3.4f * reach, 0.26f, -0.4f, 0.8f, 0.4f);
        noteScorch(e.where, 0.5f * reach);
    };
    const int playerId = shown.player().id;
    constexpr float FLURRY_WEIGHT = 0.25f;
    for (const CombatEvent& e : shown.events()) {
        hearDrama(e);
        switch (e.type) {
            case CombatEvent::Hit:
            case CombatEvent::Kill: {
                const bool isKill = e.type == CombatEvent::Kill;
                const Actor* by = shown.find(e.attacker);
                const Actor* t = shown.find(e.target);
                if (t) actorFx_[t->id].hitFlash = std::max(actorFx_[t->id].hitFlash, isKill ? 0.16f : 0.11f);
                const Vec3 blowDir = by && t && length(t->anim.pos - by->anim.pos) > 1e-3f
                                         ? normalize(Vec3{t->anim.pos.x - by->anim.pos.x, 0.25f, t->anim.pos.z - by->anim.pos.z})
                                         : Vec3{0, 0.5f, 0};
                if (by) {
                    const bool meleeBasic = animStrikeTime(by->anim) >= 0 && by->anim.attackStyle != AttackStyle::Rifle;
                    const bool heavyHit = isKill || e.damage >= 18.0f || by->anim.action == Action::Skill;
                    if (meleeBasic || heavyHit) {
                        const float heavy = meleeBasic ? loadoutHeaviness(by->anim.weapon, by->anim.offhand) : std::clamp(e.damage / 45.0f, 0.25f, 1.0f);
                        const SkillDef* cast = runningAbility(*by);
                        const float weight = cast && cast->motion.hang > 0 ? FLURRY_WEIGHT : 1.0f;
                        const float hold = ((isKill ? 0.075f : 0.045f) + 0.04f * heavy) * weight;
                        if (meleeBasic || by->anim.action == Action::Skill) hitStop(e.attacker, hold * 0.85f);
                        hitStop(e.target, hold);
                    }
                }
                const HitMatter matter = t ? matterOf(*t) : HitMatter::Flesh;
                if (e.damage > 0) splashOf(matter, e.where, blowDir, isKill);
                if (by && dramatic(*by)) burstMotes(e.where, blowDir, inkOf(*by), isKill ? 1.7f : e.critical ? 1.4f : e.damage >= 20 ? 1.0f : 0.6f);
                if (by && dramatic(*by)) breakElementOut(*by, t, e.where, isKill ? 1.6f : e.critical ? 1.3f : e.damage >= 20 ? 1.0f : 0.65f);
                if (isKill && t) throwBody(*t, blowDir, e.damage);
                if (isKill && matter == HitMatter::Flesh) {
                    for (int i = 0; i < 14; ++i) {
                        const Vec3 dir = normalize(blowDir * 0.7f + Vec3{float(fx_.range(-1, 1)), float(fx_.range(0.15, 1.25)), float(fx_.range(-1, 1))});
                        sparks_.push_back({e.where, dir * float(fx_.range(2.4, 5.8)), float(fx_.range(0.45, 0.95)), 0, float(fx_.range(0.03, 0.06)),
                                           {0.34f, 0.03f, 0.02f}, false, 9.8f});
                    }
                }
                if (isKill) {
                    ring(e.where, 14, {1.0f, 0.55f, 0.18f}, true, 4.2f, 0.055f, 5.0f, 0.35f);
                    burst(e.where, 12, {0.82f, 0.82f, 0.8f}, false, 2.5f, 0.34f, -0.5f, 1.5f);
                    flash(e.where, 7.5f, {5.5f, 2.4f, 0.8f}, 0.18f);
                }
                cone(e.where, blowDir, 10, {1.0f, 0.72f, 0.28f}, true, 4.8f, 0.65f, 0.048f, 8.5f, 0.28f);
                sparks_.push_back({e.where, blowDir * 0.4f, 0.11f, 0, isKill ? 0.38f : 0.24f, {1.0f, 0.94f, 0.72f}, true, 0.0f});
                sparks_.push_back({e.where, blowDir * 0.6f, 0.22f, 0, isKill ? 0.34f : 0.22f, {0.14f, 0.12f, 0.10f}, false, 0.5f});
                for (int i = 0; i < 12; ++i) {
                    const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)), float(fx_.range(-1, 1))});
                    const float sp = float(fx_.range(1.6, 3.8));
                    if (i % 2 == 0)
                        sparks_.push_back({e.where, dir * sp, float(fx_.range(0.22, 0.5)), 0, 0.044f, {1.0f, 0.62f, 0.22f}, true, 9.0f});
                    else
                        sparks_.push_back({e.where, dir * sp * 0.5f, float(fx_.range(0.35, 0.75)), 0, 0.14f, {0.22f, 0.19f, 0.16f}, false, 2.2f});
                }
                if (e.damage >= 18.0f) flash(e.where, 4.5f, {3.8f, 2.1f, 0.75f}, 0.09f);
                const bool friendHurt = t && t->faction == Faction::Player;
                const uint32_t col = isKill ? packColor(255, 120, 80) : friendHurt ? packColor(255, 110, 100) : packColor(255, 230, 160);
                constexpr float SMALLEST_SHOWN_DAMAGE = 0.5f;
                constexpr uint32_t CRITICAL_COLOUR = packColor(255, 150, 40);
                if (e.damage < SMALLEST_SHOWN_DAMAGE || clearView_) break;
                const bool big = isKill || e.critical || e.damage >= 20;
                texts_.push_back({e.where + Vec3{0, e.critical ? 0.75f : 0.5f, 0}, fmt(e.critical ? "%.0f!" : "%.0f", e.damage), e.critical ? CRITICAL_COLOUR : col, 0, big ? FloatText::Big : FloatText::Damage,
                                  float(fx_.range(-1, 1))});
                break;
            }
            case CombatEvent::Shot: {
                const Actor* a = shown.find(e.attacker);
                const Vec3 f = a ? Vec3{std::sin(a->anim.yaw), 0.0f, std::cos(a->anim.yaw)} : Vec3{0, 0, 1};
                cone(e.where, f, 9, {1.0f, 0.78f, 0.34f}, true, 6.2f, 0.35f, 0.045f, 1.5f, 0.16f);
                cone(e.where, f, 4, {0.72f, 0.72f, 0.7f}, false, 1.4f, 0.55f, 0.16f, -0.4f, 0.45f);
                flash(e.where, 5.2f, {4.5f, 2.8f, 1.0f}, 0.07f);
                break;
            }
            case CombatEvent::Impact: {
                burst(e.where, 10, {1.0f, 0.72f, 0.28f}, true, 3.6f, 0.038f, 9.0f, 1.2f, 0.18f, 0.42f);
                burst(e.where, 5, {0.42f, 0.39f, 0.35f}, false, 1.4f, 0.16f, 1.5f, 1.0f, 0.3f, 0.6f);
                flash(e.where, 3.5f, {3.0f, 1.8f, 0.6f}, 0.07f);
                break;
            }
            case CombatEvent::PerfectDodge: {
                ring(e.where, 18, {0.55f, 0.92f, 1.0f}, true, 4.6f, 0.055f, -0.5f, 0.34f, 0.25f);
                burst(e.where, 14, {1.0f, 0.88f, 0.42f}, true, 3.0f, 0.045f, -1.0f, 1.5f, 0.25f, 0.5f);
                flash(e.where, 6.5f, {2.8f, 4.6f, 5.5f}, 0.16f);
                hitStop(e.attacker, 0.09f);
                if (e.target == playerId) {
                }
                if (!clearView_ || e.target == playerId) texts_.push_back({e.where + Vec3{0, 0.9f, 0}, "Ausgewichen!", packColor(150, 240, 255), 0, FloatText::Big, 0});
                break;
            }
            case CombatEvent::Heal:
                burst(e.where - Vec3{0, 0.6f, 0}, 12, {0.28f, 1.0f, 0.45f}, true, 1.5f, 0.048f, -1.8f, 2.0f, 0.35f, 0.75f);
                flash(e.where - Vec3{0, 0.4f, 0}, 4.0f, {0.8f, 3.2f, 1.2f}, 0.12f);
                if (e.damage >= SMALLEST_SHOWN_HEAL && !clearView_) texts_.push_back({e.where + Vec3{0, 0.3f, 0}, fmt("+%.0f", e.damage), packColor(120, 240, 130), 0, FloatText::Heal, float(fx_.range(-1, 1))});
                break;
            case CombatEvent::Absorb:
                ring(e.where, 10, {0.65f, 0.82f, 1.0f}, true, 2.4f, 0.045f, -0.5f, 0.28f);
                burst(e.where, 8, {0.75f, 0.78f, 0.8f}, false, 1.6f, 0.18f, -0.4f);
                if (!clearView_) texts_.push_back({e.where + Vec3{0, 0.5f, 0}, fmt("%.0f", e.damage), packColor(176, 206, 255), 0, FloatText::Absorb, float(fx_.range(-1, 1))});
                break;
            case CombatEvent::Skill: {
                const Actor* a = shown.find(e.attacker);
                if (clearView_ || !a || e.skill < 0 || e.skill >= SKILL_SLOTS || (a->id != playerId && !a->bot)) break;
                texts_.push_back({a->anim.pos + Vec3{0, 2.2f, 0}, classDef(a->cls).skills[size_t(e.skill)].name,
                                  a->id == playerId ? packColor(240, 200, 110) : packColor(200, 190, 170), 0.3f, FloatText::SkillName, 0});
                break;
            }
            case CombatEvent::AbilityMark: {
                const Actor* a = shown.find(e.attacker);
                if (!a || !showsMagic(*a) || e.skill < 0 || e.skill >= SKILL_SLOTS) break;
                const SkillDef& sk = abilityDef(classDef(a->cls).skills[size_t(e.skill)].id, e.build);
                const AbilityMarker& m = sk.markers[size_t(e.step)];
                EffectAnchor anchor = effectAnchor(*a);
                if (m.cue == AbilityCue::Infuse)
                    if (const Actor* patient = shown.find(e.target)) anchor = effectAnchor(*patient);
                anchor.pos = m.cue == AbilityCue::Infuse ? anchor.pos : e.where;
                if (m.cue == AbilityCue::Evolve && explodes(sk, sk.triggers[size_t(m.trigger)], false)) {
                    fireball(e.where, EVOLVED_BLAST * sk.triggers[size_t(m.trigger)].radius);
                    break;
                }
                if (markerEffectLife(m.vfx) > 0) liveEffects_.push_back({sk.id, sk.build, e.step, -1, 0, anchor, a->anim.pos, dramatic(*a), a->id}), liveEffects_.back().charge = e.charge;
                const Vec3 f{std::sin(a->anim.yaw), 0, std::cos(a->anim.yaw)};
                const Vec3 chest = anchor.pos + Vec3{0, 1.2f * a->anim.scale, 0};
                const Vec3 ember = AbilityVisualController::palette(sk, m.cue == AbilityCue::Evolve ? sk.triggers[size_t(m.trigger)].source : -1).ember;
                switch (m.vfx) {
                    case AbilityVfx::None: break;
                    case AbilityVfx::Dust: ring(anchor.pos + Vec3{0, 0.12f, 0}, 4, {0.5f, 0.45f, 0.38f}, false, 1.2f, 0.14f, -0.2f, 0.35f, 0.25f); break;
                    case AbilityVfx::MuzzleGear:
                        cone(chest + f * 0.95f, f, 5, ember, true, 5.5f, 0.35f, 0.036f, 0.7f, 0.18f);
                        flash(chest + f * 0.95f, 5.0f, ember * 3.5f, 0.09f);
                        break;
                    case AbilityVfx::BuckShot:
                        cone(chest + f * 0.9f, f, 34, {1.0f, 0.62f, 0.22f}, true, 21.0f, 0.42f, 0.045f, 2.5f, 0.32f);
                        cone(chest + f * 0.9f, f, 7, {0.74f, 0.7f, 0.66f}, false, 5.0f, 0.5f, 0.16f, -0.4f, 0.55f);
                        flash(chest + f * 1.1f, 10.0f, {9.0f, 4.6f, 1.4f}, 0.12f);
                        break;
                    case AbilityVfx::GroundCrack:
                        ring(anchor.pos + Vec3{0, 0.2f, 0}, 12, {0.42f, 0.36f, 0.3f}, false, 4.2f, 0.11f, 6.5f, 0.7f, 0.9f);
                        burst(anchor.pos + Vec3{0, 0.3f, 0}, 10, ember, true, 4.6f, 0.04f, 6.5f, 1.6f);
                        flash(anchor.pos + Vec3{0, 0.6f, 0}, 7.5f, ember * 5.0f, 0.18f);
                        break;
                    case AbilityVfx::SteamBlast:
                        cone(chest - f * 0.3f, f * -1.0f, 8, {0.84f, 0.84f, 0.82f}, false, 3.2f, 0.55f, 0.22f, -0.5f, 0.45f);
                        cone(chest - f * 0.3f, f * -1.0f, 5, ember, true, 3.8f, 0.45f, 0.036f, 1.8f, 0.25f);
                        break;
                    case AbilityVfx::HealRing:
                    case AbilityVfx::InfuseSpiral:
                        burst(chest, 6, ember, true, 1.6f, 0.04f, -1.6f, 1.4f, 0.35f, 0.7f);
                        flash(chest, 4.5f, ember * 2.4f, 0.15f);
                        break;
                    case AbilityVfx::Smoke: burst(chest, 8, ember, true, 2.2f, 0.032f, 0.9f, 0.9f, 0.2f, 0.42f); break;
                    default:
                        ring(chest, 7, ember, true, 4.0f, 0.038f, 2.2f, 0.3f, 0.35f);
                        flash(chest, 5.5f, ember * 3.0f, 0.13f);
                        break;
                }
                break;
            }
            case CombatEvent::Evolved:
            case CombatEvent::EchoBlast: {
                const Actor* a = shown.find(e.attacker);
                if (!a || !showsMagic(*a) || !namesAbility(e)) break;
                const SkillDef& sk = evolvedFrom(e, *a);
                if (e.step >= sk.triggerCount) break;
                EffectAnchor anchor;
                anchor.pos = e.where, anchor.yaw = a->anim.yaw;
                const AbilityTrigger& t = sk.triggers[size_t(e.step)];
                if (e.type == CombatEvent::EchoBlast && t.zone >= 0 && sk.zones[size_t(t.zone)].kind == ZoneKind::Rift) {
                    const Vec3 fire{1.0f, 0.42f, 0.08f};
                    flash(e.where + Vec3{0, 2.0f, 0}, 26.0f, fire * 14.0f, 0.55f);
                    ring(e.where + Vec3{0, 0.4f, 0}, 40, fire, true, 15.0f, 0.07f, 5.0f, 0.9f, 0.6f);
                    burst(e.where + Vec3{0, 0.8f, 0}, 60, fire, true, 12.0f, 0.075f, 9.0f, 1.8f);
                    break;
                }
                if (e.type == CombatEvent::EchoBlast && t.zone >= 0 && sk.zones[size_t(t.zone)].kind == ZoneKind::Judgement) {
                    const Vec3 dawn{1.0f, 0.82f, 0.45f};
                    flash(e.where + Vec3{0, 1.6f, 0}, 12.0f, dawn * 5.0f, 0.3f);
                    ring(e.where + Vec3{0, 0.4f, 0}, 16, dawn, true, 7.0f, 0.05f, 1.5f, 0.6f);
                    break;
                }
                if (e.type == CombatEvent::EchoBlast && t.zone >= 0 && sk.zones[size_t(t.zone)].kind == ZoneKind::Stillness) {
                    const Vec3 ice{0.45f, 0.8f, 1.0f};
                    flash(e.where + Vec3{0, 2.0f, 0}, 22.0f, ice * 9.0f, 0.35f);
                    ring(e.where + Vec3{0, 0.4f, 0}, 40, ice, true, 16.0f, 0.06f, 4.0f, 0.8f, 0.5f);
                    break;
                }
                if (e.type == CombatEvent::EchoBlast && t.effect == TriggerEffect::Chain) {
                    constexpr size_t MOST_MEETINGS = 12;
                    if (meetings_.size() < MOST_MEETINGS) meetings_.push_back({e.where, 1.0f, 0.0f});
                    flash(e.where + Vec3{0, 1.0f, 0}, 8.0f, Vec3{0.3f, 0.62f, 1.0f} * 5.0f, 0.14f);
                    break;
                }
                liveEffects_.push_back({sk.id, sk.build, 0, e.step, 0, anchor, e.from, dramatic(*a), a->id, e.charge});
                const Vec3 ember = AbilityVisualController::palette(sk, t.source).ember;
                const bool blast = e.type == CombatEvent::EchoBlast || t.effect == TriggerEffect::Burst;
                if (explodes(sk, t, e.type == CombatEvent::EchoBlast)) {
                    fireball(e.where, EVOLVED_BLAST * (t.zone >= 0 ? sk.zones[size_t(t.zone)].radius : t.radius));
                    break;
                }
                if (blast) ring(e.where + Vec3{0, 0.4f, 0}, 7, ember, true, 4.0f, 0.044f, 1.8f, 0.28f);
                else burst(e.where + Vec3{0, 0.4f, 0}, 3, ember, true, 1.6f, 0.036f, -0.5f, 1.0f, 0.18f, 0.35f);
                if (blast) flash(e.where + Vec3{0, 0.6f, 0}, 4.5f, ember * 3.0f, 0.1f);
                break;
            }
            case CombatEvent::Cracked: {
                const Actor* by = shown.find(e.attacker);
                if (by && !showsMagic(*by)) break;
                burst(e.where, 9, {0.55f, 0.85f, 1.0f}, true, 5.0f, 0.05f, 2.0f, 1.0f);
                flash(e.where, 3.0f, Vec3{0.55f, 0.85f, 1.0f} * 2.5f, 0.08f);
                break;
            }
            case CombatEvent::Flourish: {
                constexpr size_t MOST_FLOURISHES = 48;
                const Actor* t = shown.find(e.target);
                const BodyFlourish kind = BodyFlourish(e.step);
                const bool shownAlready = kind != BodyFlourish::Flashed && std::any_of(flourishes_.begin(), flourishes_.end(), [&](const LiveFlourish& f) { return f.kind == kind && f.target == e.target && f.age < 0.15f && (e.target != 0 || length(f.from - e.from) < 0.1f); });
                const Actor* cause = shown.find(e.attacker);
                const bool visible = (t && t->id == playerId) || !cause || showsMagic(*cause);
                const bool bursts = kind == BodyFlourish::Shattered;
                const bool freeArc = kind == BodyFlourish::CoilArc && e.target == 0;
                const bool onBareGround = e.target == 0 && (kind == BodyFlourish::ShadeStrikes || kind == BodyFlourish::ThreadSnaps || kind == BodyFlourish::BurntOut);
                if (!visible || shownAlready || (!t && !bursts && !freeArc && !onBareGround) || flourishes_.size() >= MOST_FLOURISHES) break;
                EffectAnchor anchor;
                if (t) anchor = effectAnchor(*t);
                else anchor.pos = freeArc ? e.where - Vec3{0, FLOURISH_CHEST, 0} : e.where;
                flourishes_.push_back({kind, e.target, e.attacker, 0, anchor, e.from});
                if (!bursts) break;
                const Vec3 shard{0.55f, 0.85f, 1.0f};
                for (int k = 0; k < 26; ++k) {
                    const float around = float(fx_.range(0, 2 * PI));
                    const Vec3 out{std::sin(around), float(fx_.range(0.1, 1.1)), std::cos(around)};
                    sparks_.push_back({anchor.pos + Vec3{0, float(fx_.range(0.3, 1.7)), 0}, out * float(fx_.range(2.5, 7.0)), float(fx_.range(0.35, 0.8)), 0, float(fx_.range(0.03, 0.09)), shard * float(fx_.range(0.7, 1.6)), true, 11.0f, 0.05f, false});
                }
                flash(anchor.pos + Vec3{0, 1.0f, 0}, 5.0f, shard * 3.0f, 0.12f);
                break;
            }
            case CombatEvent::AbilityBroken:
                burst(e.where, 12, {0.8f, 0.78f, 0.74f}, false, 2.2f, 0.16f, 0.4f);
                texts_.push_back({e.where + Vec3{0, 0.4f, 0}, "Abgebrochen", packColor(255, 140, 110), 0, FloatText::Big, 0});
                break;
            case CombatEvent::ZoneTick:
                if (const Actor* maker = shown.find(e.attacker); maker && !showsMagic(*maker)) break;
                flash(e.where, 3.0f, {1.0f, 2.2f, 4.0f}, 0.06f);
                break;
            case CombatEvent::SkillImpact: {
                const Actor* a = shown.find(e.attacker);
                if (!a || a->slot < 0 || !showsMagic(*a) || e.skill < 0 || e.skill >= SKILL_SLOTS) break;
                const Vec3 ember = AbilityVisualController::palette(skillOf(*a, e.skill)).ember;
                ring(e.where, 7, ember, true, 4.0f, 0.044f, 1.4f, 0.26f);
                burst(e.where, 6, ember, true, 3.4f, 0.036f, 3.5f, 1.0f, 0.16f, 0.35f);
                flash(e.where, 5.0f, ember * 3.5f, 0.12f);
                break;
            }
            case CombatEvent::Interrupt:
                ring(e.where, 18, {1.0f, 0.88f, 0.32f}, true, 4.6f, 0.055f, 2.0f, 0.38f);
                burst(e.where, 16, {1.0f, 0.92f, 0.45f}, true, 3.0f, 0.048f, 4.0f);
                flash(e.where, 8.0f, {7.5f, 5.8f, 1.6f}, 0.18f);
                hitStop(e.target, 0.09f);
                texts_.push_back({e.where + Vec3{0, 0.3f, 0}, "Unterbrochen", packColor(255, 210, 90), 0, FloatText::Big, 0});
                break;
            case CombatEvent::SkyBolt: noteBolt(e); break;
            case CombatEvent::Crash: noteLanding(e); break;
            case CombatEvent::Blast:
                if (const Actor* maker = shown.find(e.attacker); maker && !showsMagic(*maker)) break;
                if (e.skill >= 0 && ZoneKind(e.step) == ZoneKind::Golem) {
                    noteLanding(e);
                    break;
                }
                if (e.skill >= 0 && ZoneKind(e.step) == ZoneKind::Mine && zoneDef(abilityDef(e.ability, e.build), 0).stun > 0 && bolts_.size() < 32) bolts_.push_back({e.where, 0.8f * e.damage, 0.0f});
                ring(e.where + Vec3{0, 0.25f, 0}, 16, {1.0f, 0.55f, 0.18f}, true, 4.8f, 0.065f, 4.5f, 0.38f);
                burst(e.where + Vec3{0, 0.3f, 0}, 12, {1.0f, 0.65f, 0.22f}, true, 3.2f, 0.06f, 5.0f, 1.6f);
                burst(e.where + Vec3{0, 0.2f, 0}, 6, {0.3f, 0.27f, 0.24f}, false, 1.6f, 0.32f, -0.5f, 1.4f);
                flash(e.where + Vec3{0, 0.5f, 0}, 8.5f, {7.0f, 3.4f, 0.9f}, 0.16f);
                if (e.skill >= 0) fireball(e.where, e.damage);
                if (constexpr float GREAT = 6.0f; e.skill >= 0 && e.damage >= GREAT && greatBlasts_.size() < 4) {
                    greatBlasts_.push_back({e.where, e.damage, 0.0f});
                    flash(e.where + Vec3{0, 3.0f, 0}, 5.0f * e.damage, {16.0f, 7.0f, 2.0f}, 0.45f);
                }
                break;
            default: break;
        }
    }
    for (const Projectile& pr : shown.projectiles()) {
        const Actor* owner = shown.find(pr.owner);
        const bool ability = owner && owner->slot >= 0 && pr.ability != AbilityId::None;
        const Vec3 color = pr.blade() ? AbilityVisualController::palette(waveLook(pr)).ember : ability ? AbilityVisualController::palette(abilityDef(pr.ability, pr.build)).ember : Vec3{1.0f, 0.78f, 0.34f};
        sparks_.push_back({pr.pos, Vec3{pr.dir.x, 0, pr.dir.y} * -1.8f, ability ? 0.2f : 0.14f, 0, 0.05f, color, true, 0.0f});
    }
    updateEnemyEffects();
    for (const Actor& a : shown.actors()) {
        if (!a.alive()) continue;
        if (a.slot >= 0) {
            const Action act = a.anim.action;
            const bool meleeBasic = (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3) && a.anim.attackStyle != AttackStyle::Rifle;
            if (meleeBasic && showsMagic(a)) {
                const float sweep = a.anim.actionTime / std::max(attackStepDuration(a.anim.attackStyle, a.anim.attackStep, a.anim.attackForm), 0.1f);
                const bool active = sweep > 0.22f && sweep < 0.62f;
                if (active) {
                    const float dirSign = (a.anim.attackStep % 2 == 0) ? 1.0f : -1.0f;
                    const float arcYaw = a.anim.yaw + dirSign * (sweep * 2.8f - 1.2f);
                    const Vec3 radial{std::sin(arcYaw), 0.0f, std::cos(arcYaw)};
                    const Vec3 tangent{std::cos(arcYaw) * dirSign, 0.2f, -std::sin(arcYaw) * dirSign};
                    const Vec3 col = inkOf(a);
                    sparks_.push_back({a.anim.pos + radial * 1.22f + Vec3{0, 1.15f * a.anim.scale, 0}, tangent * 2.4f, 0.12f, 0, 0.06f, col, true, 0.4f});
                    sparks_.push_back({a.anim.pos + radial * 0.82f + Vec3{0, 1.12f * a.anim.scale, 0}, tangent * 1.5f, 0.10f, 0, 0.044f, col * 0.85f, true, 0.4f});
                }
            }
        }
        if (a.anim.diving) {
            const Vec3 past{float(fx_.range(-1.4, 1.4)), float(fx_.range(-2.5, -0.5)), float(fx_.range(-1.4, 1.4))};
            sparks_.push_back({a.anim.pos + past, Vec3{0, 6.0f, 0}, 0.22f, 0, 0.035f, {0.86f, 0.90f, 0.95f}, false, 0.0f});
        }
        addMovementTrail(a);
    }
}

void Game::addMovementTrail(const Actor& a) {
    const bool dodges = inDodgeBurst(a.anim);
    if (!a.steamBoosting && !dodges) return;
    const Element element = movementElement(a.cls, a.anim.attackForm);
    const std::array<TrailLook, 2> looks{trailHaze(element), trailLook(element)};
    const auto leave = [&](int k, Vec3 from, Vec3 velocity) {
        const TrailLook& look = looks[size_t(k) % looks.size()];
        sparks_.push_back({from, velocity, look.seconds * float(fx_.range(0.75, 1.25)), 0, look.size * float(fx_.range(0.7, 1.3)), look.colour, look.glows, look.gravity});
    };
    const Vec3 back{-std::sin(a.anim.yaw), 0.0f, -std::cos(a.anim.yaw)};
    const Vec3 jet = a.anim.pos + Vec3{0.0f, 1.05f * a.anim.scale, 0.0f} + back * 0.22f;
    constexpr int PUFFS = 2, DODGE_PUFFS = 4;
    for (int k = 0; a.steamBoosting && k < PUFFS; ++k) leave(k, jet, back * 0.8f + Vec3{float(fx_.range(-0.6, 0.6)), float(fx_.range(-3.5, -1.6)), float(fx_.range(-0.6, 0.6))});
    for (int k = 0; dodges && k < DODGE_PUFFS; ++k) {
        const Vec3 beside{float(fx_.range(-0.25, 0.25)), float(fx_.range(0.05, 0.9)), float(fx_.range(-0.25, 0.25))};
        leave(k, a.anim.pos + beside, {-1.2f * a.dodgeWorld.x, float(fx_.range(0.1, 0.7)), -1.2f * a.dodgeWorld.y});
    }
}

float Game::transitFloorY(const ElevatorSite& e) const {
    if (e.floorY > NO_HEIGHT) return e.floorY;
    return sim_->ground().height(e.pos.x, e.pos.y);
}

void Game::addMapElevators(const Vec3& cam) {
    if (sim_->run().active) return;
    for (size_t i = 0; i < map_.elevators.size(); ++i) {
        const ElevatorSite& e = map_.elevators[i];
        if (e.kind != ElevatorSite::Kind::MapLift) continue;
        const Vec3 base{e.pos.x, transitFloorY(e), e.pos.y};
        if (length(base - cam) > TRANSIT_DRAW_DISTANCE) continue;
        const bool ridingThis = travel_.active() && travel_.elevator() == int(i);
        if (e.mode == TransitMode::Train) addTrain(e, base.y, ridingThis ? travel_.trainOffset() : 0.0f, ridingThis ? travel_.gate() : 0.0f);
        else addElevatorCage(e, base.y, ridingThis);
    }
}

void Game::addWorldDoors(const Vec3& cam) {
    constexpr float DOOR_DRAW_DISTANCE = 70.0f;
    constexpr const char* LEAF_L = "models/env/kit/any/door_leaf_l.glb";
    constexpr const char* LEAF_R = "models/env/kit/any/door_leaf_r.glb";
    if (sim_->run().active || doors_.count() == 0 || !pbrBank_.find(LEAF_L) || !pbrBank_.find(LEAF_R)) return;
    doorScratch_.clear();
    doors_.doorsNear(cam.x, cam.z, DOOR_DRAW_DISTANCE, doorScratch_);
    for (const int idx : doorScratch_) {
        const WorldDoor& d = doors_.doors()[size_t(idx)];
        const float swing = d.openFrac * DoorSystem::MAX_SWING_RAD;
        const Vec3 right{d.right.x, 0.0f, d.right.y};
        const float leafW = d.halfWidth;
        const Vec3 hingeL = d.center - right * d.halfWidth;
        const Vec3 hingeR = d.center + right * d.halfWidth;
        const Mat4 leafL = Mat4::translate(hingeL) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, d.yaw + swing)) *
                           Mat4::scale({leafW, d.height, 1.0f});
        const Mat4 leafR = Mat4::translate(hingeR) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, d.yaw - swing)) *
                           Mat4::scale({leafW, d.height, 1.0f});
        pbrBank_.appendPropPbr(LEAF_L, leafL, true, renderer_->pbrItems);
        pbrBank_.appendPropPbr(LEAF_R, leafR, true, renderer_->pbrItems);
    }
}

void Game::addElevatorCage(const ElevatorSite& e, float y, bool ridingThis) {
    const Vec3 iron = srgb(0.16f, 0.15f, 0.14f);
    const Vec3 brass = srgb(0.76f, 0.56f, 0.24f);
    const Vec3 lantern = srgb(1.0f, 0.78f, 0.42f);
    const Vec3 fwd{std::sin(e.yaw), 0.0f, std::cos(e.yaw)};
    const Vec3 side{fwd.z, 0.0f, -fwd.x};
    const float cageY = y + 0.24f + (ridingThis ? travel_.cageOffset() : 0.0f);
    const Vec3 cagePos{e.pos.x, cageY, e.pos.y};
    addProp(boxMesh_, cagePos, {3.0f, 0.14f, 3.0f}, e.yaw, iron, 6, 0.0f, 2.0f, 0.5f, 0.85f);
    addProp(boxMesh_, cagePos + Vec3{0.0f, 3.2f, 0.0f}, {3.0f, 0.14f, 3.0f}, e.yaw, brass, 6, 0.0f, 4.0f, 0.32f, 1.0f);
    for (float sx : {-1.4f, 1.4f})
        for (float sz : {-1.4f, 1.4f})
            addProp(boxMesh_, cagePos + side * sx + fwd * sz, {0.12f, 3.2f, 0.12f}, e.yaw, brass, 6, 0.0f, 4.0f, 0.32f, 1.0f);
    addProp(boxMesh_, cagePos + Vec3{0.0f, 2.85f, 0.0f}, {0.3f, 0.3f, 0.3f}, e.yaw, lantern, 7, 2.8f, 4.5f, 0.25f, 0.0f);
    const float gateClosed = ridingThis ? travel_.gate() : 0.0f;
    const float gateY = cageY + 2.6f * (1.0f - gateClosed) + 0.1f;
    const float gateH = 0.2f + 2.1f * gateClosed;
    addProp(boxMesh_, Vec3{e.pos.x, gateY, e.pos.y} + fwd * 1.42f, {2.7f, gateH, 0.08f}, e.yaw, brass, 6, 0.0f, 4.0f, 0.35f, 1.0f);
}

void Game::addTrain(const ElevatorSite& e, float platformY, float runOffset, float doorsClosed) {
    const Vec2 axis = e.trackAxis();
    const Vec2 centre = e.vehicleCentre() + axis * runOffset;
    const Vec3 origin{centre.x, platformY - TRAIN_PLATFORM_HEIGHT, centre.y};
    const Mat4 model = Mat4::translate(origin) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, e.yaw));
    if (pbrBank_.find(TRAIN_MODEL)) {
        pbrBank_.appendPropPbr(TRAIN_MODEL, model, true, renderer_->pbrItems);
        const float doorSlide = (1.0f - doorsClosed) * TRAIN_DOOR_TRAVEL;
        const Mat4 door = model * Mat4::translate({doorSlide, 0.0f, 0.0f});
        pbrBank_.appendPropPbr(TRAIN_DOOR_MODEL, door, false, renderer_->pbrItems);
        return;
    }
    const Vec3 body = srgb(0.20f, 0.12f, 0.08f), brass = srgb(0.76f, 0.56f, 0.24f);
    for (int car = -1; car <= 1; ++car) {
        const Vec3 at = origin + Vec3{axis.x, 0.0f, axis.y} * (float(car) * TRAIN_CAR_PITCH) + Vec3{0.0f, 2.1f, 0.0f};
        addProp(boxMesh_, at, {TRAIN_CAR_LENGTH, 2.8f, 2.7f}, e.yaw + PI * 0.5f, body, 6, 0.0f, 3.0f, 0.5f, 0.2f);
        addProp(boxMesh_, at + Vec3{0.0f, 1.55f, 0.0f}, {TRAIN_CAR_LENGTH, 0.3f, 2.9f}, e.yaw + PI * 0.5f, brass, 6, 0.0f, 4.0f, 0.35f, 1.0f);
    }
}

Vec3 Game::transitRideOffset(const ElevatorSite& e) const {
    if (e.mode == TransitMode::Train) {
        const Vec2 run = e.trackAxis() * travel_.trainOffset();
        return {run.x, 0.0f, run.y};
    }
    return {0.0f, travel_.cageOffset(), 0.0f};
}

namespace {
constexpr float ECHO_MARKER_SHARE = 0.45f;
}

void Game::markDanger(GroundMarker m) {
    if (clearView_ && m.figure == GroundFigure::None) {
        const Vec3 hero = sim_->player().anim.pos;
        m.pattern = GroundMarker::Plainly;
        m.color = m.color * warningShare(length(Vec2{hero.x - m.center.x, hero.z - m.center.z}) - m.radius);
    }
    renderer_->markers.push_back(m);
}

void Game::addTelegraphMarkers() {
    renderer_->markers.clear();
    addScorches(frameDt_);
    layTitanDisc(frameDt_);
    const float playerY = sim_->player().anim.pos.y;
    for (const Telegraph& t : sim_->telegraphs()) {
        const Actor* owner = sim_->find(t.owner);
        if (owner && !showsMagic(*owner)) continue;
        const float refY = owner && owner->colossal == NOT_COLOSSAL ? owner->anim.pos.y : playerY;
        GroundMarker m;
        m.center = {t.center.x, sim_->ground().height(t.center.x, t.center.y, refY), t.center.y};
        m.radius = t.radius;
        m.inner = t.inner;
        m.halfAngle = t.halfAngle;
        m.yaw = t.yaw;
        m.width = t.width, m.bend = t.bend;
        m.shape = t.shape == Telegraph::Ring ? GroundMarker::Ring : t.shape == Telegraph::Lane ? GroundMarker::Lane : t.shape == Telegraph::Cone ? GroundMarker::Cone : GroundMarker::Circle;
        m.color = t.heal ? Vec3{0.25f, 1.6f, 0.5f} : t.from == Faction::Player ? Vec3{0.35f, 0.9f, 2.2f} : t.arrival ? Vec3{0.9f, 0.45f, 2.4f} : Vec3{2.2f, 0.55f, 0.12f};
        if (t.heal || t.from == Faction::Player) m.pattern = GroundMarker::Blessing;
        if (t.echo > 0) m.color = m.color * ECHO_MARKER_SHARE;
        m.progress = t.progress();
        const bool lasting = t.arming > 0;
        if (lasting && t.time < t.arming) m.progress = t.time / t.arming;
        else if (lasting) m.progress = 1.0f;
        if (owner && owner->colossal != NOT_COLOSSAL) m.pattern = lasting ? GroundMarker::Stripes : t.shape == Telegraph::Ring ? GroundMarker::Arcs : GroundMarker::Spokes;
        m = paintedArea(m, t);
        if (!t.heal && t.from != Faction::Player) markDanger(m);
        else renderer_->markers.push_back(m);
    }
}

FacePose Game::faceOf(const Actor& a) const {
    if (opts_.facePose) return *opts_.facePose;
    if (inTurnaroundPose(a)) return {};
    const FaceMood mood = !a.alive()                       ? FaceMood::Dead
                          : a.anim.action == Action::Hit   ? FaceMood::Pain
                          : a.anim.weaponDrawn > 0.5f      ? FaceMood::Fighting
                                                           : FaceMood::Calm;
    const bool speaking = speech_[size_t(SpeechChannel::Hero)].speaker == a.id && speech_[size_t(SpeechChannel::Hero)].age < speech_[size_t(SpeechChannel::Hero)].seconds;
    return livingFace(a.anim.time, a.anim.seed ? a.anim.seed : uint32_t(a.id) + 1u, mood, speaking);
}

static EffectAnchor anchorOf(const Mat4& bone) {
    const Vec3 forward = bone.transformDir({0, 0, 1}), up = bone.transformDir({0, 1, 0});
    EffectAnchor anchor;
    anchor.pos = bone.transformPoint({0, 0, 0});
    anchor.scale = length(up);
    anchor.up = normalize(up);
    anchor.yaw = std::atan2(forward.x, forward.z);
    return anchor;
}

void Game::addCharacter(const Actor& a, const Look& look) {
    constexpr float CORPSE_DISSOLVED = -0.5f, DEATH_TAKES_OVER = 0.22f;
    static const HumanoidAnimator animator;
    thread_local Pose pose;
    Mat4 root;
    CharacterState anim = a.anim;
    const bool modelledEnemy = enemyView_.hasModel(a);
    if (!modelledEnemy) anim.scale *= heightOf(a);
    ActorFx& fx = actorFx_[a.id];
    if (fx.action != a.anim.action || a.anim.actionTime + 1e-4f < fx.lastTime) fx.lag = 0, fx.lastHit[0] = fx.lastHit[1] = -1;
    if (fx.freeze > 0) {
        const float f = std::min(fx.freeze, frameDt_);
        fx.lag += f, fx.freeze -= f;
    } else {
        fx.lag = std::max(0.0f, fx.lag - frameDt_ * 1.4f);
    }
    fx.hitFlash = std::max(0.0f, fx.hitFlash - frameDt_);
    anim.actionTime = std::max(0.0f, anim.actionTime - fx.lag);
    const float camDist0 = length(a.anim.pos - camera_.eye);
    const EnemyMotions* motions = modelledEnemy ? bodyDef(a.enemy.def).motions.get() : nullptr;
    const bool ownDeath = deathOf(motions, anim) != nullptr;
    if (ownDeath) anim.actionTime = std::max(anim.actionTime, a.deadTime - fx.lag);
    if (fx.action != Action::Death) fx.deathTold = 0;
    if (a.anim.action == Action::Death && !ownDeath) {
        const float impact = DEATH_IMPACT * actionDuration(Action::Death);
        if (fx.action == Action::Death && fx.lastTime < impact && anim.actionTime >= impact && camDist0 < 60) {
            const Vec3 at = a.anim.pos + Vec3{0, 0.1f, 0};
            for (int i = 0; i < 22; ++i) {
                const float ang = float(fx_.range(0, 2 * PI));
                sparks_.push_back({at, Vec3{std::cos(ang), float(fx_.range(0.1, 0.6)), std::sin(ang)} * float(fx_.range(1.0, 2.6)), float(fx_.range(0.5, 1.1)), 0,
                                   float(fx_.range(0.12, 0.26)), {0.3f, 0.27f, 0.23f}, false, 1.0f});
            }
            if (mixer_.enabled()) {
                PlayParams pp;
                pp.gain = 0.9f, pp.pitch = 0.6f, pp.maxDist = 35;
                mixer_.play(int(Sfx::Land), at, pp);
            }
        }
    }
    const bool corpseGoes = !a.alive() && a.faction == Faction::Hostile && !(a.instance && a.kind == EnemyKind::Boss);
    if (corpseGoes && a.deadTime > CORPSE_TIME - CORPSE_SINK) {
        const float k = std::clamp((a.deadTime - (CORPSE_TIME - CORPSE_SINK)) / CORPSE_SINK, 0.0f, 1.0f);
        anim.pos.y -= 1.1f * k * k * anim.scale;
        if (camDist0 < 50 && fx_.range(0, 1) < frameDt_ * 9.0 && shapeInDeath(motions, anim)[SHAPE_WIDTH] > CORPSE_DISSOLVED)
            sparks_.push_back({a.anim.pos + Vec3{float(fx_.range(-0.5, 0.5)), 0.15f, float(fx_.range(-0.5, 0.5))}, Vec3{0, float(fx_.range(0.3, 0.8)), 0},
                               float(fx_.range(0.8, 1.6)), 0, float(fx_.range(0.25, 0.5)), {0.72f, 0.71f, 0.68f}, false, -0.3f});
    }
    fx.action = a.anim.action, fx.lastTime = a.anim.actionTime;
    anim.stowReach = modelledEnemy ? 0 : int(modelOf(a).reach);
    Vec3 ride{0.0f, 0.0f, 0.0f};
    if (travel_.active() && travel_.inCage() > 0.0f && a.faction == Faction::Player && travel_.elevator() >= 0 &&
        travel_.elevator() < int(map_.elevators.size())) {
        const ElevatorSite& e = map_.elevators[size_t(travel_.elevator())];
        const float blend = travel_.inCage();
        const Vec2 board = e.vehicleCentre();
        anim.pos.x += (board.x - anim.pos.x) * blend;
        anim.pos.z += (board.y - anim.pos.z) * blend;
        ride = transitRideOffset(e);
    }
    anim.pos = anim.pos + thrownOffset(a, fx);
    if (a.fx.tossTime > 0 && a.alive()) anim.airborne = true;
    animator.evaluate(bodyBeneath(motions, anim), shownSim().ground(), pose, root);
    if (motions && a.alive() && anim.action != Action::Death) fx.lastAlive = pose;
    if (ownDeath && anim.actionTime < DEATH_TAKES_OVER && fx.lastAlive.rotation.size() == pose.rotation.size())
        for (size_t i = 0; i < pose.rotation.size(); ++i) pose.rotation[i] = Quat::slerp(fx.lastAlive.rotation[i], pose.rotation[i], anim.actionTime / DEATH_TAKES_OVER);
    if (fx.hitFlash > 0.0f && a.alive()) {
        const float amp = 0.055f * std::min(1.0f, fx.hitFlash / 0.11f);
        const float phase = a.anim.time * 135.0f + float(a.id) * 1.7f;
        root = Mat4::translate({std::sin(phase) * amp, 0.0f, std::cos(phase * 1.17f) * amp}) * root;
    }
    if (ride.x != 0.0f || ride.y != 0.0f || ride.z != 0.0f) root = Mat4::translate(ride) * root;
    if (inTurnaroundPose(a)) {
        static const Pose turnaround = characterTurnaroundPose(opts_.turnaroundArmDegrees * PI / 180.0f, opts_.turnaroundLegDegrees * PI / 180.0f,
                                                               {opts_.turnaroundArmForwardDegrees * PI / 180.0f, opts_.turnaroundElbowDegrees * PI / 180.0f,
                                                                opts_.turnaroundLeanDegrees * PI / 180.0f, opts_.turnaroundShrugDegrees * PI / 180.0f});
        pose = turnaround;
    }
    if (modelledEnemy) {
        const float pixels = characterPixels(anim.scale, camDist0);
        fx.lod = characterLod(pixels, fx.lod, opts_.characterLod);
        ++charStats_.perLod[size_t(fx.lod)];
        charStats_.nearestPixels = std::max(charStats_.nearestPixels, pixels);
        charStats_.triangles += enemyView_.draw(a, bodyDef(a.enemy.def), anim, pose, root, fx.lod, fx.hitFlash, heatShown(a), iceShown(a), *renderer_);
        watchFoeHands(a);
        if (ownDeath) watchFoeDeath(a, bodyDef(a.enemy.def), anim.scale, anim.actionTime, fx);
        return;
    }
    if (useCustomPbrCharacters_) {
        ClassId cls = ClassId::Schuetze;
        Sex sex = Sex::Male;
        const Appearance ap = actorAppearance(a, cls, sex);
        const Skeleton& skel = pbrBank_.skeleton();
        pose.rotation.resize(skel.size());
        std::vector<Mat4>& world = boneScratch_;
        computeWorld(skel, pose, root, world);
        const auto& inv = pbrBank_.inverseBind();
        const int boneBase = int(renderer_->bones.size());
        for (size_t i = 0; i < world.size(); ++i) renderer_->bones.push_back(world[i] * inv[i]);
        const float camDist = length(a.anim.pos - camera_.eye);
        const float pixels = characterPixels(anim.scale, camDist);
        fx.lod = 0;
        ++charStats_.perLod[0];
        charStats_.nearestPixels = std::max(charStats_.nearestPixels, pixels);
        pbrBank_.appendCharacterPbr(ap, cls, sex, boneBase, world, a.anim.weaponDrawn, inTurnaroundPose(a), renderer_->pbrItems,
                                    &charStats_.triangles);
        return;
    }
    std::vector<Mat4>& world = boneScratch_;
    const Model& model = modelOf(a);
    if (!inTurnaroundPose(a)) keepBothHandsOnHilt(model.skel, anim, pose);
    computeWorld(model.skel, pose, root, world);
    smearHero(a, anim.actionTime, model.skel, world);
    fx.chest = anchorOf(world[size_t(humanoidRig().chest)]);
    const size_t firstInstance = dynamic_.size();
    if (lookMenu_.isOpen() && a.id == shownSim().player().id) heroHead_ = world[size_t(humanoidRig().head)].transformPoint({0, 0, 0});
    const auto& inv = model.inverseBind;
    swingHem(a, fx);
    renderer_->bones.push_back(Mat4::translate(fx.hem));
    const int boneBase = int(renderer_->bones.size());
    for (size_t i = 0; i < world.size(); ++i) renderer_->bones.push_back(world[i] * inv[i]);
    if (model.face.active()) appendFaceBones(model.face, faceOf(a), Mat4(renderer_->bones[size_t(boneBase + model.face.headBone)]), renderer_->bones);
    const float camDist = length(a.anim.pos - camera_.eye);
    const float pixels = characterPixels(anim.scale, camDist);
    const int lod = fx.lod = characterLod(pixels, fx.lod, opts_.characterLod);
    const int shadowLod = std::min(lod + 1, CharacterModel::LODS - 1);
    ++charStats_.perLod[size_t(lod)];
    charStats_.nearestPixels = std::max(charStats_.nearestPixels, pixels);
    const float flash = std::max(fx.hitFlash > 0 ? 0.72f * std::min(1.0f, fx.hitFlash / 0.11f) : 0.0f,
                                 a.anim.action == Action::Hit && a.anim.actionTime < 0.12f ? 0.45f : 0.0f);
    const float ice = iceShown(a), heat = ice > 0 ? 0.0f : heatShown(a), glare = heat * (0.75f + 0.25f * std::sin(float(window_.time()) * (7.0f + 19.0f * heat)));
    const bool eclipsed = a.fullLook >= 0 && legendaryCatalog().collections[size_t(a.fullLook)].everywhere;
    const float seamLight = eclipsed ? eclipseSeamLight(float(window_.time())) : 1.0f;
    auto instance = [&](const MeshHandle& mesh, int slot) {
        const SlotMaterial& s = look[size_t(slot)];
        DynamicInstance d;
        d.mesh = mesh;
        d.albedo = s.albedo;
        d.roughness = s.rough;
        d.metallic = s.metal;
        d.emissive = s.emissive * (slot == GLOW ? seamLight : 1.0f) + flash;
        if (heat > 0) d.albedo = d.albedo * (1.0f - 0.85f * heat) + Vec3{1.0f, 0.035f, 0.012f} * (0.85f * heat), d.emissive += 1.1f * glare;
        if (ice > 0) {
            const Vec3 frost = Vec3{0.34f, 0.66f, 0.92f} * (0.7f + 0.5f * (d.albedo.x + d.albedo.y + d.albedo.z) / 3.0f);
            d.albedo = d.albedo * (1.0f - 0.88f * ice) + frost * (0.88f * ice), d.roughness += (0.14f - d.roughness) * ice, d.emissive = 0.14f * ice + flash;
        }
        d.material = ice >= 1 ? ICE_MATERIAL : s.type;
        if (ice >= 1) d.emissive = 0.5f * flash;
        d.standing = a.faction == Faction::Hostile ? Standing::Foe : a.id == shownSim().player().id ? Standing::Own : a.faction == Faction::Player ? Standing::Hero : Standing::Neutral;
        d.seed = float(std::abs(a.id) % 17);
        d.detailLayer = s.detailLayer;
        d.hideTop = s.hideTop;
        d.hideShorts = s.hideShorts;
        d.muscleRelief = s.muscleRelief;
        d.brows = s.brows;
        d.browColour = s.browColour;
        d.lips = s.lips;
        d.lipColour = s.lipColour;
        d.surfaceLayer = s.relief;
        d.surfaceScale = s.reliefScale;
        d.surfaceDepth = s.reliefDepth;
        static_assert(DynamicInstance::PIECES == EQ_ARMOUR_SLOTS);
        d.pieceColours = s.piece;
        d.pieceMask = s.pieceMask;
        applyScanRelief(d);
        return d;
    };
    const UploadedGlb* deepHero = nullptr;
    ClassId heroCls = ClassId::Schuetze;
    bool usingLegWeapons = false;
    bool usingLegArmor = false;
    {
        Sex sex = Sex::Male;
        const Appearance ap = actorAppearance(a, heroCls, sex);
        auto loadHero = [&](const std::string& path) {
            const uint32_t gen = meshes_->generation();
            const UploadedGlb* g = pbrBank_.findOrLoad(path, *meshes_, renderer_->pbrMaterials());
            if (meshes_->generation() != gen) renderer_->rebindMeshPool();
            return g;
        };
        if (!opts_.showcaseNaked) {
            bool hasGear = false;
            for (int e = 0; e < EQ_ARMOUR_SLOTS; ++e)
                if (ap.equipment[size_t(e)] != ITEM_NONE) hasGear = true;
            if (hasGear && opts_.armorTier > 0) {
                const char* cname = heroCls == ClassId::Bollwerk    ? "bollwerk"
                                    : heroCls == ClassId::Feldscher ? "feldscher"
                                    : heroCls == ClassId::Klinge    ? "klinge"
                                                                    : "schuetze";
                const std::string baseSlug = std::string(cname) + (sex == Sex::Female ? "_f" : "_m");
                if (opts_.armorTier == 2) {
                    deepHero = loadHero("models/heroes_deep/" + baseSlug + "_leg.glb");
                    if (deepHero) usingLegArmor = true;
                } else if (opts_.armorTier == 1) {
                    deepHero = loadHero("models/heroes_deep/" + baseSlug + "_alt.glb");
                }
            }
            usingLegWeapons = hasGear && (opts_.armorTier == 2 || opts_.showcaseLegendaryWeapons);
        }
    }
    if (!deepHero) {
        for (int s = 0; s < SLOT_COUNT; ++s) {
            const MeshHandle& m = model.slots[size_t(lod)][size_t(s)];
            if (m.indexCount == 0) continue;
            DynamicInstance d = instance(m, s);
            d.boneBase = boneBase;
            d.flowing = true;
            d.shadowMesh = model.slots[size_t(shadowLod)][size_t(s)];
            d.castsShadow = d.shadowMesh.indexCount > 0;
            charStats_.triangles += m.indexCount / 3;
            dynamic_.push_back(d);
        }
    }
    if (deepHero) {
        for (const UploadedSubmesh& sub : deepHero->parts) {
            if (sub.mesh.indexCount == 0) continue;
            PbrDrawItem item;
            item.mesh = sub.mesh;
            item.shadowMesh = sub.mesh;
            item.materialId = sub.materialId;
            item.boneBase = boneBase;
            item.castsShadow = true;
            item.isCharacter = true;
            renderer_->pbrItems.push_back(item);
            charStats_.triangles += sub.mesh.indexCount / 3;
        }
    }
    if (usingLegWeapons && !world.empty()) {
        const HumanoidRig& rig = humanoidRig();
        const char* mainPath = heroCls == ClassId::Bollwerk    ? "models/weapons_legendary/leg_abyssal_hammer.glb"
                               : heroCls == ClassId::Feldscher ? "models/weapons_legendary/leg_seraph_staff.glb"
                               : heroCls == ClassId::Klinge    ? "models/weapons_legendary/leg_eclipse_blade.glb"
                                                               : "models/weapons_legendary/leg_aether_rifle.glb";
        const char* offPath = heroCls == ClassId::Bollwerk ? "models/weapons_legendary/leg_aegis_shield.glb"
                              : heroCls == ClassId::Klinge ? "models/weapons_legendary/leg_eclipse_blade.glb"
                                                           : nullptr;
        auto attachLegWeapon = [&](const char* path, int boneIdx, const Mat4& local) {
            if (!path || boneIdx < 0 || size_t(boneIdx) >= world.size()) return;
            const UploadedGlb* wg = pbrBank_.find(path);
            if (!wg) return;
            const Mat4 xf = world[size_t(boneIdx)] * local;
            for (const UploadedSubmesh& sub : wg->parts) {
                if (sub.mesh.indexCount == 0) continue;
                PbrDrawItem item;
                item.mesh = sub.mesh;
                item.shadowMesh = sub.mesh;
                item.materialId = sub.materialId;
                item.model = xf;
                item.boneBase = -1;
                item.castsShadow = true;
                item.isCharacter = true;
                renderer_->pbrItems.push_back(item);
                charStats_.triangles += sub.mesh.indexCount / 3;
            }
        };
        const Mat4 mainLocal = Mat4::rotate(Quat::axisAngle({0, 1, 0}, -0.32f)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, 0.22f));
        const Mat4 offLocal = heroCls == ClassId::Bollwerk
            ? Mat4::rotate(Quat::axisAngle({0, 1, 0}, -0.45f))
            : Mat4::rotate(Quat::axisAngle({0, 1, 0}, 0.32f)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, 0.22f)) * Mat4::scale({-1.0f, 1.0f, 1.0f});
        attachLegWeapon(mainPath, rig.hand[1], mainLocal);
        attachLegWeapon(offPath, rig.hand[0], offLocal);
    }
    if ((usingLegArmor || usingLegWeapons) && a.alive() && camDist0 < 40.0f) {
        const Vec3 auraCol = heroCls == ClassId::Bollwerk    ? Vec3{1.0f, 0.58f, 0.08f}
                             : heroCls == ClassId::Feldscher ? Vec3{0.10f, 0.92f, 0.62f}
                             : heroCls == ClassId::Klinge    ? Vec3{0.92f, 0.12f, 0.58f}
                                                             : Vec3{0.10f, 0.72f, 1.0f};
        const float tNow = float(window_.time());
        const Vec3 basePos = a.anim.pos;
        for (int k = 0; k < 14; ++k) {
            const float ph = tNow * (1.25f + 0.18f * float(k % 5)) + float(k) * 0.87f;
            const float ang = ph * 1.4f + float(k) * 1.15f;
            const float rad = 0.28f + 0.24f * std::sin(ph * 0.7f + float(k));
            const float h = 0.35f + std::fmod(ph * 0.42f + float(k) * 0.13f, 1.48f);
            const Vec3 p = basePos + Vec3{std::cos(ang) * rad, h, std::sin(ang) * rad};
            const float sz = 0.036f + 0.028f * (0.5f + 0.5f * std::sin(ph * 3.1f));
            const float fade = 1.0f - std::abs(h - 1.15f) * 0.55f;
            sparks_.push_back({p, {0.0f, 0.25f, 0.0f}, 0.08f, 0.01f, sz, auraCol * std::max(fade, 0.35f), true, -0.35f});
        }
        legFxTimer_ += frameDt_;
        if (legFxTimer_ > 5.5f && !opts_.studio) {
            legFxTimer_ = 0.0f;
            const Sfx legSfx = heroCls == ClassId::Bollwerk    ? Sfx::LegBollwerkChime
                               : heroCls == ClassId::Feldscher ? Sfx::LegFeldscherResonance
                               : heroCls == ClassId::Klinge    ? Sfx::LegKlingeWhisper
                                                               : Sfx::LegSchuetzeHum;
            PlayParams pp;
            pp.gain = 0.38f;
            mixer_.play(int(legSfx), basePos + Vec3{0, 1.3f, 0}, pp);
        }
    }
    // the hand reaches the holster grip at weaponDrawn 0.5 (HumanoidAnimator); around that frame the weapon
    // glides from socket to hand so a leftover gap or twist never teleports
    const float grip = smoothRange(0.42f, 0.58f, a.anim.weaponDrawn);
    const SteamDrive drive[3] = {weaponSteam(anim, false), weaponSteam(anim, true), idlingOrnament(float(window_.time()))};
    const auto driverOf = [](const Part& p) { return p.hand == 2 ? 1 : p.hand > 2 ? 2 : 0; };
    partScratch_.clear();
    for (const Part& p : model.rigid) {
        DynamicInstance d = instance(p.mesh[size_t(lod)], p.slot);
        if (p.ownColour) d.albedo = *p.ownColour;
        const Mat4 hand = world[size_t(p.bone)] * p.local;
        if (p.stowBone < 0 || grip >= 1.0f) d.model = hand;
        else if (grip <= 0.0f) d.model = world[size_t(p.stowBone)] * p.stowLocal;
        else d.model = blendRigid(world[size_t(p.stowBone)] * p.stowLocal, hand, grip);
        partScratch_.push_back(d.model);
        if (p.motion != 0) {  // steam machinery: pistons ram, gears turn, needles climb with the pressure
            const SteamDrive& dr = drive[driverOf(p)];
            const auto about = [&](float angle) {
                return Mat4::translate(p.pivot) * Mat4::rotate(Quat::axisAngle(p.axis, angle)) * Mat4::translate(p.pivot * -1.0f);
            };
            switch (SteamMotion(p.motion)) {
                case SteamMotion::Piston: d.model = d.model * Mat4::translate(p.axis * (p.amount * dr.piston)); break;
                case SteamMotion::Spin: d.model = d.model * about(2 * PI * p.amount * dr.spin); break;
                case SteamMotion::Needle: d.model = d.model * about(p.amount * dr.pressure); break;
                default: break;
            }
        }
        d.detailLayer = -1;  // no body UVs
        const bool weapon = p.stowBone >= 0 || heldInHand(p.hand);
        if (d.mesh.indexCount == 0 || (weapon && (inTurnaroundPose(a) || usingLegWeapons))) continue;
        d.shadowMesh = p.mesh[size_t(shadowLod)];
        d.castsShadow = d.shadowMesh.indexCount > 0 && (p.motion == 0 || lod == 0);
        charStats_.triangles += d.mesh.indexCount / 3;
        dynamic_.push_back(d);
    }
    leaveAfterimage(a, firstInstance, boneBase);
    addSpirit(a, firstInstance, boneBase);
    if (a.breath > 0 && a.alive() && a.anim.weapon == uint8_t(Weapon::GreatKatana)) glowBreathLamps(model, a.breath);
    if (!model.vents.empty() && camDist0 < 45 && a.alive()) {
        bool burst[3] = {false, false, false};
        for (int h = 0; h < 2; ++h) {
            burst[h] = drive[h].sinceHit >= 0 && (fx.lastHit[h] < 0 || drive[h].sinceHit < fx.lastHit[h]);
            fx.lastHit[h] = drive[h].sinceHit;
        }
        bool hissed = false;
        for (const WeaponVent& v : model.vents) {
            if (v.part < 0 || size_t(v.part) >= partScratch_.size()) continue;
            const int h = driverOf(model.rigid[size_t(v.part)]);
            const Mat4& m = partScratch_[size_t(v.part)];
            const Vec3 at = m.transformPoint(v.pos), dir = normalize(m.transformDir(v.dir));
            const float wisp = (drive[h].pressure - 0.3f) * 30.0f * frameDt_;
            if (wisp > 0 && fx_.range(0, 1) < wisp)
                sparks_.push_back({at, dir * float(fx_.range(0.4, 0.9)) + Vec3{0, 0.2f, 0}, float(fx_.range(0.35, 0.6)), 0, v.size * 0.9f,
                                   {0.85f, 0.85f, 0.83f}, false, -0.5f});
            if (burst[h]) {
                for (int i = 0; i < 7; ++i) {
                    const Vec3 j{float(fx_.range(-0.4, 0.4)), float(fx_.range(-0.2, 0.5)), float(fx_.range(-0.4, 0.4))};
                    sparks_.push_back({at, normalize(dir + j) * float(fx_.range(1.6, 3.2)), float(fx_.range(0.5, 0.95)), 0, v.size * float(fx_.range(1.3, 2.0)),
                                       {0.9f, 0.9f, 0.88f}, false, -0.6f});
                }
                if (!hissed && mixer_.enabled()) {
                    PlayParams pp;
                    pp.gain = 0.35f, pp.pitch = 1.35f, pp.maxDist = 30;
                    mixer_.play(int(Sfx::SkVent), at, pp);
                    hissed = true;
                }
            }
        }
    }
}

void Game::hitStop(int actorId, float seconds) {
    ActorFx& fx = actorFx_[actorId];
    fx.freeze = std::max(fx.freeze, seconds);
}

void Game::addProp(const MeshHandle& mesh, Vec3 pos, Vec3 size, float yaw, Vec3 albedo, int type, float emissive, float seed, float rough,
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
    applyScanRelief(d);
    dynamic_.push_back(d);
}

void Game::rememberScannedCharacterTiles(const MaterialArrays& characters) {
    for (size_t i = 0; i < scannedCharacterTile_.size(); ++i) scannedCharacterTile_[i] = characters.tileMetres[i];
}

void Game::applyScanRelief(DynamicInstance& d) const {
    if (d.surfaceLayer < 0 || d.surfaceLayer >= CHARACTER_LAYERS) return;
    const float tileMetres = scannedCharacterTile_[size_t(d.surfaceLayer)];
    if (tileMetres <= 0.0f) return;
    d.surfaceScale = 1.0f / tileMetres;
    d.surfaceDepth *= CHARACTER_SCAN.reliefStrength;
}

// Game::addDungeon and Game::buildDungeonView live in game/dungeon_view.cpp (undercity stream).

// debug scene before the city exists: lamp-lined streets and steam vents at the spawn
void Game::buildLightsDemo(Vec2 spawn, std::vector<PointLight>& lamps, std::vector<SteamEmitter>& vents) {
    struct Cand {
        float d;
        Vec3 p;
    };
    std::vector<Cand> cand;
    const int R = 40;
    for (int gz = -R; gz <= R; ++gz)       // streets along x every 22 m, lamps every 11 m, alternating sides
        for (int gx = -R; gx <= R; ++gx) {
            const float x = spawn.x + float(gx) * 11.0f, z = spawn.y + float(gz) * 22.0f + ((gx & 1) ? 3.2f : -3.2f);
            const float y = hf_.height(x, z);
            if (y < Heightfield::SEA_LEVEL + 0.3f || dungeon_.walkable(x, z, 4.0f)) continue;
            cand.push_back({length(Vec2{x - spawn.x, z - spawn.y}), {x, y, z}});
        }
    std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.d < b.d; });
    Rng rng(opts_.seed ^ 0x6a5u);
    const size_t lamps0 = lamps.size(), vents0 = vents.size();
    for (const Cand& c : cand) {
        if (int(lamps.size() - lamps0) >= opts_.lightsDemo) break;
        demoLamps_.push_back(c.p);
        const float k = float(rng.range(0.85, 1.15));
        lamps.push_back({c.p + Vec3{0, 3.15f, 0}, 10.0f, Vec3{3.4f, 2.1f, 0.85f} * k, float(rng.range(0.2, 0.5))});
    }
    // vents: street grates between the lamps and a few chimney pipes
    const int nVents = std::clamp(opts_.lightsDemo / 6, 4, 24);
    for (int i = 0; i < nVents && i * 3 + 1 < int(cand.size()); ++i) {
        const Vec3 p = cand[size_t(i * 3 + 1)].p + Vec3{4.0f, 0, i % 2 ? 2.0f : -2.0f};
        const float y = hf_.height(p.x, p.z);
        const bool chimney = i % 3 == 2;
        const float h = chimney ? 4.5f + float(i % 4) : 0.0f;
        demoVents_.push_back({{p.x, y, p.z}, h});
        vents.push_back({{p.x, y + h + 0.1f, p.z}, normalize(Vec3{chimney ? 0.25f : 0.0f, 1, 0}), chimney ? 22.0f : 14.0f, chimney ? 0.45f : 0.6f});
    }
    std::printf("Gaslicht-Demo: %zu Laternen, %zu Dampfschlote\n", lamps.size() - lamps0, vents.size() - vents0);
}

void Game::addLightsDemo(const Vec3& cam) {
    const Vec3 iron = srgb(0.09f, 0.085f, 0.08f), brass = srgb(0.62f, 0.45f, 0.2f);
    const Vec3 glass = srgb(1.0f, 0.72f, 0.38f) * env_.lampLevel;
    for (const Vec3& p : demoLamps_) {
        if (length(p - cam) > 120.0f) continue;
        addProp(cylMesh_, p, {0.14f, 2.95f, 0.14f}, 0, iron, 2, 0, 1, 0.5f, 1);
        addProp(boxMesh_, p + Vec3{0, 2.95f, 0}, {0.34f, 0.42f, 0.34f}, 0.4f, glass, 0, 3.5f, 2, 0.2f, 0);
        addProp(boxMesh_, p + Vec3{0, 3.37f, 0}, {0.44f, 0.07f, 0.44f}, 0.4f, brass, 2, 0, 3, 0.35f, 1);
    }
    for (const auto& [p, h] : demoVents_) {
        if (length(p - cam) > 150.0f) continue;
        if (h > 0) addProp(cylMesh_, p, {0.5f, h, 0.5f}, 0, brass * 0.6f, 2, 0, 4, 0.45f, 1);
        else addProp(boxMesh_, p, {1.1f, 0.08f, 1.1f}, 0.2f, iron, 2, 0, 5, 0.6f, 1);
    }
}

namespace {
constexpr float CAMERA_WALL_GAP = 0.25f, CAMERA_CEILING_GAP = 0.3f;
constexpr float INDOOR_EYE_ABOVE_FLOOR = 0.55f;
constexpr float CUTAWAY_HEIGHT = 1.15f, CUTAWAY_RADIUS = 2.2f;

bool cameraBlockedByBuilding(const CityPlan& city, const Vec3& player, const Vec3& eye) {
    const BuildingInterior* room = city.interiorAt(player.x, player.z);
    if (!room) {
        const float top = city.blockedTop(eye.x, eye.z, 0.3f);
        return top > 0 && eye.y < city.groundY + top;
    }
    const int bid = city.buildingAt(player.x, player.z);
    const float base = bid >= 0 ? city.buildings[size_t(bid)].baseY : city.groundAt(player.x, player.z);
    const bool belowCeiling = eye.y < base + room->ceilingY - CAMERA_CEILING_GAP;
    const bool inRoom = room->inner.contains(eye.x, eye.z, CAMERA_WALL_GAP) && !room->wallBlocked(eye.x, eye.z, CAMERA_WALL_GAP);
    return !belowCeiling || !inRoom;
}
}  // namespace

void Game::zoomBy(float notches) {
    if (notches == 0) return;
    const bool titan = colossusHudShown();
    const float from = titan ? std::max(camDist_, COLOSSUS_CAMERA_DISTANCE) : camDist_;
    const float farthest = titan ? std::max(camDistMax_, FARTHEST_TITAN_ZOOM) : camDistMax_;
    camDist_ = std::clamp(from - notches * std::max(ZOOM_STEP, from * ZOOM_SHARE), showcase_ >= 0 ? 0.4f : NEAREST_SHOULDER_ZOOM, farthest);
}

void Game::updateCamera(float dt) {
    activeIndoorBuilding_ = -1;
    activeIndoorStorey_ = -1;
    if (renderer_) renderer_->cameraCutaway = {0.0f, 0.0f, 0.0f, 0.0f};
    if (arena_) return aimPreviewCamera(dt);
    if (lookMenu_.isOpen()) return aimHeroPreview();
    if (const DistrictDef* def = sim_->district()) followEntrance(def->colossus, sim_->colossus());
    followBossIntro();
    if (aimAtRehearsal() || aimAtEntrance() || aimAtBossIntro()) return;
    if (flyCam_) {
        const Vec2 c = authoredMap_.loaded ? Vec2{authoredMap_.scene.playerSpawn.x, authoredMap_.scene.playerSpawn.z}
                                           : (city_.buildings.empty() ? map_.bounds.center() : city_.bounds.center());
        const float ex = c.x + flyDx_, ez = c.y + flyDz_;
        const float groundY = sim_->ground().height(ex, ez);
        const float baseY = authoredMap_.loaded ? authoredMap_.scene.groundY : (city_.buildings.empty() ? groundY : std::max(groundY, city_.groundY));
        const Vec3 eye{ex, baseY + flyAlt_, ez};
        const Vec3 fwd{std::sin(flyYaw_) * std::cos(flyPitch_), std::sin(flyPitch_), std::cos(flyYaw_) * std::cos(flyPitch_)};
        camera_.eye = eye;
        camera_.target = eye + fwd * 100.0f;
        camera_.fovY = flyFov_;
        camera_.zNear = 0.4f;
        return;
    }
    const Actor& p = sim_->player();
    const bool portrait = showcase_ >= 0 && showcase_ < int(Archetype::Count);
    const bool flying = !portrait && (p.steamBoosting || p.anim.diving);
    const float tall = portrait ? heights_[size_t(showcase_)] : 1.0f;
    const float civilFocus = camDist_ < 2.1f ? 1.45f : 0.95f;
    const float focusH = portrait ? (camDist_ < 1.2f ? 1.61f : (camDist_ < 2.1f ? 1.38f : 0.96f))
                         : showcase_ == SHOWCASE_CIVILIANS || showcase_ == SHOWCASE_ALLIES ? civilFocus
                         : (flying ? 1.72f : 1.55f) * HERO_GROWTH;
    const Vec3 target = blinkView_.focus(portrait ? nullptr : runningAbility(p), p.ability.time, p.anim.pos + Vec3{0, focusH * tall, 0}, dt);
    const float k = portrait || showcase_ == SHOWCASE_CIVILIANS || showcase_ == SHOWCASE_ALLIES ? 1.0f : (1.0f - std::exp(-dt * blinkView_.rate(flying ? 22.0f : 12.0f)));
    constexpr float CUT_BEYOND = 25.0f;
    if (p.anim.diving && length(target - camFocus_) > CUT_BEYOND) camFocus_ = target, camColState_ = {};
    camFocus_ = camFocus_ + (target - camFocus_) * k;
    crowdView_ += (float(foesAround(*sim_, PRESSING_METRES)) - crowdView_) * (1.0f - std::exp(-dt * CROWD_VIEW_RATE));
    const float fightDist = colossusHudShown() ? std::max(camDist_, COLOSSUS_CAMERA_DISTANCE) : std::min(camDist_, camDistMax_);
    const float targetDist = (flying ? fightDist + 1.4f : fightDist) + blinkView_.further() + (portrait || colossusHudShown() ? 0.0f : roomForTheCrowd(crowdView_));
    camDistSmooth_ += (targetDist - camDistSmooth_) * (1.0f - std::exp(-dt * (flying ? 6.0f : 8.0f)));
    titanView_ += ((colossusHudShown() ? 1.0f : 0.0f) - titanView_) * (1.0f - std::exp(-dt * COLOSSUS_VIEW_RATE));
    const float pitch = camPitch_ - titanView_ * COLOSSUS_LOOK_UP;
    const Vec3 back{std::sin(camYaw_) * std::cos(pitch), std::sin(pitch), std::cos(camYaw_) * std::cos(pitch)};
    const Vec3 right = normalize(cross(back * -1.0f, {0, 1, 0}));
    const float wantedShoulder = portrait || showcase_ == SHOWCASE_CIVILIANS || showcase_ == SHOWCASE_ALLIES ? 0.0f : shoulderAside(camDistSmooth_);
    const bool inside = sim_->run().active;
    Vec3 pivot = camFocus_ + right * wantedShoulder;
    Vec3 eye = pivot + back * camDistSmooth_;
    if (opts_.studio) {
        camColState_ = {};
    } else if (!inside && !portrait && authoredMap_.loaded && !proving_ && !authoredMap_.collision.empty()) {
        int storey = -1;
        float floorY = p.anim.pos.y, ceilY = p.anim.pos.y + 4.0f;
        activeIndoorBuilding_ = authoredMap_.scene.buildingContaining(p.anim.pos + Vec3{0, 0.5f, 0}, storey, floorY, ceilY);
        activeIndoorStorey_ = storey;
        const bool indoors = activeIndoorBuilding_ >= 0 && !flying;
        CameraCollisionConfig rules;
        rules.passesWalls = seesThroughWalls_ = indoors || (seesThroughWalls_ && !flying);
        const CameraCollisionResult resolved =
            resolveAuthoredCamera(authoredMap_.collision, target, camFocus_, back, right, wantedShoulder, camDistSmooth_, dt, camColState_, rules);
        seesThroughWalls_ = indoors || (seesThroughWalls_ && resolved.wallBetween);
        camFocus_ = resolved.focus;
        pivot = resolved.pivot;
        eye = resolved.eye;
        if (indoors) eye.y = std::max(eye.y, floorY + INDOOR_EYE_ABOVE_FLOOR);
        if (seesThroughWalls_) renderer_->cameraCutaway = {p.anim.pos.x, p.anim.pos.y + CUTAWAY_HEIGHT, p.anim.pos.z, CUTAWAY_RADIUS};
    } else {
        camColState_ = {};
        float dist = camDistSmooth_;
        const Ground& ground = sim_->ground();
        const float floorRefY = p.anim.pos.y;
        for (float s = 0.3f; s <= 1.0f; s += 0.05f) {
            const Vec3 q = pivot + back * (camDistSmooth_ * s);
            const bool wall = inside && (!dungeon_.walkable(q.x, q.z, -0.3f) || q.y > dungeon_.ceilingAt(q.x, q.z) - 0.4f);
            const bool inHouse = !inside && cameraBlockedByBuilding(city_, p.anim.pos, q);
            if (wall || inHouse || ground.height(q.x, q.z, floorRefY) + 0.35f > q.y) {
                dist = std::max(0.8f, camDistSmooth_ * (s - 0.05f));
                break;
            }
        }
        eye = pivot + back * dist;
        if (!inside)
            if (const BuildingInterior* room = city_.interiorAt(p.anim.pos.x, p.anim.pos.z)) {
                const Vec2 clamped = room->clampInside({eye.x, eye.z}, CAMERA_WALL_GAP);
                eye.x = clamped.x, eye.z = clamped.y;
            }
        eye.y = std::max(eye.y, ground.height(eye.x, eye.z, floorRefY) + 0.4f);
    }
    shake_ = std::max(0.0f, shake_ - impactShow_.pictureTime(dt) * 1.9f);
    float fovTarget = 2.4f * p.momentum;
    const SkillDef* ability = runningAbility(p);
    const MotionDef* travel = ability ? movingStage(*ability, p.ability.time) : nullptr;
    const bool rushing = travel && travel->distance >= FAST_TRAVEL_METRES;
    const bool wider = drama_.widensView();
    if (rushing || p.anim.action == Action::Dodge) fovTarget = wider ? 9.0f : 5.0f;
    else if (flying) fovTarget = std::max(fovTarget, 5.5f);
    fovKick_ += (fovTarget - fovKick_) * (1.0f - std::exp(-dt * 11.0f));
    constexpr float DEG_TO_RAD = PI / 180.0f;
    const float tt = p.anim.time;
    const float amp = impactShow_.frozen() ? 0.0f : shake_ * shake_ * 0.14f;
    const Vec3 jolt = Vec3{std::sin(tt * 83.0f), std::sin(tt * 61.0f + 1.3f), std::cos(tt * 47.0f + 0.7f)} * amp;
    camera_.eye = eye + jolt;
    camera_.target = pivot + Vec3{0, -0.1f, 0} + jolt * 0.55f;
    const float wide = CAMERA_FOV + titanView_ * COLOSSUS_WIDER * DEG_TO_RAD;
    camera_.fovY = std::clamp(wide + fovKick_ * DEG_TO_RAD, wide - 7.0f * DEG_TO_RAD, wide + (wider ? 15.0f : 10.0f) * DEG_TO_RAD);
    camera_.zNear = 0.08f;
    makeRoomForLegendary();
}

void Game::render(float dt) {
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    followRelics();
    installFinishedHeroModel();
    {  // stream texture levels (per-frame upload budget), log time to first frame / full residency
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
    env_.sunDir = normalize(Vec3{std::cos(dayAngle), std::sin(dayAngle) * SUN_ARCH, 0.38f});
    env_.windDir = normalize(Vec2{0.8f, 0.45f});
    env_.windStrength = 0.9f + 0.4f * std::sin(sim_->player().anim.time * 0.13f);
    env_.cloudCoverage = 0.22f;

    // gas lamps are lit at dusk; at night the air turns sooty and humid, streets damp
    {
        const float dusk = smoothstep(0.22f, -0.1f, env_.sunDir.y);  // 0 day .. 1 night
        env_.lampLevel = std::max(0.32f, float(smoothstep(0.24f, -0.02f, env_.sunDir.y)) * 1.45f);
        env_.haze = 0.008f + 0.036f * dusk;
        env_.fogDensity = 1.0f + 2.5f * dusk;
        env_.fogTint = Vec3{1, 1, 1} + (Vec3{0.76f, 0.74f, 0.68f} - Vec3{1, 1, 1}) * dusk;
    }
    {
        const MapMood& mood = map_.info().mood;
        env_.fogTint = env_.fogTint * mood.fogTint;
        env_.fogDensity *= mood.fogDensity;
        env_.lampLevel *= mood.lampLevel;
        if (authoredMap_.loaded) {
            if (map_.id == MapId::Atoxic) {
                env_.sunDir = authoredMap_.scene.sunDir;
                env_.lampLevel = 1.65f;
                env_.haze = 0.045f;
            } else {
                if (mm::artStyle(opts_.artStyle).paintedSky) env_.sunDir = normalize(Vec3{env_.sunDir.x, env_.sunDir.y, std::copysign(PAINTED_SUN_SIDE, authoredMap_.scene.sunDir.z)});
                else env_.sunDir = authoredMap_.scene.sunDir;
            }
            if (!mm::artStyle(opts_.artStyle).paintedSky || map_.id == MapId::Atoxic) env_.fogTint = authoredMap_.scene.fogColor;
            env_.cloudCoverage = PAINTED_SKY_CLOUD_COVERAGE;
            if (!mm::artStyle(opts_.artStyle).paintedSky || map_.id == MapId::Atoxic) env_.fogDensity = authoredMap_.scene.fogDensity * 220.0f;
        }
    }
    env_.lightTint = {1, 1, 1};
    applyDistrictMood(dt);
    advanceWeather(dt);
    applyWeather();
    if (arena_ || proving_) {  // the showcase room and the test arena have their own steady daylight
        env_.sunDir = normalize(Vec3{-0.75f, 0.75f, -0.1f});
        env_.wetness = env_.haze = env_.rain = env_.overcast = 0;
        env_.sunlight = 1;
    }
    renderer_->dynamicLights.clear();

    updateCamera(dt);
    camera_.update(renderer_->internalExtent(w), renderer_->internalExtent(h));
    if (opts_.studio) applyStudioEnvironment(camYaw_);
    updateBounceLight();

    frameDt_ = dt;
    if (actorFx_.size() > shownSim().actors().size() + 64)  // forget actors the sim removed
        std::erase_if(actorFx_, [&](const auto& kv) { return kv.first >= 0 && !shownSim().find(kv.first); });
    dynamic_.clear();
    renderer_->pbrItems.clear();
    renderer_->blow = blowPicture();
    updateRuins(dt);
    if (sim_->run().active || arena_ || proving_) renderer_->staticPbrScene.clear();
    else if (authoredMap_.loaded && !opts_.studio) {
        CpuScope s(renderer_->cpuProfiler(), "Weltausschnitt");
        worldStream_.update(camera_, renderer_->staticPbrScene, activeIndoorBuilding_, activeIndoorStorey_,
                            renderer_->settings.shadowsOn() ? renderer_->settings.shadowDistance : 0.0f);
    }
    renderer_->bones.clear();
    charStats_ = {};
    const Vec3 cam = camera_.eye;
    const WorldSim& shown = shownSim();
    if (!(opts_.studio && showcase_ >= 0) && !portraysTitan()) {
        for (const Actor& a : shown.actors()) {
            if (a.external && !arena_ && !a.decoy.active()) continue;
            if (length(a.anim.pos - cam) > 120 || (showcase_ >= 0 && a.id == shown.player().id)) continue;
            if (lookMenu_.isOpen() && a.faction == Faction::Player && a.id != shown.player().id) continue;
            if (a.enemy.active() && (a.enemy.hidden() || !EnemyView::visible(a, camera_))) continue;
            if (clearView_ && a.faction == Faction::Player && a.id != shown.player().id && blocksView(a.anim.pos, cam, shown.player().anim.pos)) continue;
            if (isRaidBossActor(a)) addRaidBoss(a);
            else addCharacter(a, lookOf(a));
        }
    }
    for (const AbilityZone& z : shown.zones()) addAirClones(z), addGolem(z);
    for (const Actor& a : shown.actors()) addShade(a);
    addAfterimages(dt);
    advanceDrama(dt);
    renderer_->effects.clear();
    addShowcase();
    if (!opts_.studio) addAbilityEffects(dt);
    if (clearView_)
        for (EffectShape& shape : renderer_->effects) shape.alpha *= HERO_EFFECT_SHARE * effectShareBefore(shape.pos, camera_.eye, shown.player().anim.pos);
    if (civilians_ && !arena_ && !portraysTitan() && showcase_ < 0 && !lookMenu_.isOpen() && !sim_->run().active) {
        allyView_.draw(*sim_, *civilians_, camera_, opts_.characterLod, std::clamp(renderer_->settings.vegetationLod, 0.4f, 1.0f), renderer_->bones, dynamic_);
        charStats_.triangles += allyView_.triangles();
    }
    if (crowd_ && npcsPopulated_ && showcase_ < 0 && !lookMenu_.isOpen() && !sim_->run().active && !arena_ && !proving_ && !portraysTitan() &&
        (renderer_->settings.city || renderer_->settings.authoredScene)) {
        if (useCustomPbrCharacters_)
            crowd_->drawPbr(*npcs_, *sim_, camera_, std::clamp(renderer_->settings.vegetationLod, 0.4f, 1.0f), renderer_->bones,
                            renderer_->pbrItems, pbrBank_);
        else if (crowd_->ready())
            crowd_->draw(*npcs_, *sim_, camera_, std::clamp(renderer_->settings.vegetationLod, 0.4f, 1.0f), renderer_->bones, dynamic_,
                         boxMesh_);
    }
    if (arena_) {
        addShowcaseRoom();
        projectileModels_.append(shown, cam, dynamic_);
    } else if (portraysTitan()) {
        submitDistrict(dt);
    } else if (!opts_.studio) {
        addDungeon(cam);
        addMapElevators(cam);
        addWorldDoors(cam);
        projectileModels_.append(shownSim(), cam, dynamic_);
        addWalker();
        addLightsDemo(cam);
        if (!sim_->run().active) addTelegraphMarkers();
        addEnemies();
        showFoeStrikes(dt);
        showFoeDeaths(dt);
        addGroundMarks();
        showEvents(dt);
        submitDistrict(dt);
        if (proving_) addArenaFloor();
        else submitStreetGoods();
        addTownLife(dt);
    }
    if (!opts_.studio) {
        for (FlashLight& fl : flashLights_) {
            fl.age += impactShow_.pictureTime(dt);
            if (fl.age >= fl.life) continue;
            const float k = 1.0f - fl.age / fl.life;
            renderer_->dynamicLights.push_back({fl.pos, fl.radius * (0.65f + 0.35f * k), fl.color * (k * k), 0.0f});
        }
        std::erase_if(flashLights_, [](const FlashLight& fl) { return fl.age >= fl.life; });
        for (const Projectile& pr : shown.projectiles()) {
            if (length(pr.pos - cam) > 65.0f) continue;
            const Actor* owner = shown.find(pr.owner);
            const bool fromAbility = owner && owner->slot >= 0 && pr.ability != AbilityId::None;
            const Vec3 col = pr.blade() ? AbilityVisualController::palette(waveLook(pr)).ember * 4.0f : fromAbility ? AbilityVisualController::palette(abilityDef(pr.ability, pr.build)).ember * 5.0f : Vec3{4.2f, 2.8f, 1.0f};
            const float rad = fromAbility ? 6.0f : 4.2f;
            renderer_->dynamicLights.push_back({pr.pos, rad, col, 0.0f});
        }
    }
    const float sparkTime = impactShow_.pictureTime(dt) * (1.0f - 0.95f * stillness_);
    for (Spark& s : sparks_) {
        if (s.rank < 0) s.rank = float(hashToFloat(hash2(97, sparksRanked_++, 0)));
        s.age += sparkTime;
        s.vel.y -= s.gravity * sparkTime;
        s.vel = s.vel * std::exp(-sparkTime * 1.5f);
        s.pos += s.vel * sparkTime;
    }
    std::erase_if(sparks_, [](const Spark& s) { return s.age >= s.life; });
    particles_.clear();
    particles_.reserve(sparks_.size() + ambientParticles_.size());
    particles_.insert(particles_.end(), ambientParticles_.begin(), ambientParticles_.end());
    ambientParticles_.clear();
    const float share = sparkShare(sparks_.size(), clearView_ ? CLEAR_COMFORTABLE_SPARKS : COMFORTABLE_SPARKS), bold = sparkBoldness(share);
    const Vec3 heroChest = shown.player().anim.pos + Vec3{0, 1.1f, 0};
    for (const Spark& s : sparks_) {
        const float t = s.age / s.life;
        const float seen = sparkVisibility(s.rank, share) * (s.additive ? 1.0f : smokeVisibility(s.pos, camera_.eye, heroChest) * (clearView_ ? CLEAR_SMOKE_SHARE : 1.0f));
        if (seen <= 0) continue;
        particles_.push_back({s.pos, s.size * bold * (s.additive ? 1.3f - 0.6f * t : 1.0f + t * 2.0f), s.additive ? s.color * (9.5f * (1.0f - t) * seen) : s.color,
                              s.additive ? 1.0f : 0.7f * (1.0f - t) * seen, s.additive, s.vel * s.stretch, s.glint});
    }

    if (flyCam_) {
        const Vec3 fwd = normalize(camera_.target - camera_.eye);
        const float fx = camera_.eye.x + fwd.x * 75.0f, fz = camera_.eye.z + fwd.z * 75.0f;
        renderer_->focus = {fx, sim_->ground().height(fx, fz), fz};
    } else if (entranceShown()) {
        const ColossalFight& fight = sim_->colossus();
        renderer_->focus = {fight.at.x, fight.footing, fight.at.y};
    } else {
        renderer_->focus = shown.player().anim.pos;
    }
    // ---- undercity: below ground nothing of the open-world grass and foliage can be seen, and every
    // instance (characters, chest, fx) is lit like the works: a negative seed tells DYNAMIC_FS "buried"
    const RenderSettings outside = renderer_->settings;
    if (arena_ || proving_) renderer_->settings.grass = renderer_->settings.vegetation = renderer_->settings.city = false;
    if (sim_->run().active) {
        renderer_->settings.grass = renderer_->settings.vegetation = renderer_->settings.city = false;  // nothing above shows
        for (DynamicInstance& d : dynamic_) d.seed = d.seed > 0 ? -d.seed : d.seed < 0 ? d.seed : -1e-3f;
    }
    if (portraysTitan()) setTitanStudio(), particles_.clear();
    renderer_->render(camera_, env_, dt, dynamic_, particles_, w, h);
    camera_.update(w, h);
    renderer_->settings = outside;
    // ---- end undercity
    hudDt_ = std::clamp(dt, 0.0f, 0.1f);
    drawHud(w, h);
}

// HUD drawing, menu layout and pause menu drawing: game/hud.cpp

// ---- MENU: input (layout and drawing in game/hud.cpp)
bool Game::updateMenu(Input& in) {
    const bool wasOpen = menu_.open();
    const ClassId current = sim_->player().cls;
    const Sex currentSex = lookSex(sim_->player().look);
    MenuCommand cmd;
    auto take = [&](const MenuCommand& c) {
        if (c.kind != MenuCommand::Kind::None) cmd = c;
    };
    const float ratio = float(window_.pixelRatio());
    const float mx = float(in.mouseX) * ratio, my = float(in.mouseY) * ratio;
    if (pressed(in, Control::Menu)) {
        take(menu_.press(MenuKey::Escape, current, currentSex));
    } else if (menu_.open()) {
        if (pressed(in, Control::MenuUp)) take(menu_.press(MenuKey::Up, current, currentSex));
        if (pressed(in, Control::MenuDown)) take(menu_.press(MenuKey::Down, current, currentSex));
        if (pressed(in, Control::MenuLeft)) take(menu_.press(MenuKey::Left, current, currentSex));
        if (pressed(in, Control::MenuRight)) take(menu_.press(MenuKey::Right, current, currentSex));
        if (pressed(in, Control::MenuConfirm)) take(menu_.press(MenuKey::Confirm, current, currentSex));
        if (menu_.open() && cmd.kind == MenuCommand::Kind::None) {  // mouse: hover moves the cursor, a click activates
            const MenuLayout L = menuLayout(window_.framebufferWidth(), window_.framebufferHeight());
            int over = -1;
            for (int i = 0; i < menu_.entries() && i < int(L.entry.size()); ++i)
                if (L.entry[size_t(i)].contains(mx, my)) over = i;
            if (over >= 0 && (mx != menuMouseX_ || my != menuMouseY_)) menu_.hover(over);
            if (menu_.page() == MenuPage::Sound) {
                const MenuBox slider = volumeSlider(L.entry[0]);
                const bool held = in.mouseDown(key::MOUSE_LEFT);
                dragVolume(in.mousePressed(key::MOUSE_LEFT) ? over : -1, (mx - slider.x) / slider.w, held);
            }
            if (over >= 0 && in.mousePressed(key::MOUSE_LEFT)) take(menu_.activate(over, current, currentSex));
        }
    }
    menuMouseX_ = mx, menuMouseY_ = my;
    obeyMenu(cmd);
    return wasOpen || menu_.open();
}

void Game::swapPlayerClass(ClassId c, Sex sex) {
    if (!sim_->swapPlayerClass(c, sex)) return;
    skillDenied_.fill(0), skillReadyFlash_.fill(0), readyKnown_ = false;
    dodgeDenied_ = 0;
    opts_.playerClass = c, opts_.playerSex = sex;
    heroModelLive_ = false;
    refreshHeroModel(playerLook());
    std::printf("Klasse gewechselt: %s (%s)\n", classDef(c).name, sex == Sex::Male ? "m" : "w");
}

// ---- /MENU

std::string Game::frameTrace() const {
    const Actor& hero = sim_->player();
    std::string line = hero.ability.slot >= 0 ? skillOf(hero, hero.ability.slot).key : "-";
    const std::vector<float>& gpu = renderer_->gpuTimers().latest();
    const auto& names = renderer_->gpuTimers().results();
    for (size_t i = 0; i < gpu.size() && i < names.size(); ++i) line += fmt(";G %s=%.2f", names[i].first.c_str(), double(gpu[i]));
    for (const auto& c : renderer_->cpuProfiler().sections()) line += fmt(";C %s=%.2f", c.name.c_str(), c.frameMs);
    return line + fmt(";N projektile=%zu;N funken=%zu;N zonen=%zu", sim_->projectiles().size(), sparks_.size(), sim_->zones().size());
}

std::string Game::profileReport() const {
    std::string r = fmt("GPU gesamt %.2f ms\n", renderer_->gpuTimers().totalMs());
    for (const auto& p : renderer_->gpuTimers().results()) r += fmt("  GPU %-26s %7.2f ms\n", p.first.c_str(), p.second);
    for (const auto& c : renderer_->cpuProfiler().sections()) r += fmt("  CPU %-26s %7.2f ms\n", c.name.c_str(), c.smoothMs);
    if (crowd_ && npcs_) {  // NPC
        const NpcProfile& np = npcs_->profile();
        const Crowd::Stats& cs = crowd_->stats();
        r += fmt("  CPU %-26s %7.2f ms\n", "NPC-Sim", crowd_->simMs());
        r += fmt("  CPU %-26s %7.2f ms\n", "NPC-Animation", crowd_->drawMs());
        r += fmt("NPCs %zu (nah %d, mittel %d, fern %d, drinnen %d), gezeichnet %d, animiert %d, eingefroren %d, %zu Modelle\n",
                 npcs_->npcs().size(), np.near, np.mid, np.far, np.hidden, cs.drawn, cs.evaluated, cs.frozen, crowd_->models());
    }
    const RenderStats& st = renderer_->stats();
    {
        std::array<int, CharacterModel::LODS> perLod = charStats_.perLod;
        int64_t tris = charStats_.triangles;
        if (crowd_) {
            for (int l = 0; l < CharacterModel::LODS; ++l) perLod[size_t(l)] += crowd_->stats().perLod[size_t(l)];
            tris += crowd_->stats().triangles;
        }
        const CharacterLodPolicy& lp = opts_.characterLod;
        r += fmt("Figuren %d sichtbar (LOD0 %d, LOD1 %d, Proxy %d), %.0fk Dreiecke; naechste %.0f px hoch; Wechsel bei %.0f/%.0f px, Budget %u/%u/%u\n",
                 perLod[0] + perLod[1] + perLod[2], perLod[0], perLod[1], perLod[2], double(tris) / 1e3, charStats_.nearestPixels, lp.pixels[0],
                 lp.pixels[1], lp.triangles[0], lp.triangles[1], lp.triangles[2]);
        r += fmt("Dynamisch: %zu Instanzen, %zu Meshes im Multi-Draw (%.0fk Dreiecke), Schatten %zu Meshes (%.0fk Dreiecke); Mesh-Pool %.1f MB\n",
                 st.dynamicInstances, st.dynamicDraws, double(st.dynamicTriangles) / 1e3, st.dynamicShadowDraws, double(st.dynamicShadowTriangles) / 1e3,
                 double(meshes_->bytes()) / (1024.0 * 1024.0));
    }
    r += fmt("Draw Calls %d, Dispatches %d, Dreiecke %.2f Mio, Terrain-Knoten %zu, Vegetation %zu Instanzen\n", gpuStats.drawCalls,
             gpuStats.dispatches, double(gpuStats.triangles) / 1e6, st.terrainNodes, st.vegetationInstances);
    if (st.gaslight.visible > 0)
        r += fmt("Gaslicht: %d sichtbar, %d verworfen, %d Cluster voll\n", st.gaslight.visible, st.gaslight.dropped,
                 st.gaslight.clusterOverflows);
    return r;
}

}  // namespace game
