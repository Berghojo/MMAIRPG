#pragma once
#include <array>
#include <thread>
#include <optional>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/core/jobs.hpp"
#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/renderer.hpp"
#include "game/civilian_view.hpp"
#include "game/content/maps.hpp"
#include "game/content/model_cache.hpp"
#include "game/pbr_assets.hpp"
#include "game/sim/npc.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {

struct CrowdVoice {
    Sex sex = Sex::Female;
    Species species = Species::Human;
    bool elder = false;
};

class Crowd {
public:
    Crowd(mm::JobSystem& jobs, CivilianKit& civilians, const CharacterLodPolicy& policy = {});
    ~Crowd();

    /** Starts building every role's model variants on a background thread (once); call early. */
    void startBuild();
    /** Waits for the build and adds the meshes to the pool (before MeshPool::upload: the pool is static). */
    void upload(mm::MeshPool& meshes);
    bool ready() const { return !models_.empty(); }
    /** Looks of NPCs spawned since the last call (no-op until ready()). */
    void prepare(const NpcSim& sim);
    void restart(MapId district);
    void setConditions(WorldPhase phase, CivilEnvironment environment);
    std::optional<CrowdVoice> voiceOf(const NpcSim& sim, int npc) const;
    /** Collects the barks of the last sim update and ages the shown ones. */
    void update(const NpcSim& sim, float dt);

    struct Stats {
        int drawn = 0, evaluated = 0, frozen = 0, culled = 0, instances = 0;
        std::array<int, CharacterModel::LODS> perLod{};
        int64_t triangles = 0;
        double ms = 0;
    };
    void draw(const NpcSim& sim, WorldSim& world, const mm::Camera& cam, float pixelScale, std::vector<mm::Mat4>& bones,
              std::vector<mm::DynamicInstance>& out, mm::MeshHandle crate);
    void drawPbr(const NpcSim& sim, WorldSim& world, const mm::Camera& cam, float pixelScale, std::vector<mm::Mat4>& bones,
                 std::vector<mm::PbrDrawItem>& out, const PbrAssetBank& bank);
    /** Speech lines over the speakers' heads (call inside the HUD's sprite batch). */
    void drawBarks(const NpcSim& sim, const mm::Camera& cam, const hud::Kit& K) const;  // speech bubbles over the speakers
    const Stats& stats() const { return stats_; }
    /** Right hands of the townsfolk who hammer something together, as drawn last. */
    const std::vector<mm::Mat4>& hammerHands() const { return hammerHands_; }
    /** CPU time of the NPC sim tick (measured by the caller) and of draw(), smoothed like the profiler. */
    void noteSimMs(double ms) { simMs_ = simMs_ * 0.9 + ms * 0.1; }
    double simMs() const { return simMs_; }
    double drawMs() const { return drawMs_; }
    double buildMs() const { return cache_.buildMs(); }
    size_t models() const { return cache_.size(); }

    // animation LOD (metres from the camera)
    float fullRate = 20, halfRate = 50, maxDistance = 130;

private:
    using Look = std::array<SlotMaterial, SLOT_COUNT>;
    struct Part {
        int bone;
        std::array<mm::MeshHandle, CharacterModel::LODS> mesh{};
        mm::Mat4 local;
        int slot;
    };
    struct Model {
        std::array<std::array<mm::MeshHandle, SLOT_COUNT>, CharacterModel::LODS> slots{};
        std::vector<Part> rigid;
        mm::Skeleton skel;
        std::vector<mm::Mat4> inverseBind;
        FaceRig face;
        float height = 1;
    };
    CharacterLodPolicy policy_;
    struct View {
        bool civilian = false;
        CivilianOutfit outfit{};
        int model = -1;
        Look look{};
        Appearance appearance{};
        ClassId cls = ClassId::Schuetze;
        Sex sex = Sex::Male;
        float scale = 1;
        uint8_t weapon = 0;
        Species species = Species::Human;
        uint8_t offhand = 0;
        std::vector<mm::Mat4> local;
        std::vector<mm::Mat4> bonesLocal;
        int evaluatedFrame = -1000;
        int lod = -1;
    };
    struct Draw {
        int npc;
        mm::Vec3 pos;
        mm::Mat4 root;
        int boneBase;
        bool evaluate;
        int lod;
    };
    static constexpr float SPEAKING_SHARE = 0.7f;
    bool isSpeaking(int npc) const;
    struct Shown {
        int npc;
        std::string text;
        float age, duration;
    };

    CivilianLook civilianLook(const Npc& n) const;
    const mm::Skeleton& skeletonOf(const View& v) const;
    const std::vector<mm::Mat4>& inverseBindOf(const View& v) const;
    const FaceRig& faceOf(const View& v) const;
    void dressCivilian(View& v, const Npc& n) const;

    CivilianKit& civilians_;
    mm::JobSystem& jobs_;
    ModelCache cache_;  // written by builder_ until built_
    std::thread builder_;
    bool started_ = false;
    std::vector<Model> models_;
    std::vector<View> views_;
    std::vector<Draw> draws_;
    std::vector<mm::Mat4> hammerHands_;
    std::vector<mm::Mat4> guardBoneScratch_;
    std::vector<Shown> shown_;
    Stats stats_;
    MapId district_ = MapId::Innenstadt;
    WorldPhase phase_ = WorldPhase::Normal;
    CivilEnvironment environment_;
    bool redress_ = false;
    int frame_ = 0;
    float time_ = 0;
    double simMs_ = 0, drawMs_ = 0;
};

}  // namespace game
