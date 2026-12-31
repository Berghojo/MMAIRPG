#pragma once
#include <algorithm>
#include <array>
#include <limits>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/audio/ambience.hpp"  // AUDIO
#include "engine/audio/device.hpp"    // AUDIO
#include "engine/audio/mixer.hpp"     // AUDIO
#include "engine/audio/music.hpp"
#include "engine/audio/sounds.hpp"
#include "engine/core/jobs.hpp"
#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/platform/window.hpp"
#include "engine/render/renderer.hpp"
#include "engine/render/texture_stream.hpp"
#include "engine/terrain/heightfield.hpp"
#include "engine/world/camera_collision.hpp"
#include "game/content/blink_view.hpp"
#include "game/content/shoulder_view.hpp"
#include "game/content/weather.hpp"
#include "game/content/titan_figure.hpp"
#include "game/content/event_props.hpp"
#include "game/content/npc_appearance.hpp"
#include "game/content/titan_effects.hpp"
#include "game/content/death_show.hpp"
#include "game/content/titan_entrance.hpp"
#include "game/content/titan_acting.hpp"
#include "game/content/characters.hpp"
#include "game/content/hero_model.hpp"
#include "game/content/city.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/relic_looks.hpp"
#include "game/content/authored_map.hpp"
#include "game/content/maps.hpp"
#include "game/content/raid_boss_models.hpp"
#include "game/content/walker_model.hpp"
#include "game/content/materials.hpp"
#include "game/content/skill_icons.hpp"
#include "game/enemy_view.hpp"
#include "game/pbr_assets.hpp"
#include "game/world_stream.hpp"
#include "game/content/ability_effects.hpp"
#include "game/content/battle_drama.hpp"
#include "game/content/foe_attacks.hpp"
#include "game/content/elemental_surge.hpp"
#include "game/content/element_effects.hpp"
#include "game/projectile_models.hpp"
#include "game/sim/ground_marks.hpp"
#include "game/sim/npc.hpp"      // NPC
#include "game/ally_view.hpp"
#include "game/civilian_view.hpp"
#include "game/content/minimap_map.hpp"
#include "game/sim/objective_guide.hpp"
#include "game/sim/save_game.hpp"
#include "game/sim/sector_collision.hpp"
#include "game/sim/street_goods.hpp"
#include "game/sim/impact_show.hpp"
#include "game/sim/music_director.hpp"
#include "game/content/voice_lines.hpp"
#include "game/sim/speech_floor.hpp"
#include "game/sim/boss_speech.hpp"
#include "game/sim/titan_speech.hpp"
#include "game/sim/sound_mix.hpp"
#include "game/sim/voice_settings.hpp"
#include "game/sim/world_sounds.hpp"
#include "game/sim/sound_cues.hpp"  // AUDIO
#include "game/sim/travel.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/hud_kit.hpp"     // HUD look
#include "game/sim/proving_ground.hpp"
#include "game/sim/training_arena.hpp"
#include "game/ui/evolution_menu.hpp"
#include "game/ui/appearance_menu.hpp"
#include "game/ui/legendary_menu.hpp"
#include "game/ui/hero_menu.hpp"
#include "game/ui/pause_menu.hpp"  // MENU
#include "game/ui/hud_icons.hpp"

namespace game {

enum class HitMatter : uint8_t { Flesh, Metal, Shield };

enum class HeldDrama : uint8_t { None, Rush, Gather, Still };

struct GameOptions {
    std::optional<DramaLevel> drama;
    std::optional<mm::Element> heldElement;
    std::optional<bool> headwear;
    HeldDrama heldDrama = HeldDrama::None;
    std::optional<WeatherKind> weather;
    std::string loadingPicture;
    uint32_t seed = 1337;
    std::string name = "Held";
    bool profile = false;
    /** Directory with the textures baked by mm_texbake; empty or missing -> generated at runtime. */
    std::string assetDir;
    /** VRAM budget of the material textures in MiB (largest mips are dropped until it fits); -1 = from the preset. */
    int textureBudgetMB = -1;
    mm::Quality quality = mm::Quality::High;
    int artStyle = 7;
    MapId startMap = MapId::Innenstadt;
    int lightsDemo = 0;
    double walkerStartSeconds = -1;
    int npcs = NPC_DEFAULT_COUNT;
    /** Class of the local player. */
    ClassId playerClass = ClassId::Klinge;
    /** Sex of the local player's class look. */
    Sex playerSex = Sex::Female;
    bool playerChosen = false;
    std::filesystem::path savePath;
    /** Character detail: triangle budgets per LOD and the screen heights (px) at which the LODs switch. */
    CharacterLodPolicy characterLod;
    /** Group members including the player; the seats up to here are filled with bots. */
    int partySize = 1;
    /** The hero starts at least at this level (a saved lower one is raised), so all evolution points are free to spend. */
    int startLevel = MAX_HERO_LEVEL;
    /** Showcase: appearance of the Default figure (parseLook: hex record or "mensch-w" etc.); empty = naked default. */
    std::string showcaseLook;
    bool showcaseDrawn = false;  // --gezogen: the showcase figures hold their weapons
    std::string showcasePeople;  // --volk: the class figures as this race (names as for showcaseLook)
    bool showcaseHidden = false;
    float fixedExposure = 0.0f;
    bool studio = false;
    /** Flat ambient lighting for playtests (--licht spieltest, default); false = the full lighting path. F12 toggles. */
    bool playtestLighting = false;
    /** --glb-figuren: draw heroes from the old generated glb figures instead of the sculpted body + .mmm pieces. */
    bool glbCharacters = false;
    bool turnaroundPose = false;
    float turnaroundArmDegrees = 43.0f;
    float turnaroundLegDegrees = 2.9f;
    float turnaroundArmForwardDegrees = 0.0f;
    float turnaroundElbowDegrees = 0.0f;
    float turnaroundLeanDegrees = 0.0f;
    std::optional<FacePose> facePose;
    float turnaroundShrugDegrees = 0.0f;
    bool showcaseNaked = false;
    ClassSet classSet = ClassSet::Messing;
    std::string previewEffects;  // --buffs: shown beside the skill bar without earning them
    int startBreath = 0;
    int lootCollection = -1;  // start with a whole legendary set (for trying it out)
    int relicCollection = -1, relicOrnaments = 0;  // showcase in a world boss collection
    int armorTier = 0;
    bool showcaseLegendaryWeapons = false;
    int showcaseSkill = -1;
    float showcaseSkillTime = -1.0f;
    bool abilityDebug = false;
    AbilityBuild evolution;
    bool abilityStoryboard = false;
    // ---- AUDIO
    bool audio = true;    // false: --no-audio (and headless screenshots)
    bool music = true;
    std::optional<float> volume;  // master volume 0..1 (--volume)
    // ---- /AUDIO
    std::optional<WorldPhase> forcedPhase;
    bool civilianShowcase = false;
    bool alliesCasting = false;
    int civilianFirst = 1;
    int civilianCount = 8;
    float civilianSpeed = 0;
    bool civilianNamed = false;
};

class Crowd;  // NPC
class Minimap;  // MINIMAP

StrikeArea strikeAreaOf(const Telegraph& telegraph);
float strikeSeed(const StrikeArea& area);

/** Client: input -> simulation -> animation -> renderer -> HUD. */
class Game {
public:
    Game(mm::Window& window, GameOptions opts);
    ~Game();
    void update(float dt);
    void render(float dt);

    // debug / screenshot helpers
    void teleport(float x, float z);
    void setTimeOfDay(float hours);
    void setCamera(float yawDeg, float pitchDeg, float distance);
    void setFlyCamera(float dx, float altitude, float dz, float yawDeg, float pitchDeg, float fovDeg = 65.0f);
    void setHud(bool visible) { hudVisible_ = visible; }
    void showProfiler(bool on) { profiler_ = on; }
    bool startEventNearby(const std::string& id);
    bool leaveTraceNearby(const std::string& name);
    bool showDistrictPhase(const std::string& phase);
    void setWorldTempo(float tempo) { if (districts_) districts_->tempo = tempo; }
    void setStructureDamage(float share);
    void rehearseTitan(float yawDegrees, float metres, float rise);
    void portrayTitan() { rehearsal_.alone = true; }
    void rehearseStrikes(const std::string& attack);
    void rehearseMovement(const std::string& clip) { rehearsal_.clip = clip; }
    void smashGoodsAround(float metres);
    bool travelTo(MapId map);
    /** Headless demo: an enemy is placed in front of the player and attacks are triggered. */
    void debugCombat(bool on) { debugCombat_ = on; }
    void debugFlight(bool on) { debugFlight_ = on; }
    /** Character line-up at the player (camera via setCamera): -1 = off, SHOWCASE_ALL, SHOWCASE_CLASSES (the eight
     * class looks, weapons drawn), else one archetype. */
    void showcase(int which) { showcase_ = which; }
    static constexpr float PART_LABEL_METRES = 46.0f, ANNOUNCEMENT_HEIGHT = 0.24f;
    static constexpr int SHOWCASE_ALL = int(Archetype::Count);
    static constexpr int SHOWCASE_CLASSES = int(Archetype::Count) + 1;
    static constexpr int SHOWCASE_ENEMIES = int(Archetype::Count) + 2;
    static constexpr int SHOWCASE_CIVILIANS = int(Archetype::Count) + 3;
    static constexpr int SHOWCASE_ALLIES = int(Archetype::Count) + 4;
    bool previewEnemies(const std::string& which, const std::string& motion, float seconds);
    bool startEnemyFight(const std::string& id);
    /** An enemy that shows all its attacks one after another to a hero who neither fights back nor gets hurt; test arena only. */
    bool rehearseFoe(const std::string& id);
    static constexpr float FOE_REHEARSAL_SECONDS = 3.0f;
    bool visitPatrol();
    /** Calls the district's defenders to the hero as they would come at `readiness` (0..3). */
    bool callAllies(int readiness);
    void simulateAhead(float seconds, float step);
    void startDungeon(bool atBoss, int raidBoss = -1);
    bool triggerElevator(int index = 0);
    bool teleportInsideBuilding(int index = 0);
    bool teleportUpstairs(int index = 0);
    /** Headless demo: the local player is driven by a bot brain too (skills and effects in screenshots). */
    void autoplay(bool on) { autoplay_ = on; }
    /** Gives every ability of the hero the ranks of `--entwicklung`. */
    void adoptGivenPath();
    /** The test arena: opens it when it is closed and sends for the next horde. */
    void summonHorde();
    void summonRivals();
    void summonTitan();
    void showClearly(bool on) { clearView_ = on; }
    void chooseArenaTitan(MapId home) { arenaChoice_.titan = home; }
    void letFoesTakeTurns(bool on) { arenaChoice_.turns = on; }
    void fightInFlight(bool on) { flyingAutoplay_ = on; }
    /** Headless UI shots: "menu", "steuerung" (controls), "klassen" (class swap) or "gruppe" (group panel). */
    void showUi(const std::string& which);
    bool wearArmourNow(const std::vector<ArmourChoice>& choices);
    mm::Renderer& renderer() { return *renderer_; }
    WorldSim& sim() { return *sim_; }
    std::string profileReport() const;
    /** One line of a frame log: ability of the hero, then every GPU pass and CPU section in milliseconds. */
    std::string frameTrace() const;
    // ---- NPC: townsfolk
    NpcSim* npcs() { return npcs_.get(); }
    /** Headless demo: a hostile appears on the plaza; guards engage, civilians flee. */
    void townFight();
    void dropFromSky();
    // ---- /NPC
    /** Uploads every streamed texture level now (headless screenshots want final resolution). */
    void finishTextureStreaming();

private:
    struct Part {
        int bone;
        std::array<mm::MeshHandle, CharacterModel::LODS> mesh{};  // per LOD; indexCount 0: left out at that LOD
        mm::Mat4 local;
        int slot;  // material slot
        int stowBone = -1;  // weapons: holster transform while stowed
        mm::Mat4 stowLocal;
        // steam-driven weapon part (RigidPart): moved by the wielder's SteamDrive about pivot / axis
        uint8_t motion = 0, hand = 0;
        mm::Vec3 pivot, axis;
        float amount = 0;
        std::optional<mm::Vec3> ownColour{};  // of a relic weapon or ornament
    };
    /** GPU handles of one archetype: skinned slot meshes per LOD + rigidly attached parts. */
    struct Model {
        std::array<std::array<mm::MeshHandle, SLOT_COUNT>, CharacterModel::LODS> slots{};
        std::vector<Part> rigid;
        std::vector<WeaponVent> vents;      // steam vents of the weapons (rigid part index)
        StowReach reach = StowReach::None;  // holster of the main weapon (draw animation)
        mm::Skeleton skel;                  // the archetype's fitted humanoid skeleton
        std::vector<mm::Mat4> inverseBind;
        FaceRig face;
    };
    /** Materials of an archetype's slots (see CharSlot). */
    using Look = std::array<SlotMaterial, SLOT_COUNT>;
    void buildCharacterModels();
    void glowBreathLamps(const Model& model, int breath);
    static void addRigidPart(Model& model, const Appearance& look, const RigidPart& part, const std::array<mm::MeshHandle, CharacterModel::LODS>& lods);
    void addCharacter(const Actor& a, const Look& look);
    FacePose faceOf(const Actor& a) const;
    void zoomBy(float notches);
    void updateCamera(float dt);
    void spawnEffects();
    void updateAudio(float dt);  // AUDIO: sim events, footsteps, listener -> mixer commands
    // ---- HUD (game/hud.cpp; look and primitives in game/ui/hud_kit.*)
    void drawHud(int w, int h);
    void drawPlayerHud(const hud::Kit& K, int w, int h);
    void drawHeroStats(const hud::Kit& K, const Actor& hero, float x, float y) const;
    void drawHeroEmblem(const hud::Kit& K, const Actor& hero, float centreX, float centreY) const;
    void drawSkillRow(const hud::Kit& K, const Actor& hero, float x, float y) const;
    void drawVitals(const hud::Kit& K, const Actor& hero, float x, float top, float width);
    void drawPurse(const hud::Kit& K, float x, float y) const;
    void drawSteamGauge(const hud::Kit& K, const Actor& hero, int w, int h) const;
    void drawTargetHud(const hud::Kit& K, int w, int h);    // nameplates, focus target frame, combat text
    void drawArtStyleLabel(const hud::Kit& K, int w);
    void drawInstanceHud(const hud::Kit& K, int w, int h);  // waypoint, prompts, dungeon tracker, boss bar, banners
    void drawElevatorScreen(const hud::Kit& K, int w, int h);
    void drawPartyHud(const hud::Kit& K, int w, int h);     // party frames, group panel (P)
    void drawProfiler(const hud::Kit& K);
    hud::Kit hudKit() const;
    /** HUD scale: 2 at 1080p, proportional to the framebuffer height (720p .. 4K), never below 1.7. */
    float hudScale() const { return 2 * std::max(0.85f, float(window_.framebufferHeight()) / 1080.0f); }
    /** Damage trail of a bar (keyed by actor id; one update per frame). */
    float hpTrail(int id, float k);
    // ---- MENU: pause menu on Escape (state machine in game/ui/pause_menu.*, bindings in game/ui/controls.*)
    struct MenuBox {
        float x = 0, y = 0, w = 0, h = 0;
        bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    };
    struct MenuLayout {
        float s = 2, ts = 1;  // HUD scale, text scale factor of the controls page (shrinks in small windows)
        MenuBox panel;
        std::array<MenuBox, 12> entry{};  // selectable entries of the page (PauseMenu::entries())
        float keyW = 0, colW = 0;        // controls page: key column and column widths
    };
    /** Handles Escape / navigation / clicks; true if the menu was open at the start of the frame or is now. */
    bool updateMenu(mm::Input& in);
    MenuBox volumeSlider(const MenuBox& entry) const;
    void drawVolume(const MenuBox& box, MixGroup group, bool chosen) const;
    MenuLayout menuLayout(int w, int h) const;  // framebuffer pixels; shared by drawing and mouse hit tests (game/hud.cpp)
    void drawPauseMenu(int w, int h);
    void swapPlayerClass(ClassId c, Sex sex);
    void obeyMenu(const MenuCommand& cmd);
    std::string mainEntryText(MenuEntry entry) const;
    std::string menuEntryText(int entry) const;
    void chooseNextLevel();
    void chooseNextWeather();
    void grantAllSkins();
    void callDefenders();
    void steerTitan(DistrictPhase phase);
    void sayDeveloper(const std::string& text);
    std::string arenaEntryText(ArenaEntry entry) const;
    void obeyArena(MenuCommand::Kind kind);
    std::string titanEntryText() const;
    MapId arenaTitan() const;
    FightRules arenaFightRules() const;
    /** Puts the hero on a fresh, empty field; the city stands still meanwhile. */
    bool enterArena(MapId home, int partySize);
    void leaveArena();
    void forgetStage();
    void addArenaFloor();
    std::string arenaReport() const;
    /** The district whose titan is fought: that of the arena while the hero is in there. */
    MapId stageMap() const { return proving_ ? proving_->plan().id : map_.id; }
    struct ArenaChoice {
        TrialRules horde;
        ClassId rival = ClassId::Klinge;
        int rivals = 1;
        MapId titan = MapId::Count;
        bool turns = false;
    };
    ArenaChoice arenaChoice_;
    std::unique_ptr<ProvingGround> proving_;  // while the hero is in the arena it keeps the city's world
    PauseMenu menu_;
    void updateMouseLook(mm::Input& in, double mouseDx, double mouseDy);
    /** Holding RMB locks onto the enemy nearest the crosshair and the camera keeps it in view; releasing frees it. */
    void updateLockOn(const mm::Input& in, float dt);
    int pickLockTarget();
    /** Where the crosshair ray meets the ground (true), else a point CROSSHAIR_FAR_AIM along it (false). */
    bool crosshairPoint(mm::Vec3& out) const;
    void drawCrosshair(const hud::Kit& K, int w, int h);
    void reserveHeroBanks();
    bool updateHeroMenu(mm::Input& in);
    void updateHeroCamera(mm::Input& in, double mouseDx, double mouseDy, float dt);
    void readHeroKeys(mm::Input& in);
    void readHeroMouse(mm::Input& in);
    void openHeroMenu();
    void openHeroColours();
    void applyHeroEquip(const HeroEquip& change);
    void refreshHeroModel(int look);
    void refreshHeroColours(int look);
    void installFinishedHeroModel();
    void installHeroBuild(const HeroBuild& build);
    void drawHeroMenu(int w, int h);
    void drawLookPage(const hud::Kit& K, const HeroLayout& L);
    Appearance classDefault(int look) const;
    Appearance styledBase(int look) const;
    bool needsOwnModel(int look) const;
    float heightOf(const Actor& a) const;
    Species speciesOf(const Actor& a) const;
    bool movesLikeAWoman(const Actor& a) const;
    void restyleHeroes();
    void settleHeroModel();
    LookSubject lookSubject() const;
    void chooseHeroLook(const LookChoice& choice);
    bool chooseCatalogEntry(const std::string& id);
    void setHeroPage(bool appearance);
    void closeHeroMenu();
    bool clickHeroTab(mm::Input& in);
    void pressLookKey(HeroKey heroKey);
    void readLookMouse(mm::Input& in);
    void updatePreviewView(mm::Input& in, double mouseDx, double mouseDy, float dt);
    void aimHeroPreview();
    void showAppearanceUi(const std::string& tokens);
    AppearanceMenu lookMenu_;
    PreviewView preview_;
    std::optional<SavedAppearance> heroStyle_;
    std::array<std::optional<SavedAppearance>, size_t(Species::Count)> styleMemory_{};
    bool headwearShown_ = true, lensEffects_ = true;
    ElementalLens elementalLens_;
    bool previewDrag_ = false;
    std::optional<Appearance> heroRequested_;
    int heroRequestedLook_ = -1;
    float heroHeight_ = 1;
    mm::Vec3 heroHead_;
    Species heroSpecies_ = Species::Human;
    Appearance heroLook(int look) const;
    void followRelics();
    int playerLook() const { return std::clamp(sim_->player().look, 0, CLASS_LOOKS - 1); }
    bool wearsHeroModel(const Actor& a) const { return heroModelLive_ && a.id == shownSim().player().id && int(archetypeOf(a)) == heroModelLook_; }
    const Model& modelOf(const Actor& a) const { return wearsHeroModel(a) ? heroModel_ : models_[size_t(archetypeOf(a))]; }
    WorldSim& shownSim();
    void dressForAnimation(WorldSim& stage) const;
    const WorldSim& shownSim() const;
    void changeStage(std::unique_ptr<TrainingArena> arena);
    void addShowcaseRoom();
    void openEvolution();
    void closeEvolution();
    bool updateEvolution(mm::Input& in);
    bool updateDistrictMap(mm::Input& in);
    void readMapMouse(mm::Input& in);
    MapPins& pins() { return mapPins_[size_t(map_.id)]; }
    Rect districtExtent() const;
    void readEvolutionMouse(mm::Input& in);
    void pointAtNode(EvolutionNode node);
    void askForEvolution(const std::vector<EvolutionRequest>& requests);
    void showPlannedAbility();
    void updateArena(float dt);
    void aimPreviewCamera(float dt);
    EvolutionLayout shownEvolutionLayout() const;
    void drawEvolution(int w, int h);
    void drawPathTabs(const hud::Kit& K, const EvolutionLayout& L);
    void drawAboutPath(const hud::Kit& K, const EvolutionLayout& L);
    void drawEvolutionPaths(const hud::Kit& K, const EvolutionLayout& L);
    void drawEvolutionNodes(const hud::Kit& K, const EvolutionLayout& L);
    void drawEvolutionTree(const hud::Kit& K, const EvolutionLayout& L);
    void drawEvolutionPreview(const hud::Kit& K, const EvolutionLayout& L);
    void drawEvolutionDetails(const hud::Kit& K, const EvolutionLayout& L);
    void drawPointedNode(const hud::Kit& K, const EvolutionLayout& L);
    void evolutionPips(const hud::Kit& K, const SkillDef& ability, float centreX, float y) const;
    void drawFloatingTexts(const hud::Kit& K);
    EvolutionMenu evolutionMenu_;
    const mm::Heightfield showcaseGround_ = levelTrainingGround();
    std::unique_ptr<TrainingArena> arena_;
    TrainingPlace arenaPlace_;
    std::pair<int, AbilityBuild> rehearsed_{-1, {}};
    mm::Vec3 previewFocus_;
    float previewDistance_ = 12.5f;
    float previewRoom_ = 0;  // metres the workshop camera stands back at least, for abilities that fill a wide field
    float evolutionTime_ = 0, evolutionHp_ = 0;
    float evolutionMouseX_ = 0, evolutionMouseY_ = 0, lastPointerX_ = 0, lastPointerY_ = 0;
    void openLegendary();
    bool updateLegendary(mm::Input& in);
    void readLegendaryMouse(mm::Input& in);
    void askForEquipment(const std::optional<EquipmentRequest>& request);
    void lookAroundHero(const mm::Input& in, float mouseDx, float wheel);
    void makeRoomForLegendary();
    void ensureLegendaryIcons();
    void grantLoot();
    void drawLegendary(int w, int h);
    void drawLegendaryIcon(const hud::Kit& K, const HeroBox& box, int item, bool owned) const;
    void drawLegendaryCollections(const hud::Kit& K, const LegendaryLayout& L);
    void drawLegendaryPieces(const hud::Kit& K, const LegendaryLayout& L);
    void drawLegendaryDetails(const hud::Kit& K, const LegendaryLayout& L);
    LegendaryMenu legendaryMenu_;
    std::unique_ptr<mm::Texture> legendaryIcons_;
    HeroMenu heroMenu_;
    HeroLoadouts heroLoadouts_;
    std::array<uint8_t, EQ_COUNT> heroRelics_{};
    SaveFile save_;
    float saveTimer_ = 0;
    void openSave();
    void applySavedOutfit();
    void storeSave();
    std::unique_ptr<HeroModelBuilder> heroBuilder_;
    std::array<mm::MeshRegion, 2> heroBanks_{};
    size_t heroBank_ = 0;
    Model heroModel_;
    Look heroMaterials_{};
    Look heroRecoloured_{};
    int heroRecolourLook_ = -1;
    int heroModelLook_ = -1;
    bool heroModelLive_ = false;
    bool heroModelFailed_ = false;
    float menuMouseX_ = -1, menuMouseY_ = -1;  // cursor last frame (hover follows the mouse only when it moves)
    // ---- /MENU
    std::vector<mm::MeshHandle> walkerMeshes_;
    std::vector<WalkerPlacement> walkerDraws_;
    float walkerFunnelPuffs_ = 0;
    std::vector<mm::Collider> walkerFeet_;
    void buildWalkerMeshes();
    void addWalker();
    void updateWalkerEffects(float dt);
    void walkerStepEffects(const StreetWalker& walker, const WalkerFootstep& step);
    std::vector<mm::MeshHandle> raidBossMeshes_;
    std::vector<RaidBossPlacement> raidBossDraws_;
    void buildRaidBossMeshes();
    bool isRaidBossActor(const Actor& a) const;
    void addRaidBoss(const Actor& a);
    void viewFrom(mm::Vec2 place, mm::Vec2 subject);
    void steerDistrictByHand(bool nextPhase);
    struct RewardToast {
        std::string text;
        uint32_t colour = 0;
        float age = 0;
    };
    EnemyView enemyView_;
    AllyView allyView_;
    std::vector<RewardToast> rewardToasts_;
    struct EnemyPreview {
        int def = 0;
        std::string motion;
        float seconds = 0;
    };
    std::vector<EnemyPreview> enemyPreview_;
    float enemyPreviewClock_ = 0;
    bool enemyStrips_ = false;
    std::vector<EnemyPreview> enemyFilm_;
    size_t enemyFrame_ = 0;
    void cutEnemyStrip();
    void loadEnemies();
    void addEnemies();
    void addGroundMarks();
    void addEnemyPreview();
    void updateEnemyEffects();
    void loadFoeLooks();
    void showFoeStrikes(float dt);
    void watchFoeHands(const Actor& foe);
    void showCaster(const Actor& foe, const EnemyDef& def, float dt);
    void releaseFoeAbility(const Actor& foe, const EnemyDef& def, const EnemyAbility& ability);
    void showFoeMissiles(float dt);
    void continueFoeRehearsal(float dt);
    void landFoeStrike(const StrikeArea& area);
    void showFoeGathering(const StrikeLook& strike, const TitanLook& look, const Actor& foe, float share);
    MissileLook missileLookOf(int prop, int faction) const;
    void curseEffects();
    void collectRewards(float dt);
    const Actor* focusedTarget() const;
    void drawEnemyPlates(const hud::Kit& K, const Actor* focus);
    void drawCurse(const hud::Kit& K, const Actor& cursed, float x, float y);
    void drawRewardToasts(const hud::Kit& K, int h);
    void drawQuestTracker(const hud::Kit& K, int w);
    float drawEventTracker(const hud::Kit& K, int w, float y);
    void drawEventMarkers(const hud::Kit& K);
    struct Guidance {
        std::string title;
        ObjectiveGuide guide;
        uint32_t colour = 0;
        float labelledWithin = 0;
    };
    std::optional<Guidance> guidance() const;
    void drawGuidance(const hud::Kit& K, int w, int h);
    void drawInstruction(const hud::Kit& K, const Guidance& g, int w, int h);
    void drawWaypoint(const hud::Kit& K, const Guidance& g);
    std::string handOffer() const;
    mm::Vec2 viewingSpot(mm::Vec2 at) const;
    struct EventThing {
        mm::Vec2 at;
        float yaw = 0, progress = 0;
        bool done = false;
        float lift = 0;
        std::optional<mm::Vec2> fixture;  // the real thing of the map it belongs to
    };
    struct EventMemory {
        float known = 0, shown = 0;
        bool done = false;
    };
    std::vector<EventThing> eventThings(const WorldEvent& e) const;
    void showEvents(float dt);
    void loadTraceLooks();
    void markStreetAfterEvent(const EventTrace& trace);
    void showTraceSpot(const EventTrace& trace, mm::Vec2 spot, size_t index, float dt);
    void showEventTraces(float dt);
    void hangSigns(const EventTrace& trace);
    void showHeldGround(const EventTrace& trace);
    void showSigns(const EventTrace& trace, const std::string& owner);
    void loadEventLooks();
    void preloadEventModels();
    /** Everything the first picture of a district would otherwise have to wait for. */
    void stockStage();
    void showEventThing(const WorldEvent& e, const EventPropLook& look, const EventThing& thing, int key, bool shownByMap, float dt);
    void showEventCrew(const EventPropLook& look, const EventThing& thing, uint32_t seed, bool threatened, bool moving);
    void showHelpingHand(const WorldEvent& e, const EventPropLook* look);
    void leaveWorkTrace(WorkTrace trace, mm::Vec3 at, int count);
    void addEventCircles(const WorldEvent& e, const std::vector<EventThing>& things);
    void addEventCircle(mm::Vec2 at, float radius, float progress, bool contested);
    std::unique_ptr<DistrictWorld> districts_;
    SectorCollision sectors_;
    MapId dressedMap_ = MapId::Count;
    std::vector<StructureState> shownStructures_;
    DistrictMood mood_;
    bool moodKnown_ = false;
    bool worldPanel_ = false;
    std::vector<mm::Collider> townObstacles_;
    std::optional<RewardSummary> rewardShown_;
    float rewardAge_ = 0;
    float dressingClock_ = 0;
    float titanView_ = 0;
    void openDistricts();
    void restoreWorld();
    void restoreEvents();
    void storeWorld(SaveGame& save) const;
    void updateDistricts(float dt);
    void openStreetGoods();
    void addMarketGoods(const DistrictDef& def);
    void matchMarketGoods();
    void updateStreetGoods(float dt);
    void showGoodsHit(const StreetGoods::Hit& hit);
    void puffGoods(const StreetGood& good, int puffs, float speed);
    void throwShards(const StreetGood& good, mm::Vec2 away);
    bool standsInTheWay(const StreetGood& good) const;
    void mendStreetGoods();
    void finishRepair(int index);
    void soundHammers();
    void applyGoodsChange();
    void settleGoodsCollision();
    void submitAssembled(const std::string& path, const mm::Mat4& place, float work);
    void submitStreetGoods();
    const StreetGood* brokenMarketGood(size_t structure) const;
    StreetGoods goods_;
    StreetBlows blows_;
    std::vector<Blow> blowScratch_, orderedBlows_;
    std::vector<RepairSite> repairSites_;
    std::vector<int> goodOfStructure_, hammerBeats_;
    std::vector<uint8_t> gasLightBroken_;
    MapId goodsMap_ = MapId::Count;
    int goodsRevision_ = 0;
    std::vector<int> unsettledGoods_;
    void tendTownMood();
    void applyDistrictMood(float dt);
    void advanceWeather(float dt);
    void applyWeather();
    void noteScorch(mm::Vec3 at, float radius);
    void addScorches(float dt);
    void kickUpDust(const Actor& a, float dt);
    void stirGround(float dt);
    void collectChimneys();
    bool houseLost(mm::Vec3 at) const;
    void addChimneySmoke();
    void addStackSmoke();
    void collectWindowGlows();
    void addWindowLight();
    void addSpores();
    void addFallingWater(mm::Vec3 from, mm::Vec2 push, float floor, float phase, float size, float light);
    void addFountains();
    void addAirships();
    bool birdsWouldLandAt(mm::Vec2 at, float level) const;
    void settleFlock(float dt);
    void addBird(mm::Vec3 at, float yaw, float pitch, float wing, float size);
    void addCirclingBirds();
    void addBirds(float dt);
    void addTownLife(float dt);
    void throwBody(const Actor& a, mm::Vec3 blow, float damage);
    void splashOf(HitMatter matter, mm::Vec3 at, mm::Vec3 blow, bool kill);
    HitMatter matterOf(const Actor& a) const;
    void submitModel(const std::string& path, mm::Vec3 at, float yaw, float scale, uint32_t flags = 0);
    void submitModel(const std::string& path, const mm::Mat4& place, float scale, uint32_t flags = 0, mm::Vec3 drift = {});
    struct ShownHouse {
        float level = 0, speed = 0;
        bool known = false;
        float due = -1;
    };
    struct FallingPiece {
        const char* model = "";
        mm::Vec3 pos, vel, axis;
        float turn = 0, spin = 0, floor = 0, age = 0, scale = 1;
        float life = 14.0f, heft = 1;
        bool rests = false;
    };
    std::vector<ShownHouse> shownHouses_;
    std::vector<FallingPiece> fallingPieces_;
    struct Breach {
        mm::Vec2 at;
        float size = 1;
        const char* model = "structures/titan_breach";
    };
    static constexpr size_t MOST_BREACHES = 240;
    std::vector<Breach> breaches_;
    std::vector<uint8_t> feetPlanted_;
    int breachedBody_ = 0;
    struct TitanStage {
        std::string titan;
        TitanClips clips;
        TitanMotion motion;
        TitanActing acting;
        float clock = 0, sinceBlow = 0, stride = 0, dying = 0, crashedAt = 0;
        TitanDeath death;
        size_t deathTold = 0;
        size_t rehearsed = 0;
        mm::Mat4 root;
        std::vector<mm::Mat4> placed;
        std::vector<HemTrail> hems;
    };
    TitanStage titanStage_;
    struct TitanRehearsal {
        bool on = false;
        float yaw = 0, metres = 200, rise = 0;
        std::string strikes;
        std::optional<mm::Vec3> heroAt;
        std::string clip;
        int frame = 0;
        bool alone = false;
    };
    static constexpr float REHEARSAL_GAP = 0.8f;
    TitanRehearsal rehearsal_;
    struct TitanDisc {
        mm::GroundFigure figure = mm::GroundFigure::None;
        float radius = 0, shown = 0;
    };
    struct StrikeStage {
        TitanDisc disc;
        struct Landed {
            const StrikeLook* look = nullptr;
            StrikeArea area;
            std::vector<std::vector<StrikeSpot>> spots;
            float age = 0, life = 1;
        };
        std::string titan;
        TitanLook look;
        StrikeWatch watch;
        std::vector<StrikeArea> areas;
        std::vector<StrikeSpot> spots;
        std::vector<Landed> landed;
    };
    StrikeStage strikeStage_;
    struct EventShow {
        EventPropBook book;
        bool loaded = false;
        std::optional<MapId> stockedMap;
        float clock = 0;
        std::map<int, EventMemory> things;
        std::map<int, int> handled;
        std::map<int, float> travelled;
        std::map<uint32_t, CivilianLook> crew;
    } eventShow_;
    struct TraceStage {
        struct Look {
            TitanLook tones;
            std::vector<EffectLayer> layers;
            std::string thing, crew;
            mm::Vec3 light;
            float sparks = 0;
            bool keepsTheThing = false;
        };
        std::array<Look, size_t(TraceKind::Count)> looks;
        std::vector<StrikeSpot> spots;
        bool loaded = false;
        int lastMarked = 0;
        struct Sign {
            mm::Vec3 at;
            float yaw = 0, begins = 0, size = 1;
            const char* piece = "";
        };
        struct Wall {
            mm::Vec3 at, out;
            float away = 0, size = 1;
        };
        struct Search {
            int next = 0;
            std::vector<Wall> walls;
        };
        std::map<int, std::vector<Sign>> signs;
        std::map<int, Search> searches;
    } traceStage_;
    struct FoeStage {
        struct Landed {
            size_t faction = 0;
            const StrikeLook* look = nullptr;
            StrikeArea area;
            std::vector<std::vector<StrikeSpot>> spots;
            float age = 0;
        };
        struct Caster {
            HandTrail hands;
            mm::Vec3 feet;
            int ability = -1, kind = -1;
            bool released = false;
            float dust = 0;
        };
        std::vector<TitanLook> looks;
        std::map<int, Caster> casters;
        std::vector<PassingShape> passing;
        std::vector<FlyingMissile> missiles;
        MissileWatch missileWatch;
        StrikeWatch watch;
        std::vector<StrikeArea> areas;
        std::vector<StrikeSpot> spots;
        std::vector<Landed> landed;
    };
    FoeStage foeStage_;
    struct FoeRehearsal {
        int foe = 0, def = -1, next = 0;
        float clock = 0;
        mm::Vec3 hero, stand;
    };
    FoeRehearsal foeRehearsal_;
    struct DeathStage {
        struct Begun {
            const EntranceMoment* moment = nullptr;
            size_t faction = 0;
            float unit = 1, age = 0;
            std::vector<std::vector<StrikeSpot>> spots;
        };
        std::vector<DeathShow> shows;
        std::vector<Begun> begun;
    };
    DeathStage deathStage_;
    void loadFoeDeaths();
    void beginFoeDeath(const Actor& a, const EnemyDef& def, float scale, const EntranceMoment& moment);
    void showFoeDeaths(float dt);
    void showTitanDeath(const ColossalDef& c, const ColossalFight& fight);
    struct EntranceStage {
        struct Begun {
            const EntranceMoment* moment = nullptr;
            std::vector<std::vector<StrikeSpot>> spots;
            float age = 0;
        };
        std::string titan;
        TitanEntrance scene;
        int body = 0;
        bool watching = false;
        float seconds = 0, yaw = 0, health = 0;
        size_t told = 0;
        std::vector<std::optional<EntranceFraming>> framings;
        std::vector<Begun> begun;
    };
    EntranceStage entrance_;
    struct BossIntroStage {
        int body = 0;
        bool watching = false;
        float health = 0;
    };
    BossIntroStage bossIntro_;
    bool filmShown() const;
    void endFilm();
    void followBossIntro();
    bool aimAtBossIntro();
    void drawBossTitle(const hud::Kit& K, const std::string& fullName, float y, float width, float shown) const;
    void drawBossIntro(const hud::Kit& K, int w, int h) const;
    void drawBoundaryWarning(const hud::Kit& K, int w, int h) const;
    void prepareEntrance(const ColossalDef& c);
    void followEntrance(const ColossalDef& c, const ColossalFight& fight);
    bool entranceShown() const;
    void endEntrance();
    float entranceHeight(const ColossalFight& fight) const;
    const EntranceFraming& entranceFraming(size_t shot, const ColossalDef& c, mm::Vec3 ground);
    bool aimAtEntrance();
    bool spoilsEntrance(mm::Vec3 at) const;
    void showEntranceMoments(const ColossalDef& c, const ColossalFight& fight, float dt);
    void beginMoment(const ColossalDef& c, const ColossalFight& fight, const EntranceMoment& moment);
    void drawEntrance(const hud::Kit& K, int w, int h) const;
    void prepareTitanLook(const ColossalDef& c);
    void layOut(const EffectLayer& layer, const StrikeArea& area, std::vector<StrikeSpot>& spots) const;
    void scatterStrikeSparks(const StrikeSparks& sparks, const TitanLook& look, const StrikeArea& area);
    void landStrike(const ColossalDef& c, const StrikeArea& area);
    void showGrowth(const StrikeGrowth& growth, const StrikeArea& area, float age);
    mm::GroundMarker paintedArea(mm::GroundMarker m, const Telegraph& t) const;
    void layTitanDisc(float dt);
    void tearGround(const Breach& breach);
    void ploughGround(const StrikeArea& lane, bool dusty);
    void breakGround(const ColossalAttackDef& attack, const StrikeArea& area);
    void submitGhost(const std::string& path, const mm::Mat4& place, float scale, float share);
    void showDouble(const ColossalDef& c, const StrikeLook& strike, mm::Vec3 at, float share);
    void showPassing(const StrikeCarrier& carrier, mm::Vec3 to, float left);
    void showLingering(const ColossalDef& c, const StrikeLook& strike, const StrikeArea& area, float left);
    void showCarrier(const StrikeCarrier& carrier, const StrikeArea& area, mm::Vec3 from, float dt);
    void showGathering(const ColossalDef& c, const ColossalFight& fight);
    void showStanding(const StrikeLook& strike, const StrikeArea& area);
    void showTitanStrikes(const ColossalDef& c, const ColossalFight& fight, float dt);
    bool continueStrikes(const ColossalDef& c, const ColossalFight& fight, float dt);
    mm::Vec3 middleOf(const std::string& model) const;
    mm::Vec3 titanPieceAt(const ColossalDef& c, const std::string& piece) const;
    void prepareTitanMotion(const ColossalDef& c);
    TitanScene titanScene(const ColossalDef& c, const ColossalFight& fight, const Actor& boss) const;
    void titanCrashes(const ColossalDef& c, const Actor& boss);
    void moveTitan(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, float dt);
    void continueRehearsal(float dt);
    bool aimAtRehearsal();
    void updateRuins(float dt);
    float nearestRuins(const DistrictDef& def, mm::Vec2 eye) const;
    void collapse(const StructureDef& house, ShownHouse& shown, float target, float dt);
    void followBuildings();
    void stockSwath(const DistrictDef& def);
    void submitSwath(const DistrictDef& def);
    void throwPieces(const StructureDef& house, float level);
    void updateFallingPieces(float dt);
    void submitHouse(const StructureDef& house, const StructureStatus& status, float level);
    void prepareDistrictModels(const DistrictDef& def);
    void submitDistrict(float dt);
    void submitSetPieces(const DistrictDef& def, float dt);
    void submitColossus(const DistrictDef& def, float dt);
    void submitTitanBody(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, float dt);
    FigurePose titanPose(const ColossalDef& c, const ColossalFight& fight, const Actor& boss) const;
    void submitRifts(const ColossalDef& c);
    void drawRoute(const hud::Kit& K, const DistrictDef& def, float cx, float y);
    void submitTitanLegs(const ColossalDef& c, const ColossalFight& fight, const Actor& boss, const std::vector<mm::Vec3>& hips);
    void tendFootfalls(const ColossalDef& c, const ColossalFight& fight);
    void submitShell(const DistrictDef& def, const ColossalFight& fight, mm::Vec3 from);
    void crumble(const StructureDef& def, float floor, StructureState now);
    bool colossusHudShown() const;
    float drawDistrictStatus(const hud::Kit& K, int w, float y);
    std::string colossusState(bool guarded, bool open) const;
    void drawColossusHud(const hud::Kit& K, int w, int h);
    void drawColossusParts(const hud::Kit& K, const DistrictDef& def, float x, float y, float width);
    void drawRewardSummary(const hud::Kit& K, int w, int h);
    void drawWorldPanel(const hud::Kit& K, int w, int h);
    void drawAnnouncement(const hud::Kit& K, int w, int h);
    void addTelegraphMarkers();
    void addAbilityEffects(float dt);
    void showStoryboard(const Actor& performer);
    void showFrozenAbility(const Actor& a);
    EffectAnchor effectAnchor(const Actor& a) const;
    mm::Vec3 groundUp(const mm::Vec3& pos) const;
    void switchMap(MapId target, int arrivalElevator);
    void applyAuthoredMap();
    void rebuildNpcsForMap();
    void installBounceLight();
    void updateBounceLight();
    void installMapLighting();
    void addMapElevators(const mm::Vec3& cam);
    void addWorldDoors(const mm::Vec3& cam);
    std::string transitJourneyTitle() const;
    std::string transitRouteLine(const MapInfo& src, const MapInfo& dst) const;
    float transitFloorY(const ElevatorSite& e) const;
    void addElevatorCage(const ElevatorSite& e, float y, bool ridingThis);
    void addTrain(const ElevatorSite& e, float platformY, float runOffset, float doorsClosed);
    mm::Vec3 transitRideOffset(const ElevatorSite& e) const;
    void addDungeon(const mm::Vec3& cam);  // game/dungeon_view.cpp
    void buildDungeonView();
    void anchorDungeon();
    void buildLightsDemo(mm::Vec2 spawn, std::vector<mm::PointLight>& lamps, std::vector<mm::SteamEmitter>& vents);
    void addLightsDemo(const mm::Vec3& cam);
    void addProp(const mm::MeshHandle& mesh, mm::Vec3 pos, mm::Vec3 size, float yaw, mm::Vec3 albedo, int type, float emissive = 0,
                 float seed = 0, float rough = 0.85f, float metal = 0, int relief = -1, float reliefTile = 0.1f);
    bool wearsHeroColours(const Actor& a) const { return a.id == shownSim().player().id && int(archetypeOf(a)) == heroRecolourLook_; }
    const Look& lookOf(const Actor& a) const {
        if (wearsHeroModel(a)) return heroMaterials_;
        return wearsHeroColours(a) ? heroRecoloured_ : looks_[size_t(archetypeOf(a))];
    }
    /** Appearance of an archetype; the showcase's Default figure takes GameOptions::showcaseLook. */
    Appearance appearanceOf(Archetype a) const;
    static Archetype archetypeOf(const Actor& a);
    static bool isShowcaseFigure(const Actor& a);
    bool inTurnaroundPose(const Actor& a) const { return opts_.turnaroundPose && isShowcaseFigure(a); }
    void addShowcase();
    Appearance actorAppearance(const Actor& a, ClassId& outCls, Sex& outSex) const;
    PbrAssetBank pbrBank_;
    WorldStream worldStream_;
    bool useCustomPbrCharacters_ = false;
    void applyRenderSettings(const mm::RenderSettings& preset);
    void applyStudioEnvironment(float cameraYaw);
    bool portraysTitan() const { return rehearsal_.on && rehearsal_.alone; }
    void setTitanStudio();
    void cycleArtStyle();
    void applyWorldDetail();
    void applyLightingMode(mm::RenderSettings& rs) const;
    void toggleLightingMode();
    /** Projected height in pixels of a character of height scale `scale` at `distance` (scaled by the quality preset). */
    float characterPixels(float scale, float distance) const;

    mm::Window& window_;
    GameOptions opts_;
    mm::JobSystem jobs_;
    mm::Heightfield hf_;
    std::unique_ptr<mm::MeshPool> meshes_;
    // streamed material textures
    struct LoadedTextures {
        mm::MaterialArrays terrain, vegetation, characters, city;  // city: layers == 0 when no set was found
        mm::MaterialArrays undercity;
        mm::GpuTexture skin, skinNormal, skinMuscle, skinUnderwear, skinUnderwearNormal, facePaint, faceRelief, headPaint, effectTakes, lensFrost;
        int skinLayers = 0, skinNormalLayers = 0, skinMuscleLayers = 0, skinUnderwearLayers = 0, facePaintLayers = 0, faceReliefLayers = 0, headPaintLayers = 0;
    };
    LoadedTextures loadTextures(const mm::RenderSettings& preset);
    std::array<float, CHARACTER_LAYERS> scannedCharacterTile_{};
    void rememberScannedCharacterTiles(const mm::MaterialArrays& characters);
    void applyScanRelief(mm::DynamicInstance& d) const;
    std::unique_ptr<mm::TextureStreamer> streamer_;
    std::chrono::steady_clock::time_point startTime_;
    bool firstFrameLogged_ = false, residencyLogged_ = false;
    std::unique_ptr<mm::Renderer> renderer_;
    std::unique_ptr<WorldSim> sim_;
    std::unique_ptr<mm::SpriteBatch> batch_;
    std::unique_ptr<Minimap> minimap_;  // MINIMAP: top right (game/minimap.*)
    std::unique_ptr<mm::Font> font_;      // UI text: distance-field atlas of assets/fonts
    HudIconAtlas hudIconAtlas_;            // HUD glyphs (game/ui/hud_icons.*): roles, attack, dodge, skull
    std::unique_ptr<mm::Texture> hudIcons_;
    std::vector<hud::Trail> trails_;       // damage trails of the bars drawn last frame
    float hudDt_ = 1.0f / 60.0f;           // frame time for HUD animation
    int hudFrame_ = 0;
    mm::Camera camera_;
    mm::Camera2D ui_;
    mm::Environment env_;
    std::array<Model, size_t(Archetype::Count)> models_;
    std::array<Look, size_t(Archetype::Count)> looks_;
    std::array<float, size_t(Archetype::Count)> heights_;  // Appearance::heightScale() per archetype
    std::array<uint8_t, size_t(Archetype::Count)> weapons_{};  // main-hand Weapon per archetype (animation profile)
    std::array<bool, size_t(Archetype::Count)> feminine_{};
    std::array<Species, size_t(Archetype::Count)> species_{};  // movement style per archetype
    std::array<uint8_t, size_t(Archetype::Count)> offhands_{};  // off-hand item per archetype (shield / second blade)
    DungeonLayout dungeon_;
    CityPlan city_;
    MapPlan map_;
    AuthoredMapData authoredMap_;
    Travel travel_;
    DoorSystem doors_;
    bool hasDungeon_ = false;
    std::vector<mm::VegetationType> vegTypes_;
    static constexpr float FARTHEST_ZOOM = 30.0f, FARTHEST_PREVIEW_ZOOM = 10.0f;
    float camDistMax_ = FARTHEST_ZOOM;
    bool flyCam_ = false;
    float flyDx_ = 0.0f, flyAlt_ = 50.0f, flyDz_ = 0.0f, flyYaw_ = 0.0f, flyPitch_ = -10.0f, flyFov_ = 65.0f;
    mm::MeshHandle boxMesh_, cylMesh_, obeliskMesh_;
    ProjectileModels projectileModels_;
    // undercity: merged static meshes + fx pieces inside / of the lift headframe; props updated every frame
    std::vector<mm::DynamicInstance> dungeonStatic_;
    std::vector<size_t> dungeonLive_;
    std::vector<mm::DynamicInstance> dynamic_;
    std::vector<mm::Vec3> demoLamps_;                 // lamp post feet
    std::vector<std::pair<mm::Vec3, float>> demoVents_;  // vent base, chimney height (0 = grate)
    std::vector<mm::Mat4> boneScratch_;
    std::vector<mm::Particle> particles_;
    struct Spark {
        mm::Vec3 pos, vel;
        float life, age, size;
        mm::Vec3 color;
        bool additive;
        float gravity;
        float stretch = 0;  // seconds of flight the spark is drawn out over
        bool glint = false;
        float rank = -1;
    };
    std::vector<Spark> sparks_;
    int sparksRanked_ = 0;
    bool flyingAutoplay_ = false;
    std::vector<mm::Particle> ambientParticles_;
    double weatherSeconds_ = 0;
    Weather weather_;
    std::optional<MapId> chimneysKnown_;
    std::vector<mm::Vec3> chimneys_, stacks_;
    struct Fountain {
        mm::Vec3 pos;
        float yaw = 0;
    };
    std::vector<Fountain> fountains_;
    std::vector<mm::Vec3> windowGlows_;
    MapId windowGlowsMap_ = MapId::Count;
    mm::Vec2 windowGlowsAround_;
    struct Scorch {
        mm::Vec3 at;
        float radius, age;
    };
    std::vector<Scorch> scorches_;
    struct BirdFlock {
        mm::Vec2 at;
        float ground;
        mm::Vec2 away;
        float flight;
        uint32_t seed;
        int birds;
    };
    std::vector<BirdFlock> flocks_;
    float flockSearch_ = 0;
    bool flocksSettled_ = false;
    void scareFlock(BirdFlock& flock) const;
    void addFlock(const BirdFlock& flock);
    struct LiveEffect {
        AbilityId ability;
        AbilityBuild build;
        int marker;
        int trigger;
        float age;
        EffectAnchor anchor;
        mm::Vec3 from;
        bool own = false;
        int by = -1;
        float charge = 0;
    };
    std::vector<LiveEffect> liveEffects_;
    struct LiveBolt {
        mm::Vec3 at;
        float size, age;
    };
    std::vector<LiveBolt> bolts_, meetings_, greatBlasts_;
    // the player's own hero, drawn larger than life (game/battle_view.cpp)
    bool dramatic(const Actor& a) const;
    /** Circles, glows and trails belong to the own hero and to enemies; of every other friend only the body moves. */
    bool showsMagic(const Actor& a) const;
    float heroRush() const;
    void hearDrama(const CombatEvent& e);
    void prepareStroke(const Actor& hero);
    void addStrokes(float dt);
    void smearHero(const Actor& hero, float actionTime, const mm::Skeleton& skeleton, std::vector<mm::Mat4>& world) const;
    void leaveAfterimage(const Actor& hero, size_t firstInstance, int boneBase);
    void addAfterimages(float dt);
    void addSpirit(const Actor& a, size_t firstInstance, int boneBase);
    void advanceDrama(float dt);
    int motesDue(float perSecond, float dt);
    void addMote(const Spark& mote);
    void scatterCircleMotes(const mm::EffectShape& circle, float dt);
    void scatterSlashMotes(const mm::EffectShape& slash, float dt);
    void scatterShapeMotes(float dt);
    void scatterWaveMotes(const Projectile& wave, float dt);
    void scatterBodyMotes(const Actor& hero, float dt);
    void addMovementTrail(const Actor& a);
    void scatterRemedyMotes(const AbilityZone& z, float dt);
    void scatterZoneMotes(const AbilityZone& z, float dt);
    void burstMotes(mm::Vec3 where, mm::Vec3 direction, mm::Vec3 ink, float strength);
    void forgetDrama();
    void chooseDrama(DramaLevel level);
    void advanceElementalLens(float dt, bool plays);
    void showLensEffects(bool shown);
    static constexpr float MUSIC_LEVEL = 0.5f;
    void applyMix();
    void letMixBeHeard(MixGroup group);
    void dragVolume(int entry, float share, bool held);
    void letHeroSpeakUp();
    float heroPitch(const Actor& hero) const;
    SoundMix mix_;
    MixGroup dragged_ = MixGroup::Count;
    VoiceTone voiceTone_ = VoiceTone::Natural;
    mm::Mixer::Handle toneSample_ = 0;
    void showHeadwear(bool shown);
    BattleDrama drama_;
    struct ElementBurst {
        mm::Vec3 at;
        Element element;
        float strength, seed, age;
    };
    std::vector<ElementBurst> elementBursts_;
    void breakElementOut(const Actor& hero, const Actor* victim, mm::Vec3 at, float strength);
    void addElementBursts(float dt);
    void addElementAura(const Actor& a, const SkillDef& ability);
    CircledBody circledBody(const Actor& a) const { return {a.anim.pos, a.anim.scale}; }
    struct LiveStroke {
        mm::EffectShape shape;
        float age;
    };
    std::vector<LiveStroke> strokes_;
    struct Afterimage {
        float age = std::numeric_limits<float>::max();
        mm::Vec3 at, ink;
        std::vector<mm::Mat4> bones;
        std::vector<mm::DynamicInstance> pieces;
    };
    std::array<Afterimage, 6> afterimages_;
    mm::Vec3 lastAfterimage_;
    int swingHand_ = 1;
    struct LiveFlourish {
        BodyFlourish kind;
        int target, by;
        float age;
        EffectAnchor anchor;
        mm::Vec3 from;
    };
    std::vector<LiveFlourish> flourishes_;
    void addBodyConditions(const Actor& a);
    /** 0..1, how far a body heated by the player's own hero is on its way to blow up. */
    float heatShown(const Actor& a) const;
    float iceShown(const Actor& a) const;
    void watchStillness(const Actor& hero, bool plays);
    float stillness_ = 0;
    bool sheatheHeard_ = false;
    void addAirClones(const AbilityZone& zone);
    void addShade(const Actor& hero);
    void addThreads();
    void addGolem(const AbilityZone& zone);
    /** Bolts, charged bodies and live ropes of the gunner. */
    void addCurrents(float dt);
    void addFlourishes(float dt);
    struct FlashLight {
        mm::Vec3 pos;
        float radius;
        mm::Vec3 color;
        float age, life;
    };
    std::vector<FlashLight> flashLights_;
    float legFxTimer_ = 0.0f;
    struct FloatText {
        enum Kind : uint8_t { Damage, Big, Heal, Absorb, SkillName };
        mm::Vec3 pos;
        std::string text;
        uint32_t color;
        float age;
        Kind kind = Damage;
        float drift = 0;
    };
    std::vector<FloatText> texts_;
    bool clearView_ = true;  // a calmer picture of fights, see clear_view.hpp
    void markDanger(mm::GroundMarker m);
    mm::Rng fx_{4242};
    float camYaw_ = 0, camPitch_ = SHOULDER_PITCH, camDist_ = SHOULDER_DISTANCE, camDistSmooth_ = SHOULDER_DISTANCE;
    bool attackSwallowed_ = false;
    int lockTarget_ = 0;
    std::vector<GroundMark> groundMarks_;
    mm::Vec3 camFocus_;
    BlinkView blinkView_;
    mm::CameraCollisionState camColState_;
    int activeIndoorBuilding_ = -1;
    int activeIndoorStorey_ = -1;
    bool seesThroughWalls_ = false;  // from entering a house until nothing stands between camera and hero any more
    bool wasInside_ = false;
    float shake_ = 0;  // the ground trembles under a titan, nothing else moves the camera
    void tremble(float force);
    float crowdView_ = 0;  // foes around the hero, followed slowly
    float fovKick_ = 0;
    struct ActorFx {
        float freeze = 0;
        float lag = 0;
        float hitFlash = 0;
        Action action = Action::None;
        float lastTime = 0;
        float lastHit[2] = {-1, -1};
        int lod = -1;
        mm::Vec2 throwWay;
        float throwMetres = 0;
        size_t deathTold = 0;
        mm::Pose lastAlive;
        mm::Vec3 hem, hemVelocity;
        EffectAnchor chest;
    };
    void addFullLook(const Actor& a, int collection);
    void watchFoeDeath(const Actor& a, const EnemyDef& def, float scale, float since, ActorFx& fx);
    void swingHem(const Actor& a, ActorFx& fx) const;
    mm::Vec3 thrownOffset(const Actor& a, const ActorFx& fx) const;
    /** Characters drawn this frame (party, enemies, showcase; the crowd counts its own): per LOD and triangles. */
    struct CharacterStats {
        std::array<int, CharacterModel::LODS> perLod{};
        int64_t triangles = 0;
        float nearestPixels = 0;  // projected height of the nearest character
    };
    CharacterStats charStats_;
    std::unordered_map<int, ActorFx> actorFx_;
    std::vector<mm::Mat4> partScratch_;  // world matrices of the rigid parts of the character being drawn
    float frameDt_ = 0;
    void hitStop(int actorId, float seconds);
    float hours_ = 9.5f, timeScale_ = 1;
    bool hudVisible_ = true, profiler_ = false;
    // HUD feedback (seconds left): refused skill key (not ready), a charge just came back, refused dodge (Energie)
    std::array<float, SKILL_SLOTS> skillDenied_{}, skillReadyFlash_{};
    std::array<bool, SKILL_SLOTS> lastReady_{};  // ready last frame (valid once readyKnown_)
    bool readyKnown_ = false;
    // skill icons (game/content/skill_icons.*): baked for the current HUD scale, rebuilt if it changes
    std::unique_ptr<mm::Texture> icons_;
    IconAtlas iconAtlas_;  // cell layout only (pixels dropped after upload)
    int iconScale_ = 0;
    void ensureSkillIcons(float s);
    float dodgeDenied_ = 0;
    float fpsSmooth_ = 0;
    bool debugCombat_ = false;
    bool debugFlight_ = false;
    bool autoplay_ = false;
    bool partyPanel_ = false;  // P: group panel
    bool districtMap_ = false;  // M: the whole district with its event zones
    bool mapTookMouse_ = false;  // the look-around mouse was free'd for the map and goes back afterwards
    DistrictPins mapPins_;
    int showcase_ = -1;
    int frame_ = 0;
    // ---- NPC
    void updateNpcs(float dt);
    std::unique_ptr<NpcSim> npcs_;
    std::unique_ptr<CivilianKit> civilians_;
    std::unique_ptr<Crowd> crowd_;
    CivilEnvironment civilEnvironment() const;
    void addCivilianShowcase();
    bool npcsPopulated_ = false;
    // the static light list; city gas lamps map to the LampPost POI the lamplighters tend (-1: always lit)
    std::vector<mm::PointLight> gasLights_;
    std::vector<int> gasLightPoi_;
    std::vector<uint8_t> gasLightLit_;
    void syncLampLights();
    int townFight_ = 0;
    // ---- /NPC
    // ---- AUDIO (the device is declared after the mixer: it stops the callback before the mixer goes)
    void loadMusic();
    void updateMusic(float dt);
    bool fightsBoss() const;
    void playInterface(mm::Sfx sound, float gain);
    void voiceEvent(const CombatEvent& e);
    void speakAs(const Actor& hero, HeroVoice moment, float chance);
    void cryAs(const Actor& foe, FoeVoice moment, float chance);
    void playTitan(mm::Sfx sound, mm::Vec3 at, float gain, float pitch);
    void updateTitanVoice();
    void soundBrokenParts(bool sameTitan);
    void soundReward(const RewardNotice& notice);
    void stepSounds(const Actor& walker, float gain, float pitch);
    void playAt(mm::Sfx sound, mm::Vec3 at, float gain, float pitch, float maxDist);
    void warnOfAbility(const Actor& foe, int before);
    void soundLanding(const TelegraphWatch::Item& zone);
    void updateRain(float dt);
    void updateMenuSounds();
    void updateChestSound();
    VoiceGate rewardGate_;
    struct SteadyLoop {
        mm::Mixer::Handle voice = 0;
        float heard = 0;
    };
    void followLoop(SteadyLoop& loop, mm::Sfx sound, float wanted, float dt);
    void updateWorldSounds(float dt);
    void updateImpactShow(float dt);
    void gatherStrength(const Actor& hero, const SkillDef& ability, const Anticipation& coming, float dt);
    void soundOfGathering(const SkillDef* ability, const Anticipation& coming);
    void landWeightyBlows(const Actor& hero);
    mm::BlowPicture blowPicture() const;
    ImpactShow impactShow_;
    float motesDue_ = 0, silenceAsked_ = 0;
    bool gatheringHeard_ = false;
    uint32_t brokenParts_ = 0;
    void listenAround();
    bool findHaunt(Haunt haunt, float nearest, float farthest, mm::Vec3& at);
    void playAccent(const WorldAccent& accent);
    void callTheHour(float dt);
    SteadyLoop rain_, murmur_, waves_, birds_, crickets_;
    Surroundings around_;
    MapId accentsOf_ = MapId::Count;
    std::vector<float> worldAccentPause_;
    float thunderPause_ = 12, listenPause_ = 0, strikePause_ = 0, hoursHeard_ = -1;
    int strikesLeft_ = 0;
    bool menuHeard_ = false, chestHeard_ = false;
    struct TitanHeard {
        int body = 0;
        bool staggered = false, dying = false;
    };
    TitanHeard titanHeard_;
    VoiceGate voiceGate_;
    struct WallBlow {
        float left = 0;
    };
    static constexpr float WALL_BLOW_DELAY = 0.05f;
    WallBlow wallBlow_;
    StruckBody struckBody(const Actor& body) const;
    FloorKind struckWall(mm::Vec3 from, mm::Vec3 dir, float reach, mm::Vec3& at) const;
    void soundWall(const WallCue& cue, mm::Vec3 at, float gain);
    void soundImpact(const CombatEvent& shot, const Actor* shooter);
    void soundWallBlow(float dt);
    enum class SpeechChannel : uint8_t { Hero, Foe, Ally, Titan, Count };
    struct Speech {
        mm::Mixer::Handle voice = 0;
        int speaker = 0;
        std::string words;
        float age = 0, seconds = 0;
    };
    struct BattleSpeech {
        float engageRest = 0, hurtRest = 0, spreeRest = 0, sinceKill = 0, answerIn = 0;
        HeroMoment answer = HeroMoment::Titan;
        int kills = 0;
        TitanMoment titan;
    };
    void soundTitanEvents(const TitanMoment& now);
    bool castSpeaks(SpeechChannel channel, const Actor& speaker, const std::string& id, float chance);
    bool foeCallsAbility(const Actor& foe, const EnemyDef& def, int ability);
    bool foeTaunts(const Actor& foe);
    const Actor* comradeOf(const Actor& fallen) const;
    void speakOfDeath(const Actor& fallen, const Actor* killer);
    bool heroRemarks(const Actor& hero, HeroMoment moment, float chance);
    void heroHurt(const Actor& hero);
    void heroDodged(const Actor& hero);
    void defendersSpeak();
    TitanMoment titanMoment(const DistrictDef& def) const;
    void titanSpeaks(const DistrictDef& def, const TitanWords& words);
    void updateBattleSpeech(float dt);
    void updateBossSpeech(float dt);
    const Actor* bossNearby() const;
    int fallenHeroes() const;
    void bossSpeaks(const Actor& boss, const TitanWords& words);
    bool heroTeases(const Actor& hero);
    void drawTitanSpeech(const hud::Kit& K, int w, int h) const;
    void loadVoices();
    bool shoutFor(const Actor& hero, int skill);
    bool shout(const Actor& hero, const std::string& line, float chance, Urgency urgency);
    bool shoutAtStrike(const Actor& hero, const CombatEvent& e);
    void shoutAfterParry(const Actor& hero);
    void shoutAtFlourish(const CombatEvent& e);
    void breakOffSpeech(int hero);
    void updateSpeech(float dt);
    void speakInTown();
    VoiceLibrary voices_;
    SpeechFloor speechFloor_;
    std::array<Speech, size_t(SpeechChannel::Count)> speech_;
    BattleSpeech battleSpeech_;
    TitanSpeech titanSpeech_;
    BossSpeech bossSpeech_;
    mm::MusicPlayer music_;
    MusicDirector musicDirector_;
    int musicPlaying_ = mm::MusicPlayer::SILENCE;
    std::unique_ptr<mm::SoundBank> sounds_;
    mm::Mixer mixer_;
    std::unique_ptr<mm::AudioDevice> audioDevice_;
    struct AudioTrack {  // per-actor state of the previous step (edges: footfalls, jump, land, dodge)
        int id = 0;
        float phase = 0, fall = 0;
        bool airborne = false;
        Action action = Action::None;
        int ability = -1;
    };
    std::vector<AudioTrack> audioTrack_;
    std::vector<AudioTrack> audioTrackScratch_;
    std::vector<int> staffHitByScratch_;
    std::vector<int> doorScratch_;
    bool muted_ = false;
    float volumeShown_ = 0;  // volumeShown_: seconds left of the volume HUD hint
    float artStyleShown_ = 0;
    void updateAmbience(float dt);           // beds, reverb, vent loops, scattered accents
    mm::BedFader beds_;
    std::array<mm::Mixer::Handle, mm::BEDS> bedVoice_{};
    std::array<float, mm::BEDS> bedGainSent_{};
    bool bedsSnapped_ = false;
    mm::ReverbSetting reverbSent_{-1, -1, -1};
    mm::LoopPool ventPool_;
    std::array<std::vector<mm::Vec3>, 2> ventPos_;  // [0] open world (city steam, lift head), [1] Undercity
    std::array<std::vector<float>, 2> ventGain_;
    bool ventsBuilt_ = false;
    std::array<float, 4> accentTimer_{};  // seconds to the next clank / drip / groan / distant clank
    TelegraphWatch telegraphWatch_;
    std::vector<std::pair<int, float>> healGate_;  // target id, seconds until its next heal chime
    int audioSkillPressed_ = -1;  // skill slot the player pressed this frame (UI: click or "not ready")
    int audioFocus_ = 0;          // the HUD's focus enemy (UI: target switch tick)
    float targetTickGate_ = 0;
    bool audioPanel_ = false;     // group panel state last frame
    // ---- /AUDIO
};

}  // namespace game
