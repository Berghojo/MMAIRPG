#pragma once
#include <unordered_map>
#include <vector>

#include "engine/render/mesh.hpp"
#include "game/content/civil_model.hpp"

namespace game {

/** Skin and clothes of a dressed figure in the bind pose, asked by gear that has to bend along with them. */
class GearFitting {
public:
    GearFitting(const CivilShapeModel& shape, const CivilianLook& look);

    bool empty() const { return places_.empty(); }
    /** Gives every vertex of a piece in bind-pose space the blended influences of the cloth or skin nearest to it. Cloth
     *  that hangs free wants a wide blend, or it creases along each leg; behind a coat or skirt it has to
     *  move exactly as that does, so there it takes the narrower of the two. */
    void fit(mm::MeshData& piece, float blendMetres, float overSkirtMetres) const;

private:
    void add(const CivilLods& lods, bool garment);
    mm::SkinInfluence influenceAt(mm::Vec3 at, float blendMetres) const;

    std::vector<mm::Vec3> places_;
    bool skirted_ = false;
    std::vector<mm::SkinInfluence> influences_;
    std::unordered_map<uint64_t, std::vector<uint32_t>> cells_;
};

}  // namespace game
