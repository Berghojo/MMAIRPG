#pragma once
#include <array>
#include <thread>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/core/jobs.hpp"
#include "engine/render/renderer.hpp"
#include "game/content/civil_model.hpp"

namespace game {

struct CivilianOutfit {
    CivilianLook look;
    std::array<SlotMaterial, SLOT_COUNT> slots{};
    std::array<CivilAssembly, CHARACTER_LODS> assembly{};
    std::array<std::array<mm::Vec3, 6>, CIVIL_LAYERS> colours{};
    float height = 1, girth = 1;
};

struct CivilianDraw {
    int boneBase = 0;
    int lod = 0;
    float seed = 0;
};

class CivilianKit {
public:
    ~CivilianKit();

    void startBuild();
    void upload(mm::MeshPool& meshes);
    /** Waits for the build; empty again after upload(). */
    const CivilShapeModel& built(const CivilianLook& look);
    bool ready() const { return ready_; }

    CivilianOutfit dress(const CivilianLook& look) const;
    const mm::Skeleton& skeleton(const CivilianLook& look) const;
    const std::vector<mm::Mat4>& inverseBind(const CivilianLook& look) const;
    const FaceRig& faceRig(const CivilianLook& look) const;
    int64_t append(const CivilianOutfit& outfit, const CivilianDraw& draw, std::vector<mm::DynamicInstance>& out) const;
    int64_t preview(const CivilianLook& look, const mm::Pose& pose, const mm::Mat4& root, int lod, std::vector<mm::Mat4>& bones,
                    std::vector<mm::DynamicInstance>& out) const;

    double buildMs() const { return buildMs_; }
    size_t bytes() const { return bytes_; }
    size_t meshes() const { return meshes_; }

private:
    struct Part {
        CivilSurface surface = CivilSurface::Character;
        int slot = SKIN;
        mm::MeshHandle mesh;
        std::array<uint32_t, CIVIL_RANGES + 1> start{};
    };
    using Lods = std::array<std::vector<Part>, CHARACTER_LODS>;
    struct Shape {
        mm::Skeleton skel;
        std::vector<mm::Mat4> inverseBind;
        std::vector<FaceRig> faceRigs;
        Lods body;
        std::vector<Lods> heads, stubbledHeads, hair, hatHair, beards, garments;
    };

    const Shape& shapeOf(const CivilianLook& look) const {
        return shapes_[size_t(civilShapeIndex(look.identity.species, look.identity.sex))];
    }
    static const Lods* piecesOf(const Shape& shape, const CivilPiece& piece);
    Lods upload(mm::MeshPool& pool, const CivilLods& lods);
    std::vector<Lods> upload(mm::MeshPool& pool, const std::vector<CivilLods>& all);

    std::array<CivilShapeModel, CIVIL_SHAPES> built_;
    std::array<Shape, CIVIL_SHAPES> shapes_;
    std::thread builder_;
    double buildMs_ = 0;
    size_t bytes_ = 0, meshes_ = 0;
    bool started_ = false, ready_ = false;
};

}  // namespace game
