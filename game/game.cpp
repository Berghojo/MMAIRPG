#include "game/game.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "engine/audio/sounds.hpp"  // AUDIO
#include "engine/core/math.hpp"
#include "game/content/buildings.hpp"  // CITY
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
}  // namespace

Game::Game(Window& window, GameOptions opts) : window_(window), opts_(std::move(opts)) {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    hf_.seed = opts_.seed;
    // ---- CITY: plan the district first, its plateau flattens the terrain everything else stands on
    city_ = planCity(hf_, opts_.seed ^ 0xc17du, {0, 0});
    hf_.plateau = city_.plateau;
    // ---- /CITY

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
        std::string err = "kein Asset-Verzeichnis";
        if (opts_.assetDir.empty() || !loadMaterialArrays(opts_.assetDir, "city", CITY_LAYERS, skipMips, cityTex, err)) {
            std::printf("Hinweis: keine gebackenen Stadttexturen (%s) - erzeuge sie zur Laufzeit\n", err.c_str());
            cityTex = uploadMaterialArrays(buildCityMaterials(jobs_, 512, opts_.seed));
        }
        std::printf("Stadt: %zu Gebaeude, %zu Module, %zu Lichter, in %.0f ms\n", city_.buildings.size(), cityInst.size(),
                    city_.lights.size(), std::chrono::duration<double, std::milli>(clock::now() - tc).count());
    }
    // ---- /CITY
    boxMesh_ = meshes_->add(makeBox());
    cylMesh_ = meshes_->add(makeCylinder(0.5f, 1.0f, 18));
    obeliskMesh_ = meshes_->add(makeObelisk());
    // ---- undercity: the pump works buried below the district, baked into merged meshes. CITY: the lift
    // headframe stands in the city's pumping-station yard (exact site, no search: minDist = maxDist = 0)
    dungeon_ = generateDungeon(hf_, cityDungeonSite(city_).pos, opts_.seed ^ 0x5eedu, 0.0f, 0.0f);
    buildDungeonView();
    // ---- end undercity
    meshes_->upload();
    const Rect clear{dungeon_.bounds.x0 - 4, dungeon_.bounds.z0 - 4, dungeon_.bounds.x1 + 4, dungeon_.bounds.z1 + 4};
    const Rect cityClear{city_.bounds.x0 - 6, city_.bounds.z0 - 6, city_.bounds.x1 + 6, city_.bounds.z1 + 6};
    renderer_ = std::make_unique<Renderer>(jobs_, hf_, *meshes_, std::move(terrainTex), std::move(vegTex), types,
                                           placementRules(hf_, std::vector<Rect>{clear, cityClear}));
    renderer_->setCity(std::move(cityTypes), cityInst, std::move(cityTex));  // CITY
    {  // photo-sourced skin detail of the MakeHuman bodies (optional: plain skin without it)
        GpuTexture skin;
        int layers = 0;
        std::string err;
        if (loadTextureArray(humanAssetDir() + "/skin.dds", skipMips, skin, layers, err)) renderer_->setSkinDetail(std::move(skin), layers);
        else std::printf("Hinweis: keine Hautdetails (%s)\n", err.c_str());
        GpuTexture relief;
        if (loadTextureArray(humanAssetDir() + "/skin_normal.dds", skipMips, relief, layers, err, true))
            renderer_->setSkinNormal(std::move(relief), layers);
        else std::printf("Hinweis: kein Hautrelief (%s)\n", err.c_str());
        GpuTexture hair;  // strand textures of the MakeHuman hair cards (without them the cards stay invisible)
        if (loadTextureArray(humanAssetDir() + "/hair.dds", skipMips, hair, layers, err)) renderer_->setHairTextures(std::move(hair), layers);
        else std::printf("Hinweis: keine Haartexturen (%s)\n", err.c_str());
    }
    {  // tileable relief of clothes, leather, metal and skin pores (baked by mm_texbake like the terrain)
        MaterialArrays chars;
        std::string err = "kein Asset-Verzeichnis";
        if (opts_.assetDir.empty() || !loadMaterialArrays(opts_.assetDir, "character", CHARACTER_LAYERS, skipMips, chars, err)) {
            std::printf("Hinweis: keine gebackenen Figurenmaterialien (%s) - erzeuge sie zur Laufzeit\n", err.c_str());
            chars = uploadMaterialArrays(buildCharacterMaterials(jobs_, 256, opts_.seed));
        }
        renderer_->setCharacterMaterials(std::move(chars));
    }
    std::printf("%s: Lift bei %.0f, %.0f\n", dungeon_.name.c_str(), double(dungeon_.portal.x), double(dungeon_.portal.y));
    renderer_->settings = preset;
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
    // ---- AUDIO: procedural sounds, then the output device (none or --no-audio: silent, one line)
    volume_ = std::clamp(opts_.volume, 0.0f, 1.0f);
    if (opts_.audio) {
        const auto a0 = clock::now();
        sounds_ = std::make_unique<SoundBank>(buildSoundBank(opts_.seed));
        mixer_.setBank(sounds_.get());
        std::string err;
        audioDevice_ = AudioDevice::open(mixer_, err);
        std::printf("Ton: %s (%zu Klaenge, %.1f MB, %.0f ms)\n", audioDevice_ ? audioDevice_->name().c_str() : ("aus - " + err).c_str(),
                    sounds_->sounds.size(), double(sounds_->bytes()) / 1e6,
                    std::chrono::duration<double, std::milli>(clock::now() - a0).count());
        mixer_.setMasterVolume(volume_);
    } else {
        std::printf("Ton: aus (--no-audio)\n");
    }
    // ---- /AUDIO
}

Archetype Game::archetypeOf(const Actor& a) {
    if (a.faction == Faction::Player && a.slot >= 0) {  // party: players wear the hero, bots their companion look
        if (!a.bot) return Archetype::Hero;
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
    if (in.wasPressed(GLFW_KEY_M)) muted_ = !muted_;
    const bool up = in.anyPressed(GLFW_KEY_EQUAL, GLFW_KEY_RIGHT_BRACKET, GLFW_KEY_KP_ADD);  // "+" on US and QWERTZ
    const bool down = in.anyPressed(GLFW_KEY_MINUS, GLFW_KEY_SLASH, GLFW_KEY_KP_SUBTRACT);  // "-" on US and QWERTZ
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
        p.pitch = pitch * float(fx_.range(0.95, 1.05));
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
        p.pitch = float(fx_.range(0.97, 1.03));
        mixer_.play(int(s), {}, p);
    };
    auto species = [&](const Actor& a) { return archetypeAppearance(archetypeOf(a)).species; };
    const int playerId = sim_->player().id;
    bool skillUsed = false;
    for (auto& g : healGate_) g.second -= dt;
    std::erase_if(healGate_, [](const auto& g) { return g.second <= 0; });
    // combat events
    for (const CombatEvent& e : sim_->events()) {
        const Actor* att = sim_->find(e.attacker);
        const Actor* tgt = sim_->find(e.target);
        switch (e.type) {
            case CombatEvent::Swing: {
                const int k = att && att->anim.action == Action::Attack2 ? 1 : att && att->anim.action == Action::Attack3 ? 2 : 0;
                play(Sfx(int(Sfx::Swing1) + k), e.where + Vec3{0, 1.2f, 0}, 0.8f);
                break;
            }
            case CombatEvent::Hit:
            case CombatEvent::Kill: {
                const bool bot = tgt && species(*tgt) == Species::Automaton;
                const bool armour = tgt && (tgt->fx.guard > 0 || tgt->kind == EnemyKind::Brute || tgt->kind == EnemyKind::Boss);
                play(bot ? Sfx::HitAutomaton : armour ? Sfx::HitMetal : Sfx::HitFlesh, e.where, std::clamp(0.5f + e.damage / 40, 0.5f, 1.2f));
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
            case CombatEvent::Heal: {  // a small chime on the healed, at most every 0.4 s per target (heal mist ticks)
                auto gate = std::find_if(healGate_.begin(), healGate_.end(), [&](const auto& g) { return g.first == e.target; });
                if (gate != healGate_.end()) break;
                healGate_.push_back({e.target, 0.4f});
                play(Sfx::HealTick, e.where, std::clamp(0.3f + e.damage / 60, 0.3f, 0.8f), float(fx_.range(0.97, 1.06)));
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
        }
    }
    // telegraph starts / ends: the grenade's fuse loop and blast, the release of enemy area attacks
    telegraphWatch_.update(
        sim_->telegraphs(),
        [&](const Telegraph& t) -> uint32_t {
            if (t.from != Faction::Player || t.heal) return 0;
            PlayParams p;
            p.loop = true;
            p.gain = 0.55f;
            p.maxDist = 30;
            p.priority = 4;
            return mixer_.play(int(Sfx::GrenadeFuse), {t.center.x, sim_->ground().height(t.center.x, t.center.y) + 0.3f, t.center.y}, p);
        },
        [&](const TelegraphWatch::Item& it) {
            mixer_.stop(it.voice);
            if (it.heal) return;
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
            if (s.action == Action::Dodge && it->action != Action::Dodge) play(Sfx::Dodge, s.pos + Vec3{0, 0.8f, 0}, 0.9f);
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
    constexpr float bedLevel[BEDS] = {0.5f, 0.55f, 0.7f};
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
        const float g = beds_.gain(Bed(b)) * bedLevel[b];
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
            p.gain = 0.45f * ventGain_[size_t(list)][size_t(i)];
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
        for (int i = b; i < e; ++i) built[size_t(i)] = buildCharacter(Archetype(i));
    });
    for (size_t i = 0; i < built.size(); ++i) {
        for (int lod = 0; lod < CharacterModel::LODS; ++lod)
            for (int s = 0; s < SLOT_COUNT; ++s) {
                const MeshData& md = built[i].lods[size_t(lod)].slots[size_t(s)];
                if (!md.indices.empty()) models_[i].slots[size_t(lod)][size_t(s)] = meshes_->add(md);
            }
        for (const RigidPart& p : built[i].rigid) {
            models_[i].rigid.push_back({p.bone, meshes_->add(p.mesh), p.local, p.slot, p.stowBone, p.stowLocal});
            if (models_[i].reach == StowReach::None && p.bone == humanoidRig().hand[1]) models_[i].reach = p.reach;
        }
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
    if (in.wasPressed(GLFW_KEY_ESCAPE) && !window_.mouseCaptured()) window_.close();  // ignored while looking around (RMB)
    if (in.wasPressed(GLFW_KEY_F1)) hudVisible_ = !hudVisible_;
    if (in.wasPressed(GLFW_KEY_F3)) profiler_ = !profiler_;
    if (in.wasPressed(GLFW_KEY_F2)) {  // cycle quality presets (textures keep their load-time resolution)
        opts_.quality = Quality((int(opts_.quality) + 1) % 5);
        renderer_->settings = RenderSettings::preset(opts_.quality);
        std::printf("Qualitaet: %s\n", qualityName(opts_.quality));
    }
    RenderSettings& rs = renderer_->settings;
    if (in.wasPressed(GLFW_KEY_F5)) rs.shadows = !rs.shadows;  // the number keys are the class skills
    if (in.wasPressed(GLFW_KEY_F6)) rs.ssao = !rs.ssao;
    if (in.wasPressed(GLFW_KEY_F7)) rs.bloom = !rs.bloom;
    if (in.wasPressed(GLFW_KEY_F8)) rs.fxaa = !rs.fxaa;
    if (in.wasPressed(GLFW_KEY_F9)) rs.grass = !rs.grass;
    if (in.wasPressed(GLFW_KEY_F10)) rs.vegetation = !rs.vegetation;
    // group panel: fill the empty seats with bots / send the last bot away
    if (in.wasPressed(GLFW_KEY_P)) partyPanel_ = !partyPanel_;
    if (partyPanel_ && in.wasPressed(GLFW_KEY_F)) sim_->fillParty(PARTY_SIZE);
    if (partyPanel_ && in.wasPressed(GLFW_KEY_X)) sim_->removeBot();
    if (in.wasPressed(GLFW_KEY_T)) timeScale_ = timeScale_ == 1 ? 120 : 1;
    hours_ = std::fmod(hours_ + dt * timeScale_ / 60.0f * (24.0f / 40.0f), 24.0f);  // 40 real minutes per day

    // mouse look while the right button is held (MMO style): the cursor is hidden and locked meanwhile and
    // reappears where it was. Only motion that happened while captured turns the camera, so neither the
    // capture nor the release frame snaps it (captureMouse also drops the pending delta).
    double mdx = 0, mdy = 0;
    in.consumeMouseDelta(mdx, mdy);
    if (window_.mouseCaptured()) {
        camYaw_ -= float(mdx) * 0.0032f;
        camPitch_ = std::clamp(camPitch_ + float(mdy) * 0.0028f, -0.5f, 1.25f);
    }
    const bool look = in.mouseDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (look != window_.mouseCaptured()) window_.captureMouse(look);
    if (in.isDown(GLFW_KEY_LEFT)) camYaw_ += dt * 2;
    if (in.isDown(GLFW_KEY_RIGHT)) camYaw_ -= dt * 2;
    camDist_ = std::clamp(camDist_ - float(in.consumeWheel()) * 0.5f, showcase_ >= 0 ? 0.4f : 2.2f, camDistMax_);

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
    pin.aim = fwd;
    pin.sprint = in.anyDown(GLFW_KEY_LEFT_SHIFT, GLFW_KEY_RIGHT_SHIFT);
    pin.attack = in.mousePressed(GLFW_MOUSE_BUTTON_LEFT) || in.wasPressed(GLFW_KEY_J);
    pin.dodge = in.wasPressed(GLFW_KEY_V);
    pin.jump = in.wasPressed(GLFW_KEY_SPACE);
    pin.toggleWeapon = in.anyPressed(GLFW_KEY_Z, GLFW_KEY_Y);  // US key names: also the Z key of QWERTZ layouts
    pin.interact = in.wasPressed(GLFW_KEY_E);
    for (int k = 0; k < SKILL_SLOTS; ++k)
        if (in.wasPressed(GLFW_KEY_1 + k)) pin.skill = k;
    if (autoplay_ && sim_->player().alive()) {  // headless demo: the player's seat is driven like a bot's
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
    sim_->update(dt, pin);
    // ---- undercity: the lift jumps between the surface and the buried works: cut, don't swoop through the earth
    if (sim_->run().active != wasInside_) {
        wasInside_ = sim_->run().active;
        camFocus_ = sim_->player().anim.pos + Vec3{0, 1.55f, 0};
        renderer_->invalidateShadows();
    }
    // ---- end undercity
    spawnEffects();
    updateAudio(dt);  // AUDIO
    in.endFrame();
}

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
                    case SkillEffect::HealArea: burst(at, 10, {0.3f, 1.0f, 0.45f}, true, 1.0f, 0.04f, -1.0f, 2.0f); break;
                    default: burst(a->anim.pos + Vec3{0, 0.3f, 0}, 10, {0.6f, 0.58f, 0.55f}, false, 1.2f, 0.18f, -0.2f); break;  // dust
                }
                if (a->id == playerId || a->bot)  // the skill's name over the caster, small
                    texts_.push_back({a->anim.pos + Vec3{0, 2.2f, 0}, sk.name, a->id == playerId ? packColor(240, 200, 110) : packColor(200, 190, 170), 0.3f});
                break;
            }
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
    Pose pose;
    Mat4 root;
    CharacterState anim = a.anim;
    anim.scale *= heights_[size_t(archetypeOf(a))];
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
        return d;
    };
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const MeshHandle& m = model.slots[size_t(lod)][size_t(s)];
        if (m.indexCount == 0) continue;
        DynamicInstance d = instance(m, s);
        d.boneBase = boneBase;
        dynamic_.push_back(d);
    }
    const bool inHand = weaponInHand(a.anim);
    for (const Part& p : model.rigid) {
        DynamicInstance d = instance(p.mesh, p.slot);
        d.model = p.stowBone >= 0 && !inHand ? world[size_t(p.stowBone)] * p.stowLocal : world[size_t(p.bone)] * p.local;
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

// Game::addDungeon and Game::buildDungeonView live in game/dungeon_view.cpp (undercity stream).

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
            a.id = 1000 + i;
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
            const float x = all ? (float(i) - float(int(Archetype::Count) - 1) * 0.5f) * 0.95f : 0.0f;
            a.anim.pos = p.anim.pos + right * x;
            a.anim.pos.y = sim_->ground().height(a.anim.pos.x, a.anim.pos.z);
            addCharacter(a, lookOf(a));
        }
    }
    addDungeon(cam);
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
        renderer_->settings.grass = renderer_->settings.vegetation = false;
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
        drawPartyHud(s, w, h);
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
        // ---- AUDIO: mute / volume indicator
        if (muted_ || volumeShown_ > 0)
            font_.draw(*batch_, muted_ ? std::string("TON AUS") : fmt("LAUTSTAERKE %.0f %%", double(volume_ * 100)), float(w) - 14 * s,
                       14 * s, s, packColor(235, 225, 200), Align::Right, packColor(0, 0, 0, 160));
        // ---- /AUDIO
        if (!p.alive()) font_.draw(*batch_, "IHR SEID GEFALLEN", float(w) / 2, float(h) / 2 - 20 * s, s * 2, packColor(200, 40, 30), Align::Center);
        if (!window_.mouseCaptured())
            font_.draw(*batch_, "WASD LAUFEN · RMB HALTEN KAMERA · LMB ANGRIFF · 1-4 FAEHIGKEITEN · LEERTASTE SPRINGEN · V AUSWEICHEN · Z WAFFE · SHIFT SPRINT · P GRUPPE · M TON · +/- LAUTSTAERKE · F3 PROFILER",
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
    float ty = 12 * s;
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

void Game::drawPartyHud(float s, int w, int h) {
    const UvRect full{0, 0, 1, 1};
    auto rect = [&](float x, float y, float rw, float rh, uint32_t c) { batch_->draw(*white_, x + rw / 2, y + rh / 2, rw, rh, full, c); };
    auto bar = [&](float x, float y, float bw, float bh, float k, uint32_t c, uint32_t back) {
        rect(x - 1, y - 1, bw + 2, bh + 2, packColor(0, 0, 0, 160));
        rect(x, y, bw, bh, back);
        rect(x, y, bw * std::clamp(k, 0.0f, 1.0f), bh, c);
    };
    const uint32_t text = packColor(235, 228, 210), dim = packColor(150, 145, 135), gold = packColor(240, 190, 90);
    const uint32_t steam = packColor(190, 215, 235);
    auto roleColor = [](PartyRole r) {
        return r == PartyRole::Tank ? packColor(110, 150, 230) : r == PartyRole::Healer ? packColor(90, 200, 110) : packColor(220, 90, 70);
    };
    const Party& party = sim_->party();
    const Actor& p = sim_->player();
    const ClassDef& pc = classDef(p.cls);

    // ---- skill bar (bottom centre): key, name, cooldown sweep, Dampfdruck gauge
    {
        const float slot = 26 * s, gap = 4 * s;
        const float total = SKILL_SLOTS * slot + (SKILL_SLOTS - 1) * gap;
        const float x0 = float(w) / 2 - total / 2, y0 = float(h) - slot - 22 * s;
        font_.draw(*batch_, fmt("%s · %s", pc.name, pc.roleName), float(w) / 2, y0 - 11 * s, s, gold, Align::Center, packColor(0, 0, 0, 160));
        for (int k = 0; k < SKILL_SLOTS; ++k) {
            const SkillDef& sk = pc.skills[size_t(k)];
            const float x = x0 + float(k) * (slot + gap);
            const float cd = p.cooldown[size_t(k)];
            const bool affordable = p.pressure >= sk.cost;
            rect(x - 1, y0 - 1, slot + 2, slot + 2, packColor(0, 0, 0, 190));
            rect(x, y0, slot, slot, affordable ? packColor(58, 50, 40, 230) : packColor(30, 30, 38, 230));
            rect(x, y0, slot, 2 * s, roleColor(pc.role));
            if (cd > 0) {  // the sweep: a dark shutter that lifts as the cooldown runs out
                const float k01 = std::clamp(cd / sk.cooldown, 0.0f, 1.0f);
                rect(x, y0 + slot * (1 - k01), slot, slot * k01, packColor(0, 0, 0, 170));
                font_.draw(*batch_, fmt(cd >= 1 ? "%.0f" : "%.1f", double(cd)), x + slot / 2, y0 + slot / 2 - 3 * s, s, text, Align::Center);
            }
            font_.draw(*batch_, fmt("%d", k + 1), x + 2 * s, y0 + 3 * s, std::max(1.0f, s - 1), gold);
            std::string nm = sk.name;
            if (nm.size() > 7) nm = nm.substr(0, 6) + ".";
            font_.draw(*batch_, nm, x + slot / 2, y0 + slot - 8 * s, std::max(1.0f, s - 1), affordable ? text : packColor(150, 150, 170),
                       Align::Center);
        }
        bar(x0, y0 + slot + 4 * s, total, 3 * s, p.pressure / p.maxPressure, steam, packColor(20, 25, 32, 200));
        font_.draw(*batch_, fmt("DAMPFDRUCK %.0f", double(p.pressure)), x0 + total + 6 * s, y0 + slot + 2 * s, std::max(1.0f, s - 1), steam);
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
    const float pw = 260 * s, ph = 150 * s, px = float(w) / 2 - pw / 2;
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
    for (int k = 0; k < SKILL_SLOTS; ++k) {  // your kit
        font_.draw(*batch_, fmt("%d %s: %s", k + 1, pc.skills[size_t(k)].name, pc.skills[size_t(k)].hint), px + 8 * s, y, std::max(1.0f, s - 1), dim);
        y += 8 * s;
    }
    font_.draw(*batch_, "[F] MIT BOTS AUFFUELLEN · [X] BOT ENTFERNEN · [P] SCHLIESSEN", float(w) / 2, float(h) * 0.25f + ph - 10 * s, s, gold, Align::Center);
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
