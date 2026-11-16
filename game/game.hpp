#pragma once
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/platform/window.hpp"
#include "engine/render/renderer.hpp"
#include "engine/render/texture_stream.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/content/characters.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

struct GameOptions {
    uint32_t seed = 1337;
    std::string name = "Held";
    bool profile = false;
    /** Directory with the textures baked by mm_texbake; empty or missing -> generated at runtime. */
    std::string assetDir;
    /** VRAM budget of the material textures in MiB (largest mips are dropped until it fits); -1 = from the preset. */
    int textureBudgetMB = -1;
    mm::Quality quality = mm::Quality::High;
};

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
    void setHud(bool visible) { hudVisible_ = visible; }
    void showProfiler(bool on) { profiler_ = on; }
    /** Headless demo: an enemy is placed in front of the player and attacks are triggered. */
    void debugCombat(bool on) { debugCombat_ = on; }
    /** Character line-up at the player (camera via setCamera): -1 = off, Archetype::Count = all, else one. */
    void showcase(int which) { showcase_ = which; }
    /** Headless demo: start a dungeon run; `atBoss` skips the trash and places the party in the arena. */
    void startDungeon(bool atBoss);
    mm::Renderer& renderer() { return *renderer_; }
    WorldSim& sim() { return *sim_; }
    std::string profileReport() const;
    /** Uploads every streamed texture level now (headless screenshots want final resolution). */
    void finishTextureStreaming();
    /** Scanned city materials (game::CityLayer order, see TextureSet docs in assets/textures/README.md); empty
     *  (layers == 0) when the opt-in scan set was not fetched. */
    const mm::MaterialArrays& cityMaterials() const { return cityTex_; }

private:
    struct Part {
        int bone;
        mm::MeshHandle mesh;
        mm::Mat4 local;
        int slot;  // material slot
    };
    /** GPU handles of one archetype: skinned slot meshes per LOD + rigidly attached parts. */
    struct Model {
        std::array<std::array<mm::MeshHandle, SLOT_COUNT>, CharacterModel::LODS> slots{};
        std::vector<Part> rigid;
        mm::Skeleton skel;                  // the archetype's fitted humanoid skeleton
        std::vector<mm::Mat4> inverseBind;
    };
    /** Materials of an archetype's slots (see CharSlot). */
    using Look = std::array<SlotMaterial, SLOT_COUNT>;
    void buildCharacterModels();
    void addCharacter(const Actor& a, const Look& look);
    void updateCamera(float dt);
    void spawnEffects();
    void drawHud(int w, int h);
    void drawInstanceHud(float s, int w, int h);
    void addDungeon(const mm::Vec3& cam);
    void addProp(mm::MeshHandle mesh, mm::Vec3 pos, mm::Vec3 size, float yaw, mm::Vec3 albedo, int type, float emissive = 0,
                 float seed = 0, float rough = 0.85f, float metal = 0, int relief = -1, float reliefTile = 0.1f);
    const Look& lookOf(const Actor& a) const { return looks_[size_t(archetypeOf(a))]; }
    static Archetype archetypeOf(const Actor& a);

    mm::Window& window_;
    GameOptions opts_;
    mm::JobSystem jobs_;
    mm::Heightfield hf_;
    std::unique_ptr<mm::MeshPool> meshes_;
    // ---- HIRES: streamed material textures
    struct LoadedTextures {
        mm::MaterialArrays terrain, vegetation, characters;
        mm::GpuTexture skin, skinNormal;
        int skinLayers = 0, skinNormalLayers = 0;
    };
    LoadedTextures loadTextures(const mm::RenderSettings& preset);
    std::unique_ptr<mm::TextureStreamer> streamer_;
    mm::MaterialArrays cityTex_;
    std::chrono::steady_clock::time_point startTime_;
    bool firstFrameLogged_ = false, residencyLogged_ = false;
    // ---- HIRES end
    std::unique_ptr<mm::Renderer> renderer_;
    std::unique_ptr<WorldSim> sim_;
    std::unique_ptr<mm::SpriteBatch> batch_;
    std::unique_ptr<mm::Texture> white_;
    mm::PixelFont font_;
    mm::Camera camera_;
    mm::Camera2D ui_;
    mm::Environment env_;
    std::array<Model, size_t(Archetype::Count)> models_;
    std::array<Look, size_t(Archetype::Count)> looks_;
    std::array<float, size_t(Archetype::Count)> heights_;  // Appearance::heightScale() per archetype
    DungeonLayout dungeon_;
    mm::MeshHandle boxMesh_, cylMesh_, obeliskMesh_;
    std::vector<mm::DynamicInstance> dynamic_;
    std::vector<mm::Mat4> boneScratch_;
    std::vector<mm::Particle> particles_;
    struct Spark {
        mm::Vec3 pos, vel;
        float life, age, size;
        mm::Vec3 color;
        bool additive;
        float gravity;
    };
    std::vector<Spark> sparks_;
    struct FloatText {
        mm::Vec3 pos;
        std::string text;
        uint32_t color;
        float age;
    };
    std::vector<FloatText> texts_;
    mm::Rng fx_{4242};
    float camYaw_ = 0, camPitch_ = 0.25f, camDist_ = 4.6f, camDistSmooth_ = 4.6f;
    mm::Vec3 camFocus_;
    float hours_ = 9.5f, timeScale_ = 1;
    bool hudVisible_ = true, profiler_ = false;
    float fpsSmooth_ = 0;
    bool debugCombat_ = false;
    int showcase_ = -1;
    int frame_ = 0;
};

}  // namespace game
