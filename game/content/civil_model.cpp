#include "game/content/civil_model.hpp"

#include <algorithm>

#include "game/content/carved_body.hpp"
#include "game/content/carved_head.hpp"
#include "game/content/character_parts.hpp"
#include "game/content/civil_clothing.hpp"
#include "game/content/curved_skin.hpp"
#include "game/content/garment_asset.hpp"
#include "game/content/sculpt.hpp"
#include "game/sim/character.hpp"

namespace game {

using mm::MeshData;
using mm::MeshVertex;
using mm::Vec3;
using sculpt::Sculptor;

namespace {

constexpr int PROXY_LOD = CHARACTER_LODS - 1;
constexpr float COLLAR_RADIUS = 0.11f;
constexpr std::array<float, CHARACTER_LODS> BODY_ERROR{0.0f, 0.0035f, 0.012f};
constexpr std::array<size_t, CHARACTER_LODS> BODY_TARGET{0, 0, 900};
constexpr float RAT_HEADGEAR_SCALE = 1.34f;
constexpr Vec3 RAT_HEADGEAR_LIFT{0, 0.012f, 0.012f};
constexpr Vec3 AUTOMATON_HEADGEAR_LIFT{0, 0.0f, 0.016f};
constexpr uint8_t TAG_CLOTH = 1, TAG_CLOTH2 = 2, TAG_LEATHER = 3, TAG_METAL = 4, TAG_TRIM = 5, TAG_GLOW = 6;

int rangeOfRegion(uint8_t bit) {
    for (int r = 0; r < CIVIL_RANGES; ++r)
        if (CIVIL_RANGE_BITS[size_t(r)] == bit) return r;
    return 0;
}

std::vector<uint8_t> boneRanges(const mm::Skeleton& skel) {
    const HumanoidRig& rig = humanoidRig();
    std::vector<uint8_t> range(skel.size(), 0);
    auto rangeOf = [&](int bone) -> int {
        if (bone == rig.head || bone == rig.neck) return 0;
        if (bone == rig.spine || bone == rig.chest) return rangeOfRegion(REGION_TORSO);
        if (bone == rig.pelvis) return rangeOfRegion(REGION_HIPS);
        for (int s = 0; s < 2; ++s) {
            if (bone == rig.shoulder[size_t(s)]) return rangeOfRegion(REGION_TORSO);
            if (bone == rig.upperArm[size_t(s)]) return rangeOfRegion(REGION_UPPER_ARMS);
            if (bone == rig.foreArm[size_t(s)]) return rangeOfRegion(REGION_FOREARMS);
            if (bone == rig.hand[size_t(s)]) return rangeOfRegion(REGION_HANDS);
            if (bone == rig.thigh[size_t(s)]) return rangeOfRegion(REGION_THIGHS);
            if (bone == rig.shin[size_t(s)]) return rangeOfRegion(REGION_SHINS);
            if (bone == rig.foot[size_t(s)]) return rangeOfRegion(REGION_FEET);
        }
        return -1;
    };
    for (size_t b = 0; b < skel.size(); ++b) {
        int found = -1;
        for (int bone = int(b); bone >= 0 && found < 0; bone = skel.bones()[size_t(bone)].parent) found = rangeOf(bone);
        range[b] = uint8_t(std::max(found, 0));
    }
    return range;
}

struct RegionMap {
    std::vector<uint8_t> bones;
    Vec3 neck;
    float collarRadius = 0;
    float bareAnkleTop = 0;

    int vertex(const MeshData& md, uint32_t i) const {
        const mm::SkinInfluence& s = md.skin[i];
        const int range = s.bone[0] < bones.size() ? bones[s.bone[0]] : 0;
        const Vec3 p{md.vertices[i].px, md.vertices[i].py, md.vertices[i].pz};
        const bool collar = range == rangeOfRegion(REGION_TORSO) && length(p - neck) < collarRadius;
        if (range == rangeOfRegion(REGION_SHINS) && p.y < bareAnkleTop) return rangeOfRegion(REGION_FEET);
        return collar ? 0 : range;
    }
};

CivilMesh sortedByRegion(CivilSurface surface, int slot, MeshData mesh, const RegionMap* regions) {
    CivilMesh out{surface, slot, std::move(mesh), {}};
    const size_t triangles = out.mesh.indices.size() / 3;
    std::array<std::vector<uint32_t>, CIVIL_RANGES> buckets;
    for (size_t t = 0; t < triangles; ++t) {
        const uint32_t* tri = &out.mesh.indices[t * 3];
        int range = 0;
        if (regions) {
            range = CIVIL_RANGES;
            for (int k = 0; k < 3; ++k) range = std::min(range, regions->vertex(out.mesh, tri[k]));
        }
        buckets[size_t(range)].insert(buckets[size_t(range)].end(), tri, tri + 3);
    }
    out.mesh.indices.clear();
    for (int r = 0; r < CIVIL_RANGES; ++r) {
        out.start[size_t(r)] = uint32_t(out.mesh.indices.size());
        out.mesh.indices.insert(out.mesh.indices.end(), buckets[size_t(r)].begin(), buckets[size_t(r)].end());
    }
    out.start[CIVIL_RANGES] = uint32_t(out.mesh.indices.size());
    return out;
}

void dropUnusedVertices(MeshData& md) {
    constexpr uint32_t UNUSED = 0xffffffffu;
    std::vector<uint32_t> moved(md.vertices.size(), UNUSED);
    MeshData out;
    for (uint32_t i : md.indices) {
        if (moved[i] == UNUSED) {
            moved[i] = uint32_t(out.vertices.size());
            out.vertices.push_back(md.vertices[i]);
            out.skin.push_back(md.skin[i]);
        }
        out.indices.push_back(moved[i]);
    }
    md = std::move(out);
}

void append(MeshData& into, const MeshData& from) {
    const uint32_t base = uint32_t(into.vertices.size());
    into.vertices.insert(into.vertices.end(), from.vertices.begin(), from.vertices.end());
    into.skin.insert(into.skin.end(), from.skin.begin(), from.skin.end());
    for (uint32_t i : from.indices) into.indices.push_back(base + i);
}

CivilLods civilBody(const Sculptor& S, const RegionMap& regions) {
    CivilLods out;
    MeshData skin = S.mh->body;
    if (S.rat()) bareHandsAndFeet(S, skin);
    cutOwnHead(S, skin);
    if (S.automaton()) skin = underPlates(skin, S.r);
    const int skinSlot = S.automaton() ? int(FLESH) : int(SKIN);
    std::array<CharacterLod, CHARACTER_LODS> parts;
    if (S.carvedBody) parts = carvedBodyParts(S);
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) {
        MeshData simplified = lod == 0 ? roundedAlongNormals(skin) : simplifyMakeHuman(skin, BODY_ERROR[size_t(lod)], BODY_TARGET[size_t(lod)]);
        std::array<MeshData, SLOT_COUNT> slots;
        append(slots[size_t(skinSlot)], simplified);
        for (int slot = 0; slot < SLOT_COUNT; ++slot) {
            MeshData& part = parts[size_t(lod)].slots[size_t(slot)];
            if (part.indices.empty()) continue;
            dropUnusedVertices(part);
            const bool tail = S.rat() && slot == FLESH;
            if (tail) out[size_t(lod)].push_back(sortedByRegion(CivilSurface::Character, slot, std::move(part), nullptr));
            else append(slots[size_t(slot)], part);
        }
        for (int slot = 0; slot < SLOT_COUNT; ++slot)
            if (!slots[size_t(slot)].indices.empty())
                out[size_t(lod)].push_back(sortedByRegion(CivilSurface::Character, slot, std::move(slots[size_t(slot)]), &regions));
    }
    return out;
}

CivilLods carvedPiece(const Sculptor& S, const std::string& name, CarvedRole role) {
    CivilLods out;
    CharacterModel model;
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) {
        appendCarvedAsset(S, name, role, model, lod);
        for (int slot = 0; slot < SLOT_COUNT; ++slot) {
            MeshData& md = model.lods[size_t(lod)].slots[size_t(slot)];
            if (!md.indices.empty()) out[size_t(lod)].push_back(sortedByRegion(CivilSurface::Character, slot, std::move(md), nullptr));
        }
    }
    return out;
}

CivilSurface surfaceOf(const std::string& material) {
    if (material == "linen" || material == "feather") return CivilSurface::Linen;
    if (material == "wool" || material == "felt" || material == "rope") return CivilSurface::Wool;
    if (material == "canvas" || material == "wicker") return CivilSurface::Canvas;
    if (material == "brass" || material == "iron" || material == "glass") return CivilSurface::Metal;
    if (material == "glow") return CivilSurface::Glow;
    return CivilSurface::Leather;
}

uint8_t roleTag(int slot) {
    switch (slot) {
        case CLOTH: return TAG_CLOTH;
        case CLOTH2: return TAG_CLOTH2;
        case LEATHER: return TAG_LEATHER;
        case METAL: return TAG_METAL;
        case TRIM: return TAG_TRIM;
        default: return TAG_GLOW;
    }
}

CivilSurface roleSurface(int slot, const ClothingDefinition& g) {
    switch (slot) {
        case CLOTH: return surfaceOf(g.primaryMaterial);
        case CLOTH2: return surfaceOf(g.accentMaterial);
        case LEATHER: return surfaceOf(g.strapMaterial);
        case GLOW: return CivilSurface::Glow;
        default: return CivilSurface::Metal;
    }
}

void fitHeadgear(const Sculptor& S, MeshData& md) {
    const Vec3 centre = S.P(S.r.head, {0, 0.1f, 0});
    const float scale = S.rat() ? RAT_HEADGEAR_SCALE : 1.0f;
    const Vec3 lift = S.rat() ? RAT_HEADGEAR_LIFT : AUTOMATON_HEADGEAR_LIFT;
    for (MeshVertex& v : md.vertices) {
        const Vec3 p = centre + (Vec3{v.px, v.py, v.pz} - centre) * scale + lift;
        v.px = p.x, v.py = p.y, v.pz = p.z;
    }
}

bool reachesUpTheShin(const Sculptor& S, const std::vector<std::pair<int, MeshData>>& parts) {
    constexpr float LEAST_SHAFT = 0.12f;
    const float ankle = S.P(S.r.foot[0], {0, 0, 0}).y;
    for (const auto& [slot, mesh] : parts)
        for (const MeshVertex& v : mesh.vertices)
            if (v.py > ankle + LEAST_SHAFT) return true;
    return false;
}

CivilLods garmentPiece(const Sculptor& S, const ClothingDefinition& g, const RegionMap& regions) {
    CivilLods out;
    const GarmentAsset* asset = cachedNamedGarment("outfits/" + civilGarmentAsset(g, S.ph.fem > 0.5f ? Sex::Female : Sex::Male));
    if (!asset || asset->bodyVertices != S.mh->body.vertices.size()) return out;
    const MaterialRoles roles{CLOTH, CLOTH2, LEATHER};
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) {
        std::array<MeshData, size_t(CivilSurface::Glow) + 1> bySurface;
        auto fitted = fitGarment(*asset, std::min(lod, asset->model.lodCount - 1), *S.mh, roles, 0);
        const bool shaftOnly = g.layer == CivilLayer::Footwear && S.carvedBody;
        if (shaftOnly && !reachesUpTheShin(S, fitted)) continue;
        for (auto& [slot, mesh] : fitted) {
            if (shaftOnly) leaveFeetBare(S, mesh);
            if (g.layer == CivilLayer::Head && (S.rat() || S.automaton())) fitHeadgear(S, mesh);
            if (g.layer == CivilLayer::Head) deepenHeadgear(S, mesh);
            for (MeshVertex& v : mesh.vertices) v.g = roleTag(slot);
            dropUnusedVertices(mesh);
            append(bySurface[size_t(roleSurface(slot, g))], mesh);
        }
        for (size_t s = 0; s < bySurface.size(); ++s)
            if (!bySurface[s].indices.empty())
                out[size_t(lod)].push_back(sortedByRegion(CivilSurface(s), CLOTH, std::move(bySurface[s]), &regions));
    }
    return out;
}

bool wearable(const ClothingDefinition& g, Species species, Sex sex) {
    return g.species & 1 << int(species) && g.sexes & 1 << int(sex);
}

}  // namespace

int visibleRanges(const std::array<uint32_t, CIVIL_RANGES + 1>& start, uint8_t omit, std::array<IndexRange, CIVIL_RANGES>& out) {
    int count = 0;
    for (int r = 0; r < CIVIL_RANGES; ++r) {
        const uint32_t first = start[size_t(r)], length = start[size_t(r) + 1] - first;
        if (length == 0 || CIVIL_RANGE_BITS[size_t(r)] & omit) continue;
        if (count && out[size_t(count - 1)].first + out[size_t(count - 1)].count == first) out[size_t(count - 1)].count += length;
        else out[size_t(count++)] = {first, length};
    }
    return count;
}

size_t civilTriangles(const CivilLods& lods, int lod) {
    size_t n = 0;
    for (const CivilMesh& m : lods[size_t(lod)]) n += m.mesh.indices.size() / 3;
    return n;
}

CivilShapeModel buildCivilShape(const CivilCatalog& catalog, Species species, Sex sex) {
    CivilShapeModel out;
    out.species = species;
    out.sex = sex;
    if (!humanBodyAvailable()) return out;
    Sculptor S(nakedAppearance(species, sex == Sex::Female));
    if (!S.mh || !S.carvedHead) return out;
    out.skel = S.mh->skel;
    for (const mm::Mat4& b : S.B) out.inverseBind.push_back(b.inverse());
    constexpr float BARE_ANKLE = 0.12f;
    const bool bareFooted = species == Species::Ratfolk || species == Species::Automaton;
    const RegionMap regions{boneRanges(out.skel), S.P(S.r.neck, {0, 0, 0}), species == Species::Automaton ? 0.0f : COLLAR_RADIUS,
                            bareFooted ? S.P(S.r.foot[0], {0, 0, 0}).y + BARE_ANKLE : 0.0f};
    out.body = civilBody(S, regions);

    const bool automaton = species == Species::Automaton;
    const size_t headCount = automaton ? catalog.heads.size() : catalog.faces.size();
    out.heads.resize(headCount);
    out.stubbledHeads.resize(headCount);
    out.faceRigs.resize(headCount);
    out.beards.resize(headCount * catalog.beards.size());
    const Appearance plain = S.look;
    const bool growsBeards = sex == Sex::Male && hasHumanBody(species);
    for (size_t h = 0; h < headCount; ++h) {
        const bool fits = automaton ? catalog.heads[h].species & 1 << int(species)
                                    : catalog.faces[h].species == species && catalog.faces[h].sex == sex;
        if (!fits) continue;
        S.look = plain;
        (automaton ? S.look.mechanicalHead : S.look.face) = uint8_t(h + 1);
        S.look.styles[size_t(StyleCategory::FacialHair)] = uint8_t(FacialHair::None);
        out.faceRigs[h] = carvedFaceRig(S);
        out.heads[h] = carvedPiece(S, carvedHeadName(S.look), CarvedRole::Head);
        if (!growsBeards) continue;
        S.look.styles[size_t(StyleCategory::FacialHair)] = uint8_t(FacialHair::ShortBeard);
        out.stubbledHeads[h] = carvedPiece(S, carvedHeadName(S.look), CarvedRole::Head);
        for (size_t b = 0; b < catalog.beards.size(); ++b)
            if (catalog.beards[b].species & 1 << int(species))
                out.beards[h * catalog.beards.size() + b] = carvedPiece(S, catalog.beards[b].asset, CarvedRole::Beard);
    }
    S.look = plain;

    out.hair.resize(catalog.hair.size());
    out.hatHair.resize(catalog.hair.size());
    for (size_t i = 0; i < catalog.hair.size(); ++i) {
        if (!(catalog.hair[i].species & 1 << int(species))) continue;
        out.hair[i] = carvedPiece(S, catalog.hair[i].asset, CarvedRole::Hair);
        out.hatHair[i] = carvedPiece(S, hairUnderHatAsset(catalog.hair[i]), CarvedRole::Hair);
    }
    out.garments.resize(catalog.clothing.size());
    for (size_t i = 0; i < catalog.clothing.size(); ++i)
        if (wearable(catalog.clothing[i], species, sex)) out.garments[i] = garmentPiece(S, catalog.clothing[i], regions);
    return out;
}

int civilHeadIndex(const CivilianIdentity& identity) {
    return identity.species == Species::Automaton ? identity.head : identity.face;
}

namespace {

bool droppedFarAway(const ClothingDefinition& g, const CivilCatalog& catalog, const ClothingSelection& worn) {
    switch (g.layer) {
        case CivilLayer::Gloves:
        case CivilLayer::Neck:
        case CivilLayer::Belt: return true;
        case CivilLayer::Waistcoat: return worn[size_t(CivilLayer::Jacket)].worn();
        case CivilLayer::Bag: {
            const bool bulky = g.id == "evac_pack" || g.id == "basket";
            return !bulky || !catalog.garment(worn[size_t(CivilLayer::Bag)].garment);
        }
        default: return false;
    }
}

bool coversCompletely(CivilLayer layer) {
    return layer == CivilLayer::Jacket || layer == CivilLayer::Footwear || layer == CivilLayer::Gloves;
}

}  // namespace

CivilAssembly assembleCivilian(const CivilCatalog& catalog, const CivilianLook& look, int lod) {
    const ClothingSelection& worn = look.clothing.drawn;
    std::array<const ClothingDefinition*, CIVIL_LAYERS> shown{};
    for (size_t layer = 0; layer < shown.size(); ++layer) {
        const ClothingDefinition* g = catalog.garment(worn[layer].garment);
        if (g && !(lod == PROXY_LOD && droppedFarAway(*g, catalog, worn))) shown[layer] = g;
    }
    const bool bareFooted = look.identity.species == Species::Ratfolk || look.identity.species == Species::Automaton;
    uint8_t hidden = 0;
    bool flattens = false;
    for (const ClothingDefinition* g : shown) {
        if (!g) continue;
        flattens = flattens || g->flattensHair;
        if (!bareFooted || g->layer != CivilLayer::Footwear) hidden = uint8_t(hidden | g->hides);
    }
    if (bareFooted) hidden = uint8_t(hidden & ~REGION_FEET);

    CivilAssembly out;
    out.add({CivilPieceKind::Body, 0, 0, false, hidden});
    const CivilianIdentity& id = look.identity;
    const int head = civilHeadIndex(id);
    const FacialHairDefinition* beard = catalog.facialHair(id.beard);
    if (head >= 0) out.add({CivilPieceKind::Head, head, 0, beard != nullptr, 0});
    if (catalog.hairstyle(id.hair)) out.add({CivilPieceKind::Hair, id.hair, 0, flattens, 0});
    if (beard && head >= 0) out.add({CivilPieceKind::Beard, head * int(catalog.beards.size()) + id.beard, 0, false, 0});
    for (int layer = 0; layer < CIVIL_LAYERS; ++layer) {
        if (!shown[size_t(layer)]) continue;
        uint8_t omit = 0;
        for (int above = layer + 1; above < CIVIL_LAYERS && lod > 0; ++above)
            if (shown[size_t(above)] && coversCompletely(CivilLayer(above))) omit = uint8_t(omit | shown[size_t(above)]->hides);
        out.add({CivilPieceKind::Garment, worn[size_t(layer)].garment, layer, false, omit});
    }
    return out;
}

}  // namespace game
