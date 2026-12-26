#pragma once
#include <array>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/render/renderer.hpp"
#include "game/civilian_view.hpp"
#include "game/content/ally_defs.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

namespace hud {
struct Kit;
}

/** Pictures of the defenders: dressed townsfolk bodies with hand-modelled gear, and the two machines with their own rigs. */
class AllyView {
public:
    static constexpr int LODS = 3;

    /** Before CivilianKit::upload() and MeshPool::upload(): cloth takes its skinning from the dressed bodies. */
    void load(const AllyCatalog& catalog, CivilianKit* civilians, mm::MeshPool& pool);
    void hear(const WorldSim& sim, float dt);
    void draw(const WorldSim& sim, const CivilianKit& civilians, const mm::Camera& camera, const CharacterLodPolicy& policy, float pixelScale, std::vector<mm::Mat4>& bones,
              std::vector<mm::DynamicInstance>& out);
    /** One force side by side in front of `at`, for the studio. */
    void drawLineup(const AllyForce& force, const CivilianKit& civilians, const Ground& ground, mm::Vec3 at, float time, bool casting, std::vector<mm::Mat4>& bones, std::vector<mm::DynamicInstance>& out);
    void drawLabels(const WorldSim& sim, const mm::Camera& camera, const hud::Kit& K) const;
    void forget() { figures_.clear(), barks_.clear(); }
    int64_t triangles() const { return triangles_; }

private:
    using Slots = std::array<mm::MeshHandle, SLOT_COUNT>;
    struct Piece {
        std::array<Slots, LODS> lods{};
        int bone = -1;
        AllyHold hold = AllyHold::Worn;
        std::string place;
    };
    struct Leg {
        mm::Vec3 planted, from, to;
        float step = 1;
        bool known = false;
    };
    struct Figure {
        CivilianOutfit outfit;
        bool dressed = false;
        int lod = 0;
        float follow = 0;
        float spin = 0;
        std::array<Leg, 4> legs;
    };
    struct Bark {
        int ally = 0;
        std::string text;
        float age = 0;
    };

    void drawFigure(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const CivilianKit& civilians, const Ground& ground, std::vector<mm::Mat4>& bones,
                    std::vector<mm::DynamicInstance>& out);
    void drawHumanoid(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const CivilianKit& civilians, const Ground& ground, std::vector<mm::Mat4>& bones,
                      std::vector<mm::DynamicInstance>& out);
    void drawFloater(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, std::vector<mm::DynamicInstance>& out);
    void drawCrawler(const AllyUnit& unit, int index, const CharacterState& state, Figure& figure, const Ground& ground, std::vector<mm::DynamicInstance>& out);
    void place(const Piece& piece, int force, const mm::Mat4& model, int lod, int boneBase, std::vector<mm::DynamicInstance>& out);

    std::vector<std::vector<Piece>> gear_;
    std::vector<std::array<SlotMaterial, SLOT_COUNT>> palettes_;
    std::unordered_map<int, Figure> figures_;
    std::vector<Bark> barks_;
    float dt_ = 0;
    int64_t triangles_ = 0;
};

}  // namespace game
