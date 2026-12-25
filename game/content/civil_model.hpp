#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/characters.hpp"
#include "game/content/civil_defs.hpp"
#include "game/content/npc_appearance.hpp"

namespace game {

constexpr int CIVIL_REGIONS = 8;
constexpr int CIVIL_RANGES = CIVIL_REGIONS + 1;
constexpr std::array<uint8_t, CIVIL_RANGES> CIVIL_RANGE_BITS{0, REGION_HANDS, REGION_FOREARMS, REGION_UPPER_ARMS, REGION_TORSO,
                                                             REGION_HIPS, REGION_THIGHS, REGION_SHINS, REGION_FEET};

enum class CivilSurface : uint8_t { Character, Linen, Wool, Canvas, Leather, Metal, Glow };

struct CivilMesh {
    CivilSurface surface = CivilSurface::Character;
    int slot = SKIN;
    mm::MeshData mesh;
    std::array<uint32_t, CIVIL_RANGES + 1> start{};
};

using CivilLods = std::array<std::vector<CivilMesh>, CHARACTER_LODS>;

struct IndexRange {
    uint32_t first = 0, count = 0;
};
int visibleRanges(const std::array<uint32_t, CIVIL_RANGES + 1>& start, uint8_t omit, std::array<IndexRange, CIVIL_RANGES>& out);

struct CivilShapeModel {
    Species species = Species::Human;
    Sex sex = Sex::Female;
    mm::Skeleton skel;
    std::vector<mm::Mat4> inverseBind;
    CivilLods body;
    std::vector<CivilLods> heads, stubbledHeads;
    std::vector<FaceRig> faceRigs;
    std::vector<CivilLods> hair, hatHair;
    std::vector<CivilLods> beards;
    std::vector<CivilLods> garments;
    bool built() const { return !skel.bones().empty(); }
};

constexpr int CIVIL_SHAPES = CIVIL_SPECIES * 2;
constexpr int civilShapeIndex(Species s, Sex sex) { return int(s) * 2 + int(sex == Sex::Female); }

CivilShapeModel buildCivilShape(const CivilCatalog& catalog, Species species, Sex sex);
size_t civilTriangles(const CivilLods& lods, int lod);

enum class CivilPieceKind : uint8_t { Body, Head, Hair, Beard, Garment };

struct CivilPiece {
    CivilPieceKind kind = CivilPieceKind::Body;
    int index = 0;
    int layer = 0;
    bool variant = false;
    uint8_t omit = 0;
};

constexpr int CIVIL_MAX_PIECES = CIVIL_LAYERS + 4;
struct CivilAssembly {
    std::array<CivilPiece, CIVIL_MAX_PIECES> pieces{};
    int count = 0;
    void add(const CivilPiece& p) { pieces[size_t(count++)] = p; }
};

CivilAssembly assembleCivilian(const CivilCatalog& catalog, const CivilianLook& look, int lod);
int civilHeadIndex(const CivilianIdentity& identity);

}  // namespace game
