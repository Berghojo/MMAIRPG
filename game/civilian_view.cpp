#include "game/civilian_view.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "game/content/materials.hpp"

namespace game {
using namespace mm;

namespace {

constexpr Vec3 DUST{0.42f, 0.35f, 0.26f};
constexpr float DUST_COVER = 0.6f, DUST_ROUGHENS = 0.22f;
constexpr float GIRTH_SLIM = 0.95f, GIRTH_RANGE = 0.12f;
constexpr Vec3 IRON{0.36f, 0.34f, 0.32f}, BRASS{0.66f, 0.5f, 0.24f}, LANTERN_LIGHT{1.0f, 0.68f, 0.32f};
constexpr float LANTERN_GLOW = 3.6f;

struct SurfaceLook {
    int type;
    float roughness, metallic;
    int relief;
    float reliefMetres, reliefDepth;
};

SurfaceLook surfaceLook(CivilSurface s) {
    switch (s) {
        case CivilSurface::Linen: return {1, 0.82f, 0.0f, CM_CANVAS, 0.07f, 0.45f};
        case CivilSurface::Wool: return {1, 0.9f, 0.0f, CM_TWILL, 0.09f, 0.7f};
        case CivilSurface::Canvas: return {1, 0.8f, 0.0f, CM_CANVAS, 0.11f, 0.85f};
        case CivilSurface::Metal: return {2, 0.34f, 1.0f, CM_HAMMERED, 0.22f, 0.7f};
        case CivilSurface::Glow: return {0, 0.3f, 0.0f, -1, 1.0f, 0.0f};
        default: return {3, 0.5f, 0.0f, CM_LEATHER, 0.1f, 0.7f};
    }
}

Vec3 dusted(Vec3 colour, float dirt) { return colour + (srgb(DUST) - colour) * (dirt * DUST_COVER); }

std::array<Vec3, 6> roleColours(const GarmentVariant& v, float dirt) {
    std::array<Vec3, 6> out{srgb(v.primary), srgb(v.accent), srgb(v.strap), srgb(IRON), srgb(BRASS), srgb(LANTERN_LIGHT)};
    for (size_t i = 0; i + 1 < out.size(); ++i) out[i] = dusted(out[i], dirt);
    return out;
}

}  // namespace

CivilianKit::~CivilianKit() {
    if (builder_.joinable()) builder_.join();
}

void CivilianKit::startBuild() {
    if (started_) return;
    started_ = true;
    builder_ = std::thread([this] {
        const auto t0 = std::chrono::steady_clock::now();
        const CivilCatalog& catalog = civilCatalog();
        JobSystem pool(std::max(2u, std::thread::hardware_concurrency()));
        pool.parallelFor(CIVIL_SHAPES, 1, [&](int begin, int end) {
            for (int i = begin; i < end; ++i) built_[size_t(i)] = buildCivilShape(catalog, Species(i / 2), i % 2 ? Sex::Female : Sex::Male);
        });
        buildMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    });
}

CivilianKit::Lods CivilianKit::upload(MeshPool& pool, const CivilLods& lods) {
    Lods out;
    for (size_t lod = 0; lod < CHARACTER_LODS; ++lod)
        for (const CivilMesh& m : lods[lod]) {
            out[lod].push_back({m.surface, m.slot, pool.add(m.mesh), m.start});
            ++meshes_;
        }
    return out;
}

std::vector<CivilianKit::Lods> CivilianKit::upload(MeshPool& pool, const std::vector<CivilLods>& all) {
    std::vector<Lods> out;
    out.reserve(all.size());
    for (const CivilLods& lods : all) out.push_back(upload(pool, lods));
    return out;
}

const CivilShapeModel& CivilianKit::built(const CivilianLook& look) {
    startBuild();
    if (builder_.joinable()) builder_.join();
    return built_[size_t(civilShapeIndex(look.identity.species, look.identity.sex))];
}

void CivilianKit::upload(MeshPool& pool) {
    startBuild();
    const auto t0 = std::chrono::steady_clock::now();
    if (builder_.joinable()) builder_.join();
    const size_t before = pool.bytes();
    for (size_t i = 0; i < shapes_.size(); ++i) {
        CivilShapeModel& from = built_[i];
        Shape& to = shapes_[i];
        if (!from.built()) continue;
        to.skel = std::move(from.skel);
        to.inverseBind = std::move(from.inverseBind);
        to.faceRigs = std::move(from.faceRigs);
        to.body = upload(pool, from.body);
        to.heads = upload(pool, from.heads);
        to.stubbledHeads = upload(pool, from.stubbledHeads);
        to.hair = upload(pool, from.hair);
        to.hatHair = upload(pool, from.hatHair);
        to.beards = upload(pool, from.beards);
        to.garments = upload(pool, from.garments);
        from = {};
    }
    bytes_ = pool.bytes() - before;
    ready_ = std::all_of(shapes_.begin(), shapes_.end(), [](const Shape& s) { return !s.skel.bones().empty(); });
    std::printf("Zivilisten: %zu Teilnetze, %.0f MB, gebaut in %.0f ms (parallel, %.0f ms gewartet)\n", meshes_,
                double(bytes_) / 1048576.0, buildMs_,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
}

CivilianOutfit CivilianKit::dress(const CivilianLook& look) const {
    const CivilCatalog& catalog = civilCatalog();
    CivilianOutfit out;
    out.look = look;
    const Appearance appearance = civilianAppearance(look, catalog);
    out.slots = slotMaterials(appearance);
    out.slots[SKIN].hideTop = (look.clothing.hiddenRegions & REGION_TORSO) != 0;
    out.slots[SKIN].hideShorts = (look.clothing.hiddenRegions & REGION_HIPS) != 0;
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) out.assembly[size_t(lod)] = assembleCivilian(catalog, look, lod);
    for (size_t layer = 0; layer < CIVIL_LAYERS; ++layer) {
        const CivilGarment& piece = look.clothing.drawn[layer];
        const ClothingDefinition* g = catalog.garment(piece.garment);
        if (g && piece.variant < g->variants.size()) out.colours[layer] = roleColours(g->variants[piece.variant], look.dirt);
    }
    out.height = appearance.heightScale();
    out.girth = GIRTH_SLIM + GIRTH_RANGE * float(look.identity.weight) / 255.0f;
    return out;
}

const Skeleton& CivilianKit::skeleton(const CivilianLook& look) const { return shapeOf(look).skel; }
const std::vector<Mat4>& CivilianKit::inverseBind(const CivilianLook& look) const { return shapeOf(look).inverseBind; }

const FaceRig& CivilianKit::faceRig(const CivilianLook& look) const {
    static const FaceRig none;
    const Shape& shape = shapeOf(look);
    const int head = civilHeadIndex(look.identity);
    return head >= 0 && head < int(shape.faceRigs.size()) ? shape.faceRigs[size_t(head)] : none;
}

const CivilianKit::Lods* CivilianKit::piecesOf(const Shape& shape, const CivilPiece& piece) {
    const std::vector<Lods>* all = nullptr;
    switch (piece.kind) {
        case CivilPieceKind::Body: return &shape.body;
        case CivilPieceKind::Head: all = piece.variant && !shape.stubbledHeads.empty() ? &shape.stubbledHeads : &shape.heads; break;
        case CivilPieceKind::Hair: all = piece.variant ? &shape.hatHair : &shape.hair; break;
        case CivilPieceKind::Beard: all = &shape.beards; break;
        case CivilPieceKind::Garment: all = &shape.garments; break;
    }
    return piece.index >= 0 && piece.index < int(all->size()) ? &(*all)[size_t(piece.index)] : nullptr;
}

int64_t CivilianKit::append(const CivilianOutfit& outfit, const CivilianDraw& draw, std::vector<DynamicInstance>& out) const {
    const Shape& shape = shapeOf(outfit.look);
    const size_t lod = size_t(draw.lod), shadowLod = std::min(lod + 1, size_t(CHARACTER_LODS - 1));
    const CivilAssembly& assembly = outfit.assembly[lod];
    int64_t triangles = 0;
    std::array<IndexRange, CIVIL_RANGES> ranges;
    for (int p = 0; p < assembly.count; ++p) {
        const CivilPiece& piece = assembly.pieces[size_t(p)];
        const Lods* lods = piecesOf(shape, piece);
        if (!lods) continue;
        const std::vector<Part>& parts = (*lods)[lod];
        const CivilLayer layer = CivilLayer(piece.layer);
        const bool castsShadow = piece.kind != CivilPieceKind::Garment || layer == CivilLayer::Legs || layer == CivilLayer::Jacket;
        for (size_t k = 0; k < parts.size(); ++k) {
            const Part& part = parts[k];
            DynamicInstance d;
            d.boneBase = draw.boneBase;
            d.seed = draw.seed;
            d.standing = Standing::Calm;
            if (part.surface == CivilSurface::Character) {
                const SlotMaterial& s = outfit.slots[size_t(part.slot)];
                d.albedo = s.albedo, d.roughness = s.rough, d.metallic = s.metal, d.emissive = s.emissive, d.material = s.type;
                d.detailLayer = s.detailLayer, d.hideTop = s.hideTop, d.hideShorts = s.hideShorts, d.muscleRelief = s.muscleRelief;
                d.brows = s.brows, d.browColour = s.browColour, d.lips = s.lips, d.lipColour = s.lipColour;
                d.surfaceLayer = s.relief, d.surfaceScale = s.reliefScale, d.surfaceDepth = s.reliefDepth;
                d.pieceColours = s.piece, d.pieceMask = s.pieceMask;
            } else {
                const SurfaceLook look = surfaceLook(part.surface);
                const std::array<Vec3, 6>& colours = outfit.colours[size_t(piece.layer)];
                d.albedo = colours[0];
                d.pieceColours = colours;
                d.pieceMask = 0x3f;
                d.material = look.type;
                d.roughness = std::min(look.roughness + DUST_ROUGHENS * outfit.look.dirt, 1.0f);
                d.metallic = look.metallic * (1.0f - 0.5f * outfit.look.dirt);
                d.emissive = part.surface == CivilSurface::Glow ? LANTERN_GLOW : 0.0f;
                d.surfaceLayer = look.relief;
                d.surfaceScale = 1.0f / look.reliefMetres;
                d.surfaceDepth = look.reliefDepth;
            }
            const std::vector<Part>& shadowParts = (*lods)[shadowLod];
            const MeshHandle shadow = k < shadowParts.size() && shadowParts[k].surface == part.surface && shadowParts[k].slot == part.slot
                                          ? shadowParts[k].mesh
                                          : MeshHandle{};
            const int count = visibleRanges(part.start, piece.omit, ranges);
            for (int r = 0; r < count; ++r) {
                d.mesh = part.mesh;
                d.mesh.firstIndex += ranges[size_t(r)].first;
                d.mesh.indexCount = ranges[size_t(r)].count;
                d.shadowMesh = shadow;
                d.castsShadow = castsShadow && r == 0;
                out.push_back(d);
                triangles += d.mesh.indexCount / 3;
            }
        }
    }
    return triangles;
}

int64_t CivilianKit::preview(const CivilianLook& look, const Pose& pose, const Mat4& root, int lod, std::vector<Mat4>& bones,
                             std::vector<DynamicInstance>& out) const {
    if (!ready_) return 0;
    const CivilianOutfit outfit = dress(look);
    const Skeleton& skel = skeleton(look);
    const std::vector<Mat4>& inverse = inverseBind(look);
    std::vector<Mat4> world;
    const Mat4 scaled = root * Mat4::scale({outfit.height * outfit.girth, outfit.height, outfit.height * outfit.girth});
    computeWorld(skel, pose, scaled, world);
    const int base = int(bones.size());
    for (size_t b = 0; b < world.size(); ++b) bones.push_back(world[b] * inverse[b]);
    const FaceRig& face = faceRig(look);
    if (face.active()) appendFaceBones(face, FacePose{}, bones[size_t(base + face.headBone)], bones);
    return append(outfit, {base, lod, 0.0f}, out);
}

}  // namespace game
