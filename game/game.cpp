#include "game/game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "engine/audio/sounds.hpp"  // AUDIO
#include "engine/core/math.hpp"
#include "game/content/buildings.hpp"  // CITY
#include "game/crowd.hpp"               // NPC
#include "game/minimap.hpp"             // MINIMAP
#include "game/content/humanbody.hpp"
#include "game/content/materials.hpp"
#include "game/content/meshes.hpp"
#include "game/content/weapons.hpp"
#include "game/content/world_rules.hpp"
#include "game/sim/character.hpp"
#include "game/ui/controls.hpp"  // MENU

#ifndef MM_AUDIO_DIR  // set by CMake to the source tree's assets/audio
#define MM_AUDIO_DIR "assets/audio"
#endif

namespace game {
using namespace mm;

/** Showcase figures are copies outside the simulation: negative ids (sim ids are positive) name their archetype. */
constexpr int SHOWCASE_ID = -100;

// ---- MENU: the controls table (game/ui/controls.*) uses GLFW's key codes without including GLFW
static_assert(key::SPACE == GLFW_KEY_SPACE && key::MINUS == GLFW_KEY_MINUS && key::SLASH == GLFW_KEY_SLASH && key::EQUAL == GLFW_KEY_EQUAL);
static_assert(key::NUM_1 == GLFW_KEY_1 && key::NUM_2 == GLFW_KEY_2 && key::NUM_3 == GLFW_KEY_3 && key::NUM_4 == GLFW_KEY_4);
static_assert(key::NUM_5 == GLFW_KEY_5 && key::NUM_6 == GLFW_KEY_6 && key::NUM_7 == GLFW_KEY_7 && key::NUM_8 == GLFW_KEY_8);
static_assert(key::A == GLFW_KEY_A && key::D == GLFW_KEY_D && key::E == GLFW_KEY_E && key::F == GLFW_KEY_F && key::J == GLFW_KEY_J);
static_assert(key::M == GLFW_KEY_M && key::N == GLFW_KEY_N && key::P == GLFW_KEY_P && key::S == GLFW_KEY_S && key::T == GLFW_KEY_T);
static_assert(key::V == GLFW_KEY_V && key::W == GLFW_KEY_W && key::X == GLFW_KEY_X && key::Y == GLFW_KEY_Y && key::Z == GLFW_KEY_Z);
static_assert(key::RIGHT_BRACKET == GLFW_KEY_RIGHT_BRACKET && key::ESCAPE == GLFW_KEY_ESCAPE && key::ENTER == GLFW_KEY_ENTER);
static_assert(key::RIGHT == GLFW_KEY_RIGHT && key::LEFT == GLFW_KEY_LEFT && key::DOWN == GLFW_KEY_DOWN && key::UP == GLFW_KEY_UP);
static_assert(key::F1 == GLFW_KEY_F1 && key::F2 == GLFW_KEY_F2 && key::F3 == GLFW_KEY_F3 && key::F4 == GLFW_KEY_F4 && key::F5 == GLFW_KEY_F5 && key::F6 == GLFW_KEY_F6);
static_assert(key::F7 == GLFW_KEY_F7 && key::F8 == GLFW_KEY_F8 && key::F9 == GLFW_KEY_F9 && key::F10 == GLFW_KEY_F10 && key::F11 == GLFW_KEY_F11);
static_assert(key::KP_SUBTRACT == GLFW_KEY_KP_SUBTRACT && key::KP_ADD == GLFW_KEY_KP_ADD && key::KP_ENTER == GLFW_KEY_KP_ENTER);
static_assert(key::LEFT_SHIFT == GLFW_KEY_LEFT_SHIFT && key::RIGHT_SHIFT == GLFW_KEY_RIGHT_SHIFT);
static_assert(key::MOUSE_LEFT == GLFW_MOUSE_BUTTON_LEFT && key::MOUSE_RIGHT == GLFW_MOUSE_BUTTON_RIGHT);

namespace {
/** Held: any key of the binding (or its mouse button). */
bool held(const Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (int k : b.keys)
        if (k && in.isDown(k)) return true;
    return b.mouse >= 0 && in.mouseDown(b.mouse);
}
/** Pressed this frame: any key of the binding (or its mouse button). */
bool pressed(const Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (int k : b.keys)
        if (k && in.wasPressed(k)) return true;
    return b.mouse >= 0 && in.mousePressed(b.mouse);
}
/** Which key of the binding was pressed this frame (Skills: the slot), -1 = none. */
int pressedIndex(const Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (size_t i = 0; i < b.keys.size(); ++i)
        if (b.keys[i] && in.wasPressed(b.keys[i])) return int(i);
    return -1;
}
// ---- /MENU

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
Vec3 srgb(float r, float g, float b) { return {std::pow(r, 2.2f), std::pow(g, 2.2f), std::pow(b, 2.2f)}; }  // GASLIGHT demo (dungeon_view.cpp has its own)
std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}
}  // namespace

Game::Game(Window& window, GameOptions opts) : window_(window), opts_(std::move(opts)) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    startTime_ = t0;
    hf_.seed = opts_.seed;
    // ---- CITY: plan the district first, its plateau flattens the terrain everything else stands on
    city_ = planCity(hf_, opts_.seed ^ 0xc17du, {0, 0});
    hf_.plateau = city_.plateau;
    // ---- /CITY

    // ---- NPC: the townsfolk's ~24 models take the longest: start them first, on their own threads
    if (opts_.npcs > 0) {
        crowd_ = std::make_unique<Crowd>(jobs_);
        crowd_->startBuild();
    }
    // ---- /NPC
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
    // ---- CITY: building kit into the shared mesh pool, textures, instances
    std::vector<StaticPropType> cityTypes;
    std::vector<StaticInstance> cityInst;
    MaterialArrays cityTex;
    {
        const auto tc = clock::now();
        const std::vector<KitPiece> kit = buildCityKit();
        for (const KitPiece& k : kit) {
            StaticPropType t;
            for (int l = 0; l < 3; ++l) {
                if (l > 0 && k.lodDistance[l - 1] >= 1e8f) break;  // never selected: keep it out of the pool
                if (!k.lod[size_t(l)].indices.empty()) t.lod[l] = meshes_->add(k.lod[size_t(l)]);
            }
            t.lodDistance[0] = k.lodDistance[0], t.lodDistance[1] = k.lodDistance[1];
            t.maxDistance = k.maxDistance;
            t.castsShadow = k.castsShadow;
            cityTypes.push_back(t);
        }
        cityInst = cityInstances(city_);
        cityTex = std::move(tex.city);  // HIRES: scans > 4K bake > bake (budgeted, streamed), else generated now
        if (cityTex.layers == 0) cityTex = uploadMaterialArrays(buildCityMaterials(jobs_, 512, opts_.seed));
        std::printf("Stadt: %zu Gebaeude, %zu Module, %zu Lichter, in %.0f ms\n", city_.buildings.size(), cityInst.size(),
                    city_.lights.size(), std::chrono::duration<double, std::milli>(clock::now() - tc).count());
    }
    // ---- /CITY
    boxMesh_ = meshes_->add(makeBox());
    cylMesh_ = meshes_->add(makeCylinder(0.5f, 1.0f, 18));
    obeliskMesh_ = meshes_->add(makeObelisk());
    // ---- undercity: the pump works buried below the district, baked into merged meshes. CITY: the lift
    // headframe stands in the city's pumping-station yard (exact site, no search: minDist = maxDist = 0), gate to the street
    const CitySite liftSite = cityDungeonSite(city_);
    dungeon_ = generateDungeon(hf_, liftSite.pos, opts_.seed ^ 0x5eedu, 0.0f, 0.0f, liftSite.yaw);
    buildDungeonView();
    // ---- end undercity
    if (crowd_) crowd_->upload(*meshes_);  // NPC
    meshes_->upload();
    const Rect clear{dungeon_.bounds.x0 - 4, dungeon_.bounds.z0 - 4, dungeon_.bounds.x1 + 4, dungeon_.bounds.z1 + 4};
    const Rect cityClear{city_.bounds.x0 - 6, city_.bounds.z0 - 6, city_.bounds.x1 + 6, city_.bounds.z1 + 6};
    renderer_ = std::make_unique<Renderer>(jobs_, hf_, *meshes_, std::move(tex.terrain), std::move(tex.vegetation), types,
                                           placementRules(hf_, std::vector<Rect>{clear, cityClear}));
    renderer_->setCity(std::move(cityTypes), cityInst, std::move(cityTex));  // CITY (+ HIRES scans when fetched)
    {  // HIRES: photo-sourced skin detail + relief of the MakeHuman bodies, hair strands, tileable character relief
        if (tex.skinLayers > 0) renderer_->setSkinDetail(std::move(tex.skin), tex.skinLayers);
        if (tex.skinNormalLayers > 0) renderer_->setSkinNormal(std::move(tex.skinNormal), tex.skinNormalLayers);
        if (tex.hairLayers > 0) renderer_->setHairTextures(std::move(tex.hair), tex.hairLayers);  // without them the cards stay invisible
        renderer_->setCharacterMaterials(std::move(tex.characters));
    }
    std::printf("%s: Lift bei %.0f, %.0f\n", dungeon_.name.c_str(), double(dungeon_.portal.x), double(dungeon_.portal.y));
    renderer_->settings = preset;
    renderer_->settings.conceptLook = opts_.conceptLook;  // CONCEPT
    std::printf("Qualitaet: %s (Renderskalierung %.0f %%, F2 wechselt)\n", qualityName(opts_.quality), double(preset.renderScale) * 100.0);
    std::printf("Inhalte generiert in %.0f ms (%u Worker-Threads)\n",
                std::chrono::duration<double, std::milli>(clock::now() - t0).count(), jobs_.workerCount());

    sim_ = std::make_unique<WorldSim>(hf_, opts_.seed, [this](float x, float z, float r, std::vector<Collider>& out) {
        renderer_->vegetation().colliders(x, z, r, out);
    });
    sim_->setDungeon(&dungeon_);
    sim_->setCity(&city_);                                           // CITY
    const Vec2 spawn = sim_->findSpawn(city_.spawn.x, city_.spawn.y);  // CITY: on the plaza
    // stream vegetation around the spawn before placing actors (needed for collisions)
    renderer_->vegetation().update({spawn.x, 0, spawn.y}, 0);
    sim_->spawnPlayer(opts_.name, spawn, opts_.playerClass);
    sim_->fillParty(opts_.partySize);  // empty seats get bots (tank, healer, then damage)
    {  // GASLIGHT: the district's lamps, windows and furnaces plus the lift lamp light up at dusk (static, scaled by
       // lampLevel); its vents and chimneys and the undercity's steam jets feed the steam particle pool
        std::vector<PointLight> lamps;
        std::vector<SteamEmitter> vents;
        for (const CityLight& l : cityLights(city_)) lamps.push_back({l.pos, l.radius, l.colour, l.flicker});
        for (const CitySteam& s : citySteam(city_))
            vents.push_back({s.pos, s.dir, 12.0f * s.strength, 0.3f + 0.15f * s.strength});
        for (const DungeonLight& l : dungeon_.lights)
            if (!l.inside) lamps.push_back({l.pos, l.radius, l.colour, 0.15f});  // inside lights: per frame during a run
        for (const SteamVent& v : dungeon_.vents) vents.push_back({v.pos, v.dir, 14.0f * v.radius, 0.45f * v.radius});
        if (opts_.lightsDemo > 0) buildLightsDemo(spawn, lamps, vents);
        renderer_->setPointLights(lamps);
        renderer_->setSteamEmitters(vents);
        std::printf("Gaslicht: %zu Lichter, %zu Dampfquellen\n", lamps.size(), vents.size());
        gasLights_ = std::move(lamps);
        gasLightPoi_.assign(gasLights_.size(), -1);
        gasLightLit_.assign(gasLights_.size(), 1);
    }
    camFocus_ = sim_->player().anim.pos;
    // ---- NPC: townsfolk on the city's walkways (populated on the first update, after --time / --teleport)
    if (opts_.npcs > 0) {
        NpcWorld nw;
        nw.colliders = [this](float x, float z, float r, std::vector<Collider>& out) { city_.colliders(x, z, r, out); };
        nw.blocked = [this](float x, float z) { return city_.blocked(x, z, 0.3f); };
        nw.reachable = [this](float x, float z) { return city_.reachable(x, z); };
        nw.height = [this](float x, float z) { return hf_.height(x, z); };
        npcs_ = std::make_unique<NpcSim>(cityNav(city_), opts_.seed ^ 0x6e7063u, std::move(nw));
        // GASLIGHT x NPC: both lists come from the plan's GasLamp props - the light hangs 0.55 m out on the arm
        // above the post, the LampPost POI sits at the post. Guard-post lanterns have no POI and stay lit.
        const auto& pois = npcs_->nav().data().pois;
        const std::vector<CityLight>& cl = cityLights(city_);
        int mapped = 0;
        for (size_t i = 0; i < cl.size() && i < gasLightPoi_.size(); ++i) {
            if (cl[i].kind != CityLight::GasLamp) continue;
            float bd = 0.8f;
            for (size_t k = 0; k < pois.size(); ++k) {
                if (pois[k].kind != CityNav::PoiKind::LampPost) continue;
                const float d = length(pois[k].pos - Vec2{cl[i].pos.x, cl[i].pos.z});
                if (d < bd) bd = d, gasLightPoi_[i] = int(k);
            }
            mapped += gasLightPoi_[i] >= 0;
        }
        std::printf("Laternenanzuender: %d Gaslaternen zugeordnet\n", mapped);
    }
    // ---- /NPC

    batch_ = std::make_unique<SpriteBatch>(renderer_->uiQuad());
    const uint8_t w[4] = {255, 255, 255, 255};
    white_ = std::make_unique<Texture>(1, 1, TexFormat::RGBA8, TexFilter::Nearest, w);
    minimap_ = std::make_unique<Minimap>(jobs_, hf_, city_, dungeon_, renderer_->uiQuad());  // MINIMAP: bakes its layers once

    // looks: slot materials (linear albedo) and body height from each archetype's appearance
    for (int i = 0; i < int(Archetype::Count); ++i) {
        const Appearance look = appearanceOf(Archetype(i));
        looks_[size_t(i)] = slotMaterials(look);
        heights_[size_t(i)] = look.heightScale();
        weapons_[size_t(i)] = uint8_t(look.weapon());
        species_[size_t(i)] = look.species;
        offhands_[size_t(i)] = uint8_t(look.offhand());
    }
    // ---- AUDIO: CC0 recordings where assets/audio has them, procedural for the rest; then the output device
    //      (none or --no-audio: silent, one line)
    volume_ = std::clamp(opts_.volume, 0.0f, 1.0f);
    if (opts_.audio) {
        const auto a0 = clock::now();
        std::error_code ec;
        const std::string recordings = std::filesystem::is_directory(MM_AUDIO_DIR, ec) ? MM_AUDIO_DIR : "assets/audio";
        sounds_ = std::make_unique<SoundBank>(buildSoundBank(opts_.seed, recordings));
        mixer_.setBank(sounds_.get());
        std::string err;
        audioDevice_ = AudioDevice::open(mixer_, err);
        std::printf("Ton: %s (%zu Klaenge, davon %d aufgenommen, %.1f MB, %.0f ms)\n",
                    audioDevice_ ? audioDevice_->name().c_str() : ("aus - " + err).c_str(), sounds_->sounds.size(),
                    sounds_->recordedCount(), double(sounds_->bytes()) / 1e6,
                    std::chrono::duration<double, std::milli>(clock::now() - a0).count());
        mixer_.setMasterVolume(volume_);
    } else {
        std::printf("Ton: aus (--no-audio)\n");
    }
    // ---- /AUDIO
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
    enum { TERRAIN, VEGETATION, CHARACTER, SKIN_DETAIL, SKIN_NORMAL, CITY, HAIR_STRANDS, SETS };
    std::array<TextureSet, SETS> sets;
    std::array<bool, SETS> found{};
    std::array<std::string, SETS> errors;
    const int priority[SETS] = {3, 2, 3, 4, 4, 2, 4};
    found[TERRAIN] = probeSet("terrain", TERRAIN_LAYERS, sets[TERRAIN], errors[TERRAIN]);
    found[VEGETATION] = probeSet("vegetation", VEGETATION_LAYERS, sets[VEGETATION], errors[VEGETATION]);
    found[CHARACTER] = probeSet("character", CHARACTER_LAYERS, sets[CHARACTER], errors[CHARACTER]);
    found[SKIN_DETAIL] = probeTextureArray(humanAssetDir() + "/skin.dds", false, sets[SKIN_DETAIL], errors[SKIN_DETAIL]);
    found[SKIN_NORMAL] = probeTextureArray(humanAssetDir() + "/skin_normal.dds", true, sets[SKIN_NORMAL], errors[SKIN_NORMAL]);
    found[CITY] = probeSet("city", CITY_LAYERS, sets[CITY], errors[CITY]);  // INTEGRATION: scan_city > ultra > city bake
    found[HAIR_STRANDS] = probeTextureArray(humanAssetDir() + "/hair.dds", false, sets[HAIR_STRANDS], errors[HAIR_STRANDS]);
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
    if (!(found[SKIN_DETAIL] && openTextureArray(*streamer_, sets[SKIN_DETAIL], skip[SKIN_DETAIL], priority[SKIN_DETAIL], out.skin, out.skinLayers, errors[SKIN_DETAIL])))
        std::printf("Hinweis: keine Hautdetails (%s)\n", errors[SKIN_DETAIL].c_str()), out.skinLayers = 0;
    if (!(found[SKIN_NORMAL] && openTextureArray(*streamer_, sets[SKIN_NORMAL], skip[SKIN_NORMAL], priority[SKIN_NORMAL], out.skinNormal,
                                                 out.skinNormalLayers, errors[SKIN_NORMAL])))
        std::printf("Hinweis: kein Hautrelief (%s)\n", errors[SKIN_NORMAL].c_str()), out.skinNormalLayers = 0;
    if (!openSet(CITY, out.city))
        std::printf("Hinweis: keine gebackenen Stadttexturen (%s) - erzeuge sie zur Laufzeit\n", errors[CITY].c_str());
    if (!(found[HAIR_STRANDS] && openTextureArray(*streamer_, sets[HAIR_STRANDS], skip[HAIR_STRANDS], priority[HAIR_STRANDS], out.hair, out.hairLayers, errors[HAIR_STRANDS])))
        std::printf("Hinweis: keine Haartexturen (%s)\n", errors[HAIR_STRANDS].c_str()), out.hairLayers = 0;

    const char* names[SETS] = {"Gelaende", "Vegetation", "Figuren", "Haut", "Hautrelief", "Stadt", "Haare"};
    for (int i = 0; i < SETS; ++i)
        if (found[size_t(i)])
            std::printf("  Texturen %-10s %-22s %4d px (Datei %d px), %6.1f MB\n", names[i], sets[size_t(i)].name.c_str(),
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
}

Appearance Game::appearanceOf(Archetype a) const {
    Appearance look;
    if (a == Archetype::Default && !opts_.showcaseLook.empty() && parseLook(opts_.showcaseLook, look)) return look;
    return archetypeAppearance(a);
}

Archetype Game::archetypeOf(const Actor& a) {
    if (a.id <= SHOWCASE_ID && a.id > SHOWCASE_ID - int(Archetype::Count)) return Archetype(SHOWCASE_ID - a.id);  // showcase lineup
    if (a.faction == Faction::Player && a.slot >= 0) {  // party: players and bots wear their class's look (classLook)
        constexpr Archetype looks[] = {Archetype::Hero, Archetype::Vanguard, Archetype::Mender, Archetype::Striker};
        return looks[size_t(std::clamp(a.look, 0, 3))];
    }
    if (a.kind == EnemyKind::Boss) return Archetype::Boss;
    if (a.kind == EnemyKind::Brute) return Archetype::Brute;
    // Undercity trash looks (Actor::look); open-world street gangs keep the scavenger look
    return a.instance && a.look == 0 ? Archetype::Rustbot : a.instance && a.look == 1 ? Archetype::Ganger : Archetype::Scrapper;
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

// ---- AUDIO: everything here only queues mixer commands (no-ops without a device)
void Game::updateAudio(float dt) {
    Input& in = window_.input();
    const bool keys = !menu_.open();  // MENU: the menu takes the keyboard
    if (keys && pressed(in, Control::Mute)) muted_ = !muted_;
    const bool up = keys && pressed(in, Control::VolumeUp);      // "+" on US and QWERTZ
    const bool down = keys && pressed(in, Control::VolumeDown);  // "-" on US and QWERTZ
    if (up || down) {
        volume_ = std::clamp(std::round((volume_ + (up ? 0.1f : -0.1f)) * 10) / 10, 0.0f, 1.0f);
        volumeShown_ = 1.5f;
    }
    volumeShown_ = std::max(0.0f, volumeShown_ - dt);
    if (!mixer_.enabled()) return;
    GLFWwindow* win = glfwGetCurrentContext();
    const bool focused = !win || glfwGetWindowAttrib(win, GLFW_FOCUSED);
    static float lastMaster = -1;
    const float master = muted_ ? 0.0f : volume_ * (focused ? 1.0f : 0.25f);  // quieter in the background
    if (master != lastMaster) mixer_.setMasterVolume(master), lastMaster = master;
    mixer_.setListener(camera_.eye, normalize(camera_.target - camera_.eye), {0, 1, 0});

    auto play = [&](Sfx s, Vec3 at, float gain = 1, float pitch = 1, float maxDist = 40, float priority = 1) {
        PlayParams p;
        p.gain = gain;
        p.pitch = pitch;  // the mixer varies pitch, level and brightness a little on every play
        p.maxDist = maxDist;
        p.priority = priority;
        return mixer_.play(int(s), at, p);
    };
    auto ui = [&](Sfx s, float gain = 1) {  // interface: centred, dry, high priority
        PlayParams p;
        p.gain = gain;
        p.bus = Bus::Ui;
        p.spatial = false;
        p.reverb = 0;
        p.priority = 50;
        mixer_.play(int(s), {}, p);
    };
    auto species = [&](const Actor& a) { return archetypeAppearance(archetypeOf(a)).species; };
    const int playerId = sim_->player().id;
    bool skillUsed = false;
    for (auto& g : healGate_) g.second -= dt;
    std::erase_if(healGate_, [](const auto& g) { return g.second <= 0; });
    // combat events
    std::vector<int> staffHitBy;  // lantern-staff attackers that hit this frame (their Heal is the Funkenglut spark)
    for (const CombatEvent& e : sim_->events()) {
        const Actor* att = sim_->find(e.attacker);
        const Actor* tgt = sim_->find(e.target);
        switch (e.type) {
            case CombatEvent::Swing: {  // the weapon through air (game/sim/sound_cues.hpp swingCue)
                const SwingCue c = swingCue(e.style, e.step);
                if (c.silent) break;
                Vec3 at = e.where + Vec3{0, 1.2f, 0};
                if (c.side != 0 && att) {  // the hand that swings: a little to the attacker's left or right
                    const float yaw = att->anim.yaw;
                    at = at + Vec3{std::cos(yaw), 0, -std::sin(yaw)} * (0.6f * c.side);
                }
                play(c.sfx, at, c.gain, c.pitch);
                break;
            }
            case CombatEvent::Hit:
            case CombatEvent::Kill: {
                const bool bot = tgt && species(*tgt) == Species::Automaton;
                const bool armour = tgt && (tgt->fx.guard > 0 || tgt->kind == EnemyKind::Brute || tgt->kind == EnemyKind::Boss);
                const float level = std::clamp(0.5f + e.damage / 40, 0.5f, 1.2f);
                // a melee basic attack in progress may change the hit: shield bash, the cleavers' double chop
                const bool basic = att && (att->anim.action == Action::Attack1 || att->anim.action == Action::Attack2 || att->anim.action == Action::Attack3);
                const HitCue cue = basic ? hitCue(att->anim.attackStyle, att->anim.attackStep) : HitCue::Material;
                if (cue == HitCue::ShieldBash) play(Sfx::ShieldBash, e.where, std::max(level, 0.9f));
                else play(bot ? Sfx::HitAutomaton : armour ? Sfx::HitMetal : Sfx::HitFlesh, e.where, level);
                if (cue == HitCue::MaterialPlusSecondChop) play(Sfx::CleaverSecondHit, e.where, level * 0.9f);
                if (basic && att->anim.attackStyle == AttackStyle::LanternStaff) staffHitBy.push_back(att->id);
                if (e.type == CombatEvent::Kill) play(Sfx::Kill, e.where, 1.0f, bot ? 0.85f : 1.0f);
                break;
            }
            case CombatEvent::Absorb: play(Sfx::HitMetal, e.where, 0.6f, 1.3f); break;
            case CombatEvent::Skill: {  // the class skill's own sound at the caster
                Sfx sfx;
                if (!att || !skillEventSound(att->cls, e.skill, sfx)) break;
                if (e.attacker == playerId) skillUsed = true;
                play(sfx, e.where, e.attacker == playerId ? 1.0f : 0.75f, 1.0f, 45, 2);
                break;
            }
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
                const bool boss = att && att->kind == EnemyKind::Boss;
                PlayParams p;
                p.gain = boss ? 1.1f : 0.9f;
                p.minDist = boss ? 12.0f : 6.0f;  // stays loud across the arena: it is a warning
                p.maxDist = boss ? 80.0f : 45.0f;
                p.priority = 8;
                mixer_.play(int(boss ? Sfx::TelegraphBoss : Sfx::TelegraphWarn), e.where + Vec3{0, 1.5f, 0}, p);
                break;
            }
            case CombatEvent::Impact: play(Sfx::Ricochet, e.where, 0.7f, 1.0f, 30); break;
            case CombatEvent::Shot:  // basic rifle shot (every 0.42 s): its own light report, kept below the skill shot
                play(Sfx::RifleShot, e.where, e.attacker == playerId ? 0.6f : 0.4f, 1.0f, 45, 1);
                break;
            case CombatEvent::Interrupt: play(Sfx::ShieldBash, e.where, 1.0f, 1.25f, 45, 4); break;  // a wind-up snapped shut
            case CombatEvent::Blast: play(Sfx::GrenadeBlast, e.where, 0.5f, 1.25f, 50, 2); break;   // one mortar shell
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
            if (it.heal || it.ticking) return;
            const Vec3 at{it.center.x, sim_->ground().height(it.center.x, it.center.y) + 0.5f, it.center.y};
            if (it.from == Faction::Player) play(Sfx::GrenadeBlast, at, 1.1f, 1.0f, 60, 5);
            else if (it.shape != Telegraph::Cone) play(Sfx::SkVent, at, 0.9f, 0.8f, 50, 5);  // cones end in the brute's swing
        });
    // interface: skill click / "not ready", target switch, group panel
    if (audioSkillPressed_ >= 0 && sim_->player().alive()) ui(skillUsed ? Sfx::UiSkill : Sfx::UiDenied, skillUsed ? 0.5f : 0.6f);
    audioSkillPressed_ = -1;
    {
        const Actor& p = sim_->player();
        int focus = 0;
        float best = 14;  // same pick as the HUD's focus frame
        for (const Actor& a : sim_->actors())
            if (a.faction != Faction::Player && a.alive())
                if (const float d = length(a.anim.pos - p.anim.pos); d < best) best = d, focus = a.id;
        targetTickGate_ -= dt;
        if (focus != audioFocus_ && focus && targetTickGate_ <= 0) ui(Sfx::UiTarget, 0.45f), targetTickGate_ = 0.4f;
        audioFocus_ = focus;
    }
    if (partyPanel_ != audioPanel_) ui(partyPanel_ ? Sfx::UiPanelOpen : Sfx::UiPanelClose, 0.6f);
    audioPanel_ = partyPanel_;
    updateAmbience(dt);
    // movement: footfalls, jump landings, dodge rolls (actors near the camera only)
    std::vector<AudioTrack> next;
    next.reserve(sim_->actors().size());
    for (const Actor& a : sim_->actors()) {
        const CharacterState& s = a.anim;
        AudioTrack t{a.id, s.walkPhase, 0, s.airborne, s.action};
        auto it = std::find_if(audioTrack_.begin(), audioTrack_.end(), [&](const AudioTrack& o) { return o.id == a.id; });
        const bool near = length(s.pos - camera_.eye) < 35;
        if (it != audioTrack_.end() && near && a.alive()) {
            const Species sp = species(a);
            const float lightK = sp == Species::Ratfolk ? 0.6f : 1.0f;
            if (!s.airborne && !it->airborne && a.speed > 0.3f && footfalls(it->phase, s.walkPhase)) {
                Sfx step = Sfx::StepGrass;
                if (sim_->run().active) step = Sfx::StepGrate;
                else if (hf_.plateauMask(s.pos.x, s.pos.z) > 0.5f) step = Sfx::StepCobble;
                if (sp == Species::Automaton) step = Sfx::StepAutomaton;
                const float gain = std::clamp(0.35f + a.speed * 0.08f, 0.3f, 0.9f) * lightK;
                play(step, s.pos, gain, sp == Species::Ratfolk ? 1.25f : 1.0f, 25);
            }
            t.fall = s.airborne ? std::min(it->fall, s.vertVel) : 0;
            if (it->airborne && !s.airborne) play(Sfx::Land, s.pos, std::clamp(-it->fall / 8, 0.25f, 1.2f) * lightK);  // scaled by fall speed
            if (s.action == Action::Dodge && it->action != Action::Dodge) play(sp == Species::Automaton ? Sfx::DodgeAutomaton : Sfx::Dodge, s.pos + Vec3{0, 0.8f, 0}, 0.9f);
        }
        next.push_back(t);
    }
    audioTrack_.swap(next);
}

void Game::updateAmbience(float dt) {
    const Actor& pl = sim_->player();
    const bool under = sim_->run().active;
    // beds: one non-spatial loop each, always running; their gains crossfade by place
    constexpr Sfx bedSfx[BEDS] = {Sfx::LoopWorld, Sfx::LoopCity, Sfx::LoopUndercity};
    const BedWeights target = bedTargets(under, under ? 0.0f : hf_.plateauMask(pl.anim.pos.x, pl.anim.pos.z));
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
    accent(0, beds_.weight(Bed::City), Sfx::AmbClank, 3, 8, 10, 28, 0.5f);
    accent(1, beds_.weight(Bed::Undercity), Sfx::AmbDrip, 0.8f, 3.5f, 3, 14, 0.45f);
    accent(2, beds_.weight(Bed::Undercity), Sfx::AmbGroan, 9, 20, 8, 25, 0.7f);
    accent(3, beds_.weight(Bed::World), Sfx::AmbClank, 8, 16, 30, 40, 0.35f);
}
// ---- /AUDIO

void Game::buildCharacterModels() {
    // sculpting + simplification takes ~1 s per archetype: build them all in parallel
    std::array<CharacterModel, size_t(Archetype::Count)> built;
    jobs_.parallelFor(int(Archetype::Count), 1, [&](int b, int e) {
        for (int i = b; i < e; ++i) built[size_t(i)] = buildCharacter(appearanceOf(Archetype(i)));
    });
    for (size_t i = 0; i < built.size(); ++i) {
        for (int lod = 0; lod < CharacterModel::LODS; ++lod)
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const MeshData& md = built[i].lods[size_t(lod)].slots[size_t(s)];
                if (!md.indices.empty()) models_[i].slots[size_t(lod)][size_t(s)] = meshes_->add(md);
            }
        for (const RigidPart& p : built[i].rigid) {
            models_[i].rigid.push_back({p.bone, meshes_->add(p.mesh), p.local, p.slot, p.stowBone, p.stowLocal, p.motion, p.hand, p.pivot, p.axis, p.amount});
            if (models_[i].reach == StowReach::None && p.bone == humanoidRig().hand[1]) models_[i].reach = p.reach;
        }
        models_[i].vents = std::move(built[i].vents);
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
    camDistMax_ = std::max(10.0f, distance);  // CITY: overview shots from far away
}

void Game::update(float dt) {
    Input& in = window_.input();
    // ---- MENU: Escape opens the pause menu; while it is open (or was at the start of this frame, so the click or
    // key that closed it does not act too) the player's character, the camera and the game hotkeys ignore input.
    // The world keeps running.
    const bool menuOpen = updateMenu(in);
    double mdx = 0, mdy = 0;
    in.consumeMouseDelta(mdx, mdy);
    if (menuOpen) {
        in.consumeWheel();
        if (window_.mouseCaptured()) window_.captureMouse(false);  // free cursor for the menu
    } else {
        if (pressed(in, Control::Hud)) hudVisible_ = !hudVisible_;
        if (pressed(in, Control::Profiler)) profiler_ = !profiler_;
        if (pressed(in, Control::Fullscreen)) window_.setFullscreen(!window_.fullscreen());
        if (pressed(in, Control::Quality)) {  // cycle quality presets (textures keep their load-time resolution)
            opts_.quality = Quality((int(opts_.quality) + 1) % 5);
            renderer_->settings = RenderSettings::preset(opts_.quality);
            renderer_->settings.conceptLook = opts_.conceptLook;
            std::printf("Qualitaet: %s\n", qualityName(opts_.quality));
        }
        RenderSettings& rs = renderer_->settings;
        if (pressed(in, Control::Style)) {  // CONCEPT: A/B the concept-art look
            opts_.conceptLook = rs.conceptLook = !rs.conceptLook;
            std::printf("Bildstil: %s\n", rs.conceptLook ? "Konzept" : "Standard");
        }
        if (pressed(in, Control::Shadows)) rs.shadows = !rs.shadows;  // the number keys are the class skills
        if (pressed(in, Control::Ssao)) rs.ssao = !rs.ssao;
        if (pressed(in, Control::Bloom)) rs.bloom = !rs.bloom;
        if (pressed(in, Control::Fxaa)) rs.fxaa = !rs.fxaa;
        if (pressed(in, Control::Grass)) rs.grass = !rs.grass;
        if (pressed(in, Control::Vegetation)) rs.vegetation = !rs.vegetation;
        // group panel: fill the empty seats with bots / send the last bot away
        if (pressed(in, Control::PartyPanel)) partyPanel_ = !partyPanel_;
        if (partyPanel_ && pressed(in, Control::PartyFill)) sim_->fillParty(PARTY_SIZE);
        if (partyPanel_ && pressed(in, Control::PartyRemove)) sim_->removeBot();
        if (pressed(in, Control::MinimapNorth)) minimap_->toggleNorthUp();  // MINIMAP: north-up / turn with the camera
        if (pressed(in, Control::TimeLapse)) timeScale_ = timeScale_ == 1 ? 120 : 1;

        // mouse look while the right button is held (MMO style): the cursor is hidden and locked meanwhile and
        // reappears where it was. Only motion that happened while captured turns the camera, so neither the
        // capture nor the release frame snaps it (captureMouse also drops the pending delta).
        if (window_.mouseCaptured()) {
            camYaw_ -= float(mdx) * 0.0032f;
            camPitch_ = std::clamp(camPitch_ + float(mdy) * 0.0028f, -0.5f, 1.25f);
        }
        const bool look = held(in, Control::Look);
        if (look != window_.mouseCaptured()) window_.captureMouse(look);
        if (held(in, Control::TurnLeft)) camYaw_ += dt * 2;
        if (held(in, Control::TurnRight)) camYaw_ -= dt * 2;
        camDist_ = std::clamp(camDist_ - float(in.consumeWheel()) * 0.5f, showcase_ >= 0 ? 0.4f : 2.2f, camDistMax_);
    }
    // ---- /MENU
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
    pin.sprint = held(in, Control::Sprint);
    pin.attack = pressed(in, Control::Attack);
    pin.dodge = pressed(in, Control::Dodge);
    pin.jump = pressed(in, Control::Jump);
    pin.toggleWeapon = pressed(in, Control::ToggleWeapon);  // US key names Z and Y: also the Z key of QWERTZ layouts
    pin.interact = pressed(in, Control::Interact);
    if (const int k = pressedIndex(in, Control::Skills); k >= 0 && k < SKILL_SLOTS) pin.skill = k;
    if (menuOpen) {  // MENU: the character stands idle (the world goes on)
        pin = PlayerInput{};
        pin.aim = fwd;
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
    // animation looks (visual only): weapon profile, species style and holster of every actor the client draws
    for (Actor& a : sim_->actors()) {
        if (a.external) continue;  // townsfolk guards: Crowd sets theirs
        const size_t arch = size_t(archetypeOf(a));
        a.anim.weapon = weapons_[arch];
        a.anim.species = species_[arch];
        a.anim.offhand = offhands_[arch];
        a.anim.stowReach = int(models_[arch].reach);
    }
    {  // HUD feedback: a refused key flashes its slot / the Energie bar, a returning charge flashes once
        const Actor& p = sim_->player();
        for (int k = 0; k < SKILL_SLOTS; ++k) {
            const size_t i = size_t(k);
            skillDenied_[i] = std::max(0.0f, skillDenied_[i] - dt);
            skillReadyFlash_[i] = std::max(0.0f, skillReadyFlash_[i] - dt);
            const int charges = skillCharges(p, k);
            if (chargesKnown_ && charges > lastCharges_[i]) skillReadyFlash_[i] = 0.35f;
            lastCharges_[i] = charges;
        }
        chargesKnown_ = true;
        if (pin.skill >= 0 && pin.skill < SKILL_SLOTS && !skillReady(p, pin.skill)) skillDenied_[size_t(pin.skill)] = 0.45f;
        dodgeDenied_ = std::max(0.0f, dodgeDenied_ - dt);
        if (pin.dodge && p.alive() && p.energy < DODGE_ENERGY) dodgeDenied_ = 0.45f;
    }
    sim_->update(dt, pin);
    // ---- undercity: the lift jumps between the surface and the buried works: cut, don't swoop through the earth
    if (sim_->run().active != wasInside_) {
        wasInside_ = sim_->run().active;
        camFocus_ = sim_->player().anim.pos + Vec3{0, 1.55f, 0};
        renderer_->invalidateShadows();
    }
    // ---- end undercity
    updateNpcs(dt);  // NPC
    spawnEffects();
    updateAudio(dt);  // AUDIO
    in.endFrame();
}

// ---- NPC: townsfolk
void Game::updateNpcs(float dt) {
    if (!npcs_) return;
    if (!npcsPopulated_) {
        npcs_->populate(opts_.npcs, hours_);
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
    npcs_->update(dt, hours_, sim_.get(), &jobs_);
    crowd_->noteSimMs(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    crowd_->update(*npcs_, dt);
    syncLampLights();
}

// GASLIGHT x NPC: lamps the lamplighters have not lit (or have put out) drop out of the static light list.
// The list only changes when a lamp flips, a few times a minute at dusk and dawn.
void Game::syncLampLights() {
    bool changed = false;
    for (size_t i = 0; i < gasLightPoi_.size(); ++i) {
        const uint8_t lit = gasLightPoi_[i] < 0 || npcs_->lampLit(gasLightPoi_[i]) ? 1 : 0;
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
// ---- /NPC

void Game::spawnEffects() {
    auto burst = [&](Vec3 at, int n, Vec3 color, bool additive, float speed, float size, float gravity, float up = 1.0f) {
        for (int i = 0; i < n; ++i) {
            const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)) * up, float(fx_.range(-1, 1))});
            sparks_.push_back({at, dir * float(fx_.range(0.4, 1.0)) * speed, float(fx_.range(0.35, 0.8)), 0, size, color, additive, gravity});
        }
    };
    const int playerId = sim_->player().id;
    for (const CombatEvent& e : sim_->events()) {
        switch (e.type) {
            case CombatEvent::Hit:
            case CombatEvent::Kill: {
                if (e.damage >= 20 || e.target == playerId) shake_ = std::min(1.0f, shake_ + (e.damage >= 20 ? 1.0f : 0.6f));
                // weight: a melee blow stops both bodies for a beat (hit-stop), the player's own blows shake the view
                if (const Actor* by = sim_->find(e.attacker); by && animStrikeTime(by->anim) >= 0 && by->anim.attackStyle != AttackStyle::Rifle) {
                    const float hold = 0.05f + 0.04f * loadoutHeaviness(by->anim.weapon, by->anim.offhand);
                    hitStop(e.attacker, hold);
                    hitStop(e.target, hold);
                    if (e.attacker == playerId) shake_ = std::min(1.0f, shake_ + 0.3f + 0.3f * loadoutHeaviness(by->anim.weapon, by->anim.offhand));
                }
                if (e.type == CombatEvent::Kill) {  // the killing blow: a spray of oil and blood, a gout of steam
                    for (int i = 0; i < 26; ++i) {
                        const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(0.1, 1.2)), float(fx_.range(-1, 1))});
                        sparks_.push_back({e.where, dir * float(fx_.range(2.0, 5.0)), float(fx_.range(0.5, 1.0)), 0, float(fx_.range(0.025, 0.05)),
                                           {0.28f, 0.03f, 0.02f}, false, 9.8f});
                    }
                    burst(e.where, 10, {0.82f, 0.82f, 0.8f}, false, 2.2f, 0.32f, -0.5f, 1.5f);
                    if (e.attacker == playerId) shake_ = std::min(1.0f, shake_ + 0.5f);
                }
                for (int i = 0; i < 16; ++i) {
                    const Vec3 dir = normalize(Vec3{float(fx_.range(-1, 1)), float(fx_.range(-0.2, 1)), float(fx_.range(-1, 1))});
                    const float sp = float(fx_.range(1.5, 3.5));
                    if (i % 2 == 0)  // metal sparks
                        sparks_.push_back({e.where, dir * sp, float(fx_.range(0.25, 0.6)), 0, 0.035f, {1.0f, 0.55f, 0.18f}, true, 9.0f});
                    else  // dust / bone chips
                        sparks_.push_back({e.where, dir * sp * 0.5f, float(fx_.range(0.4, 0.9)), 0, 0.12f, {0.22f, 0.2f, 0.17f}, false, 2.0f});
                }
                const Actor* t = sim_->find(e.target);
                const bool friendHurt = t && t->faction == Faction::Player;
                const uint32_t col = e.type == CombatEvent::Kill ? packColor(255, 120, 80) : friendHurt ? packColor(255, 110, 100) : packColor(255, 230, 160);
                texts_.push_back({e.where + Vec3{0, 0.5f, 0}, fmt("%.0f", e.damage), col, 0});
                break;
            }
            case CombatEvent::Heal:  // green numbers and rising motes
                burst(e.where - Vec3{0, 0.6f, 0}, 10, {0.25f, 1.0f, 0.4f}, true, 1.2f, 0.04f, -1.5f, 2.0f);
                texts_.push_back({e.where + Vec3{0, 0.3f, 0}, fmt("+%.0f", e.damage), packColor(110, 240, 120), 0});
                break;
            case CombatEvent::Absorb:  // the steam shield eats the hit
                burst(e.where, 8, {0.75f, 0.78f, 0.8f}, false, 1.5f, 0.18f, -0.4f);
                texts_.push_back({e.where + Vec3{0, 0.5f, 0}, fmt("(%.0f)", e.damage), packColor(170, 200, 255), 0});
                break;
            case CombatEvent::Skill: {
                const Actor* a = sim_->find(e.attacker);
                if (!a || e.skill < 0 || e.skill >= SKILL_SLOTS) break;
                const SkillDef& sk = classDef(a->cls).skills[size_t(e.skill)];
                const Vec3 at = a->anim.pos + Vec3{0, 1.1f, 0};
                switch (sk.effect) {
                    case SkillEffect::Vent:
                    case SkillEffect::Spin:  // a ring of steam around the caster
                        for (int i = 0; i < 28; ++i) {
                            const float ang = float(i) / 28.0f * 2 * PI;
                            const Vec3 dir{std::cos(ang), 0.15f, std::sin(ang)};
                            sparks_.push_back({a->anim.pos + Vec3{0, 0.6f, 0}, dir * sk.radius * 1.4f, 0.7f, 0, 0.3f, {0.8f, 0.8f, 0.78f}, false, -0.3f});
                        }
                        break;
                    case SkillEffect::Guard: burst(at, 18, {0.5f, 0.7f, 1.0f}, true, 1.6f, 0.05f, 0.0f); break;
                    case SkillEffect::Taunt: burst(at + Vec3{0, 0.8f, 0}, 12, {1.0f, 0.5f, 0.1f}, true, 1.2f, 0.05f, -1.0f, 2.0f); break;
                    case SkillEffect::Empower: burst(at, 16, {1.0f, 0.3f, 0.1f}, true, 1.4f, 0.05f, -2.0f, 2.0f); break;
                    case SkillEffect::Shot: {  // muzzle flash and a puff in the facing direction
                        const Vec3 f{std::sin(a->anim.yaw), 0, std::cos(a->anim.yaw)};
                        burst(at + Vec3{0, 0.25f, 0} + f * 0.6f, 8, {1.0f, 0.7f, 0.3f}, true, 2.5f, 0.04f, 0.0f);
                        burst(at + Vec3{0, 0.25f, 0} + f * 0.6f, 4, {0.7f, 0.7f, 0.68f}, false, 0.6f, 0.2f, -0.3f);
                        break;
                    }
                    case SkillEffect::Heal:
                    case SkillEffect::HealArea:
                    case SkillEffect::Regen:
                        if (sk.radius > 0)  // Lazarettglocke: a golden ring rolls out over the group
                            for (int i = 0; i < 36; ++i) {
                                const float ang = float(i) / 36.0f * 2 * PI;
                                sparks_.push_back({a->anim.pos + Vec3{0, 0.3f, 0}, Vec3{std::cos(ang), 0.05f, std::sin(ang)} * sk.radius * 0.9f, 1.0f, 0,
                                                   0.05f, {1.0f, 0.85f, 0.4f}, true, -0.4f});
                            }
                        burst(at, 10, {0.3f, 1.0f, 0.45f}, true, 1.0f, 0.04f, -1.0f, 2.0f);
                        break;
                    case SkillEffect::Revive: burst(at, 26, {1.0f, 0.9f, 0.55f}, true, 1.2f, 0.05f, -1.4f, 2.5f); break;  // the lantern's light
                    case SkillEffect::Stun:
                        if (sk.radius > 0) burst(at + Vec3{0, 0.5f, 0}, 40, {1.0f, 0.92f, 0.6f}, true, sk.radius * 1.2f, 0.06f, 0.0f);  // Blendlaterne flash
                        else burst(at, 10, {1.0f, 0.75f, 0.35f}, true, 2.5f, 0.04f, 6.0f);  // sparks off the slam
                        break;
                    case SkillEffect::Pull:
                    case SkillEffect::Intercept: burst(at, 12, {0.6f, 0.58f, 0.55f}, false, 1.6f, 0.16f, -0.2f); break;  // steam off the chain / the run
                    case SkillEffect::Consume:
                    case SkillEffect::Execute: burst(at, 14, {0.75f, 0.06f, 0.04f}, false, 2.4f, 0.05f, 6.0f); break;  // blood
                    case SkillEffect::Barrage: burst(at + Vec3{0, 0.4f, 0}, 8, {0.7f, 0.7f, 0.68f}, false, 1.2f, 0.25f, -0.6f); break;  // mortar puff
                    case SkillEffect::ThreatDrop:  // the smoke pot: a thick grey cloud around the shooter
                        for (int i = 0; i < 40; ++i) {
                            const float ang = float(i) * 2.4f;
                            sparks_.push_back({a->anim.pos + Vec3{0, 0.4f, 0}, Vec3{std::cos(ang), float(fx_.range(0.1, 0.5)), std::sin(ang)} * sk.radius,
                                               float(fx_.range(1.2, 2.2)), 0, 0.45f, {0.42f, 0.42f, 0.44f}, false, -0.2f});
                        }
                        break;
                    default: burst(a->anim.pos + Vec3{0, 0.3f, 0}, 10, {0.6f, 0.58f, 0.55f}, false, 1.2f, 0.18f, -0.2f); break;  // dust
                }
                if (a->id == playerId || a->bot)  // the skill's name over the caster, small
                    texts_.push_back({a->anim.pos + Vec3{0, 2.2f, 0}, sk.name, a->id == playerId ? packColor(240, 200, 110) : packColor(200, 190, 170), 0.3f});
                break;
            }
            case CombatEvent::Interrupt:  // a wind-up snapped shut: says so over the enemy
                burst(e.where, 14, {1.0f, 0.85f, 0.3f}, true, 2.2f, 0.04f, 4.0f);
                texts_.push_back({e.where + Vec3{0, 0.3f, 0}, "UNTERBROCHEN", packColor(255, 210, 90), 0});
                break;
            case CombatEvent::Blast:  // one barrage shell: fire, sparks and a puff of dirt
                burst(e.where + Vec3{0, 0.3f, 0}, 12, {1.0f, 0.55f, 0.2f}, true, 3.0f, 0.06f, 5.0f, 1.6f);
                burst(e.where + Vec3{0, 0.2f, 0}, 6, {0.3f, 0.27f, 0.24f}, false, 1.4f, 0.3f, -0.5f, 1.4f);
                shake_ = std::min(1.0f, shake_ + 0.15f);
                break;
            default: break;  // swings, telegraph starts
        }
    }
    // bullet and vial trails
    for (const Projectile& pr : sim_->projectiles())
        sparks_.push_back({pr.pos, Vec3{pr.dir.x, 0, pr.dir.y} * 2.0f, 0.12f, 0, 0.05f, {1.0f, 0.75f, 0.35f}, true, 0.0f});
}

void Game::addTelegraphMarkers() {
    renderer_->markers.clear();
    for (const Telegraph& t : sim_->telegraphs()) {
        GroundMarker m;
        m.center = {t.center.x, sim_->ground().height(t.center.x, t.center.y), t.center.y};
        m.radius = t.radius;
        m.inner = t.inner;
        m.halfAngle = t.halfAngle;
        m.yaw = t.yaw;
        m.shape = t.shape == Telegraph::Ring ? GroundMarker::Ring : t.shape == Telegraph::Cone ? GroundMarker::Cone : GroundMarker::Circle;
        m.color = t.heal ? Vec3{0.25f, 1.6f, 0.5f} : t.from == Faction::Player ? Vec3{0.35f, 0.9f, 2.2f} : Vec3{2.2f, 0.55f, 0.12f};
        m.progress = t.progress();
        renderer_->markers.push_back(m);
    }
}

void Game::addCharacter(const Actor& a, const Look& look) {
    static const HumanoidAnimator animator;
    thread_local Pose pose;  // reused: no per-character allocation
    Mat4 root;
    CharacterState anim = a.anim;
    anim.scale *= heights_[size_t(archetypeOf(a))];
    // ---- per-actor feel (client only): hit-stop hold and catch-up, death impact, corpses sinking away
    ActorFx& fx = actorFx_[a.id];
    if (fx.action != a.anim.action || a.anim.actionTime + 1e-4f < fx.lastTime) fx.lag = 0, fx.lastHit[0] = fx.lastHit[1] = -1;
    if (fx.freeze > 0) {
        const float f = std::min(fx.freeze, frameDt_);
        fx.lag += f, fx.freeze -= f;
    } else {
        fx.lag = std::max(0.0f, fx.lag - frameDt_ * 0.6f);
    }
    anim.actionTime = std::max(0.0f, anim.actionTime - fx.lag);
    const float camDist0 = length(a.anim.pos - camera_.eye);
    if (a.anim.action == Action::Death) {
        const float impact = DEATH_IMPACT * actionDuration(Action::Death);
        if (fx.action == Action::Death && fx.lastTime < impact && anim.actionTime >= impact && camDist0 < 60) {  // the body slams down
            const Vec3 at = a.anim.pos + Vec3{0, 0.1f, 0};
            for (int i = 0; i < 22; ++i) {
                const float ang = float(fx_.range(0, 2 * PI));
                sparks_.push_back({at, Vec3{std::cos(ang), float(fx_.range(0.1, 0.6)), std::sin(ang)} * float(fx_.range(1.0, 2.6)), float(fx_.range(0.5, 1.1)), 0,
                                   float(fx_.range(0.12, 0.26)), {0.3f, 0.27f, 0.23f}, false, 1.0f});
            }
            if (camDist0 < 14) shake_ = std::min(1.0f, shake_ + 0.4f * (1.0f - camDist0 / 14.0f));
            if (mixer_.enabled()) {
                PlayParams pp;
                pp.gain = 0.9f, pp.pitch = 0.6f, pp.maxDist = 35;
                mixer_.play(int(Sfx::Land), at, pp);
            }
        }
    }
    const bool corpseGoes = !a.alive() && a.faction == Faction::Hostile && !(a.instance && a.kind == EnemyKind::Boss);
    if (corpseGoes && a.deadTime > CORPSE_TIME - CORPSE_SINK) {  // sinks into the ground, steaming, before the sim drops it
        const float k = std::clamp((a.deadTime - (CORPSE_TIME - CORPSE_SINK)) / CORPSE_SINK, 0.0f, 1.0f);
        anim.pos.y -= 1.1f * k * k * anim.scale;
        if (camDist0 < 50 && fx_.range(0, 1) < frameDt_ * 9.0)
            sparks_.push_back({a.anim.pos + Vec3{float(fx_.range(-0.5, 0.5)), 0.15f, float(fx_.range(-0.5, 0.5))}, Vec3{0, float(fx_.range(0.3, 0.8)), 0},
                               float(fx_.range(0.8, 1.6)), 0, float(fx_.range(0.25, 0.5)), {0.72f, 0.71f, 0.68f}, false, -0.3f});
    }
    fx.action = a.anim.action, fx.lastTime = a.anim.actionTime;
    anim.stowReach = int(models_[size_t(archetypeOf(a))].reach);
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
        static_assert(DynamicInstance::PIECES == EQ_ARMOUR_SLOTS);
        d.pieceColours = s.piece;
        d.pieceMask = s.pieceMask;
        return d;
    };
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const MeshHandle& m = model.slots[size_t(lod)][size_t(s)];
        if (m.indexCount == 0) continue;
        DynamicInstance d = instance(m, s);
        d.boneBase = boneBase;
        dynamic_.push_back(d);
    }
    // the hand reaches the holster grip at weaponDrawn 0.5 (HumanoidAnimator); around that frame the weapon
    // glides from socket to hand so a leftover gap or twist never teleports
    const float grip = smoothRange(0.42f, 0.58f, a.anim.weaponDrawn);
    const SteamDrive drive[2] = {weaponSteam(anim, false), weaponSteam(anim, true)};
    partScratch_.clear();
    for (const Part& p : model.rigid) {
        DynamicInstance d = instance(p.mesh, p.slot);
        const Mat4 hand = world[size_t(p.bone)] * p.local;
        if (p.stowBone < 0 || grip >= 1.0f) d.model = hand;
        else if (grip <= 0.0f) d.model = world[size_t(p.stowBone)] * p.stowLocal;
        else d.model = blendRigid(world[size_t(p.stowBone)] * p.stowLocal, hand, grip);
        partScratch_.push_back(d.model);
        if (p.motion != 0) {  // steam machinery: pistons ram, gears turn, needles climb with the pressure
            const SteamDrive& dr = drive[p.hand == 2 ? 1 : 0];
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
        dynamic_.push_back(d);
    }
    // vents: wisps while the pressure builds, a gout of steam (and a hiss) when the blow lands
    if (!model.vents.empty() && camDist0 < 45 && a.alive()) {
        bool burst[2] = {false, false};
        for (int h = 0; h < 2; ++h) {
            burst[h] = drive[h].sinceHit >= 0 && (fx.lastHit[h] < 0 || drive[h].sinceHit < fx.lastHit[h]);
            fx.lastHit[h] = drive[h].sinceHit;
        }
        bool hissed = false;
        for (const WeaponVent& v : model.vents) {
            if (v.part < 0 || size_t(v.part) >= partScratch_.size()) continue;
            const int h = model.rigid[size_t(v.part)].hand == 2 ? 1 : 0;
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

// Game::addDungeon and Game::buildDungeonView live in game/dungeon_view.cpp (undercity stream).

// ---- GASLIGHT: debug scene before the city exists: lamp-lined streets and steam vents at the spawn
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
        // undercity: walls and the vaults above (the works are buried; beyond them there is only earth)
        const bool wall = inside && (!dungeon_.walkable(q.x, q.z, -0.3f) || q.y > dungeon_.ceilingAt(q.x, q.z) - 0.4f);
        // CITY: stay out of buildings and the city wall; the margin keeps the near plane off facades
        const float top = inside ? 0.0f : city_.blockedTop(q.x, q.z, 0.3f);
        const bool inHouse = top > 0 && q.y < city_.groundY + top;
        if (wall || inHouse || ground.height(q.x, q.z) + 0.35f > q.y) {
            dist = std::max(0.8f, camDistSmooth_ * (s - 0.05f));
            break;
        }
    }
    Vec3 eye = pivot + back * dist;
    eye.y = std::max(eye.y, ground.height(eye.x, eye.z) + 0.4f);
    // shake on big hits: a few cm, deterministic wobble from the sim clock, decays quickly
    shake_ *= std::exp(-dt * 9.0f);
    const float tt = p.anim.time;
    const Vec3 jolt = Vec3{std::sin(tt * 71.0f), std::sin(tt * 53.0f + 1.3f), 0} * (shake_ * 0.06f);
    camera_.eye = eye + jolt;
    camera_.target = pivot + Vec3{0, -0.1f, 0} + jolt * 0.5f;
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

    // ---- GASLIGHT: gas lamps are lit at dusk; at night the air turns sooty and humid, streets damp
    {
        const float dusk = smoothstep(0.16f, -0.1f, env_.sunDir.y);  // 0 day .. 1 night
        env_.lampLevel = smoothstep(0.14f, 0.0f, env_.sunDir.y);
        env_.haze = 0.03f * dusk;
        env_.fogDensity = 1.0f + 2.5f * dusk;
        env_.fogTint = Vec3{1, 1, 1} + (Vec3{0.8f, 0.72f, 0.62f} - Vec3{1, 1, 1}) * dusk;
        env_.wetness = opts_.lightsDemo > 0 ? 0.75f : 0.3f * dusk;
    }
    // ---- CONCEPT: the concept art's air - warm coal smoke over the city at every hour (distant spires fade
    // into amber haze instead of blue), heavier clouds, a little lamp haze even by day
    if (renderer_->settings.conceptLook) {
        const float day = smoothstep(-0.05f, 0.25f, env_.sunDir.y);
        env_.cloudCoverage = 0.4f;
        env_.fogDensity *= 1.6f + 1.0f * day;
        env_.fogTint = env_.fogTint * Vec3{1.06f, 0.88f, 0.68f};
        env_.haze += 0.008f;
    }
    renderer_->dynamicLights.clear();

    updateCamera(dt);

    // characters
    frameDt_ = dt;
    if (actorFx_.size() > sim_->actors().size() + 64)  // forget actors the sim removed
        std::erase_if(actorFx_, [&](const auto& kv) { return kv.first >= 0 && !sim_->find(kv.first); });
    dynamic_.clear();
    renderer_->bones.clear();
    const Vec3 cam = camera_.eye;
    for (const Actor& a : sim_->actors()) {
        if (a.external) continue;  // NPC: guards are drawn by the crowd
        if (length(a.anim.pos - cam) > 120 || (showcase_ >= 0 && a.id == sim_->player().id)) continue;
        addCharacter(a, lookOf(a));
    }
    if (showcase_ >= 0) {
        const Actor& p = sim_->player();
        const Vec3 right{std::cos(p.anim.yaw), 0, -std::sin(p.anim.yaw)};
        const bool all = showcase_ >= int(Archetype::Count);
        for (int i = 0; i < int(Archetype::Count); ++i) {
            if (!all && i != showcase_) continue;
            Actor a = p;
            a.id = SHOWCASE_ID - i;  // archetypeOf maps the id back to the lineup's archetype
            a.slot = i <= int(Archetype::Striker) ? 0 : -1;
            a.bot = i > 0;
            a.look = i <= int(Archetype::Striker) ? i : 0;
            a.faction = a.slot >= 0 ? Faction::Player : Faction::Hostile;
            a.kind = i == int(Archetype::Brute) ? EnemyKind::Brute : i == int(Archetype::Boss) ? EnemyKind::Boss : EnemyKind::Warrior;
            a.instance = i >= int(Archetype::Rustbot);
            if (a.slot < 0) a.look = i == int(Archetype::Ganger) ? 1 : 0;
            a.anim.scale = 1;
            a.anim.velocity = {};
            a.anim.action = Action::None;
            a.anim.weaponDrawn = 0;  // lineup: weapons in their holsters
            a.anim.lookW = 0;
            a.anim.dyn.init = false;  // pose from the state, not the player's springs
            a.anim.weapon = weapons_[size_t(i)];
            a.anim.species = species_[size_t(i)];
            a.anim.offhand = offhands_[size_t(i)];
            a.anim.seed = uint32_t(a.id) * 2654435761u;
            const float x = all ? (float(i) - float(int(Archetype::Count) - 1) * 0.5f) * 0.85f : 0.0f;
            a.anim.pos = p.anim.pos + right * x;
            a.anim.pos.y = sim_->ground().height(a.anim.pos.x, a.anim.pos.z);
            addCharacter(a, lookOf(a));
        }
    }
    if (crowd_ && npcsPopulated_ && showcase_ < 0 && crowd_->ready() && !sim_->run().active && renderer_->settings.city)  // NPC: open world only
        crowd_->draw(*npcs_, *sim_, camera_, renderer_->settings.vegetationLod, renderer_->bones, dynamic_, boxMesh_);
    addDungeon(cam);
    addLightsDemo(cam);  // GASLIGHT
    if (!sim_->run().active) addTelegraphMarkers();  // in the works addDungeon draws them with the works' palette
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
    // ---- undercity: below ground nothing of the open-world grass and foliage can be seen, and every
    // instance (characters, chest, fx) is lit like the works: a negative seed tells DYNAMIC_FS "buried"
    const RenderSettings outside = renderer_->settings;
    if (sim_->run().active) {
        renderer_->settings.grass = renderer_->settings.vegetation = renderer_->settings.city = false;  // nothing above shows
        for (DynamicInstance& d : dynamic_) d.seed = d.seed > 0 ? -d.seed : d.seed < 0 ? d.seed : -1e-3f;
    }
    renderer_->render(camera_, env_, dt, dynamic_, particles_, w, h);
    renderer_->settings = outside;
    // ---- end undercity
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
    const float s = hudScale();
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    auto bar = [&](float x, float y, float bw, float bh, float k, uint32_t c, uint32_t back) {
        rect(x - 2, y - 2, bw + 4, bh + 4, packColor(0, 0, 0, 150));
        rect(x, y, bw, bh, back);
        rect(x, y, bw * std::clamp(k, 0.0f, 1.0f), bh, c);
    };

    if (hudVisible_) {
        const Actor& p = sim_->player();
        // health + Energie (bottom left). Energie is only for dodging: notches mark one roll each, the bar
        // dims while a roll is not affordable and flashes red when one was refused.
        const float bx = 14 * s, by = float(h) - 30 * s, ew = 110 * s;
        bar(bx, by, ew, 5 * s, p.hp / p.maxHp, packColor(170, 32, 28), packColor(40, 10, 10, 200));
        const bool canDodge = p.energy >= DODGE_ENERGY;
        const uint32_t energyCol = dodgeDenied_ > 0 ? packColor(230, 60, 40) : canDodge ? packColor(225, 185, 70) : packColor(120, 100, 60);
        bar(bx, by + 9 * s, ew, 4 * s, p.energy / p.maxEnergy, energyCol, dodgeDenied_ > 0 ? packColor(70, 15, 10, 220) : packColor(30, 25, 10, 200));
        for (float e = DODGE_ENERGY; e < p.maxEnergy - 1; e += DODGE_ENERGY)
            rect(bx + ew * e / p.maxEnergy - std::max(1.0f, s / 2) / 2, by + 9 * s, std::max(1.0f, s / 2), 4 * s, packColor(0, 0, 0, 200));
        font_.draw(*batch_, fmt("ENERGIE %d", int(p.energy / DODGE_ENERGY)), bx + ew + 5 * s, by + 8 * s, std::max(1.0f, s - 1),
                   energyCol);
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
        drawPartyHud(s, w, h);
        minimap_->draw(*batch_, font_, s, w, h, camYaw_, *sim_, npcs_.get());  // MINIMAP
        if (focus && !(sim_->run().active && sim_->run().bossEngaged && !sim_->run().bossDead)) {
            const float bw = 160 * s;
            font_.draw(*batch_, focus->name, float(w) / 2, 12 * s, s, packColor(230, 220, 200), Align::Center);
            bar(float(w) / 2 - bw / 2, 23 * s, bw, 3 * s, focus->hp / focus->maxHp, packColor(170, 32, 28), packColor(30, 8, 8, 200));
        }
        if (crowd_ && npcsPopulated_ && crowd_->ready() && !sim_->run().active) crowd_->drawBarks(*npcs_, camera_, font_, *batch_, std::max(1.0f, s - 1));  // NPC
        for (const FloatText& t : texts_) {
            float sx, sy;
            if (!camera_.worldToScreen(t.pos, sx, sy)) continue;
            const float a = std::clamp(1.4f - t.age * 1.2f, 0.0f, 1.0f);
            font_.draw(*batch_, t.text, sx, sy, s, (t.color & 0x00ffffffu) | (uint32_t(a * 255) << 24), Align::Center,
                       packColor(0, 0, 0, uint32_t(a * 200)));
        }
        // ---- AUDIO: mute / volume indicator
        if (muted_ || volumeShown_ > 0)
            font_.draw(*batch_, muted_ ? std::string("TON AUS") : fmt("LAUTSTAERKE %.0f %%", double(volume_ * 100)), float(w) - 14 * s,
                       14 * s, s, packColor(235, 225, 200), Align::Right, packColor(0, 0, 0, 160));
        // ---- /AUDIO
        if (!p.alive()) font_.draw(*batch_, "IHR SEID GEFALLEN", float(w) / 2, float(h) / 2 - 20 * s, s * 2, packColor(200, 40, 30), Align::Center);
        if (!window_.mouseCaptured() && !menu_.open()) {
            static const std::string hint = controlHintLine();  // MENU: from the controls table
            font_.draw(*batch_, hint, float(w) / 2, float(h) - 10 * s, std::max(1.0f, s - 1), packColor(230, 225, 210, 200), Align::Center);
        }
    }
    if (profiler_) {
        std::vector<std::string> lines;
        const RenderStats& st = renderer_->stats();
        lines.push_back(fmt("%.0f FPS · %d DRAW CALLS · %d DISPATCHES · %.2f MIO DREIECKE", fpsSmooth_, gpuStats.drawCalls, gpuStats.dispatches,
                            double(gpuStats.triangles) / 1e6));
        lines.push_back(fmt("TERRAIN %zu KNOTEN · VEGETATION %zu INSTANZEN / %zu ZELLEN · %zu DYN", st.terrainNodes, st.vegetationInstances,
                            st.vegetationCells, st.dynamicInstances));
        if (st.gaslight.visible > 0)  // GASLIGHT: cap hits drop the farthest lights
            lines.push_back(fmt("GASLICHT %d SICHTBAR · %d VERWORFEN · %d CLUSTER VOLL", st.gaslight.visible, st.gaslight.dropped,
                                st.gaslight.clusterOverflows));
        lines.push_back(fmt("GPU GESAMT %.2f MS", renderer_->gpuTimers().totalMs()));
        for (const auto& r : renderer_->gpuTimers().results()) lines.push_back(fmt("  GPU %-26s %6.2f MS", r.first.c_str(), r.second));
        for (const auto& c : renderer_->cpuProfiler().sections()) lines.push_back(fmt("  CPU %-26s %6.2f MS", c.name.c_str(), c.smoothMs));
        if (crowd_) {  // NPC
            lines.push_back(fmt("  CPU %-26s %6.2f MS", "NPC-SIM", crowd_->simMs()));
            lines.push_back(fmt("  CPU %-26s %6.2f MS", "NPC-ANIMATION", crowd_->drawMs()));
        }
        float mw = 0;
        for (const auto& l : lines) mw = std::max(mw, font_.measure(l, s));
        rect(8 * s, 8 * s, mw + 8 * s, float(lines.size()) * 9 * s + 6 * s, packColor(6, 8, 12, 190));
        for (size_t i = 0; i < lines.size(); ++i) font_.draw(*batch_, lines[i], 12 * s, 11 * s + float(i) * 9 * s, s, packColor(220, 230, 220));
    }
    if (menu_.open()) drawPauseMenu(w, h);  // MENU: over everything, also with the HUD hidden (F1)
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
            rect(sx - 3 * s, sy - 3 * s, 6 * s, 6 * s, packColor(240, 175, 80, 220));  // brass lift beacon
            font_.draw(*batch_, fmt("%s · %.0f M", dungeon_.name.c_str(), double(dist)), sx, sy - 12 * s, s, text, Align::Center, packColor(0, 0, 0, 160));
        } else if (dist > 6) {
            font_.draw(*batch_, fmt("%s · %.0f M (HINTER DIR)", dungeon_.name.c_str(), double(dist)), cx, 40 * s, s, dim, Align::Center,
                       packColor(0, 0, 0, 160));
        }
        if (sim_->nearPortal())
            font_.draw(*batch_, fmt("[E] LIFT IN DIE TIEFE · %s · SCHLUESSELSTUFE +%d", dungeon_.name.c_str(), run.keyLevel), cx, float(h) * 0.62f, s, gold,
                       Align::Center, packColor(0, 0, 0, 180));
        return;
    }

    // ---- tracker (top right)
    const float tw = 150 * s, tx = float(w) - tw - 12 * s;
    float ty = minimapLayout(s, w).bottom + 10 * s;  // MINIMAP: below the map
    rect(tx - 6 * s, ty - 5 * s, tw + 12 * s, 70 * s, packColor(8, 10, 14, 170));
    font_.draw(*batch_, fmt("%s +%d", dungeon_.name.c_str(), run.keyLevel - run.keyChange), tx, ty, s, gold);
    ty += 11 * s;
    const bool late = run.elapsed > run.timeLimit;
    font_.draw(*batch_, clock(run.elapsed) + " / " + clock(run.timeLimit), tx, ty, s, late ? packColor(230, 80, 60) : text);
    bar(tx, ty + 9 * s, tw, 2 * s, run.elapsed / run.timeLimit, late ? packColor(200, 60, 40) : packColor(225, 215, 195), packColor(20, 25, 35, 200));  // steam gauge
    ty += 15 * s;
    const float trash = std::min(1.0f, float(run.trash) / float(run.trashRequired));
    font_.draw(*batch_, fmt("FEINDE %.0f %%", double(trash) * 100.0), tx, ty, s, trash >= 1 ? packColor(120, 220, 120) : text);
    bar(tx, ty + 9 * s, tw, 2 * s, trash, packColor(200, 150, 70), packColor(30, 25, 15, 200));
    ty += 15 * s;
    font_.draw(*batch_, run.bossDead ? "DRUCKMEISTERIN BESIEGT" : run.sealed ? "DAMPFSCHOTT VERSCHLOSSEN" : "DAMPFSCHOTT OFFEN · KESSELHALLE", tx, ty, s,
               run.bossDead ? packColor(120, 220, 120) : run.sealed ? dim : gold);
    ty += 10 * s;
    font_.draw(*batch_, fmt("TODE %d", run.deaths), tx, ty, s, dim);

    // ---- boss bar
    if (run.bossEngaged && !run.bossDead)
        for (const Actor& a : sim_->actors()) {
            if (a.id != run.bossId) continue;
            const float bw = 240 * s;
            font_.draw(*batch_, a.name, cx, 10 * s, s, packColor(255, 175, 90), Align::Center, packColor(0, 0, 0, 160));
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
        font_.draw(*batch_, run.chestOpened ? "[E] LIFT NACH OBEN" : "[E] LOHNKISTE OEFFNEN", cx, float(h) * 0.62f, s, gold, Align::Center,
                   packColor(0, 0, 0, 180));
}

void Game::ensureSkillIcons(float s) {
    if (icons_ && iconScale_ == int(s)) return;  // only on the first frame and after a HUD scale change
    iconAtlas_ = buildSkillIcons(std::clamp(int(std::lround(30 * s)), 32, 192));
    icons_ = std::make_unique<Texture>(iconAtlas_.width(), iconAtlas_.height(), TexFormat::RGBA8, TexFilter::Linear, iconAtlas_.rgba.data());
    iconAtlas_.rgba = {};
    iconScale_ = int(s);
}

void Game::drawPartyHud(float s, int w, int h) {
    const UvRect full{0, 0, 1, 1};
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    auto bar = [&](float x, float y, float bw, float bh, float k, uint32_t c, uint32_t back) {
        rect(x - 1, y - 1, bw + 2, bh + 2, packColor(0, 0, 0, 160));
        rect(x, y, bw, bh, back);
        rect(x, y, bw * std::clamp(k, 0.0f, 1.0f), bh, c);
    };
    const uint32_t text = packColor(235, 228, 210), dim = packColor(150, 145, 135), gold = packColor(240, 190, 90);
    auto roleColor = [](PartyRole r) {
        return r == PartyRole::Tank ? packColor(110, 150, 230) : r == PartyRole::Healer ? packColor(90, 200, 110) : packColor(220, 90, 70);
    };
    const Party& party = sim_->party();
    const Actor& p = sim_->player();
    const ClassDef& pc = classDef(p.cls);

    // ---- skill bar (bottom centre): icon, key, charges; a shutter + seconds while a skill waits (single-use skills:
    // the cooldown; charge skills: the short lockout between uses, or the next charge once all are spent), a thin bar for
    // the recharge of a spent charge; red flash on a refused key, bright when a charge comes back.
    // Keys 1-4 (core kit) and 5-8 (second row) sit in two groups of four with a wider gap between them.
    ensureSkillIcons(s);
    {
        const float slot = 30 * s, gap = 4 * s, groupGap = 10 * s;
        const float total = SKILL_SLOTS * slot + (SKILL_SLOTS - 1) * gap + groupGap;
        const float x0 = float(w) / 2 - total / 2, y0 = float(h) - slot - 24 * s;
        const float small = std::max(1.0f, s - 1);
        font_.draw(*batch_, fmt("%s · %s", pc.name, pc.roleName), float(w) / 2, y0 - 11 * s, s, gold, Align::Center, packColor(0, 0, 0, 160));
        for (int k = 0; k < SKILL_SLOTS; ++k) {
            const size_t i = size_t(k);
            const SkillDef& sk = pc.skills[i];
            const float x = x0 + float(k) * (slot + gap) + (k >= SKILL_SLOTS / 2 ? groupGap : 0.0f);
            const int charges = skillCharges(p, k);
            const bool ready = skillReady(p, k);
            const float denied = skillDenied_[i], flash = skillReadyFlash_[i];
            if (denied > 0 || flash > 0) {
                const float fw = 2 * s;
                rect(x - fw, y0 - fw, slot + 2 * fw, slot + 2 * fw, denied > 0 ? packColor(230, 50, 35, 240) : packColor(255, 235, 170, 240));
            }
            const std::array<float, 4> uv = iconAtlas_.uv(skillIconIndex(p.cls, k));
            batch_->draw(*icons_, x + slot / 2, y0 + slot / 2, slot, slot, UvRect{uv[0], uv[1], uv[2], uv[3]},
                         ready ? 0xffffffffu : packColor(125, 125, 140));
            // what the slot waits for: the next charge (all spent) or the cooldown / lockout
            float wait = p.cooldown[i], span = sk.cooldown;
            if (sk.charges > 1 && charges == 0 && p.recharge[i] > wait) wait = p.recharge[i], span = sk.recharge;
            if (wait > 0) {  // the sweep: a dark shutter that lifts as the wait runs out
                const float k01 = std::clamp(wait / std::max(0.01f, span), 0.0f, 1.0f);
                rect(x + 2 * s, y0 + 2 * s + (slot - 4 * s) * (1 - k01), slot - 4 * s, (slot - 4 * s) * k01, packColor(0, 0, 0, 150));
                if (charges == 0 || wait >= 0.3f)
                    font_.draw(*batch_, fmt(wait >= 1 ? "%.0f" : "%.1f", double(wait)), x + slot / 2, y0 + slot / 2 - 3 * s, s, text, Align::Center,
                               packColor(0, 0, 0, 200));
            }
            if (sk.charges > 1) {  // stored charges (bottom right) and the regen of the next one (bottom edge)
                if (p.spent[i] > 0) {
                    const float k01 = 1 - std::clamp(p.recharge[i] / std::max(0.01f, sk.recharge), 0.0f, 1.0f);
                    rect(x + 3 * s, y0 + slot - 4 * s, (slot - 6 * s), 2 * s, packColor(0, 0, 0, 200));
                    rect(x + 3 * s, y0 + slot - 4 * s, (slot - 6 * s) * k01, 2 * s, packColor(120, 200, 255));
                }
                font_.draw(*batch_, fmt("%d", charges), x + slot - 4 * s, y0 + slot - 12 * s, s, charges > 0 ? gold : packColor(230, 80, 60),
                           Align::Right, packColor(0, 0, 0, 200));
            }
            font_.draw(*batch_, fmt("%d", k + 1), x + 4 * s, y0 + 4 * s, small, gold, Align::Left, packColor(0, 0, 0, 200));
            std::string nm = sk.name;
            if (nm.size() > 8) nm.replace(7, std::string::npos, ".");
            font_.draw(*batch_, nm, x + slot / 2, y0 + slot + 3 * s, small, ready ? text : packColor(150, 150, 170), Align::Center,
                       packColor(0, 0, 0, 160));
        }
    }

    // ---- party frames (left): all five seats, the player first
    float py = float(h) * 0.36f;
    for (int i = 0; i < PARTY_SIZE; ++i) {
        const PartySlot& ps = party.slots[size_t(i)];
        if (ps.kind == PartySlot::Kind::Empty) continue;
        const Actor* a = sim_->find(ps.actorId);
        if (!a) continue;
        const ClassDef& cd = classDef(a->cls);
        rect(12 * s, py - 2 * s, 3 * s, 15 * s, roleColor(cd.role));
        font_.draw(*batch_, fmt("%s · %s%s", a->name.c_str(), cd.name, ps.kind == PartySlot::Kind::Bot ? " · BOT" : ""), 18 * s, py, s,
                   a->alive() ? text : dim);
        bar(18 * s, py + 9 * s, 90 * s, 3 * s, a->hp / a->maxHp, a->alive() ? packColor(170, 40, 34) : packColor(60, 60, 60), packColor(30, 10, 10, 200));
        if (a->fx.shield > 0) rect(18 * s, py + 8 * s, 90 * s * std::min(1.0f, a->fx.shield / a->maxHp), 1 * s, packColor(200, 220, 255));
        py += 19 * s;
    }

    // ---- group panel (P)
    if (!partyPanel_) return;
    const float pw = 280 * s, ph = (122 + 8 * SKILL_SLOTS) * s, px = float(w) / 2 - pw / 2;  // room for the whole kit
    float y = float(h) * 0.25f;
    rect(px, y, pw, ph, packColor(10, 12, 16, 220));
    rect(px, y, pw, 2 * s, gold);
    font_.draw(*batch_, fmt("GRUPPE %d / %d", party.members(), PARTY_SIZE), px + 8 * s, y + 6 * s, s, gold);
    if (sim_->run().active)
        font_.draw(*batch_, fmt("GEGNERSTAERKE X%.2f", double(sim_->run().scale)), px + pw - 8 * s, y + 6 * s, s, dim, Align::Right);
    y += 20 * s;
    for (int i = 0; i < PARTY_SIZE; ++i) {
        const PartySlot& ps = party.slots[size_t(i)];
        if (ps.kind == PartySlot::Kind::Empty) {
            font_.draw(*batch_, fmt("%d  - FREI -", i + 1), px + 8 * s, y, s, dim);
        } else {
            const ClassDef& cd = classDef(ps.cls);
            const Actor* a = sim_->find(ps.actorId);
            rect(px + 8 * s, y - 1 * s, 3 * s, 9 * s, roleColor(cd.role));
            font_.draw(*batch_, fmt("%d  %s", i + 1, a ? a->name.c_str() : "?"), px + 14 * s, y, s, text);
            font_.draw(*batch_, fmt("%s · %s", cd.name, cd.roleName), px + 110 * s, y, s, text);
            font_.draw(*batch_, ps.kind == PartySlot::Kind::Bot ? "BOT" : "SPIELER", px + pw - 8 * s, y, s,
                       ps.kind == PartySlot::Kind::Bot ? dim : gold, Align::Right);
        }
        y += 12 * s;
    }
    y += 4 * s;
    for (int k = 0; k < SKILL_SLOTS; ++k) {  // your kit: icon, key, name, wait (charge skills: per charge), hint
        const SkillDef& sk = pc.skills[size_t(k)];
        const std::array<float, 4> uv = iconAtlas_.uv(skillIconIndex(p.cls, k));
        batch_->draw(*icons_, px + 11 * s, y + 2.5f * s, 7 * s, 7 * s, UvRect{uv[0], uv[1], uv[2], uv[3]});
        const std::string wait = sk.charges > 1 ? fmt("je %g s", double(sk.recharge)) : fmt("%g s", double(sk.cooldown));
        font_.draw(*batch_, fmt("%d %s (%s): %s", k + 1, sk.name, wait.c_str(), sk.hint), px + 17 * s, y, std::max(1.0f, s - 1), dim);
        y += 8 * s;
    }
    font_.draw(*batch_, "[F] MIT BOTS AUFFUELLEN · [X] BOT ENTFERNEN · [P] SCHLIESSEN", float(w) / 2, float(h) * 0.25f + ph - 10 * s, s, gold, Align::Center);
}

// ---- MENU: pause menu (Escape). State machine: game/ui/pause_menu.*; key table: game/ui/controls.*
namespace {
/** The controls page's columns: groups up to Party on the left, the rest on the right. */
int controlsColumn(ControlGroup g) { return g <= ControlGroup::Party ? 0 : 1; }
/** Lines of a controls column: one per group heading plus one per listed binding (keyLabel set). */
int controlsLines(int column) {
    int n = 0;
    for (int g = 0; g < int(ControlGroup::Count); ++g) {
        if (controlsColumn(ControlGroup(g)) != column) continue;
        ++n;
        for (const ControlBinding& b : controlBindings()) n += b.group == ControlGroup(g) && b.keyLabel ? 1 : 0;
    }
    return n;
}
const char* menuTitle(MenuPage p) {
    switch (p) {
        case MenuPage::Main: return "PAUSE";
        case MenuPage::Controls: return "STEUERUNG";
        case MenuPage::SwapClass: return "KLASSE WECHSELN";
        case MenuPage::Closed: break;
    }
    return "";
}
}  // namespace

Game::MenuLayout Game::menuLayout(int w, int h) const {
    MenuLayout L;
    const float s = hudScale();
    L.s = L.ts = s;
    const float pad = 10 * s, title = 26 * s, gap = 4 * s, backH = 18 * s;
    float pw = 200 * s, ph = 0;
    const int n = menu_.entries();
    switch (menu_.page()) {
        case MenuPage::Main: ph = pad + title + float(n) * (18 * s + gap) - gap + pad; break;
        case MenuPage::SwapClass: pw = 300 * s, ph = pad + title + float(int(ClassId::Count)) * (26 * s + gap) + 4 * s + backH + pad; break;
        case MenuPage::Controls:
            for (const float ts : {s, std::max(1.0f, s - 1)}) {  // smaller text when the window is too small
                float kw = 0, aw = 0;
                for (const ControlBinding& b : controlBindings()) {
                    if (!b.keyLabel) continue;
                    kw = std::max(kw, font_.measure(b.keyLabel, ts));
                    aw = std::max(aw, font_.measure(b.action, ts));
                }
                for (int g = 0; g < int(ControlGroup::Count); ++g) aw = std::max(aw, font_.measure(controlGroupName(ControlGroup(g)), ts) - kw);
                L.ts = ts, L.keyW = kw, L.colW = kw + 8 * ts + aw;
                const float lines = float(std::max(controlsLines(0), controlsLines(1)));
                pw = 2 * L.colW + 3 * pad;
                ph = pad + title + lines * 10 * ts + 8 * s + backH + pad;
                if (pw <= float(w) * 0.96f && ph <= float(h) * 0.92f) break;
            }
            break;
        case MenuPage::Closed: return L;
    }
    L.panel = {std::floor((float(w) - pw) / 2), std::floor((float(h) - ph) / 2), pw, ph};
    const MenuBox& P = L.panel;
    float y = P.y + pad + title;
    for (int i = 0; i < n && i < int(L.entry.size()); ++i) {
        const bool back = i == menu_.backEntry();
        if (back) {
            const float bw = std::min(P.w - 2 * pad, 120 * s);
            L.entry[size_t(i)] = {P.x + P.w / 2 - bw / 2, P.y + P.h - pad - backH, bw, backH};
            continue;
        }
        const float eh = menu_.page() == MenuPage::SwapClass ? 26 * s : 18 * s;
        L.entry[size_t(i)] = {P.x + pad, y, P.w - 2 * pad, eh};
        y += eh + gap;
    }
    return L;
}

bool Game::updateMenu(Input& in) {
    const bool wasOpen = menu_.open();
    const ClassId current = sim_->player().cls;
    MenuCommand cmd;
    auto take = [&](MenuCommand c) {
        if (c.kind != MenuCommand::Kind::None) cmd = c;
    };
    const float ratio = float(window_.pixelRatio());
    const float mx = float(in.mouseX) * ratio, my = float(in.mouseY) * ratio;
    if (pressed(in, Control::Menu)) {
        take(menu_.press(MenuKey::Escape, current));
    } else if (menu_.open()) {
        if (pressed(in, Control::MenuUp)) take(menu_.press(MenuKey::Up, current));
        if (pressed(in, Control::MenuDown)) take(menu_.press(MenuKey::Down, current));
        if (pressed(in, Control::MenuConfirm)) take(menu_.press(MenuKey::Confirm, current));
        if (menu_.open() && cmd.kind == MenuCommand::Kind::None) {  // mouse: hover moves the cursor, a click activates
            const MenuLayout L = menuLayout(window_.framebufferWidth(), window_.framebufferHeight());
            int over = -1;
            for (int i = 0; i < menu_.entries() && i < int(L.entry.size()); ++i)
                if (L.entry[size_t(i)].contains(mx, my)) over = i;
            if (over >= 0 && (mx != menuMouseX_ || my != menuMouseY_)) menu_.hover(over);
            if (over >= 0 && in.mousePressed(key::MOUSE_LEFT)) take(menu_.activate(over, current));
        }
    }
    menuMouseX_ = mx, menuMouseY_ = my;
    if (cmd.kind == MenuCommand::Kind::Quit) window_.close();
    if (cmd.kind == MenuCommand::Kind::SwapClass) swapPlayerClass(cmd.cls);
    return wasOpen || menu_.open();
}

void Game::swapPlayerClass(ClassId c) {
    if (!sim_->swapPlayerClass(c)) return;
    // the skill bar starts fresh: no "ready" flashes for charges the swap refilled
    skillDenied_.fill(0), skillReadyFlash_.fill(0), chargesKnown_ = false;
    dodgeDenied_ = 0;
    opts_.playerClass = c;
    std::printf("Klasse gewechselt: %s\n", classDef(c).name);
}

void Game::drawPauseMenu(int w, int h) {
    const MenuLayout L = menuLayout(w, h);
    const float s = L.s;
    const UvRect full{0, 0, 1, 1};
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    const uint32_t text = packColor(235, 228, 210), dim = packColor(160, 150, 132), gold = packColor(240, 190, 90);
    const uint32_t brass = packColor(176, 128, 62), brassDark = packColor(78, 54, 28), rivet = packColor(228, 186, 112);
    auto roleColor = [](PartyRole r) {
        return r == PartyRole::Tank ? packColor(110, 150, 230) : r == PartyRole::Healer ? packColor(90, 200, 110) : packColor(220, 90, 70);
    };

    rect(0, 0, float(w), float(h), packColor(4, 5, 8, 170));  // dim the world
    const MenuBox& P = L.panel;
    // brass-framed iron plate with rivets in the corners and a pipe under the title
    rect(P.x - 4 * s, P.y - 4 * s, P.w + 8 * s, P.h + 8 * s, brassDark);
    rect(P.x - 2 * s, P.y - 2 * s, P.w + 4 * s, P.h + 4 * s, brass);
    rect(P.x, P.y, P.w, P.h, packColor(20, 17, 14, 245));
    rect(P.x, P.y, P.w, 1 * s, packColor(60, 46, 30));
    for (const float rx : {P.x + 3 * s, P.x + P.w - 6 * s})
        for (const float ry : {P.y + 3 * s, P.y + P.h - 6 * s}) {
            rect(rx, ry, 3 * s, 3 * s, rivet);
            rect(rx + 2 * s, ry + 2 * s, 1 * s, 1 * s, brassDark);
        }
    const float pad = 10 * s, cx = P.x + P.w / 2;
    const std::string title = menuTitle(menu_.page());
    const float tscale = font_.measure(title, 2 * s) <= P.w - 2 * pad ? 2 * s : s;
    font_.draw(*batch_, title, cx, P.y + pad, tscale, gold, Align::Center, packColor(0, 0, 0, 200));
    rect(P.x + pad, P.y + pad + 19 * s, P.w - 2 * pad, 2 * s, brassDark);
    rect(P.x + pad, P.y + pad + 19 * s, P.w - 2 * pad, 1 * s, brass);

    auto entryFrame = [&](const MenuBox& b, bool sel) {
        rect(b.x, b.y, b.w, b.h, sel ? packColor(74, 52, 26, 240) : packColor(34, 29, 24, 230));
        rect(b.x, b.y + b.h - 1 * s, b.w, 1 * s, sel ? brass : packColor(52, 42, 32));
        if (sel) {
            rect(b.x, b.y, 3 * s, b.h, gold);
            rect(b.x + b.w - 3 * s, b.y, 3 * s, b.h, gold);
        }
    };
    const int cursor = menu_.cursor();
    switch (menu_.page()) {
        case MenuPage::Main:
            for (int i = 0; i < int(MenuEntry::Count); ++i) {
                const MenuBox& b = L.entry[size_t(i)];
                entryFrame(b, i == cursor);
                font_.draw(*batch_, PauseMenu::entryLabel(MenuEntry(i)), b.x + b.w / 2, b.y + b.h / 2 - 3.5f * s, s, i == cursor ? gold : text,
                           Align::Center);
            }
            break;
        case MenuPage::SwapClass: {
            const ClassId current = sim_->player().cls;
            for (int i = 0; i < int(ClassId::Count); ++i) {
                const MenuBox& b = L.entry[size_t(i)];
                const ClassDef& cd = classDef(ClassId(i));
                entryFrame(b, i == cursor);
                rect(b.x + 6 * s, b.y + 4 * s, 3 * s, b.h - 8 * s, roleColor(cd.role));
                font_.draw(*batch_, fmt("%s · %s", cd.name, cd.roleName), b.x + 14 * s, b.y + 4 * s, s, i == cursor ? gold : text);
                font_.draw(*batch_, PauseMenu::classWeapon(ClassId(i)), b.x + 14 * s, b.y + 15 * s, std::max(1.0f, s - 1), dim);
                if (ClassId(i) == current) font_.draw(*batch_, "AKTIV", b.x + b.w - 8 * s, b.y + b.h / 2 - 3.5f * s, s, gold, Align::Right);
            }
            break;
        }
        case MenuPage::Controls: {
            const float ts = L.ts;
            for (int col = 0; col < 2; ++col) {
                const float x = P.x + pad + float(col) * (L.colW + pad);
                float y = P.y + pad + 26 * s;
                for (int g = 0; g < int(ControlGroup::Count); ++g) {
                    if (controlsColumn(ControlGroup(g)) != col) continue;
                    font_.draw(*batch_, controlGroupName(ControlGroup(g)), x, y, ts, gold);
                    rect(x, y + 8 * ts, L.colW, std::max(1.0f, ts / 2), brassDark);
                    y += 10 * ts;
                    for (const ControlBinding& b : controlBindings()) {
                        if (b.group != ControlGroup(g) || !b.keyLabel) continue;
                        font_.draw(*batch_, b.keyLabel, x, y, ts, rivet);
                        font_.draw(*batch_, b.action, x + L.keyW + 8 * ts, y, ts, text);
                        y += 10 * ts;
                    }
                }
            }
            break;
        }
        case MenuPage::Closed: break;
    }
    if (const int back = menu_.backEntry(); back >= 0) {
        const MenuBox& b = L.entry[size_t(back)];
        entryFrame(b, cursor == back);
        font_.draw(*batch_, "ZURUECK", b.x + b.w / 2, b.y + b.h / 2 - 3.5f * s, s, cursor == back ? gold : text, Align::Center);
    }
    // key help under the plate (labels from the controls table)
    font_.draw(*batch_,
               fmt("%s WAEHLEN · %s BESTAETIGEN · %s %s", controlBinding(Control::MenuUp).keyLabel, controlBinding(Control::MenuConfirm).keyLabel,
                   controlBinding(Control::Menu).keyLabel, menu_.page() == MenuPage::Main ? "SCHLIESSEN" : "ZURUECK"),
               cx, std::min(float(h) - 10 * s, P.y + P.h + 9 * s), std::max(1.0f, s - 1), packColor(230, 225, 210, 220), Align::Center,
               packColor(0, 0, 0, 200));
}
// ---- /MENU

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
    r += fmt("Draw Calls %d, Dispatches %d, Dreiecke %.2f Mio, Terrain-Knoten %zu, Vegetation %zu Instanzen\n", gpuStats.drawCalls,
             gpuStats.dispatches, double(gpuStats.triangles) / 1e6, st.terrainNodes, st.vegetationInstances);
    if (st.gaslight.visible > 0)  // GASLIGHT
        r += fmt("Gaslicht: %d sichtbar, %d verworfen, %d Cluster voll\n", st.gaslight.visible, st.gaslight.dropped,
                 st.gaslight.clusterOverflows);
    return r;
}

}  // namespace game
