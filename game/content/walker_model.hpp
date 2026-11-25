#pragma once
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/mesh.hpp"
#include "game/sim/walker.hpp"

namespace game {

enum class WalkerPart : int {
    BodyIron,
    BodyCopper,
    BodyBrass,
    Lamp,
    ThighIron,
    ThighBrass,
    ShinIron,
    ShinBrass,
    Foot,
    FootBrass,
    PistonHousing,
    PistonRod,
    Count
};
constexpr int WALKER_PARTS = int(WalkerPart::Count);

struct WalkerSurface {
    mm::Vec3 albedo;
    float roughness = 0.5f;
    float metallic = 1;
    float emissive = 0;
    int material = 2;
    float seed = 1;
};

struct WalkerPlacement {
    WalkerPart part;
    mm::Mat4 model;
};

std::vector<mm::MeshData> buildWalkerModel();
WalkerSurface walkerSurface(WalkerPart part);
void walkerPlacements(const WalkerPose& pose, std::vector<WalkerPlacement>& out);

}  // namespace game
