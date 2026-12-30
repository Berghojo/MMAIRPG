#include "game/content/carved_head.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

#include "engine/core/bytes.hpp"
#include "game/content/civil_defs.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/items.hpp"
#include "game/content/model_asset.hpp"
#include "game/content/sculpt.hpp"

namespace game {

using mm::Mat4;
using mm::MeshData;
using mm::MeshVertex;
using mm::SkinInfluence;
using mm::Vec3;
using sculpt::Physique;
using sculpt::Sculptor;

namespace {

constexpr int PROXY_LOD = CHARACTER_LODS - 1;
constexpr uint32_t CARVED_VERSION = 2;
constexpr uint32_t MAX_CARVED_PARTS = 16;
constexpr uint32_t MAX_CARVED_VERTICES = 1u << 16;
constexpr float MILLIMETRE = 0.001f;
constexpr float STORED_STEP = 0.01f;
constexpr float NORMAL_STEP = 1.0f / 127.0f;

Vec3 readVec3(mm::ByteReader& r) {
    const float x = r.get<float>(), y = r.get<float>(), z = r.get<float>();
    return {x, y, z};
}

CarvedFace readFace(mm::ByteReader& r) {
    CarvedFace f;
    f.present = r.get<float>() > 0.5f;
    f.eye = readVec3(r);
    f.eyeRadius = r.get<float>();
    f.acrossMiddle = r.get<float>();
    f.halfWidth = r.get<float>();
    f.top = r.get<float>();
    f.bottom = r.get<float>();
    f.jawHinge.y = r.get<float>();
    f.jawHinge.z = r.get<float>();
    f.mouth.y = r.get<float>();
    f.mouth.z = r.get<float>();
    f.mouthHalfWidth = r.get<float>();
    f.brow = readVec3(r);
    f.chin = r.get<float>();
    return f;
}

bool readMesh(mm::ByteReader& r, CarvedMesh& mesh) {
    const uint32_t count = r.get<uint32_t>();
    if (!r.good() || count > MAX_CARVED_VERTICES) return false;
    mesh.vertices.resize(count);
    for (CarvedVertex& v : mesh.vertices) {
        const float x = r.get<int16_t>(), y = r.get<int16_t>(), z = r.get<int16_t>();
        const float nx = r.get<int8_t>(), ny = r.get<int8_t>(), nz = r.get<int8_t>();
        v.pos = Vec3{x, y, z} * STORED_STEP;
        v.normal = mm::normalize(Vec3{nx, ny, nz + 1e-4f} * NORMAL_STEP);
        v.edge = float(r.get<int8_t>()) * NORMAL_STEP;
        v.uv.x = r.get<float>();
        v.uv.y = r.get<float>();
        v.jaw = float(r.get<uint8_t>()) / 255.0f;
        if (!r.good() || !std::isfinite(v.uv.x) || !std::isfinite(v.uv.y)) return false;
    }
    if (!r.array(mesh.indices, MAX_CARVED_VERTICES * 6) || mesh.indices.size() % 3 != 0) return false;
    return std::all_of(mesh.indices.begin(), mesh.indices.end(), [&](uint32_t i) { return i < count; });
}

constexpr float EAR_BELOW_NOSE = 20.0f, JAW_LENGTH = 106.0f, CHIN_DEPTH = 22.0f;

float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

/** The heads are carved after frontal pictures and came out shallow: seen from the side the face has to stand farther before the ear. */
struct HeadDepth {
    float faceForward = 0, noseStretch = 0, skullBack = 0;

    static constexpr float FACE_FROM = -112.0f, FACE_TO = -68.0f, NOSE_FROM = -30.0f, SKULL_FROM = -112.0f, SKULL_TO = -178.0f;
    float at(float z) const {
        return faceForward * smooth(FACE_FROM, FACE_TO, z) + noseStretch * std::max(z - NOSE_FROM, 0.0f) - skullBack * smooth(SKULL_FROM, SKULL_TO, z);
    }
    float slope(float z) const { return at(z + 0.5f) - at(z - 0.5f); }
};
constexpr HeadDepth CARVED_DEPTH{21.0f, 0.22f, 15.0f}, RAT_DEPTH{14.0f, 0.32f, 4.0f};
constexpr float DEPTH_SETS_IN = -28.0f, DEPTH_REACHED = 2.0f;

struct HeadPlacement {
    Vec3 tip;
    HeadDepth depth;
    float scale = 1;
    float chin = 80.0f;
    float mouth = -34.0f;
    /** Height over the line from chin to ear (mm): negative on the neck. */
    float aboveJawLine(Vec3 carved) const { return carved.y + chin - (chin - EAR_BELOW_NOSE) / JAW_LENGTH * (-carved.z - CHIN_DEPTH); }
    float shareAboveJaw(Vec3 carved) const { return smooth(DEPTH_SETS_IN, DEPTH_REACHED, aboveJawLine(carved)); }
    Vec3 world(Vec3 millimetres, float share = 1.0f) const {
        return tip + Vec3{millimetres.x, millimetres.y, millimetres.z + share * depth.at(millimetres.z)} * (scale * MILLIMETRE);
    }
    Vec3 deepenedNormal(Vec3 normal, float z, float share) const { return mm::normalize(Vec3{normal.x, normal.y, normal.z / (1.0f + share * depth.slope(z))}); }
    /** Both halves of a face meet in the middle: a sideways lean there would show as a line. */
    Vec3 deepenedNormal(Vec3 normal, Vec3 carved, float share) const {
        constexpr float MIDDLE = 0.6f;
        return deepenedNormal(std::abs(carved.x) < MIDDLE && std::abs(normal.x) < 0.9f ? Vec3{0, normal.y, normal.z} : normal, carved.z, share);
    }
    Vec3 carved(Vec3 position) const { return (position - tip) * (1.0f / (scale * MILLIMETRE)); }
};

constexpr float HEAD_SIZE_RANGE = 0.07f;
constexpr float MACHINE_HEAD_SIZE = 0.97f, RAT_HEAD_SIZE = 1.22f, RAT_ON_BODY = 1.58f;
constexpr Vec3 RAT_HEAD_LIFT{0, 0.022f, 0.004f};
constexpr Vec3 EYE_LINE{0, 44.0f, -48.0f};

HeadPlacement placementOf(const Sculptor& S) {
    HeadPlacement place;
    place.depth = S.rat() ? RAT_DEPTH : CARVED_DEPTH;
    if (const CarvedAsset* head = cachedCarvedAsset(carvedHeadName(S.look))) place.chin = head->face.chin, place.mouth = head->face.mouth.y;
    if (S.mh) {
        const auto& fit = humanConceptFit();
        place.scale = (fit[0].headScale * S.ph.fem + fit[1].headScale * (1.0f - S.ph.fem)) * (1.0f + HEAD_SIZE_RANGE * S.look.c(SL_HEAD)) *
                      speciesFigure(S.look.species).head * (S.look.species == Species::Ratfolk ? RAT_ON_BODY : 1.0f);
        place.tip = (S.mh->eyeCentre[0] + S.mh->eyeCentre[1]) * 0.5f - EYE_LINE * (place.scale * MILLIMETRE);
        place.tip.x = 0;
        if (S.look.species == Species::Ratfolk) place.tip = place.tip + RAT_HEAD_LIFT;
        return place;
    }
    place.scale = (S.look.species == Species::Ratfolk ? RAT_HEAD_SIZE : MACHINE_HEAD_SIZE) * S.headScale;
    place.tip = S.P(S.r.head, {0, S.face.eye.y, S.face.eye.z}) - EYE_LINE * (place.scale * MILLIMETRE);
    return place;
}

constexpr float SEAM_STARTS = -5.0f, SEAM_ENDS = -30.0f, CARVED_ENDS = -38.0f, BODY_BEGINS = -33.0f;
constexpr float NECK_SETS_IN = -8.0f, NECK_TAKES_OVER = -45.0f, CHEST_SETS_IN = -60.0f, CHEST_TAKES_OVER = -115.0f;

struct BoneShare {
    int bone;
    float share;
};

SkinInfluence influence(std::vector<BoneShare> shares) {
    std::stable_sort(shares.begin(), shares.end(), [](const BoneShare& a, const BoneShare& b) { return a.share > b.share; });
    shares.resize(4, {shares.front().bone, 0.0f});
    float sum = 0;
    for (const BoneShare& s : shares) sum += s.share;
    SkinInfluence out;
    int left = 255;
    for (size_t k = 3; k > 0; --k) {
        const int weight = std::min(left, int(std::lround(255.0f * shares[k].share / sum)));
        out.bone[k] = uint8_t(shares[k].bone);
        out.weight[k] = uint8_t(weight);
        left -= weight;
    }
    out.bone[0] = uint8_t(shares[0].bone);
    out.weight[0] = uint8_t(left);
    return out;
}

SkinInfluence onBody(const Sculptor& S, Vec3 position, float bodyShare) {
    std::vector<float> weights(S.B.size(), 0.0f);
    S.mh->field.weights(position, weights.data(), weights.size());
    std::vector<BoneShare> shares{{S.r.head, 1.0f - bodyShare + bodyShare * weights[size_t(S.r.head)]}};
    for (size_t b = 0; b < weights.size(); ++b)
        if (int(b) != S.r.head && weights[b] > 0) shares.push_back({int(b), bodyShare * weights[b]});
    return influence(std::move(shares));
}

SkinInfluence downTheNeck(const Sculptor& S, float jawHeight) {
    const float neck = 1.0f - smooth(NECK_TAKES_OVER, NECK_SETS_IN, jawHeight);
    const float chest = 1.0f - smooth(CHEST_TAKES_OVER, CHEST_SETS_IN, jawHeight);
    return influence({{S.r.head, 1.0f - neck}, {S.r.neck, neck * (1.0f - chest)}, {S.r.chest, neck * chest}});
}

SkinInfluence hanging(const Sculptor& S, float height, float from, float to, float most) {
    const float chest = most * (1.0f - smooth(to, from, height));
    return influence({{S.r.head, 1.0f - chest}, {S.r.chest, chest}});
}

constexpr float CREASE_DARKENS = 0.62f;

MeshVertex rendered(const CarvedVertex& v, Vec3 position, Vec3 normal) {
    MeshVertex out{};
    out.px = position.x, out.py = position.y, out.pz = position.z;
    out.normal = mm::packNormal(normal);
    out.tangent = mm::packTangent({1, 0, 0});
    out.u = v.uv.x, out.v = v.uv.y;
    out.wind = uint8_t(std::lround(255.0f * std::max(v.edge, 0.0f)));
    out.ao = uint8_t(std::lround(255.0f * (1.0f + CREASE_DARKENS * std::min(v.edge, 0.0f))));
    return out;
}

void moveWithFace(const Sculptor& S, const FaceRig& rig, const CarvedPart& part, const CarvedVertex& v, Vec3 position, SkinInfluence& skin) {
    const int side = position.x > 0 ? 0 : 1, firstFaceBone = int(S.B.size());
    switch (part.purpose) {
        case CarvedPurpose::Eye: skin = influence({{firstFaceBone + FACE_EYE_L + side, 1.0f}}); break;
        case CarvedPurpose::UpperLid: skin = influence({{firstFaceBone + FACE_UPPER_LID_L + side, 1.0f}}); break;
        case CarvedPurpose::LowerLid: skin = influence({{firstFaceBone + FACE_LOWER_LID_L + side, 1.0f}}); break;
        case CarvedPurpose::Face:
        case CarvedPurpose::Beard: bindCarvedFace(rig, firstFaceBone, position, v.jaw, part.purpose == CarvedPurpose::Face, skin); break;
        default: break;
    }
}

void flowUv(MeshVertex& v, Vec3 fromHeadMiddle) {
    v.u = std::atan2(fromHeadMiddle.x, fromHeadMiddle.z) * (1.8f / mm::PI);
    v.v = 1.2f - fromHeadMiddle.y * 6.0f + fromHeadMiddle.z * 1.2f;
}

void dropUnusedVertices(MeshData& mesh) {
    constexpr uint32_t UNUSED = 0xffffffffu;
    std::vector<uint32_t> moved(mesh.vertices.size(), UNUSED);
    for (uint32_t i : mesh.indices) moved[i] = 0;
    uint32_t used = 0;
    for (size_t i = 0; i < moved.size(); ++i) {
        if (moved[i] == UNUSED) continue;
        mesh.vertices[used] = mesh.vertices[i];
        mesh.skin[used] = mesh.skin[i];
        moved[i] = used++;
    }
    mesh.vertices.resize(used);
    mesh.skin.resize(used);
    for (uint32_t& i : mesh.indices) i = moved[i];
}

void keepTriangles(MeshData& mesh, const std::vector<uint8_t>& dropped) {
    std::vector<uint32_t> kept;
    kept.reserve(mesh.indices.size());
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        const uint32_t a = mesh.indices[t], b = mesh.indices[t + 1], c = mesh.indices[t + 2];
        if (dropped[a] && dropped[b] && dropped[c]) continue;
        kept.insert(kept.end(), {a, b, c});
    }
    mesh.indices = std::move(kept);
    dropUnusedVertices(mesh);
}

constexpr float STUBBLE_ON_JAW_FROM = 24.0f, STUBBLE_ON_JAW_TO = 4.0f, STUBBLE_CLIMBS = 0.42f, STUBBLE_ABOVE_THROAT = -14.0f;

/** Beard shadow along the jaw, chin and upper lip, climbing towards the ear. */
float stubbleShare(const HeadPlacement& place, Vec3 carved) {
    const float line = -22.0f + STUBBLE_CLIMBS * std::max(-carved.z - 40.0f, 0.0f);
    const float below = smooth(STUBBLE_ON_JAW_FROM, STUBBLE_ON_JAW_TO, carved.y - line + 14.0f);
    const float beforeEar = smooth(-118.0f, -96.0f, carved.z);
    return below * beforeEar * smooth(STUBBLE_ABOVE_THROAT, -STUBBLE_ABOVE_THROAT, place.aboveJawLine(carved));
}

constexpr float SEAM_LIFT = 0.0011f;

Vec3 bodyNormal(const Sculptor& S, Vec3 position) {
    constexpr float STEP = 0.006f;
    constexpr uint32_t EVERY_BONE = 0xffffffffu;
    auto distance = [&](Vec3 offset) { return S.mh->field.sample(position + offset, EVERY_BONE, 1.0f); };
    return mm::normalize(Vec3{distance({STEP, 0, 0}) - distance({-STEP, 0, 0}), distance({0, STEP, 0}) - distance({0, -STEP, 0}),
                              distance({0, 0, STEP}) - distance({0, 0, -STEP})} + Vec3{0, 0, 1e-6f});
}

/** The carved neck runs onto the body's skin, so any body fits under any head. */
Vec3 settledOnNeck(const Sculptor& S, Vec3 position, float jawHeight) {
    const float onto = 1.0f - smooth(SEAM_ENDS, SEAM_STARTS, jawHeight);
    if (onto <= 0) return position;
    const Vec3 skin = S.mh->field.nearestSkinPoint(position);
    const Vec3 outward = mm::normalize(Vec3{position.x, 0, position.z - S.P(S.r.neck, {0, 0, 0}).z});
    return position + (skin + outward * SEAM_LIFT - position) * onto;
}

MeshData faceMesh(const Sculptor& S, const HeadPlacement& place, const CarvedPart& part, const CarvedMesh& mesh, const FaceRig& rig) {
    MeshData out;
    out.indices = mesh.indices;
    std::vector<uint8_t> dropped(mesh.vertices.size(), 0);
    const bool bearded = hasHumanBody(S.look.species) && S.look.facialHair() != FacialHair::None && S.look.facialHair() != FacialHair::Moustache;
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        const CarvedVertex& v = mesh.vertices[i];
        const float jawHeight = place.aboveJawLine(v.pos);
        const float share = place.shareAboveJaw(v.pos);
        Vec3 position = place.world(v.pos, share), normal = place.deepenedNormal(v.normal, v.pos, share);
        if (S.mh && !S.automaton()) {
            position = settledOnNeck(S, position, jawHeight);
            const float onto = 1.0f - smooth(SEAM_ENDS, SEAM_STARTS, jawHeight);
            if (onto > 0) normal = mm::normalize(normal * (1.0f - onto) + bodyNormal(S, position) * onto);
            out.skin.push_back(onBody(S, position, 1.0f - smooth(SEAM_ENDS, SEAM_STARTS, jawHeight)));
            dropped[i] = jawHeight < CARVED_ENDS;
        } else {
            out.skin.push_back(downTheNeck(S, jawHeight));
        }
        if (rig.active()) moveWithFace(S, rig, part, v, position, out.skin.back());
        out.vertices.push_back(rendered(v, position, normal));
        if (bearded) out.vertices.back().r = uint8_t(std::lround(255.0f * stubbleShare(place, v.pos)));
    }
    if (S.mh && !S.automaton()) keepTriangles(out, dropped);
    return out;
}

constexpr Vec3 HEAD_MIDDLE{0, 55.0f, -105.0f};
constexpr float TAIL_LOOSENS = -30.0f, TAIL_FOLLOWS_CHEST = -170.0f, TAIL_CHEST_SHARE = 0.80f;
constexpr float BEARD_LOOSENS = -95.0f, BEARD_FOLLOWS_CHEST = -230.0f, BEARD_CHEST_SHARE = 0.45f;

struct HeadwearCut {
    float height = 1e9f;
    float tilt = 0;
    float over(Vec3 position, float middleZ) const { return position.y - height - tilt * (position.z - middleZ); }
};

HeadwearCut headwearCut(const Sculptor& S) {
    HeadwearCut cut;
    if (S.headwearRim < sculpt::NO_HEADWEAR_RIM) cut.height = S.P(S.r.head, {0, S.headwearRim, 0}).y, cut.tilt = S.headwearRimTilt;
    return cut;
}

MeshData attachedMesh(const Sculptor& S, const HeadPlacement& place, const CarvedPart& part, const CarvedMesh& mesh, const FaceRig& rig,
                      bool underHeadwear) {
    MeshData out;
    out.indices = mesh.indices;
    const HeadwearCut cut = underHeadwear ? headwearCut(S) : HeadwearCut{};
    const Vec3 middle = place.world(HEAD_MIDDLE);
    std::vector<uint8_t> dropped(mesh.vertices.size(), 0);
    for (size_t i = 0; i < mesh.vertices.size(); ++i) {
        const CarvedVertex& v = mesh.vertices[i];
        const float share = part.purpose == CarvedPurpose::Fixed && part.slot != HAIR ? place.shareAboveJaw(v.pos) : 1.0f;
        Vec3 position = place.world(v.pos, share);
        const float over = cut.over(position, middle.z);
        if (over > 0) dropped[i] = 1, position.y -= over;
        MeshVertex vertex = rendered(v, position, place.deepenedNormal(v.normal, v.pos, share));
        if (part.slot == HAIR) flowUv(vertex, position - middle);
        if (part.purpose == CarvedPurpose::Mouth) vertex.ao = MOUTH_INTERIOR_AO;
        out.vertices.push_back(vertex);
        switch (part.purpose) {
            case CarvedPurpose::Tail: out.skin.push_back(hanging(S, v.pos.y, TAIL_LOOSENS, TAIL_FOLLOWS_CHEST, TAIL_CHEST_SHARE)); break;
            case CarvedPurpose::Beard: out.skin.push_back(hanging(S, v.pos.y, BEARD_LOOSENS, BEARD_FOLLOWS_CHEST, BEARD_CHEST_SHARE)); break;
            case CarvedPurpose::Eye:
            case CarvedPurpose::UpperLid:
            case CarvedPurpose::LowerLid:
            case CarvedPurpose::Mouth: out.skin.push_back(influence({{S.r.head, 1.0f}})); break;
            default: out.skin.push_back(downTheNeck(S, place.aboveJawLine(v.pos))); break;
        }
        if (rig.active()) moveWithFace(S, rig, part, v, position, out.skin.back());
    }
    keepTriangles(out, dropped);
    return out;
}

void appendMesh(MeshData& into, const MeshData& from) {
    const uint32_t base = uint32_t(into.vertices.size());
    into.vertices.insert(into.vertices.end(), from.vertices.begin(), from.vertices.end());
    into.skin.insert(into.skin.end(), from.skin.begin(), from.skin.end());
    for (uint32_t i : from.indices) into.indices.push_back(base + i);
}

/** Beards are carved on one head; on another they follow its mouth and chin. */
CarvedMesh movedToChin(CarvedMesh mesh, const CarvedFace& carvedOn, const HeadPlacement& place) {
    for (CarvedVertex& v : mesh.vertices) {
        const float towardsChin = std::clamp((carvedOn.mouth.y - v.pos.y) / (carvedOn.mouth.y + carvedOn.chin), 0.0f, 1.0f);
        const float front = std::clamp(1.0f + (v.pos.z + CHIN_DEPTH) / JAW_LENGTH, 0.0f, 1.0f);
        const float mouthMoves = place.mouth - carvedOn.mouth.y, chinMoves = carvedOn.chin - place.chin;
        v.pos.y += (mouthMoves + (chinMoves - mouthMoves) * towardsChin) * front;
    }
    return mesh;
}

constexpr float EARS_FROM = 62.0f, RAT_EARS_FROM = 30.0f;

enum class CarvedKind { Head, Hair, ShapedHair, Beard };

void fitUnder(const Sculptor& S, const HeadCover& worn, CarvedKind kind, int slot, const HeadPlacement& place, MeshData& built) {
    const bool rat = S.look.species == Species::Ratfolk;
    if (worn.closed) {
        hideHeadUnder(*worn.cover, rat && kind == CarvedKind::Head ? RAT_EARS_FROM * place.scale * MILLIMETRE : DirectionalDepth::NOTHING, built);
        return;
    }
    if (worn.cover && slot == HAIR) tuckHairUnder(*worn.cover, built);
    if (kind != CarvedKind::Head) return;
    if (worn.mask) pressFaceBehind(*worn.mask, built);
    if (!worn.cover || rat) return;
    hideEarsUnder(*worn.cover, EARS_FROM * place.scale * MILLIMETRE, built);
    pressFaceBehind(*worn.cover, built);
}

void appendAsset(const Sculptor& S, const HeadPlacement& place, const CarvedAsset& asset, const FaceRig& rig, CarvedKind kind, CharacterModel& model, int lod,
                 const HeadCover& worn = {}) {
    for (const CarvedPart& part : asset.parts) {
        const bool foreignChin = part.purpose == CarvedPurpose::Beard && asset.face.chin != place.chin;
        const CarvedMesh mesh = foreignChin ? movedToChin(part.lods[size_t(lod)], asset.face, place) : part.lods[size_t(lod)];
        const bool skin = part.purpose == CarvedPurpose::Face && part.slot == SKIN;
        const bool underHeadwear = kind == CarvedKind::Hair && part.purpose != CarvedPurpose::Beard;
        MeshData built = skin ? faceMesh(S, place, part, mesh, rig) : attachedMesh(S, place, part, mesh, rig, underHeadwear);
        if (kind == CarvedKind::Beard && part.slot == HAIR)
            for (MeshVertex& v : built.vertices) v.g = BEARD_PIECE_TAG;
        fitUnder(S, worn, kind, part.slot, place, built);
        appendMesh(model.lods[size_t(lod)].slots[size_t(part.slot)], built);
    }
}

const FaceDefinition* chosenFace(const Appearance& look, bool feminine) {
    const FaceDefinition* face = look.face ? civilCatalog().face(look.face - 1) : nullptr;
    const bool fitting = face && face->species == look.species && (face->sex == Sex::Female) == feminine;
    return fitting ? face : nullptr;
}

template <typename Definition>
const Definition* ofSpecies(const Definition* d, const Appearance& look) {
    return d && d->species & 1 << int(look.species) ? d : nullptr;
}

const HairstyleDefinition* chosenHair(const Appearance& look) {
    return look.hairStyle ? ofSpecies(civilCatalog().hairstyle(look.hairStyle - 1), look) : nullptr;
}

}  // namespace

std::optional<CarvedAsset> parseCarvedAsset(std::vector<uint8_t> bytes) {
    mm::ByteReader r(std::move(bytes));
    if (!r.magic("MMHD") || r.get<uint32_t>() != CARVED_VERSION) return std::nullopt;
    const uint32_t parts = r.get<uint32_t>();
    if (!r.good() || parts == 0 || parts > MAX_CARVED_PARTS) return std::nullopt;
    CarvedAsset asset;
    asset.face = readFace(r);
    asset.parts.resize(parts);
    for (CarvedPart& part : asset.parts) {
        const uint32_t slot = r.get<uint32_t>(), purpose = r.get<uint32_t>();
        if (!r.good() || slot >= SLOT_COUNT || purpose >= uint32_t(CarvedPurpose::Count)) return std::nullopt;
        part.slot = int(slot);
        part.purpose = CarvedPurpose(purpose);
        for (CarvedMesh& mesh : part.lods)
            if (!readMesh(r, mesh)) return std::nullopt;
    }
    return asset;
}

const CarvedAsset* cachedCarvedAsset(const std::string& name, const std::string& folder) {
    static std::mutex guard;
    static std::map<std::string, std::optional<CarvedAsset>> loaded;
    const std::lock_guard<std::mutex> lock(guard);
    auto known = loaded.find(folder + "/" + name);
    if (known == loaded.end()) known = loaded.emplace(folder + "/" + name, parseCarvedAsset(mm::readFileBytes(modelAssetDir() + "/" + folder + "/" + name + ".mmh"))).first;
    return known->second ? &*known->second : nullptr;
}

std::string carvedHeadName(const Appearance& look) {
    const bool feminine = Physique::of(look).fem > 0.5f;
    if (const FaceDefinition* face = chosenFace(look, feminine)) return face->asset;
    if (look.species == Species::Automaton && look.mechanicalHead)
        if (const MechanicalHeadDefinition* head = ofSpecies(civilCatalog().mechanicalHead(look.mechanicalHead - 1), look)) return head->asset;
    const std::string sex = feminine ? "_f" : "_m";
    switch (look.species) {
        case Species::Automaton: return "automaton" + sex;
        case Species::Ratfolk: return "rat" + sex;
        case Species::Elf: return "elf" + sex;
        case Species::Dwarf: return "dwarf" + sex;
        default: return "human" + sex;
    }
}

std::string carvedHairName(const Appearance& look) {
    if (look.species == Species::Automaton) return {};
    if (const HairstyleDefinition* hair = chosenHair(look)) return hair->asset;
    const bool feminine = Physique::of(look).fem > 0.5f;
    if (look.species == Species::Ratfolk) return feminine ? "hair_tuft_tail" : "";
    switch (look.hair()) {
        case Hair::Bald: return {};
        case Hair::Cropped:
        case Hair::Undercut:
        case Hair::Curls: return "hair_cropped";
        case Hair::Mohawk: return "hair_crest";
        case Hair::Bob: return "hair_bob";
        case Hair::Bun:
        case Hair::Topknot: return "hair_bun";
        case Hair::Long:
            if (look.species == Species::Elf) return feminine ? "hair_half_up" : "hair_long_swept";
            return feminine ? "hair_loose" : "hair_long_swept";
        case Hair::Braid: return feminine ? "hair_parted_braids" : "hair_slicked_mane";
        case Hair::Ponytail:
        case Hair::Tied: return "hair_high_tail";
        case Hair::Choppy: return feminine ? "hair_bob" : "hair_tousled";
        default: return "hair_combed_back";
    }
}

std::string hairUnderHeadwear(const Sculptor& S) {
    const std::string own = carvedHairName(S.look);
    if (own.empty()) return {};
    if (wearsOpenHelm(S.look) && hasHumanBody(S.look.species)) return "hair_bob";
    if (S.headwearRim < 0) return {};
    if (const HairstyleDefinition* hair = chosenHair(S.look))
        return S.openHood || S.headwearRim < sculpt::NO_HEADWEAR_RIM ? hairUnderHatAsset(*hair) : own;
    if (S.openHood) return hasHumanBody(S.look.species) ? "hair_combed_back" : "";
    if (S.look.item(EQ_HEAD) == IT_SICKLE_HELM) return {};
    const bool underBrim = S.headwearRim < sculpt::NO_HEADWEAR_RIM;
    return underBrim && (own == "hair_combed_back" || own == "hair_tousled") ? "hair_cropped" : own;
}

std::string carvedBeardName(const Appearance& look) {
    if (!hasHumanBody(look.species)) return {};
    if (look.beardStyle)
        if (const FacialHairDefinition* beard = ofSpecies(civilCatalog().facialHair(look.beardStyle - 1), look)) return beard->asset;
    switch (look.facialHair()) {
        case FacialHair::None:
        case FacialHair::Stubble: return {};
        case FacialHair::Goatee: return "beard_goatee";
        case FacialHair::Moustache: return "beard_moustache";
        case FacialHair::BraidedBeard: return "beard_braided";
        default: return "beard_trimmed";
    }
}

bool hasCarvedHead(const Appearance& look) {
    if (hasHumanBody(look.species) && !humanBodyAvailable()) return false;
    return cachedCarvedAsset(carvedHeadName(look)) != nullptr;
}

void cutOwnHead(const Sculptor& S, MeshData& skin) {
    if (!S.mh) {
        for (MeshVertex& v : skin.vertices) v.u = v.v = 0;
        return;
    }
    const HeadPlacement place = placementOf(S);
    std::vector<uint8_t> above(skin.vertices.size(), 0);
    for (size_t i = 0; i < skin.vertices.size(); ++i) {
        const MeshVertex& v = skin.vertices[i];
        float ofHead = 0;
        for (int k = 0; k < 4; ++k)
            if (skin.skin[i].bone[k] == S.r.head || skin.skin[i].bone[k] == S.r.neck || skin.skin[i].bone[k] >= S.B.size()) ofHead += float(skin.skin[i].weight[k]);
        above[i] = ofHead > 0 && place.aboveJawLine(place.carved({v.px, v.py, v.pz})) > BODY_BEGINS;
    }
    keepTriangles(skin, above);
}

void deepenHeadgear(const Sculptor& S, MeshData& gear) {
    if (!S.carvedHead) return;
    const HeadPlacement place = placementOf(S);
    for (size_t i = 0; i < gear.vertices.size(); ++i) {
        MeshVertex& v = gear.vertices[i];
        float ofHead = gear.skin.empty() ? 1.0f : 0.0f;
        if (!gear.skin.empty())
            for (int k = 0; k < 4; ++k)
                if (gear.skin[i].bone[k] == S.r.head) ofHead += float(gear.skin[i].weight[k]) / 255.0f;
        if (ofHead <= 0) continue;
        const Vec3 carved = place.carved({v.px, v.py, v.pz});
        const float share = ofHead * place.shareAboveJaw(carved);
        v.pz = place.world(carved, share).z;
        v.normal = mm::packNormal(place.deepenedNormal(mm::unpackNormal10(v.normal), carved.z, share));
    }
}

DirectionalDepth carvedSkull(const Sculptor& S) {
    const HeadPlacement place = placementOf(S);
    DirectionalDepth skull(place.world(HEAD_MIDDLE));
    const CarvedAsset* head = cachedCarvedAsset(carvedHeadName(S.look));
    if (!head) return skull;
    for (const CarvedPart& part : head->parts)
        if (part.purpose == CarvedPurpose::Face) skull.add(faceMesh(S, place, part, part.lods.front(), FaceRig{}));
    return skull;
}

void appendCarvedHead(const Sculptor& S, CharacterModel& model, int firstLod, int lastLod, const HeadCover& worn) {
    const CarvedAsset* head = cachedCarvedAsset(carvedHeadName(S.look));
    if (!head) return;
    const HeadPlacement place = placementOf(S);
    for (int lod = firstLod; lod <= std::min(lastLod, model.lodCount - 1); ++lod) {
        const FaceRig rig = lod < PROXY_LOD ? carvedFaceRig(S) : FaceRig{};
        appendAsset(S, place, *head, rig, CarvedKind::Head, model, lod, worn);
        const std::string hair = hairUnderHeadwear(S);
        const CarvedKind hairKind = chosenHair(S.look) || wearsOpenHelm(S.look) ? CarvedKind::ShapedHair : CarvedKind::Hair;
        if (const CarvedAsset* asset = hair.empty() ? nullptr : cachedCarvedAsset(hair)) appendAsset(S, place, *asset, rig, hairKind, model, lod, worn);
        const std::string beard = S.faceMasked || worn.closed ? std::string() : carvedBeardName(S.look);
        if (const CarvedAsset* asset = beard.empty() ? nullptr : cachedCarvedAsset(beard)) appendAsset(S, place, *asset, rig, CarvedKind::Beard, model, lod, worn);
    }
}

void appendCarvedAsset(const Sculptor& S, const std::string& name, CarvedRole role, CharacterModel& model, int lod) {
    const CarvedAsset* asset = cachedCarvedAsset(name);
    if (!asset) return;
    const FaceRig rig = lod < PROXY_LOD ? carvedFaceRig(S) : FaceRig{};
    const CarvedKind kind = role == CarvedRole::Head ? CarvedKind::Head : role == CarvedRole::Hair ? CarvedKind::ShapedHair : CarvedKind::Beard;
    appendAsset(S, placementOf(S), *asset, rig, kind, model, lod);
}

FaceRig carvedFaceRig(const Sculptor& S) {
    FaceRig rig;
    const CarvedAsset* head = cachedCarvedAsset(carvedHeadName(S.look));
    if (!head || !head->face.present) return rig;
    const CarvedFace& face = head->face;
    const HeadPlacement place = placementOf(S);
    for (size_t side = 0; side < 2; ++side) {
        const float outward = side ? -1.0f : 1.0f;
        auto mirrored = [&](Vec3 p) { return place.world({p.x * outward, p.y, p.z}); };
        EyeOpening& eye = rig.eyes[side];
        eye.centre = mirrored(face.eye);
        eye.radius = face.eyeRadius * place.scale * MILLIMETRE;
        eye.acrossMiddle = outward * face.acrossMiddle;
        eye.halfWidth = face.halfWidth;
        eye.top = face.top;
        eye.bottom = face.bottom;
        rig.brows[side] = mirrored(face.brow);
    }
    rig.jawHinge = place.world(face.jawHinge);
    rig.mouth = place.world(face.mouth);
    rig.mouthHalfWidth = face.mouthHalfWidth * place.scale * MILLIMETRE;
    rig.headBone = S.r.head;
    return rig;
}

}  // namespace game
