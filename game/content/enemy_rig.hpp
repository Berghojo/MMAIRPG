#pragma once
#include <array>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/render/glb_loader.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/sim/character.hpp"

namespace game {

struct EnemyRig {
    enum class Cloth : uint8_t { None, Leg, CoatFront, CoatBack, CoatLeft, CoatRight, Tail, Sack, Dangle, HandLamp, HandHeld, WingLeft, WingRight, OrbitX, OrbitY, OrbitZ, Float };
    struct Joint {
        std::string name;
        int parent = -1;
        int animated = -1;
        mm::Vec3 offset;
        mm::Mat4 inverseBind, bind;
        Cloth cloth = Cloth::None;
        int link = 0;
    };
    std::vector<Joint> joints;
    struct Leg {
        int hip = -1, knee = -1, foot = -1;
        float beat = 0;
    };
    std::array<int, 2> foot{-1, -1}, knee{-1, -1};
    std::vector<Leg> legs;
    int core = -1;

    bool valid() const { return !joints.empty(); }
    int find(const std::string& name) const;
};

EnemyRig buildEnemyRig(const mm::GlbSkin& skin);
void poseEnemy(const EnemyRig& rig, const EnemyDef& def, const CharacterState& state, const mm::Pose& pose, const mm::Mat4& root,
               std::vector<mm::Mat4>& world);

}  // namespace game
