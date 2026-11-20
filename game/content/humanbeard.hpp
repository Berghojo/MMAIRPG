#pragma once
#include <cstdint>

#include "engine/core/math.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct HumanBody;

class FacialHairGrowth {
public:
    FacialHairGrowth(const HumanBody& hb, FacialHair kind, int headBone);
    
    float density(mm::Vec3 bindPoint) const;
    
    float thickness(mm::Vec3 bindPoint) const;
    
    float maxThickness() const;
    FacialHair kind() const { return kind_; }

private:
    mm::Vec3 headLocal(mm::Vec3 bindPoint) const;
    const HumanBody& hb_;
    FacialHair kind_;
    mm::Mat4 toHead_;
};

void beardShadow(const HumanBody& hb, FacialHair kind, int headBone, mm::MeshData& body);

}  // namespace game
