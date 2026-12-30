// Steam-age outfit catalogue: hair, facial hair, and the sculpt pieces of the equipment items (items.hpp):
// headwear, garments, footwear, gloves, shoulder and back pieces (SDF layers wrapped around the anatomy in a
// fixed layer order, see LAYER_GAP in sculpt.hpp), and the weapons (rigid meshes).
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <tuple>

#include "engine/render/simplify.hpp"
#include "engine/core/rng.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/hand_grip.hpp"
#include "game/content/items.hpp"
#include "game/content/meshes.hpp"
#include "game/content/relic_looks.hpp"
#include "game/content/sculpt.hpp"
#include "game/content/weapons.hpp"

namespace game::sculpt {
using mm::PI;

namespace {

Vec3 V(float v) { return {v, v, v}; }
/** Cloth thickness of an open long coat (tunic `hollow`): openings show the clothes and legs under it. */
constexpr Vec3 PONYTAIL_HIGH_TIE{0, 0.19f, -0.112f};
constexpr Vec3 PONYTAIL_LOW_TIE{0, 0.108f, -0.112f};
constexpr float PONYTAIL_TIE_RADIUS = 0.017f;
constexpr float PONYTAIL_FULL_RADIUS = 0.031f;
constexpr float PONYTAIL_TIP_RADIUS = 0.004f;
constexpr float PONYTAIL_FULLEST_AT = 0.38f;
constexpr float PONYTAIL_TAPER_POWER = 1.5f;
constexpr float PONYTAIL_MID_BELOW_NECK = 0.03f;
constexpr float PONYTAIL_TIP_BELOW_NECK = 0.19f;
constexpr float PONYTAIL_TIP_STANDOFF = 0.022f;
constexpr Vec3 PONYTAIL_RISE{0, 0.036f, -0.055f};
constexpr Vec3 PONYTAIL_RISE_UNDER_HEADWEAR{0, 0.004f, -0.028f};
constexpr float PONYTAIL_WAVE_AMPLITUDE = 0.019f;
constexpr float PONYTAIL_WAVE_DEPTH = 0.7f;
constexpr float PONYTAIL_BUNDLE_PHASE = 0.25f;
constexpr float PONYTAIL_TIP_FAN = 0.6f;
constexpr float PONYTAIL_WAVES = 1.35f;
constexpr int PONYTAIL_SEGMENTS = 30;
constexpr float PONYTAIL_CELL = 0.0035f;
constexpr float PONYTAIL_BLEND = 0.007f;
constexpr float PONYTAIL_CHEST_WEIGHT_FROM = 0.12f;
constexpr float PONYTAIL_CHEST_WEIGHT_TO = 0.7f;
constexpr float PONYTAIL_MAX_CHEST_WEIGHT = 0.85f;
struct PonytailBundle {
    Vec3 offset;
    float length;
    float thickness;
    float wavePhase;
};
constexpr PonytailBundle PONYTAIL_BUNDLES[] = {
    {{0, 0, 0}, 1.0f, 1.0f, 0.0f},
    {{0.0145f, 0.002f, 0.003f}, 0.93f, 0.68f, 1.4f},
    {{-0.0155f, -0.001f, 0.004f}, 0.88f, 0.66f, 2.7f},
    {{0.003f, 0.002f, -0.015f}, 0.82f, 0.64f, 4.2f},
};
constexpr float COAT_SHELL = 0.016f;
constexpr float DUSTER_BELT_HALF_WIDTH = 0.032f;
constexpr float DUSTER_BELT_HEIGHT = 0.06f;
constexpr float BACK_VENT_WIDTH = 0.24f;
constexpr float BACK_VENT_BELOW_BELT = 0.05f;
constexpr float TABARD_LENGTH = 0.5f;
constexpr float TABARD_HALF_WIDTH = 0.07f;
constexpr float TABARD_STANDOFF = 0.012f;
constexpr float FRONT_OPENING = 0.22f;
constexpr Vec3 HEAD_CENTRE{0, 0.1f, -0.01f};
constexpr Vec3 CROWN{0, 0.215f, -0.045f};
constexpr Vec3 FOREHEAD_PARTING{0, 0.19f, 0.06f};
constexpr Vec3 BEARD_FLOW_ORIGIN{0, 0.215f, -0.045f};
constexpr Vec3 BEARD_FLOW_TOWARD{0, 0.1f, -0.01f};
constexpr Vec3 BEARD_FLOW_SEAM{0, 0, -1};
constexpr Vec3 SIDE_PARTING{0.038f, 0.2f, 0.035f};
constexpr float SCULPTED_HAIRLINE_Z = 0.066f;
constexpr float MAKEHUMAN_HAIRLINE_Z = 0.09f;
constexpr float HAIR_CELL = 0.0045f;
constexpr float SHAVED_SCALP_VOLUME = -0.004f;
constexpr float HAIRLINE_RAGGEDNESS = 0.0012f;
constexpr float HAIRLINE_RAGGEDNESS_FREQUENCY = 48.0f;
constexpr float HAIRLINE_SOFTNESS = 0.02f;
constexpr float NAPE_SOFTNESS = 0.012f;
constexpr Vec3 EAR_LOBE_CLEARING{0.085f, 0.035f, 0.015f};
constexpr Vec3 EAR_LOBE_RADII{0.035f, 0.025f, 0.04f};
constexpr float EAR_LOBE_SOFTNESS = 0.006f;
constexpr Vec3 FACE_OVAL_RADII{0.106f, 0.104f, 0.122f};
constexpr float FACE_OVAL_FORWARD = 0.016f;
constexpr float UNDERCUT_EDGE_ROUNDING = 0.018f;
constexpr float GROWN_FACIAL_HAIR_CELL = 0.0035f, GROOMED_BEARD_CELL = 0.0025f;
constexpr float FACIAL_HAIR_CLUMPS = 0.0012f, FACIAL_HAIR_CLUMP_FREQUENCY = 55.0f;
constexpr float LOCK_BLEND = 0.013f;
constexpr float LOCK_SINK = 0.5f;
constexpr float LOCK_EDGE_MARGIN = 0.012f;
constexpr float LOCK_LENGTH_SPREAD = 0.4f;
constexpr float LOCK_AZIMUTH_JITTER = 0.35f;
constexpr float HIGHEST_LOCK_ELEVATION = 1.42f;
constexpr float WHORL_RADIUS = 0.012f;
constexpr float SCALP_PROBE_START = 0.03f;
constexpr float SCALP_PROBE_STEP = 0.0015f;
constexpr float SCALP_PROBE_REACH = 0.2f;

Vec3 hairFlowOrigin(Hair h, Vec3 ponytailTie) {
    switch (h) {
        case Hair::SweptBack:
        case Hair::Mohawk:
        case Hair::Undercut: return FOREHEAD_PARTING;
        case Hair::SidePart: return SIDE_PARTING;
        case Hair::Tied:
        case Hair::Ponytail: return ponytailTie;
        default: return CROWN;
    }
}

Vec3 cubicBezier(const std::array<Vec3, 4>& control, float t) {
    const float s = 1 - t;
    return control[0] * (s * s * s) + control[1] * (3 * s * s * t) + control[2] * (3 * s * t * t) + control[3] * (t * t * t);
}

float softStep(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float ponytailRadius(float t) {
    if (t < PONYTAIL_FULLEST_AT) return PONYTAIL_TIE_RADIUS + (PONYTAIL_FULL_RADIUS - PONYTAIL_TIE_RADIUS) * softStep(0, PONYTAIL_FULLEST_AT, t);
    const float taper = std::pow((t - PONYTAIL_FULLEST_AT) / (1 - PONYTAIL_FULLEST_AT), PONYTAIL_TAPER_POWER);
    return PONYTAIL_FULL_RADIUS + (PONYTAIL_TIP_RADIUS - PONYTAIL_FULL_RADIUS) * taper;
}

constexpr float HAIR_UNCOVERED = 1.0f;
constexpr float HAIR_HIDDEN = -1.0f;
constexpr float IRON_HELM_RIM = 0.1f;
constexpr float BRIMMED_HAT_HAIR_TOP = 0.166f;
constexpr float HOOD_HAIR_TOP = 0.182f;
constexpr float BRIMMED_HAT_CUT_SOFTNESS = 0.006f;
constexpr float BRIMMED_HAT_CUT_TILT = -0.14f;

bool wearsBrimmedHat(const ItemInfo& head) {
    if (!head.id) return false;
    switch (Headwear(head.piece)) {
        case Headwear::GunnerHat:
        case Headwear::WideHat:
        case Headwear::TopHat:
        case Headwear::Bowler:
        case Headwear::FlatCap: return true;
        default: return false;
    }
}

/** Headwear whose sculpted volume decides where the hair under it ends. A modelled piece of this kind keeps
 * that volume as an invisible proxy: hair inside it is dropped and it shades the hair, as the sculpted hat did. */
bool clipsHairUnderHat(const ItemInfo& head) { return wearsBrimmedHat(head); }

bool wearsFaceMask(const ItemInfo& head) {
    if (!head.id) return false;
    const Headwear piece = Headwear(head.piece);
    return (piece == Headwear::GunnerHat || piece == Headwear::Hood || piece == Headwear::HalfMask) && (head.variant & HV_FACE_MASK);
}

float hairRim(const ItemInfo& head) {
    if (!head.id) return HAIR_UNCOVERED;
    switch (Headwear(head.piece)) {
        case Headwear::DomeHelm:
        case Headwear::Hood:
        case Headwear::PlagueMask: return HAIR_HIDDEN;
        case Headwear::IronHelm: return IRON_HELM_RIM;
        default: return HAIR_UNCOVERED;
    }
}

struct LockPattern {
    int rings = 4;
    int perRing = 14;
    float lowestElevation = -0.3f;
    float length = 0.045f;
    float rootRadius = 0.011f;
    float tipRadius = 0.008f;
    float lift = 0.002f;
};
constexpr LockPattern CROPPED_LOCKS{5, 15, -0.3f, 0.055f, 0.015f, 0.008f, 0.004f};
constexpr LockPattern PULLED_BACK_LOCKS{4, 13, -0.2f, 0.075f, 0.013f, 0.009f, 0.0015f};
constexpr Vec3 CROPPED_TOP_CENTRE{0, 0.176f, 0.006f};
constexpr Vec3 CROPPED_TOP_RADII{0.07f, 0.036f, 0.098f};
constexpr float CROPPED_TOP_TOUSLE = 0.0035f;
constexpr float CROPPED_TOP_TOUSLE_FREQUENCY = 38.0f;
constexpr int CROPPED_TUFTS = 7;
constexpr Vec3 CROPPED_TUFT_RADII{0.016f, 0.009f, 0.022f};
constexpr float CROPPED_TUFT_SPREAD = 0.045f;
constexpr float CROPPED_TUFT_BLEND = 0.008f;
constexpr float CROPPED_TOP_BLEND = 0.03f;
constexpr Vec3 FRINGE_PARTING{0.034f, 0.203f, 0.05f};
constexpr Vec3 FRINGE_LONG_SIDE_TEMPLE{-0.087f, 0.122f, 0.052f};
constexpr Vec3 FRINGE_SHORT_SIDE_TEMPLE{0.09f, 0.128f, 0.046f};
constexpr int FRINGE_SWEEP_STRANDS = 5;
constexpr float FRINGE_SWEEP_ROOT_RADIUS = 0.0075f;
constexpr float FRINGE_SWEEP_TIP_RADIUS = 0.002f;
constexpr float FRINGE_ROOT_SPAN = 0.08f;
constexpr float FRINGE_BLEND = 0.01f;
constexpr Vec3 PULLED_BACK_EAR_CLEARING{0.096f, 0.082f, -0.014f};
constexpr Vec3 PULLED_BACK_EAR_RADII{0.03f, 0.042f, 0.042f};
constexpr float PULLED_BACK_EAR_SOFTNESS = 0.014f;
constexpr float FRINGE_CELL = 0.0035f;
constexpr float FRINGE_DIP_INWARD = 0.035f;
constexpr float FRINGE_LONG_SIDE_DIP = -0.012f;
constexpr float FRINGE_SHORT_SIDE_DIP = 0.012f;
constexpr float FRINGE_SCALP_INFLATE = -0.004f;
constexpr float PULLED_BACK_HAIRLINE_SOFTNESS = 0.045f;
constexpr float STRAND_LEAVES_FACE_FROM = 0.4f;
constexpr float STRAND_LEAVES_FACE_TO = 0.72f;
constexpr int FRINGE_SEGMENTS = 18;
constexpr float SIDE_STRAND_ROOT_RADIUS = 0.006f;
constexpr float SIDE_STRAND_TIP_RADIUS = 0.002f;
constexpr LockPattern SWEPT_LOCKS{4, 13, -0.1f, 0.065f, 0.012f, 0.008f, 0.004f};
constexpr LockPattern SLICKED_LOCKS{4, 12, -0.2f, 0.06f, 0.009f, 0.007f, 0.001f};
constexpr LockPattern UNDERCUT_LOCKS{3, 12, 0.55f, 0.07f, 0.013f, 0.009f, 0.006f};
constexpr LockPattern PARTED_LOCKS{4, 14, -0.25f, 0.06f, 0.011f, 0.008f, 0.003f};
constexpr LockPattern CURLS{5, 17, -0.4f, 0.008f, 0.013f, 0.012f, 0.004f};
constexpr LockPattern LONG_TOP_LOCKS{4, 13, 0.0f, 0.07f, 0.011f, 0.008f, 0.003f};

bool scalpAlong(const Layer& scalp, Vec3 from, Vec3 dir, Vec3& hit) {
    if (scalp.eval(from + dir * SCALP_PROBE_START, 0) > 0) return false;
    for (float t = SCALP_PROBE_START; t < SCALP_PROBE_REACH; t += SCALP_PROBE_STEP) {
        const Vec3 p = from + dir * (t + SCALP_PROBE_STEP);
        if (scalp.eval(p, 0) > 0) {
            hit = from + dir * t;
            return true;
        }
    }
    return false;
}
constexpr float ROUNDED_PAULDRON = 0.92f;
constexpr int ROUNDED_PAULDRON_LAMES = 3;
constexpr int CRESTED_PAULDRON_LAMES = 4;
PauldronStyle pauldronStyle(uint32_t variant) {
    if (variant & SV_WINGED) return PauldronStyle::Winged;
    if (variant & SV_ROUNDED) return PauldronStyle::Rounded;
    if (variant & SV_CRESTED) return PauldronStyle::Crested;
    return PauldronStyle::Spiked;
}
constexpr float GUNNER_BRIM_Y = 0.165f;
constexpr float GUNNER_BRIM_HALF_WIDTH = 0.235f;
constexpr float GUNNER_BRIM_HALF_DEPTH = 0.245f;
constexpr float GUNNER_CROWN_BASE = 0.155f;
constexpr float GUNNER_CROWN_SHOULDER = 0.235f;
constexpr float GUNNER_CROWN_DOME_HEIGHT = 0.05f;
constexpr float GUNNER_CROWN_TOP = GUNNER_CROWN_SHOULDER + GUNNER_CROWN_DOME_HEIGHT;
constexpr float GUNNER_CROWN_BASE_RADIUS = 0.1f;
constexpr float GUNNER_CROWN_SHOULDER_RADIUS = 0.086f;
constexpr float GUNNER_CROWN_BACK_LEAN = 0.012f;
constexpr float GUNNER_BAND_BOTTOM = 0.172f;
constexpr float GUNNER_BAND_TOP = 0.2f;
constexpr int GUNNER_BAND_RIVETS = 12;
constexpr float GUNNER_BOSS_RADIUS = 0.022f;
constexpr float FACE_MASK_TOP = 0.050f;
constexpr float FACE_MASK_BACK = 0.015f;
constexpr float FACE_MASK_OFFSET = 0.029f;
constexpr float LEGGING_UNDER_GUARD = 0.02f;
constexpr float GORGET_COLLAR_HEIGHT = 0.04f;
constexpr float GORGET_COLLAR_INFLATE = 0.018f;
constexpr Vec3 QUIVER_TOP{0.11f, 0.17f, 0};
constexpr Vec3 QUIVER_BOTTOM{-0.02f, -0.36f, 0};
constexpr float QUIVER_RADIUS = 0.042f;
constexpr float QUIVER_GAP = 0.008f;
constexpr float QUIVER_TIP_LENGTH = 0.055f;
constexpr int QUIVER_ARROWS = 5;
constexpr float QUIVER_ARROW_REACH = 0.13f;
constexpr float QUIVER_STRAP_SHOULDER_X = 0.09f;
constexpr float PLUNGE_NECKLINE_BOTTOM = -0.03f;
constexpr float PLUNGE_NECKLINE_WIDTH = 0.11f;
constexpr float WIDE_FRONT_OPENING = 0.3f;
constexpr float HARNESS_STANDOFF = 0.006f;
constexpr int HARNESS_KNOTS = 7;
constexpr float BUCKLE_RELIEF = 0.012f;
constexpr float WIDE_BRIM_HALF_WIDTH = 0.25f;
constexpr float WIDE_BRIM_HALF_DEPTH = 0.258f;
constexpr float WIDE_HAT_CROWN_HEIGHT = 0.085f;
constexpr float WIDE_HAT_CROWN_CENTRE = 0.19f;
constexpr float DUSTER_BUCKLE_RADIUS = 0.054f;
constexpr float DUSTER_DRAPE_DROP = 0.32f;
constexpr float SHORT_DUSTER_DRAPE_DROP = 0.1f;
constexpr float BANDOLIER_RADIUS = 0.015f;
/** Pelvis-local hem of a TV_SHORT coat at the front (mid-thigh; tails behind) and how far its skirt flares out. */
constexpr float SHORT_HEM = -0.42f;
constexpr float SHORT_FLARE = 0.05f;
constexpr float LONG_DUSTER_FLARE = 0.2f;
constexpr float SKIRT_CLIP_TOP = -0.14f;
constexpr float SKIRT_FRONT_ALLOWANCE = 0.05f;
constexpr float SKIRT_BACK_ALLOWANCE = 0.14f;
constexpr float SKIRT_CLIP_SLAB = 0.3f;
constexpr float SKIRT_CLIP_BLEND = 0.04f;
/** Pelvis-local top of a coat worn as tails only (bare midriff and arms): just over the belt it hangs from. */
constexpr float TAILS_TOP = 0.09f;
/** SV_ASYMMETRIC on heavy plate: the single great pauldron is cut to the wearer instead of a man's matched pair. */
constexpr float FITTED_SHOULDER = 0.92f;
/** Heavy pauldron size before the armour's stand-off: layered and broad, but the head still rises clear of them. */
constexpr float HEAVY_PAULDRON = 1.02f;

struct Outfit {
    Sculptor& S;
    const HumanoidRig& r;
    uint32_t seed;
    float off;  // garment offset over automaton plating
    bool heavy = false;  // Bollwerk plate (plated top with the signal horn): bulkier, layered, belted
    static size_t I(int i) { return size_t(i); }
    static float SX(int s) { return s == 0 ? 1.0f : -1.0f; }

    // ---- modelled armour: plate layers are not meshed by surface nets; they are trim masks (and, like the fills,
    // hide what lies under them). finishModelledArmour() builds the visible plates with the hard-surface kit.
    struct ShellRec {
        int layer, bone, slot;
        bool edge;   // rolled edge along every border (plates; rims and bands are bands already)
        int nu, nv;  // grid over the shell's surface
    };
    std::vector<ShellRec> shellRecs;
    /** Layer `l` = one shell shape (ellipsoid, cone or loft) + cuts / subtractions: modelled instead of meshed. */
    void modelShell(int l, int bone, int slot, bool edge = true, int nu = 20, int nv = 0) {
        S.layers[I(l)].proxy = true;
        S.layers[I(l)].hard = true;
        shellRecs.push_back({l, bone, slot, edge, nu, nv});
    }
    struct RivetRec {
        Vec3 p, n;
        float r;
        int bone, slot;
        int8_t equip = -1;  // set by dressOutfit's tag()
    };
    std::vector<RivetRec> rivetRecs;

    /** Sleeves and gloves fit over a limb unless it is a prosthetic (automaton standard limbs follow the proxy). */
    bool armCovered(int s) const { return !S.mechArm[s] || (S.automaton() && S.look.prosthetic(ProstheticSlot(P_ARM_L + s)) == 0); }
    bool legCovered(int s) const { return !S.mechLeg[s] || (S.automaton() && S.look.prosthetic(ProstheticSlot(P_LEG_L + s)) == 0); }

    // ---- garments
    /** Adds the draped (lofted) cloth of equipment slot `equip` to layer `l`, a layer gap further out. */
    void enclose(int l, int equip, float gap = LAYER_GAP + 0.001f) {
        for (size_t i = 0, n = S.layers.size(); i < n; ++i) {
            if (S.layers[i].equip != equip || S.layers[i].proxy) continue;
            for (Shape sh : S.layers[i].shapes)
                if (sh.op == Shape::Add && sh.kind == Shape::LoftK && sh.shellT <= 0) {
                    sh.r.x += gap;
                    S.add(l, sh);
                }
        }
    }
    /** Torso garment down to `hem` (pelvis-local y) with a skirt split front/back (and at the sides if `strips`). */
    /** Cross-section of a long coat's skirt: two cones side by side at pelvis-local x = +-`ox`, z = `cz` (centred
     * between belly and back: the pelvis joint sits near the back), radius `r`. Their union holds the pelvis' skin all
     * the way down to where it ends at the thighs (the hips' wrap ends in a ledge there); a stadium, since hips are
     * wider than deep. The SDF body's old round fit without the MakeHuman body. */
    struct HipFit {
        float cz, ox, r;
    };
    HipFit hipFit() const {
        if (!S.mh) return {-0.005f, 0.0f, 0.165f};
        const uint32_t m = S.boneMask(bit(R_HIPS), -1);
        const BodyField& f = S.mh->field;
        const Vec3 at = S.P(r.pelvis, {0, 0.02f, 0});  // belly height, above the crotch
        float front = at.z + 0.4f, back = at.z - 0.4f;
        while (front > at.z - 0.4f && f.sample({at.x, at.y, front}, m, 1.0f) >= 0) front -= 0.002f;
        while (back < front && f.sample({at.x, at.y, back}, m, 1.0f) >= 0) back += 0.002f;
        const float cz = (front + back) * 0.5f - at.z;
        std::vector<std::pair<float, float>> skin;  // outermost skin points (x, z - cz) round the axis, pelvis-local
        for (float y = 0.0f; y >= -0.24f; y -= 0.02f)
            for (int k = 0; k < 24; ++k) {
                const float an = 2 * PI * float(k) / 24.0f, cx = std::sin(an), cs = std::cos(an);
                for (float d = 0.26f; d > 0.02f; d -= 0.002f)
                    if (f.sample(S.P(r.pelvis, {cx * d, y, cz + cs * d}), m, 1.0f) < 0) {
                        skin.push_back({cx * d, cs * d});
                        break;
                    }
            }
        float z0 = 1, z1 = -1;  // centre the skirt on the seat and belly together, not only on the belly
        for (const auto& pt : skin) z0 = std::min(z0, pt.second), z1 = std::max(z1, pt.second);
        const float dz = skin.empty() ? 0.0f : (z0 + z1) * 0.5f;
        for (auto& pt : skin) pt.second -= dz;
        HipFit best{cz + dz, 0, 1};
        for (float ox = 0; ox <= 0.1f; ox += 0.005f) {  // the narrowest stadium round all of them
            float rr = 0.06f;
            for (const auto& [x, z] : skin) rr = std::max(rr, std::sqrt((std::abs(x) - ox) * (std::abs(x) - ox) + z * z));
            if (PI * rr + 2 * ox < PI * best.r + 2 * best.ox) best = {cz + dz, ox, rr};
        }
        return best;
    }
    /** Widens a long coat `l` round thigh `side` so it still covers what is strapped to the thigh (modelled straps,
     * buckles, pouches) and the trouser leg: the skirt cone is only as wide as the wearer's hips. */
    void coverThigh(int l, int side, float inflate) {
        const int th = r.thigh[I(side)];
        const float len = 0.42f;
        const Vec3 a = S.P(th, {0, 0, 0}), dir = normalize(S.P(th, {0, -len, 0}) - a);
        float need = 0;  // distance of the outermost part from the thigh axis
        for (const Sculptor::Modelled& m : S.modelled) {
            if (m.bone != th && m.bone2 != th) continue;
            for (const Vec3& p : m.soup.p) {
                const float t = dot(p - a, dir);
                if (t > 0 && t < len) need = std::max(need, length(p - a - dir * t));
            }
        }
        if (need <= 0) return;  // nothing on the thigh: the hips' cone covers the trouser leg
        const float rr = need + 0.006f + 0.25f * inflate;
        S.add(l, S.cone(th, {0, -0.02f, 0}, th, {0, -len, 0}, rr, rr + 0.012f, 0.04f));
    }
    int tunic(int slot, float inflate, float hem, float flare, bool strips, float ragged = 0, float drop = 0.2f, float hollow = 0) {
        inflate += off;
        const int l = S.layer(slot, 0.011f);
        S.wrapCentre(l, bit(R_TORSO) | bit(R_HIPS), inflate);
        LoftStyle st;
        st.drop = drop;
        S.drapeTorso(l, st);
        if (hem < -0.3f) {
            const HipFit h = hipFit();  // the skirt hangs from the wearer's hips: slim bodies get slim coats
            const float hr = h.r + 0.004f;
            for (float sx : {1.0f, -1.0f})
                S.add(l, S.cone(r.pelvis, {sx * h.ox, -0.06f, h.cz}, r.pelvis, {sx * h.ox, hem + 0.05f, h.cz - 0.005f}, hr + inflate, hr + inflate + flare, 0.06f));
            for (int side = 0; side < 2; ++side) coverThigh(l, side, inflate);
        }
        if (hollow > 0) S.add(l, Sculptor::hollow(hollow));  // a coat of real thickness: openings show what is under it
        if (hem < -0.3f) {
            // split from the hem up to the crotch, so each half follows its own leg
            const float y0 = hem - 0.06f, y1 = -0.13f;
            S.add(l, S.box(r.pelvis, {0, (y0 + y1) * 0.5f, 0}, {0.011f, (y1 - y0) * 0.5f, 0.45f}, 0.005f, 0.006f)).sub();
            if (strips)
                for (float sx : {1.0f, -1.0f})
                    S.add(l, S.box(r.pelvis, {sx * 0.3f, (y0 + y1) * 0.5f, 0}, {0.16f, (y1 - y0) * 0.5f, 0.011f}, 0.005f, 0.006f)).sub();
        }
        Shape h = S.cut(r.pelvis, {0, hem, 0}, {0, -1, 0}, 0.004f);
        if (ragged > 0) h.noisy(ragged, 28, seed + 11);
        S.add(l, h);
        S.add(l, S.cone(r.neck, {0, -0.06f, -0.008f}, r.neck, {0, 0.05f, 0}, 0.058f + inflate, 0.052f + inflate, 0.01f)).sub();
        return l;
    }
    /** Opens the front of a hollow long coat `l` (tunic with `hollow`): a V from the belt down to the hem, the skirts
     * swept apart over the legs, and with `chest` a V from the belt up to the collar over what is worn under it
     * (`wide`: the coat hangs open over a bustier and the bare midriff, its fronts pushed back to the sides).
     * `belt` = pelvis-local height of the belt's middle, `width` = half width of the opening at the hem. */
    void openCoat(int l, float hem, float belt, float width, bool chest, bool wide = false) {
        auto front = [&](int bone, Vec3 at) { return S.frontZ(l, S.P(bone, at)) - Z(bone); };  // bone-local front z
        // the chest V follows the front surface (over the bust) in a chain of cones: probe it before cutting anything
        struct Knot {
            int bone;
            Vec3 at;
            float r;
        };
        std::vector<Knot> v;
        if (chest) {
            const float pc = Y(r.chest) - Y(r.pelvis);  // chest height, pelvis-local
            const std::pair<float, float> narrow[] = {{belt + 0.035f, 0.004f}, {pc - 0.08f, 0.022f}, {pc - 0.02f, 0.04f}, {pc + 0.05f, 0.058f}, {pc + 0.11f, 0.072f}};
            const std::pair<float, float> open[] = {{belt + 0.035f, 0.07f}, {pc - 0.08f, 0.1f}, {pc - 0.02f, 0.1f}, {pc + 0.05f, 0.095f}, {pc + 0.11f, 0.09f}};
            for (const auto& [y, rr] : wide ? open : narrow) v.push_back({r.pelvis, {0, y, front(r.pelvis, {0, y, 0}) + 0.002f}, rr});
            v.push_back({r.neck, {0, 0.03f, 0.045f}, 0.09f});  // the throat: the coat has no surface there to probe
        }
        const float y0 = belt - 0.035f, y1 = hem - 0.1f;
        S.add(l, S.cone(r.pelvis, {0, y0, front(r.pelvis, {0.03f, y0, 0}) + 0.004f}, r.pelvis, {0, y1, front(r.pelvis, {0.06f, hem + 0.02f, 0}) + 0.07f},
                        0.006f, width + 0.05f, 0.012f))
            .sub();
        for (size_t i = 1; i < v.size(); ++i) S.add(l, S.cone(v[i - 1].bone, v[i - 1].at, v[i].bone, v[i].at, v[i - 1].r, v[i].r, 0.006f)).sub();
    }
    void clipSkirtDepth(int l, float hem) {
        const HipFit h = hipFit();
        const float hipDepth = h.r + 0.021f + off;
        const float top = SKIRT_CLIP_TOP, bottom = hem - 0.1f, midY = (top + bottom) * 0.5f, halfY = (top - bottom) * 0.5f;
        const float front = h.cz + hipDepth + SKIRT_FRONT_ALLOWANCE, back = h.cz - hipDepth - SKIRT_BACK_ALLOWANCE;
        std::vector<Shape>& shapes = S.layers[I(l)].shapes;
        const auto hollowAt = std::find_if(shapes.begin(), shapes.end(), [](const Shape& sh) { return sh.op == Shape::Hollow; });
        const size_t at = size_t(hollowAt - shapes.begin());
        Shape frontCut = S.box(r.pelvis, {0, midY, front + SKIRT_CLIP_SLAB}, {0.6f, halfY, SKIRT_CLIP_SLAB}, 0.01f, SKIRT_CLIP_BLEND);
        Shape backCut = S.box(r.pelvis, {0, midY, back - SKIRT_CLIP_SLAB}, {0.6f, halfY, SKIRT_CLIP_SLAB}, 0.01f, SKIRT_CLIP_BLEND);
        frontCut.op = backCut.op = Shape::Sub;
        shapes.insert(shapes.begin() + std::ptrdiff_t(at), {frontCut, backCut});
    }
    void backVent(int l, float hem, float belt, float width) {
        auto back = [&](Vec3 at) { return S.outerZ(S.P(r.pelvis, at), -1.0f) - Z(r.pelvis); };
        const float y0 = belt - BACK_VENT_BELOW_BELT, y1 = hem - 0.1f;
        S.add(l, S.cone(r.pelvis, {0, y0, back({0, y0, 0}) - 0.004f}, r.pelvis, {0, y1, back({0, hem + 0.02f, 0}) - 0.03f}, 0.006f, width, 0.012f))
            .sub()
            .nearOnly();
    }
    void tabard(int slot, float belt) {
        const float top = belt - 0.02f, bottom = top - TABARD_LENGTH, mid = (top + bottom) * 0.5f;
        const float z = S.outerZ(S.P(r.pelvis, {0, mid, 0}), 1.0f) - Z(r.pelvis) + TABARD_STANDOFF;
        const int k = S.layer(slot, 0.004f);
        S.add(k, S.box(r.pelvis, {0, mid, z}, {TABARD_HALF_WIDTH, TABARD_LENGTH * 0.5f, 0.004f}, 0.002f, 0.006f, {0.06f, 0, 0}))
            .noisy(0.002f, 35, seed + 61)
            .rigid(r.pelvis);
    }
    int collar(int slot, float height, float inflate) {
        inflate += off;
        const int l = S.layer(slot, 0.008f);
        S.add(l, S.cone(r.neck, {0, -0.06f, -0.01f}, r.neck, {0, height, 0}, 0.075f + inflate, 0.062f + inflate, 0.02f));
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, height + 0.05f, 0}, 0.05f + off, 0.05f + off, 0.005f)).sub();
        return l;
    }
    /** A V neckline cut into `garment` (and the collar `collar`) from chest-local height `bottom` up past the
     * collar, `width` wide there (the cone reaches in to the skin: a jerkin is solid down to the body). */
    void vNeck(int garment, int collar, float bottom, float width) {
        const float z = S.frontZ(garment, S.P(r.chest, {0, bottom, 0})) - Z(r.chest);  // the collar has no surface there
        neckline = S.cone(r.chest, {0, bottom, z + 0.004f}, r.neck, {0, 0.06f, 0.06f}, 0.004f, width, 0.008f).sub();
        for (int l : {garment, collar}) S.add(l, neckline);
    }
    /** The V neckline cut (vNeck), also taken out of a scarf worn over it; op Add = none. */
    Shape neckline;
    /** Sleeves from the shoulder to `end` (forearm-local y, <= 0; above 0 = short). Prosthetic arms keep a bare stump. */
    void sleeves(int slot, float inflate, float end, float bell = 0, float ragged = 0) {
        inflate += off;
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.01f);
            if (!armCovered(s)) {
                S.wrap(l, bit(R_UPPERARM), inflate, s);
                S.add(l, S.cut(r.upperArm[I(s)], {0, S.automaton() ? -0.2f : -0.095f, 0}, {0, -1, 0}, 0.003f));
                continue;
            }
            S.wrap(l, bit(R_UPPERARM) | (end < 0 ? bit(R_FOREARM) : 0), inflate, s);
            if (bell > 0) S.add(l, S.cone(r.foreArm[I(s)], {0, 0.0f, 0}, r.hand[I(s)], {0, 0.03f, 0}, 0.05f + inflate, 0.05f + bell, 0.04f));
            Shape c = S.cut(r.foreArm[I(s)], {0, end, 0}, {0, -1, 0}, 0.003f);
            if (ragged > 0) c.noisy(ragged, 30, seed + 20 + uint32_t(s));
            S.add(l, c);
        }
    }
    /** Trouser legs down to `bottom` (shin-local y; below -0.4 = full length) and the seat. */
    void trousers(int slot, float inflate, float bottom = -1, float puff = 0, bool fitted = false) {
        inflate += off;
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.011f);
            const float b = legCovered(s) ? bottom : std::max(bottom, -0.03f);
            S.wrap(l, bit(R_THIGH) | (b < 0.0f ? bit(R_SHIN) : 0), inflate, s);
            if (!fitted) S.add(l, S.cone(r.thigh[I(s)], {0, 0.06f, 0}, r.thigh[I(s)], {0, -0.1f, 0}, 0.1f + inflate, 0.09f + inflate, 0.04f));
            if (puff > 0) S.add(l, S.ell(r.thigh[I(s)], {0, -0.3f, 0.005f}, {0.07f + puff, 0.13f, 0.065f + puff}, 0.04f));
            if (b > -0.4f) S.add(l, S.cut(r.shin[I(s)], {0, b, 0}, {0, -1, 0}, 0.003f));
        }
        const int l = S.layer(slot, 0.011f);  // seat
        S.wrapCentre(l, bit(R_HIPS), inflate);
        S.add(l, S.cut(r.spine, {0, -0.04f, 0}, {0, 1, 0}, 0.004f));
    }
    void bareUpperThighs(size_t firstLeg) {
        for (int s = 0; s < 2; ++s) S.add(int(firstLeg) + s, S.cut(r.thigh[I(s)], {0, -THIGH_GUARD_TOP - LEGGING_UNDER_GUARD, 0}, {0, 1, 0}, 0.003f));
    }
    void skirt(int slot, float inflate, float hem, float flare) {
        inflate += off;
        const int l = S.layer(slot, 0.01f);
        S.wrapCentre(l, bit(R_HIPS), inflate);
        S.add(l, S.cone(r.pelvis, {0, 0.02f, 0}, r.pelvis, {0, hem + 0.05f, -0.01f}, 0.165f + inflate, 0.165f + inflate + flare, 0.06f));
        S.add(l, S.cut(r.spine, {0, -0.03f, 0}, {0, 1, 0}, 0.004f));
        S.add(l, S.cut(r.pelvis, {0, hem, 0}, {0, -1, 0}, 0.004f));
        const float y0 = hem - 0.06f, y1 = -0.13f;  // hidden split between the legs
        S.add(l, S.box(r.pelvis, {0, (y0 + y1) * 0.5f, -0.25f}, {0.011f, (y1 - y0) * 0.5f, 0.2f}, 0.005f, 0.006f)).sub();
    }
    /** Boots up to `top` (shin-local y), optional cuff and metal toe cap. */
    void boots(int slot, float top, float inflate, bool cuff, int capSlot = -1) {
        inflate += off;
        for (int s = 0; s < 2; ++s) {
            if (!legCovered(s)) continue;
            const int l = S.layer(slot, 0.009f);
            S.wrap(l, bit(R_SHIN) | bit(R_FOOT), inflate, s);
            const float floorY = -S.B[I(r.foot[I(s)])](1, 3);
            const float soleHalfY = 0.010f;
            S.add(l, S.box(r.foot[I(s)], {0, std::max(-0.072f, floorY + soleHalfY), 0.046f}, {0.038f + inflate * 0.5f, soleHalfY, 0.106f + inflate * 0.5f}, 0.008f, 0.008f));
            S.add(l, S.ell(r.foot[I(s)], {0, -0.05f, 0.114f}, {0.042f + inflate * 0.6f, 0.024f + inflate * 0.4f, 0.052f + inflate * 0.4f}, 0.012f));
            S.add(l, S.cut(r.foot[I(s)], {0, floorY, 0}, {0, -1, 0}, 0.002f));
            S.add(l, S.cut(r.shin[I(s)], {0, top, 0}, {0, 1, 0}, 0.003f));
            if (cuff) S.add(l, S.cone(r.shin[I(s)], {0, top + 0.012f, 0.004f}, r.shin[I(s)], {0, top - 0.05f, 0.004f}, 0.07f + inflate, 0.064f + inflate, 0.01f));
            if (capSlot >= 0) {
                const int c = S.layer(capSlot, 0.006f);
                S.add(c, S.ell(r.foot[I(s)], {0, -0.052f, 0.125f}, {0.046f + inflate * 0.6f, 0.032f + inflate * 0.4f, 0.055f}, 0)).rigid(r.foot[I(s)]);
                S.add(c, S.cut(r.foot[I(s)], {0, 0, 0.11f}, {0, 0, -1}, 0.003f));
                S.add(c, S.cut(r.foot[I(s)], {0, std::max(-0.074f, floorY), 0}, {0, -1, 0}, 0.002f));
            }
        }
    }
    void highBoots(int slot, int cuffSlot, float top, float shaft = 0.006f) {
        for (int s = 0; s < 2; ++s) {
            if (!legCovered(s)) continue;
            const int th = r.thigh[I(s)];
            const int l = S.layer(slot, 0.008f);
            S.wrap(l, bit(R_THIGH) | bit(R_SHIN) | bit(R_FOOT), shaft + off, s);
            const float floorY = -S.B[I(r.foot[I(s)])](1, 3);
            const float soleHalfY = 0.009f;
            S.add(l, S.box(r.foot[I(s)], {0, std::max(-0.072f, floorY + soleHalfY), 0.046f}, {0.036f + off * 0.5f, soleHalfY, 0.102f + off * 0.5f}, 0.007f, 0.008f));
            S.add(l, S.cut(r.foot[I(s)], {0, floorY, 0}, {0, -1, 0}, 0.002f));
            S.add(l, S.cut(th, {0, top, 0}, {0, 1, -0.35f}, 0.003f));
            const int c = S.layer(cuffSlot, 0.006f);
            S.wrap(c, bit(R_THIGH), shaft + 0.005f + off, s);
            S.add(c, S.cut(th, {0, top + 0.004f, 0}, {0, 1, -0.35f}, 0.002f));
            S.add(c, S.cut(th, {0, top - 0.035f, 0}, {0, -1, 0.35f}, 0.002f));
        }
    }
    /** Chest-local height of a bodice's top edge (sweetheart neckline). */
    static constexpr float NECKLINE = 0.078f, CUP_ABOVE_APEX = 0.05f;
    /** Chest-local height of the under-bust line: a cropped bodice ends here and a bare midriff starts. */
    static constexpr float UNDERBUST = -0.035f;
    /** Fitted, strapless bodice: sweetheart neckline, pointed front, busk and crossed front lacing; `cropped` ends it
     * under the bust (a bustier over a bare midriff). */
    int corset(int slot, int lacingSlot, int buskSlot, bool cropped = false, float topEdge = NECKLINE, float apex = 0.035f, bool splitCups = true) {
        const int l = S.layer(slot, 0.007f);
        S.wrapCentre(l, bit(R_TORSO) | bit(R_HIPS), 0.0065f + off);
        LoftStyle st;  // boned: pulls the waist in, but bridges the cleavage
        st.drop = 2.0f, st.smooth = 2, st.hullArc = 1.1f;
        S.drapeTorso(l, st);
        S.add(l, S.cut(r.chest, {0, topEdge, 0}, {0, 1, -0.3f}, 0.004f));    // neckline, lower at the back
        S.add(l, S.cut(r.pelvis, {0, -0.015f, 0}, {0, -1, -0.45f}, 0.004f));   // pointed at the front
        S.add(l, S.ell(r.chest, {0, 0.1f, 0.12f}, {0.016f, 0.032f, 0.06f}, 0.01f)).sub();  // sweetheart dip
        const Shape underBust = S.cut(r.chest, {0, UNDERBUST, 0}, {0, -1, 0}, 0.004f);
        if (cropped) {
            S.add(l, underBust);
            if (splitCups) S.add(l, cleavage(apex));
        }
        // piping along the top edge
        const int p = S.layer(buskSlot, 0.0045f);
        {
            Layer src = S.layers[I(l)];
            for (Shape& sh : src.shapes)
                if (sh.op == Shape::Add && (sh.kind == Shape::LoftK || sh.kind == Shape::Field)) sh.r.x += 0.0045f, S.add(p, sh);
        }
        S.add(p, S.cut(r.chest, {0, topEdge, 0}, {0, 1, -0.3f}, 0.002f));
        S.add(p, S.cut(r.chest, {0, topEdge - 0.012f, 0}, {0, -1, 0.3f}, 0.002f));
        S.add(p, S.ell(r.chest, {0, 0.1f, 0.12f}, {0.016f, 0.032f, 0.06f}, 0.01f)).sub();
        if (cropped) {
            bottomPiping(l, p);
            if (splitCups) S.add(p, cleavage(apex));
        }
        // lacing: eyelets either side of the centre front, criss-crossed cord
        const int lace = S.layer(lacingSlot, 0.0022f);
        const float y0 = cropped ? Y(r.chest) + UNDERBUST + 0.012f : S.B[I(r.pelvis)].transformPoint({0, 0, 0}).y - 0.01f;
        const float y1 = S.B[I(r.chest)].transformPoint({0, 0, 0}).y + std::min(0.035f, topEdge - 0.01f);
        constexpr int N = 7;
        Vec3 prev[2];
        for (int i = 0; i < N; ++i) {
            const float y = y0 + (y1 - y0) * float(i) / float(N - 1);
            for (int s = 0; s < 2; ++s) {
                const float x = SX(s) * 0.014f;
                const float z = S.frontZ(l, {x, y, 0}) + 0.0012f;
                const Vec3 e{x, y, z};
                Shape eyelet = S.ell(0, {}, V(0.0024f));
                eyelet.c = e, eyelet.bone = r.spine;
                S.add(p, eyelet);
                if (i > 0) {
                    Shape c = S.cone(0, {}, 0, {}, 0.0012f, 0.0012f, 0.001f);
                    c.c = prev[1 - s], c.b = e, c.bone = r.spine;
                    S.add(lace, c);
                }
                prev[s] = e;
            }
        }
        return l;
    }
    /** Chest-local height where the front of the body stands out furthest beside the sternum (bust or pectorals):
     * bodies differ, so cups and bands are placed from it rather than at fixed heights. */
    float bustApex() {
        constexpr float X = 0.06f, LOW = -0.04f, HIGH = 0.22f, STEP = 0.005f;
        float best = -1e9f, apex = 0.04f;
        for (float y = LOW; y <= HIGH; y += STEP) {
            const float z = S.outerZ(S.P(r.chest, {X, y, 0}), 1);
            if (z > best) best = z, apex = y;
        }
        return apex;
    }
    /** Brass studs down both front edges of the open coat `coat`, from the pelvis-local height `bottom` up to `top`:
     * along each height a ray from the front finds where the coat begins beside the opening. */
    void frontEdgeStuds(int coat, float bottom, float top) {
        constexpr float STUD = 0.011f, PITCH = 0.08f, STEP = 0.003f, INSET = 0.016f;
        const int l = S.layer(TRIM, 0.0035f);  // before taking the coat: adding a layer may move the others
        const Layer& L = S.layers[I(coat)];
        const Vec3 axis = S.P(r.pelvis, {0, 0, 0});
        for (float y = bottom; y <= top; y += PITCH)
            for (int s = 0; s < 2; ++s) {
                const float sx = SX(s);
                for (float x = 0.0f; x < 0.2f; x += STEP) {
                    bool hit = false;
                    for (float z = 0.35f; z > -0.05f && !hit; z -= STEP) {
                        const Vec3 p = axis + Vec3{sx * (x + INSET), y, z};
                        if (L.eval(p, 0) > 0) continue;
                        S.add(l, S.ell(r.pelvis, p + Vec3{0, 0, 0.002f} - axis, {STUD, STUD, STUD}));
                        hit = true;
                    }
                    if (hit) break;
                }
            }
    }
    /** The V between the cups of a cropped bodice (it becomes an armoured bra instead of a band round the bust). */
    Shape cleavage(float apex = 0.035f) const { return S.ell(r.chest, {0, apex + 0.04f, 0.14f}, {0.034f, 0.11f, 0.09f}, 0.014f).sub(); }
    /** A band of piping `p` along the under-bust edge of the cropped bodice `l`: the bodice a little further out. */
    void bottomPiping(int l, int p) {
        const int band = S.layer(S.layers[I(p)].slot, 0.0045f);
        for (Shape sh : S.layers[I(l)].shapes)
            if (sh.op == Shape::Add && (sh.kind == Shape::LoftK || sh.kind == Shape::Field)) sh.r.x += 0.0045f, S.add(band, sh);
        S.add(band, S.cut(r.chest, {0, UNDERBUST - 0.002f, 0}, {0, -1, 0}, 0.002f));
        S.add(band, S.cut(r.chest, {0, UNDERBUST + 0.01f, 0}, {0, 1, 0}, 0.002f));
    }
    /** Brass studs round the hem of the long coat `coat`, `above` the hem line (pelvis-local height `hemAt(z)` at
     * pelvis-local depth z): each sits on the coat's surface where a ray from outside meets it, so the open front
     * gets none. The studs are a layer of their own and follow the coat like its buttons. */
    void hemStuds(int coat, const std::function<float(float)>& hemAt, float above) {
        constexpr int STUDS = 30;
        constexpr float STUD = 0.011f, REACH = 0.4f, STEP = 0.002f;  // chunky: read at game distance, survive the budget  // chunky: read from the game camera
        S.outerZ({0, 0, 0}, 1);  // finishes the layers
        const int l = S.layer(TRIM, 0.0035f);  // before taking the coat: adding a layer may move the others
        const Layer& L = S.layers[I(coat)];
        const Vec3 axis = S.P(r.pelvis, {0, 0, 0});
        for (int k = 0; k < STUDS; ++k) {
            const float a = 2 * PI * (float(k) + 0.5f) / float(STUDS);
            const Vec3 dir{std::sin(a), 0, std::cos(a)};
            const float y = hemAt(dir.z * 0.15f) + above;
            for (float d = REACH; d > 0.05f; d -= STEP) {
                const Vec3 p = axis + Vec3{0, y, 0} + dir * d;
                if (L.eval(p, 0) > 0) continue;
                S.add(l, S.ell(r.pelvis, p + dir * 0.002f - axis, {STUD, STUD, STUD}));
                break;
            }
        }
    }
    /** A TV_SHORT coat: the hem climbs from the calves at the back to mid-thigh at the front (tails behind, legs free). */
    static constexpr float SHORT_SLOPE = 2.2f;
    void cutFrontHigh(int coat) {
        S.add(coat, S.cut(r.pelvis, {0, SHORT_HEM - 0.18f, 0}, normalize(Vec3{0, -1, SHORT_SLOPE}), 0.006f));
    }
    /** Pelvis-local height of a TV_SHORT coat's hem at pelvis-local depth z (front positive). */
    static float shortHemAt(float z) { return SHORT_HEM - 0.18f + SHORT_SLOPE * z; }
    void gloves(int slot, float cuff, float flare) {
        for (int s = 0; s < 2; ++s) {
            if (S.mechArm[s]) continue;
            const int l = S.layer(slot, 0.0075f);
            S.wrap(l, bit(R_HAND), 0.005f, s);
            S.add(l, S.cone(r.foreArm[I(s)], {0, cuff, 0}, r.hand[I(s)], {0, -0.005f, 0}, 0.038f + flare, 0.034f, 0.012f));
        }
    }
    /** Belt at pelvis-local height y. Over a draped garment (`on` >= 0) it is a loft of that garment's surface,
     * so it sits on the cloth instead of sinking into it; with a buckle and, if `pouches`, two riveted pouches. */
    int solidScratchCopy(int l) {
        const std::vector<Shape>& shapes = S.layers[I(l)].shapes;
        const auto hollowAt = std::find_if(shapes.begin(), shapes.end(), [](const Shape& sh) { return sh.op == Shape::Hollow; });
        if (hollowAt == shapes.end()) return l;
        std::vector<Shape> solid(shapes.begin(), hollowAt);
        const int copy = S.layer(S.layers[I(l)].slot, S.layers[I(l)].cell);
        S.layers[I(copy)].shapes = std::move(solid);
        return copy;
    }
    void dropScratchCopy(int copy, int original) {
        if (copy != original) S.layers.pop_back();
    }
    Vec3 belt(int slot, float y, float width, float inflate, int buckleSlot, int on = -1, bool pouches = false, bool overHollowCoat = false) {
        inflate += off;
        const int l = S.layer(slot, 0.006f);
        const float yw = Y(r.pelvis) + y;
        const Loft* lf = nullptr;
        if (on >= 0) {
            LoftStyle st;
            st.drop = st.rise = 0.2f, st.smooth = 2, st.offset = 0.004f;
            const int probe = overHollowCoat ? solidScratchCopy(on) : on;
            lf = &S.layerLoft(probe, yw - width - 0.02f, yw + width + 0.02f, st);
            dropScratchCopy(probe, on);
            S.add(l, S.loftShape(*lf, 0, r.pelvis));
        } else {
            S.wrapCentre(l, bit(R_TORSO) | bit(R_HIPS), inflate);
        }
        S.add(l, S.cut(r.pelvis, {0, y + width, 0}, {0, 1, 0}, 0.003f));
        S.add(l, S.cut(r.pelvis, {0, y - width, 0}, {0, -1, 0}, 0.003f));
        const Vec3 front = lf ? lf->point(yw, 0, 0.002f) : Vec3{0, yw, S.frontZ(l, S.P(r.pelvis, {0, y, 0})) - 0.002f};
        if (buckleSlot >= 0) {
            const int b = S.layer(buckleSlot, 0.004f);
            S.add(b, wCyl(r.pelvis, front - Vec3{0, 0, 0.004f}, front + Vec3{0, 0, BUCKLE_RELIEF}, width * 1.25f, 0.002f));
            S.add(b, wEll(r.pelvis, front + Vec3{0, 0, BUCKLE_RELIEF}, {0.005f, width * 0.9f, 0.005f}));
        }
        if (pouches && lf)
            for (float a : {1.05f, -1.05f}) {  // leather pouches on the hips, brass stud on the flap
                const Vec3 n = lf->dir(a), c = lf->point(yw - width * 0.4f, a, 0.02f);
                const Vec3 side = cross(Vec3{0, 1, 0}, n);
                const int p = S.layer(LEATHER, 0.004f);
                Shape box = S.box(r.pelvis, {}, {0.045f, 0.05f, 0.02f}, 0.008f);
                box.c = c - Vec3{0, 0.03f, 0}, box.ax = side, box.ay = {0, 1, 0}, box.az = n;
                S.add(p, box).rigid(r.pelvis);
                Shape flap = box;
                flap.c = c + n * 0.004f - Vec3{0, 0.006f, 0}, flap.r = {0.048f, 0.026f, 0.02f};
                S.add(p, flap).rigid(r.pelvis);
                const int t = S.layer(TRIM, 0.003f);
                S.add(t, wEll(r.pelvis, c + n * 0.025f - Vec3{0, 0.022f, 0}, V(0.006f))).rigid(r.pelvis);
            }
        return front;
    }
    void roundBuckle(int slot, Vec3 c, float radius) {
        const int b = S.layer(slot, 0.002f);
        const Vec3 out{0, 0, 1};
        auto disc = [&](float rad, float back, float front) { return wCyl(r.pelvis, c + out * back, c + out * front, rad, 0.0015f); };
        S.add(b, disc(radius, -0.004f, 0.008f)).rigid(r.pelvis);
        S.add(b, disc(radius * 0.8f, 0.005f, 0.02f)).sub();
        S.add(b, disc(radius * 0.56f, 0.0f, 0.009f)).rigid(r.pelvis);
        S.add(b, disc(radius * 0.4f, 0.0065f, 0.02f)).sub();
        S.add(b, wEll(r.pelvis, c + out * 0.006f, {radius * 0.26f, radius * 0.26f, 0.006f})).rigid(r.pelvis);
    }
    void band(int slot, uint32_t regions, float inflate, int bone, float y0, float y1) {
        inflate += off;
        const int l = S.layer(slot, 0.007f);
        S.wrapCentre(l, regions, inflate);
        S.add(l, S.cut(bone, {0, y1, 0}, {0, 1, 0}, 0.002f));
        S.add(l, S.cut(bone, {0, y0, 0}, {0, -1, 0}, 0.002f));
    }
    /** Domed shoulder plate with overlapping lames (rigidly following upper arm and chest); `sides` bit mask. */
    void pauldrons(int slot, int lames, float size, int trimSlot, int sides) {
        size *= S.ph.shoulders * (1 + off * 4);
        for (int s = 0; s < 2; ++s) {
            if (!(sides & (1 << s))) continue;
            const float sx = SX(s);
            const int ua = r.upperArm[I(s)];
            const Vec3 tilt{0, 0, -sx * 0.35f};
            for (int i = 0; i < lames; ++i) {
                const float k = std::pow(0.93f, float(i));
                const Vec3 c{sx * 0.03f, 0.02f - 0.042f * float(i) * size, 0};
                const Vec3 rad = Vec3{0.118f, i == 0 ? 0.085f : 0.06f, 0.12f} * (size * k);
                const float lo = c.y - (i == 0 ? 0.01f : 0.028f) * size, hi = c.y + 0.012f * size;
                const int l = S.layer(slot, 0.007f);
                S.add(l, S.ell(ua, c, rad, 0, tilt)).shell(0.0075f).rigid(ua, r.chest, 0.4f);
                S.add(l, S.cut(ua, {0, lo, 0}, {0, -1, 0}, 0.003f));
                if (i > 0) S.add(l, S.cut(ua, {0, hi, 0}, {0, 1, 0}, 0.003f));
                S.add(l, S.cut(ua, {-sx * 0.045f, 0, 0}, {-sx, 0, 0}, 0.004f));
                modelShell(l, ua, slot, true, 14, 8);
                if (trimSlot >= 0) {  // rolled edge along the rim
                    const int t = S.layer(trimSlot, 0.0055f);
                    S.add(t, S.ell(ua, c, rad + V(0.003f), 0, tilt)).shell(0.0068f).rigid(ua, r.chest, 0.4f);
                    S.add(t, S.cut(ua, {0, lo, 0}, {0, -1, 0}, 0.002f));
                    S.add(t, S.cut(ua, {0, lo + 0.013f, 0}, {0, 1, 0}, 0.002f));
                    S.add(t, S.cut(ua, {-sx * 0.045f, 0, 0}, {-sx, 0, 0}, 0.004f));
                    modelShell(t, ua, trimSlot, false, 14, 24);
                }
            }
        }
    }
    // ---- hard-surface armour: lofted plates with a stand-off over what they cover, real thickness, rigid binding
    static constexpr float PLATE_T = 0.004f;  // half thickness (shell): 8 mm, reads as plate at game distance
    float Y(int bone) const { return S.P(bone, {0, 0, 0}).y; }
    /** World z of a bone: frontZ/outerZ give world depths, torso shapes take bone-local ones (the axes are aligned, the
     * MakeHuman body's origin is not at z = 0). */
    float Z(int bone) const { return S.P(bone, {0, 0, 0}).z; }
    /** Shape at a bind-pose point: an ellipsoid (rivet, boss) or a flat cylinder between two world points. */
    Shape wEll(int bone, Vec3 c, Vec3 rad) const {
        Shape e = S.ell(bone, {}, rad);
        e.c = c;
        return e;
    }
    Shape wCyl(int bone, Vec3 a, Vec3 b, float rad, float round = 0.001f) const {
        Shape c = S.cyl(bone, {}, {0, 0.01f, 0}, rad, round);
        c.c = a, c.b = b;
        return c;
    }
    Shape wRod(int bone, Vec3 a, Vec3 b, float rad) const {
        Shape c = S.cone(bone, {}, bone, {0, 0.01f, 0}, rad, rad, 0);
        c.c = a, c.b = b;
        return c;
    }
    /** A plate from a loft: shell of half thickness PLATE_T whose inner face lies on the loft (+ `out`). The same
     * volume, solid and slightly smaller, goes into a proxy layer: whatever is under the plate (cloth, skin) is
     * hidden there, which saves triangles and keeps the body from poking through when it bends under a rigid plate. */
    int plate(int slot, const Loft& lf, float out, int b0, int b1 = -1, float w = 0, float fillOut = -1) {
        const int l = S.layer(slot, 0.0045f);
        S.layers[I(l)].hard = true;
        S.add(l, S.loftShape(lf, out + PLATE_T, b0)).shell(PLATE_T).rigid(b0, b1, w);
        modelShell(l, b0, slot, true);
        const int fill = S.layer(slot, 0.01f);
        S.layers[I(fill)].proxy = true;
        S.add(fill, S.loftShape(lf, fillOut >= 0 ? fillOut : out - 0.002f, b0));
        return l;
    }
    /** Applies a cut (or subtraction) to a plate and its fill proxy (the layer after it). */
    void plateCut(int l, const Shape& c) {
        S.add(l, c);
        S.add(l + 1, c);
    }
    /** Rivets along a loft ring at axis parameter t, angles a0..a1. */
    void rivets(int slot, const Loft& lf, float t, float a0, float a1, int n, float out, int b0, int b1 = -1, float w = 0) {
        (void)b1, (void)w;
        for (int i = 0; i < n; ++i) {
            const float a = n > 1 ? a0 + (a1 - a0) * float(i) / float(n - 1) : a0;
            const Vec3 p = lf.point(t, a, out), q = lf.point(t, a, out + 0.01f);
            rivetRecs.push_back({p, normalize(q - p), 0.0055f, b0, slot});
        }
    }
    /** Rolled rim: a thicker band of the plate between axis parameters t0 and t1. */
    int rim(int slot, const Loft& lf, float out, float t0, float t1, int b0, int b1 = -1, float w = 0) {
        const int l = S.layer(slot, 0.003f);
        S.layers[I(l)].hard = true;
        S.add(l, S.loftShape(lf, out + PLATE_T, b0)).shell(PLATE_T + 0.0025f).rigid(b0, b1, w);
        modelShell(l, b0, slot, false);
        const Vec3 o = lf.o, ax = lf.ay;
        Shape lo = S.cut(b0, {}, {0, -1, 0}, 0.002f), hi = S.cut(b0, {}, {0, 1, 0}, 0.002f);
        lo.c = o + ax * t0, lo.ay = ax * -1.0f;
        hi.c = o + ax * t1, hi.ay = ax;
        S.add(l, lo), S.add(l, hi);
        return l;
    }
    /**
     * Builds the visible armour from the records: each plate is the loft surface trimmed where its layer (shell and
     * every cut applied to it since) has material, with real thickness, walls and a rolled edge; rivets are modelled
     * heads. Merged per (bone, material, piece) into rigid meshes in the bone's frame.
     */
    void finishModelledArmour() {
        std::map<std::tuple<int, int, int>, mm::hs::Soup> acc;
        for (const ShellRec& rec : shellRecs) {
            Layer L = S.layers[I(rec.layer)];
            L.finish();
            const Shape sh = L.shapes[0];
            const float half = sh.shellT;
            // the shell's middle surface over (u, v) in [0, 1]^2, u wrapping around
            std::function<Vec3(float, float)> mid;
            std::function<Vec3(float, float, Vec3)> outward;  // reference direction to orient the normal
            int nv = rec.nv;
            if (sh.kind == Shape::LoftK) {
                const Loft& lf = *sh.loft;
                const float inflate = sh.r.x;
                mid = [&lf, inflate](float u, float v) { return lf.point(lf.t0 + (lf.t1 - lf.t0) * v, -PI + 2 * PI * u, inflate); };
                outward = [&lf](float u, float, Vec3) { return lf.dir(-PI + 2 * PI * u); };
                if (nv <= 0) nv = std::clamp(int((lf.t1 - lf.t0) / 0.03f), 3, 24);  // faceted: forged plate, not cloth
            } else if (sh.kind == Shape::Ellipsoid) {
                mid = [sh](float u, float v) {
                    const float ph = 2 * PI * u, th = PI * v;
                    return sh.c + sh.ax * (sh.r.x * std::sin(th) * std::cos(ph)) + sh.ay * (sh.r.y * std::cos(th)) + sh.az * (sh.r.z * std::sin(th) * std::sin(ph));
                };
                outward = [sh](float, float, Vec3 p) { return p - sh.c; };
                if (nv <= 0) nv = 10;
            } else if (sh.kind == Shape::Cone) {
                const Vec3 A = sh.b - sh.c, e = normalize(A);
                const Vec3 e1 = normalize(std::abs(e.y) < 0.9f ? cross(e, Vec3{0, 1, 0}) : cross(e, Vec3{1, 0, 0})), e2 = cross(e, e1);
                mid = [sh, A, e1, e2](float u, float v) {
                    const float ph = 2 * PI * u;
                    return sh.c + A * v + (e1 * std::cos(ph) + e2 * std::sin(ph)) * (sh.r.x + (sh.r.y - sh.r.x) * v);
                };
                outward = [sh, A](float, float v, Vec3 p) { return p - (sh.c + A * v); };
                if (nv <= 0) nv = 3;
            } else {
                continue;  // not a shell this can model: stays a proxy (should not happen)
            }
            auto f = [&](float u, float v, Vec3& p, Vec3& n) {
                const Vec3 m = mid(u, v);
                const float e = 1e-3f;
                n = normalize(cross(mid(u, v + e) - mid(u, v - e), mid(u + e, v) - mid(u - e, v)));
                if (length(n) < 0.5f || dot(n, outward(u, v, m)) < 0) n = n * -1.0f;
                if (length(n) < 0.5f) n = normalize(outward(u, v, m));
                p = m - n * half;
            };
            auto keep = [&](float u, float v) { return -L.eval(mid(u, v), 0); };
            const mm::hs::Trimmed t = mm::hs::trimmedPlate(f, keep, rec.nu, nv, 2 * half, true);
            mm::hs::Soup& dst = acc[{rec.bone, rec.slot, L.equip}];
            dst.append(t.soup);
            if (rec.edge)  // a square-edged, slightly proud border (forged edge)
                for (size_t b = 0; b < t.borders.size(); ++b)
                    dst.append(mm::hs::barAlong(t.borders[b], t.borderUV[b], 2 * half + 0.003f, 0.012f, [](mm::Vec2) { return true; }, -half));
        }
        for (const RivetRec& rv : rivetRecs) acc[{rv.bone, rv.slot, rv.equip}].append(mm::hs::rivet(rv.p - rv.n * 0.0015f, rv.n, rv.r));
        for (auto& [key, soup] : acc)
            if (!soup.idx.empty()) {
                S.modelled.push_back({std::get<0>(key), std::get<1>(key), std::move(soup)});
                S.modelled.back().equip = int8_t(std::get<2>(key));
            }
        shellRecs.clear();
        rivetRecs.clear();
    }

    /** Cut across a loft's axis at parameter t, removing the part beyond it (`up`: towards t1). */
    Shape loftCut(const Loft& lf, int bone, float t, bool up, float k = 0.002f) const {
        Shape c = S.cut(bone, {}, {0, 1, 0}, k);
        c.c = lf.o + lf.ay * t;
        c.ay = up ? lf.ay : lf.ay * -1.0f;
        return c;
    }

    /** Breastplate over a garment of offset `over`: a convex, stiff shell standing off the chest (no anatomy), a
     * medial ridge, arm and neck openings with rolled rims, a riveted plackart over the belly, a brass pressure
     * gauge on the left breast with its pipe running over the shoulder. Returns the outer offset over the skin. */
    /** `bustier`: a plate bustier ending under the bust (no plackart, gauge or chest bands), the belt on the hips. */
    float breastplate(int slot, int trimSlot, float over, bool bustier = false) {
        over += off;
        const int ch = r.chest, sp = r.spine, pv = r.pelvis;
        const bool barrel = heavy && !bustier;
        const float waist = bustier ? Y(ch) + UNDERBUST - 0.008f : Y(sp) - 0.02f, top = Y(ch) + 0.2f;
        LoftStyle st;
        st.drop = 0.15f, st.rise = 0.7f, st.smooth = 8, st.ridge = 0.007f, st.ridgeW = 0.45f;  // stiffer than any shirt (drop 0.2) under it
        st.flare0 = 0.01f;  // the plackart's lower edge
        const float pTop = Y(sp) + 0.07f, pBot = std::min(Y(pv) + 0.035f, waist - 0.04f);
        if (barrel) st.ridge = 0.03f, st.ridgeW = 0.3f;  // barrel chest with a sharp medial keel
        const Loft& lf = S.torsoLoft(bit(R_TORSO) | bit(R_HIPS), over, pBot - 0.01f, top, st);
        const float gap = barrel ? 0.042f : 0.012f;  // air between the garment and the plate (Bollwerk: massive chest)
        const int bp = plate(slot, lf, gap, ch, sp, 0.2f);
        plateCut(bp, loftCut(lf, ch, waist, false));
        // shoulder line, lower at the back (the Bollwerk's backplate goes up as high as the front)
        plateCut(bp, S.cut(ch, {0, barrel ? HEAVY_BREASTPLATE_TOP : top - Y(ch) - 0.03f, 0}, {0, 1, heavy ? 0.0f : -0.25f}, 0.004f));
        plateCut(bp, S.cone(r.neck, {0, -0.12f, 0.012f}, r.neck, {0, 0.1f, 0.0f}, 0.088f + over, 0.08f + over, 0.012f).sub());
        for (int s = 0; s < 2; ++s) {  // arm openings
            const int ua = r.upperArm[I(s)];
            const float g2 = gap - 0.012f;  // a heavier stand-off needs wider openings
            plateCut(bp, S.ell(ua, {SX(s) * 0.02f, -0.05f, 0}, {0.08f + over + g2 * 1.4f, 0.15f + g2, 0.09f + over + g2 * 1.4f}, 0.01f).sub());  // clear of the biceps
        }
        rim(trimSlot, lf, gap, waist, waist + 0.014f, ch, sp, 0.2f);
        rivets(trimSlot, lf, waist + 0.026f, -1.4f, 1.4f, 9, gap + 2 * PLATE_T, ch, sp, 0.2f);
        if (bustier) {
            plateCut(bp, cleavage());
            if (heavy) plateBelt(S, lf, pBot + 0.04f, gap + 0.006f, sp, LEATHER, trimSlot);
            bustierCore(lf, gap + 2 * PLATE_T, trimSlot);
            return gap + 2 * PLATE_T + over + 0.003f;
        }
        // plackart: over the lower half of the breastplate, pointed at the top, front and sides only
        const Loft& pl = lf;  // the same form, one plate thickness further out
        const float pOut = gap + 2 * PLATE_T + 0.004f;
        const int pk = plate(slot, pl, pOut, sp, pv, 0.35f, gap - 0.005f);  // the fill stays under the breastplate
        plateCut(pk, loftCut(pl, sp, pBot, false));
        for (float sx : {1.0f, -1.0f}) plateCut(pk, S.cut(sp, {0, pTop - Y(sp), pl.o.z}, {sx * 0.55f, 1, 0}, 0.004f));
        plateCut(pk, S.cut(sp, {0, 0, pl.o.z - 0.02f}, {0, 0, -1}, 0.006f));
        S.add(rim(trimSlot, pl, pOut, pBot, pBot + 0.012f, sp, pv, 0.35f), S.cut(sp, {0, 0, pl.o.z - 0.02f}, {0, 0, -1}, 0.006f));
        rivets(trimSlot, pl, pBot + 0.024f, -1.1f, 1.1f, 7, pOut + 2 * PLATE_T, sp, pv, 0.35f);
        if (heavy) {
            plateBelt(S, pl, pBot + 0.04f, pOut + 2 * PLATE_T + 0.004f, sp, LEATHER, trimSlot);
            heavyChest(S, lf, Y(ch), gap + 2 * PLATE_T, pl, pBot, pOut + 2 * PLATE_T, ch, sp, slot, trimSlot);
        }
        if (!heavy) {
            const float gt = Y(ch) + 0.07f, ga = 0.62f;
            const Vec3 n = lf.dir(ga), g = lf.point(gt, ga, gap + 2 * PLATE_T);
            const int br = S.layer(trimSlot, 0.003f);
            S.add(br, wCyl(ch, g - n * 0.006f, g + n * 0.016f, 0.028f, 0.003f));
            S.add(br, wCyl(ch, g + n * 0.012f, g + n * 0.02f, 0.031f, 0.002f));
            const Vec3 p0 = g + Vec3{0.012f, 0.024f, 0}, p1 = lf.point(top - 0.035f, 0.8f, gap + 2 * PLATE_T + 0.008f);
            const Vec3 p2 = S.P(ch, {0.11f, top - Y(ch) + 0.012f, -0.04f});
            S.add(br, wRod(ch, p0, p1, 0.0065f));
            S.add(br, wRod(ch, p1, p2, 0.0065f));
            S.add(br, wCyl(ch, p1 - Vec3{0, 0, 0.003f}, p1 + Vec3{0, 0, 0.012f}, 0.013f, 0.002f));
            const int face = S.layer(GLOW, 0.0025f);
            S.add(face, wCyl(ch, g + n * 0.015f, g + n * 0.019f, 0.023f, 0.001f));
        }
        return pOut + 2 * PLATE_T + over + 0.003f;
    }
    /** A small brass-ringed steam core between the cups of a plate bustier (`lf` its form, `out` its outer face). */
    void bustierCore(const Loft& lf, float out, int trimSlot) {
        const float y = Y(r.chest) + 0.02f;
        const Vec3 n = lf.dir(0), c = lf.point(y, 0, out);
        const int ring = S.layer(trimSlot, 0.003f);
        S.add(ring, wCyl(r.chest, c - n * 0.004f, c + n * 0.014f, 0.028f, 0.002f));
        for (float sx : {1.0f, -1.0f}) {
            const Vec3 p0 = lf.point(y + 0.01f, sx * 0.15f, out + 0.004f);
            const Vec3 p1 = lf.point(y + 0.09f, sx * 0.52f, out + 0.004f);
            S.add(ring, wRod(r.chest, p0, p1, 0.007f));
        }
        const int core = S.layer(GLOW, 0.0025f);
        S.add(core, wCyl(r.chest, c + n * 0.011f, c + n * 0.016f, 0.018f, 0.001f));
    }
    /** Steel collar over the top of the breastplate: two overlapping lames around the base of the neck. */
    void gorget(int slot, int trimSlot, float over) {
        // two conical lames around the neck: the lower one covers the breastplate's neck opening (see breastplate)
        over += off;
        const float base = Y(r.chest) + 0.2f - Y(r.neck);  // the breastplate's shoulder line, neck-local
        for (int i = 0; i < 2; ++i) {
            const float y0 = base - 0.03f + 0.03f * float(i), y1 = y0 + 0.045f;
            const float r0 = 0.15f + over - 0.025f * float(i), r1 = 0.09f + over - 0.006f * float(i);
            const int l = S.layer(i ? trimSlot : slot, 0.0045f);
            S.add(l, S.cone(r.neck, {0, y0, 0.03f}, r.neck, {0, y1, 0.012f}, r0, r1, 0)).shell(PLATE_T * 0.8f).rigid(r.chest, r.neck, 0.15f + 0.25f * float(i));
            S.add(l, S.cut(r.neck, {0, y1 - 0.006f, 0}, {0, 1, -0.15f}, 0.002f));
            S.add(l, S.cut(r.neck, {0, y0 + 0.006f, 0}, {0, -1, 0.15f}, 0.002f));
            modelShell(l, r.chest, i ? trimSlot : slot, true, 16, 3);
        }
    }
    /** Lames hanging from the waist over the hips (each a little further out than the one above, like shingles)
     * and a tasset on each thigh, bound to the thigh with some pelvis so it lifts with the leg. */
    void faulds(int slot, int trimSlot, float over, bool thighs = true) {
        over += off;
        const int pv = r.pelvis;
        LoftStyle st;
        st.drop = 0.2f, st.rise = 0.6f, st.smooth = 6;
        const float y0 = Y(pv) + 0.04f;
        const Loft& lf = S.torsoLoft(bit(R_HIPS), over, y0 - 0.2f, y0 + 0.02f, st);
        for (int i = 0; i < 3; ++i) {
            const float hi = y0 - 0.038f * float(i), lo = hi - 0.05f, out = 0.008f + float(i) * (2 * PLATE_T + 0.0025f);
            const int l = plate(slot, lf, out, pv);
            plateCut(l, loftCut(lf, pv, hi, true));
            plateCut(l, loftCut(lf, pv, lo, false));
            plateCut(l, S.cut(pv, {0, 0, lf.o.z - 0.035f}, {0, 0, -1}, 0.006f));
            rivets(trimSlot, lf, hi - 0.012f, -0.9f, 0.9f, 2, out + 2 * PLATE_T, pv);
        }
        for (int s = 0; s < 2 && thighs; ++s) {
            const int th = r.thigh[I(s)];
            LoftStyle ts;
            ts.drop = ts.rise = 0.3f, ts.smooth = 4, ts.flare1 = 0.008f;
            const Loft& tl = S.limbLoft(bit(R_THIGH), s, th, 0.02f, -0.2f, over, ts);
            const int l = plate(slot, tl, 0.02f, th, pv, 0.4f);
            plateCut(l, loftCut(tl, th, 0.0f, false));
            plateCut(l, loftCut(tl, th, 0.17f, true));
            plateCut(l, S.cut(th, {0, 0, -0.005f}, {0, 0, -1}, 0.006f));
            plateCut(l, S.cut(th, {-SX(s) * 0.035f, 0, 0}, {-SX(s), 0, 0.3f}, 0.006f));
            rim(trimSlot, tl, 0.02f, 0.155f, 0.17f, th, pv, 0.4f);
        }
    }
    /** Forearm plates: a stiff tube flared at the elbow and the wrist, rivets along the top. */
    void vambraces(int slot, int trimSlot, float y0, float y1, float inflate) {
        inflate += off;
        for (int s = 0; s < 2; ++s) {
            if (S.mechArm[s]) continue;
            const int fa = r.foreArm[I(s)];
            LoftStyle st;
            st.drop = st.rise = 0.25f, st.smooth = 4, st.flare0 = 0.01f, st.flare1 = 0.006f, st.flareLen = 0.035f;
            const Loft& lf = S.limbLoft(bit(R_FOREARM), s, fa, y0 + 0.02f, y1 - 0.02f, inflate, st);
            const int l = plate(slot, lf, 0.004f, fa);
            plateCut(l, loftCut(lf, fa, -y0, false));
            plateCut(l, loftCut(lf, fa, -y1, true));
            rivets(trimSlot, lf, -y0 + 0.02f, -0.5f, 0.5f, 3, 0.010f + 2 * PLATE_T, fa);
        }
    }
    /** A column of buttons down the front of layer `on` (chest-local heights), at offset x. */
    void buttons(int slot, int on, int count, float y0, float y1, float x) {
        const int l = S.layer(slot, 0.0025f);
        for (int i = 0; i < count; ++i) {
            const float y = count > 1 ? y0 + (y1 - y0) * float(i) / float(count - 1) : y0;
            const float z = S.frontZ(on, S.P(r.chest, {x, y, 0})) - Z(r.chest);
            S.add(l, S.ell(r.chest, {x, y, z + 0.001f}, {0.0065f, 0.0065f, 0.0035f}));
        }
    }
    /** Short shoulder cape (over armour with a larger `inflate`). */
    void mantle(int slot, float inflate, float ragged) {
        inflate += off;
        const int l = S.layer(slot, 0.009f);
        S.wrap(l, bit(R_TORSO) | bit(R_UPPERARM), inflate, -1, 0.02f);
        enclose(l, EQ_TOP);  // over a draped top (a corset over the bandeau stands off the bust)
        Shape c = S.cut(r.chest, {0, 0.06f, 0}, {0, -1, 0}, 0.004f);
        if (ragged > 0) c.noisy(ragged, 25, seed + 9);
        S.add(l, c);
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, 0.1f, 0}, 0.062f + off, 0.062f + off, 0.01f)).sub();
    }

    /** Greaves over trousers of inflate `over`: cuisse on the front of the thigh, a knee cop with a side wing and a
     * shin plate flared over the instep, all rigid on their bone; leather straps close them round the back. The
     * shin plate straps over the boot shafts; a prosthetic leg keeps only the cuisse. */
    void greaves(int slot, int trimSlot, float over) {
        over += off;
        for (int s = 0; s < 2; ++s) {
            const int th = r.thigh[I(s)], sh = r.shin[I(s)];
            LoftStyle st;
            st.drop = st.rise = 0.3f, st.smooth = 4, st.ridge = 0.004f, st.ridgeW = 0.6f;
            const Loft& cl = S.limbLoft(bit(R_THIGH), s, th, -0.08f, -0.36f, over, st);
            const float cOut = 0.012f;
            const int cu = plate(slot, cl, cOut, th);
            plateCut(cu, S.cut(th, {-SX(s) * 0.03f, 0, 0}, {-SX(s), 0, 0}, 0.006f));  // front and outside only, clear of the other leg
            plateCut(cu, loftCut(cl, th, 0.1f, false));
            plateCut(cu, loftCut(cl, th, 0.34f, true));
            plateCut(cu, S.cut(th, {0, 0, -0.01f}, {0, 0, -1}, 0.006f));  // front half
            rim(trimSlot, cl, cOut, 0.1f, 0.113f, th);
            if (!legCovered(s)) continue;
            // knee cop: a dome over the knee, half on the shin so it follows the bend
            const float kz = cl.radius(0.4f, 0) + 0.01f;
            const int kn = S.layer(slot, 0.004f);
            const float ks = heavy ? 1.45f : 1.0f;  // Bollwerk: big domed knee cops
            S.add(kn, S.ell(sh, {0, 0.0f, kz * 0.5f}, Vec3{0.056f + over * 0.5f, 0.052f, 0.036f} * ks, 0, {-0.2f, 0, 0})).shell(0.003f).rigid(sh, th, 0.5f);
            S.add(kn, S.cut(sh, {0, 0, kz * 0.5f}, {0, 0, -1}, 0.004f));
            modelShell(kn, sh, slot, true, 12, 6);
            const int wing = S.layer(slot, 0.004f);
            S.layers[I(wing)].hard = true;
            S.add(wing, S.ell(sh, {SX(s) * 0.05f, 0.0f, kz * 0.3f}, {0.012f, 0.04f, 0.035f}, 0.004f)).rigid(sh, th, 0.5f);  // side wing
            LoftStyle ss = st;
            ss.flare1 = 0.014f, ss.flareLen = 0.05f, ss.flare0 = 0.006f;
            const Loft& gl = S.limbLoft(bit(R_SHIN), s, sh, -0.04f, -0.36f, over + LAYER_GAP + 0.004f, ss);
            const int gr = plate(slot, gl, 0.008f, sh);
            plateCut(gr, loftCut(gl, sh, 0.065f, false));
            plateCut(gr, loftCut(gl, sh, 0.33f, true));
            plateCut(gr, S.cut(sh, {0, 0, -0.008f}, {0, 0, -1}, 0.006f));
            rivets(trimSlot, gl, 0.08f, -0.9f, 0.9f, 2, 0.008f + 2 * PLATE_T, sh);
            for (float t : {0.12f, 0.27f}) {  // straps round the calf
                const int band = S.layer(LEATHER, 0.003f);
                S.add(band, S.loftShape(gl, 0.003f, sh)).shell(0.0025f).rigid(sh);
                S.add(band, loftCut(gl, sh, t, false));
                S.add(band, loftCut(gl, sh, t + 0.02f, true));
            }
        }
    }
    /** Shoulder straps from the top of a back piece at depth `zb` to its lower corners over the chest. */
    void backStraps(float zb) {
        const int straps = S.layer(LEATHER, 0.006f);
        for (float sx : {1.0f, -1.0f}) {
            const Vec3 front = S.P(r.chest, {sx * 0.08f, 0.0f, 0});
            const float zf = S.outerZ(front, 1) - Z(r.chest);
            S.add(straps, S.cone(r.chest, {sx * 0.07f, 0.12f, zb - 0.01f}, r.chest, {sx * 0.085f, 0.21f, -0.02f}, 0.012f, 0.012f)).rigid(r.chest);
            S.add(straps, S.cone(r.chest, {sx * 0.085f, 0.21f, -0.02f}, r.chest, {sx * 0.08f, 0.02f, zf + 0.002f}, 0.012f, 0.012f)).rigid(r.chest);
        }
    }
    /** Leather knapsack with a flap, buckles and a rolled blanket on top. */
    void satchel(int slot, int trimSlot) {
        const float chestY = S.B[I(r.chest)].transformPoint({0, 0, 0}).y;
        const float zb = S.outerZ({0, chestY - 0.02f, Z(r.chest)}, -1) - Z(r.chest);
        const int l = S.layer(slot, 0.007f);
        S.add(l, S.box(r.chest, {0, -0.06f, zb - 0.055f}, {0.125f, 0.14f, 0.048f}, 0.024f)).rigid(r.chest);
        S.add(l, S.box(r.chest, {0, 0.035f, zb - 0.058f}, {0.13f, 0.055f, 0.053f}, 0.02f)).rigid(r.chest);  // flap
        const int t = S.layer(trimSlot, 0.004f);
        for (float sx : {1.0f, -1.0f}) S.add(t, S.box(r.chest, {sx * 0.06f, -0.01f, zb - 0.111f}, {0.014f, 0.012f, 0.004f}, 0.002f)).rigid(r.chest);
        const int roll = S.layer(CLOTH2, 0.006f);
        S.add(roll, S.cyl(r.chest, {-0.15f, 0.125f, zb - 0.06f}, {0.15f, 0.125f, zb - 0.06f}, 0.042f, 0.02f)).noisy(0.002f, 40, seed + 14);
        backStraps(zb);
    }

    void quiver(int slot, int trimSlot, bool midriff = false) {
        const int ch = r.chest;
        const float chestY = S.B[I(ch)].transformPoint({0, 0, 0}).y;
        const float zTop = S.outerZ({QUIVER_TOP.x, chestY + QUIVER_TOP.y, Z(ch)}, -1) - Z(ch);
        const float zBottom = S.outerZ({QUIVER_BOTTOM.x, chestY + QUIVER_BOTTOM.y, Z(ch)}, -1) - Z(ch);
        const float z = std::min(zTop, zBottom) - QUIVER_RADIUS - QUIVER_GAP;
        const Vec3 top{QUIVER_TOP.x, QUIVER_TOP.y, z}, bottom{QUIVER_BOTTOM.x, QUIVER_BOTTOM.y, z};
        const Vec3 axis = normalize(top - bottom);
        auto along = [&](float t) { return bottom + (top - bottom) * t; };
        const int l = S.layer(slot, 0.005f);
        S.add(l, S.cone(ch, bottom, ch, top, QUIVER_RADIUS * 0.9f, QUIVER_RADIUS, 0.004f)).rigid(ch);
        const int t = S.layer(trimSlot, 0.003f);
        S.layers[I(t)].hard = true;
        S.add(t, S.cone(ch, bottom + axis * 0.01f, ch, bottom - axis * QUIVER_TIP_LENGTH, QUIVER_RADIUS * 0.95f, 0.006f, 0.003f)).rigid(ch);
        for (float band : {0.06f, 0.55f, 0.97f})
            S.add(t, S.cyl(ch, along(band) - axis * 0.008f, along(band) + axis * 0.008f, QUIVER_RADIUS + 0.004f, 0.002f)).rigid(ch);
        const Vec3 medallion = along(0.72f) + Vec3{0, 0, -QUIVER_RADIUS - 0.002f};
        S.add(t, S.ell(ch, medallion, {0.028f, 0.042f, 0.007f})).rigid(ch);
        S.add(t, S.ell(ch, medallion + Vec3{0, 0, -0.006f}, {0.017f, 0.026f, 0.005f}, 0.002f)).sub();
        const int shafts = S.layer(LEATHER, 0.002f), fletching = S.layer(CLOTH2, 0.002f);
        for (int k = 0; k < QUIVER_ARROWS; ++k) {
            const float a = 2.0f * PI * float(k) / float(QUIVER_ARROWS);
            const Vec3 offset = Vec3{std::cos(a), 0, std::sin(a)} * (QUIVER_RADIUS * 0.5f);
            const Vec3 base = top - axis * 0.05f + offset, tip = top + axis * (QUIVER_ARROW_REACH + 0.012f * float(k % 2)) + offset * 1.6f;
            S.add(shafts, S.cone(ch, base, ch, tip, 0.0045f, 0.0045f, 0.0f)).rigid(ch);
            const Vec3 vane = normalize(tip - base);
            for (float spin : {0.0f, PI * 0.5f}) {
                const Vec3 side = Vec3{std::cos(a + spin), 0, std::sin(a + spin)};
                S.add(fletching, S.cone(ch, tip - vane * 0.075f + side * 0.006f, ch, tip - vane * 0.01f + side * 0.006f, 0.003f, 0.007f, 0.0f)).rigid(ch);
                S.add(fletching, S.cone(ch, tip - vane * 0.075f - side * 0.006f, ch, tip - vane * 0.01f - side * 0.006f, 0.003f, 0.007f, 0.0f)).rigid(ch);
            }
        }
        quiverStrap(along(0.9f), along(0.15f), midriff);
    }
    void quiverStrap(Vec3 high, Vec3 low, bool midriff = false) {
        const int straps = S.layer(LEATHER, 0.006f);
        const Vec3 shoulder{QUIVER_STRAP_SHOULDER_X, 0.21f, -0.02f};
        if (midriff) {
            const Vec3 path[] = {low, high, shoulder};
            for (size_t i = 1; i < std::size(path); ++i)
                S.add(straps, S.cone(r.chest, path[i - 1], r.chest, path[i], 0.012f, 0.012f, 0.004f)).rigid(r.chest).nearOnly();
            return;
        }
        const Vec3 chestFront{-0.02f, 0.0f, S.outerZ(S.P(r.chest, {-0.02f, 0.0f, 0}), 1) - Z(r.chest) + 0.004f};
        const Vec3 hip{-0.14f, -0.25f, S.outerZ(S.P(r.chest, {-0.14f, -0.25f, 0}), 1) - Z(r.chest) + 0.004f};
        const Vec3 path[] = {low, high, shoulder, chestFront, hip};
        for (size_t i = 1; i < std::size(path); ++i)
            S.add(straps, S.cone(r.chest, path[i - 1], r.chest, path[i], 0.012f, 0.012f, 0.004f)).rigid(r.chest).nearOnly();
    }
    void combFrom(size_t firstLayer, Vec3 origin, Vec3 toward, Vec3 seam) {
        HairFlow flow;
        flow.on = true;
        flow.origin = S.P(r.head, origin);
        flow.axis = S.P(r.head, toward) - flow.origin;
        flow.seam = S.P(r.head, seam) - S.P(r.head, {0, 0, 0});
        for (size_t i = firstLayer; i < S.layers.size(); ++i)
            if (S.layers[i].slot == HAIR && !S.layers[i].flow.on) S.layers[i].flow = flow;
    }
    Shape faceOval(float height, float softness = HAIRLINE_SOFTNESS) const {
        const float z = S.mh ? MAKEHUMAN_HAIRLINE_Z : SCULPTED_HAIRLINE_Z;
        return S.ell(r.head, {0, height - FACE_OVAL_RADII.y, z + FACE_OVAL_FORWARD}, FACE_OVAL_RADII, softness);
    }
    bool nearHairEdge(Vec3 p, const Shape& oval, float sides) const {
        const float aboveNape = dot(p - S.P(r.head, {0, sides, 0}), S.D(r.head, {0, 1, 0}));
        return aboveNape < LOCK_EDGE_MARGIN || oval.dist(p) < LOCK_EDGE_MARGIN;
    }
    void combedLocks(int l, Vec3 origin, const LockPattern& pattern, uint32_t seedOff, float height, float sides) {
        const int hd = r.head;
        Layer scalp = S.layers[I(l)];
        scalp.finish();
        const Vec3 centre = S.P(hd, HEAD_CENTRE), from = S.P(hd, origin);
        const Vec3 up = S.D(hd, {0, 1, 0}), forward = S.D(hd, {0, 0, 1}), side = cross(up, forward);
        mm::Rng rng(seed + seedOff);
        const Shape oval = faceOval(height);
        for (int ring = 0; ring < pattern.rings; ++ring) {
            const float elevation = pattern.lowestElevation + (HIGHEST_LOCK_ELEVATION - pattern.lowestElevation) * (float(ring) + 0.5f) / float(pattern.rings);
            const int count = std::max(3, int(std::lround(float(pattern.perRing) * std::cos(elevation))));
            for (int i = 0; i < count; ++i) {
                const float jitter = float(rng.range(-LOCK_AZIMUTH_JITTER, LOCK_AZIMUTH_JITTER));
                const float azimuth = 2 * PI * (float(i) + 0.5f * float(ring & 1) + jitter) / float(count);
                const Vec3 dir = up * std::sin(elevation) + (forward * std::cos(azimuth) + side * std::sin(azimuth)) * std::cos(elevation);
                Vec3 root;
                if (!scalpAlong(scalp, centre, dir, root)) continue;
                Vec3 flow = root - from;
                flow = flow - dir * dot(flow, dir);
                if (length(flow) < WHORL_RADIUS) continue;
                flow = normalize(flow);
                const float len = pattern.length * (1 + float(rng.range(-LOCK_LENGTH_SPREAD, LOCK_LENGTH_SPREAD)) * 0.5f);
                const Vec3 tipDir = normalize(root + flow * len - centre);
                Vec3 tipOnScalp;
                if (!scalpAlong(scalp, centre, tipDir, tipOnScalp)) continue;
                if (nearHairEdge(root, oval, sides) || nearHairEdge(tipOnScalp, oval, sides)) continue;
                Shape lock = S.cone(hd, {}, hd, {}, pattern.rootRadius, pattern.tipRadius, LOCK_BLEND);
                lock.c = root - dir * (pattern.rootRadius * LOCK_SINK);
                lock.b = tipOnScalp + tipDir * (pattern.lift - pattern.tipRadius * LOCK_SINK);
                S.add(l, lock.rigid(hd));
            }
        }
    }
    int scalpLayer(int slot, float volume, float noise) {
        const int l = S.layer(slot, HAIR_CELL);
        if (S.mh) {
            S.wrap(l, bit(R_HEAD), 0.006f + volume);
            S.layers[I(l)].shapes.back().noisy(noise, 70, seed).rigid(r.head);
        } else {
            S.add(l, S.ell(r.head, {0, 0.123f, -0.016f}, Vec3{0.083f, 0.096f, 0.104f} + V(volume))).noisy(noise, 70, seed).rigid(r.head);
        }
        return l;
    }
    void hairline(int l, float height, float sides) {
        const int hd = r.head;
        S.add(l, faceOval(height)).noisy(HAIRLINE_RAGGEDNESS, HAIRLINE_RAGGEDNESS_FREQUENCY, seed + 3).sub();
        S.add(l, S.cut(hd, {0, sides, 0}, {0, -1, -0.12f}, NAPE_SOFTNESS)).noisy(HAIRLINE_RAGGEDNESS, HAIRLINE_RAGGEDNESS_FREQUENCY, seed + 4);
        for (float sx : {1.0f, -1.0f}) {
            S.add(l, S.ell(hd, {sx * 0.08f, 0.075f, 0.0f}, {0.03f, 0.04f, 0.035f}, 0.008f)).sub();
            S.add(l, S.ell(hd, {sx * EAR_LOBE_CLEARING.x, EAR_LOBE_CLEARING.y, EAR_LOBE_CLEARING.z}, EAR_LOBE_RADII, EAR_LOBE_SOFTNESS)).sub();
        }
    }
    int hairCap(int slot, float volume, float height = 0.158f, float sides = 0.045f, float noise = 0.0035f) {
        const int l = scalpLayer(slot, volume, noise);
        hairline(l, height, sides);
        return l;
    }
    void shavedScalp(int slot, float height, float sides) {
        const int l = hairCap(slot, SHAVED_SCALP_VOLUME, height, sides, 0);
        S.layers[I(l)].proxy = true;
    }
    int lockedCap(int slot, Vec3 origin, const LockPattern& locks, float volume, float height, float sides) {
        const int l = scalpLayer(slot, volume, 0.0015f);
        combedLocks(l, origin, locks, 31, height, sides);
        hairline(l, height, sides);
        return l;
    }
    void hairLong(int slot, float len) {
        lockedCap(slot, CROWN, LONG_TOP_LOCKS, 0.006f, 0.158f, 0.045f);
        constexpr int HANGING_LOCKS = 9;
        constexpr float BACK_SPAN = 1.9f;
        const int l = S.layer(slot, 0.006f);
        S.add(l, S.cone(r.head, {0, 0.11f, -0.07f}, r.chest, {0, 0.24f - len, -0.12f}, 0.068f, 0.05f, 0.03f)).noisy(0.003f, 45, seed + 1);
        mm::Rng rng(seed + 2);
        for (int i = 0; i < HANGING_LOCKS; ++i) {
            const float a = BACK_SPAN * (float(i) / float(HANGING_LOCKS - 1) - 0.5f);
            const float drop = len * (0.85f + 0.2f * float(rng.next()));
            const Vec3 top{0.072f * std::sin(a), 0.11f, -0.03f - 0.05f * std::cos(a)};
            const Vec3 tip{0.1f * std::sin(a), 0.25f - drop, -0.07f - 0.07f * std::cos(a)};
            S.add(l, S.cone(r.head, top, r.chest, tip, 0.024f, 0.009f, 0.012f)).noisy(0.002f, 50, seed + 3 + uint32_t(i));
        }
        S.add(l, S.cut(r.head, {0, 0.142f, 0.06f}, {0, -0.3f, 1}, 0.01f));
    }
    Vec3 overUpperBack(float heightBelowNeck, float standOff) {
        const Vec3 neck = S.P(r.neck, {0, 0, 0});
        const Vec3 world{0, neck.y - heightBelowNeck, 0};
        return {0, world.y, S.outerZ(world, -1) - standOff};
    }
    void tousledTop(int l) {
        S.add(l, S.ell(r.head, CROPPED_TOP_CENTRE, CROPPED_TOP_RADII, CROPPED_TOP_BLEND)).noisy(CROPPED_TOP_TOUSLE, CROPPED_TOP_TOUSLE_FREQUENCY, seed + 6).rigid(r.head);
        mm::Rng rng(seed + 7);
        for (int i = 0; i < CROPPED_TUFTS; ++i) {
            const float across = float(rng.range(-1.0, 1.0)) * CROPPED_TUFT_SPREAD;
            const float along = float(rng.range(-1.0, 1.0)) * CROPPED_TUFT_SPREAD * 1.4f;
            const Vec3 centre = CROPPED_TOP_CENTRE + Vec3{across, CROPPED_TOP_RADII.y * 0.75f, along};
            const float tilt = float(rng.range(-0.5, 0.5));
            S.add(l, S.ell(r.head, centre, CROPPED_TUFT_RADII, CROPPED_TUFT_BLEND, {tilt, 0, 0})).rigid(r.head);
        }
    }
    void cropped(int slot, bool underHat) {
        const int l = scalpLayer(slot, 0.0f, 0.0015f);
        if (!underHat) tousledTop(l);
        combedLocks(l, CROWN, CROPPED_LOCKS, 31, 0.158f, 0.045f);
        hairline(l, 0.158f, 0.045f);
    }
    std::array<Vec3, 4> ponytailCurve(Vec3 tieLocal, Vec3 riseLocal) {
        const Vec3 tie = S.P(r.head, tieLocal);
        const Vec3 rise = S.P(r.head, tieLocal + riseLocal);
        return {tie, rise, overUpperBack(PONYTAIL_MID_BELOW_NECK, PONYTAIL_FULL_RADIUS * 1.5f), overUpperBack(PONYTAIL_TIP_BELOW_NECK, PONYTAIL_TIP_STANDOFF)};
    }
    void ponytailBundle(int l, const std::array<Vec3, 4>& curve, const PonytailBundle& bundle) {
        const Vec3 start = curve[0] + bundle.offset * 0.35f;
        Vec3 previous = start;
        float previousRadius = PONYTAIL_TIE_RADIUS * bundle.thickness;
        for (int i = 1; i <= PONYTAIL_SEGMENTS; ++i) {
            const float along = float(i) / float(PONYTAIL_SEGMENTS);
            const float t = along * bundle.length;
            const float spread = softStep(0, PONYTAIL_FULLEST_AT, along);
            const float wave = PONYTAIL_WAVE_AMPLITUDE * along * std::sin(2 * PI * PONYTAIL_WAVES * along + bundle.wavePhase * PONYTAIL_BUNDLE_PHASE);
            const Vec3 point = cubicBezier(curve, t) + bundle.offset * spread * (1 - PONYTAIL_TIP_FAN * along) + Vec3{wave, 0, wave * PONYTAIL_WAVE_DEPTH};
            const float radius = std::max(ponytailRadius(along) * bundle.thickness, PONYTAIL_TIP_RADIUS);
            Shape segment = S.cone(r.head, {}, r.head, {}, previousRadius, radius, PONYTAIL_BLEND);
            segment.c = previous;
            segment.b = point;
            const float chestWeight = PONYTAIL_MAX_CHEST_WEIGHT * softStep(PONYTAIL_CHEST_WEIGHT_FROM, PONYTAIL_CHEST_WEIGHT_TO, along);
            S.add(l, segment.rigid(r.head, r.chest, chestWeight));
            previous = point;
            previousRadius = radius;
        }
    }
    void combLayer(int l, Vec3 originWorld, Vec3 axisWorld, Vec3 seamWorld) {
        HairFlow& flow = S.layers[I(l)].flow;
        flow.on = true;
        flow.origin = originWorld;
        flow.axis = axisWorld;
        flow.seam = seamWorld;
    }
    void ponytail(int slot, bool underHat) {
        const Vec3 tieLocal = underHat ? PONYTAIL_LOW_TIE : PONYTAIL_HIGH_TIE;
        const int cap = lockedCap(slot, tieLocal, PULLED_BACK_LOCKS, 0.003f, 0.165f, 0.05f);
        S.add(cap, faceOval(0.165f, PULLED_BACK_HAIRLINE_SOFTNESS)).sub();
        S.add(cap, S.ell(r.head, SIDE_PARTING + Vec3{0, 0.008f, -0.03f}, {0.0022f, 0.009f, 0.055f}, 0.004f)).sub();
        for (float side : {1.0f, -1.0f}) S.add(cap, S.ell(r.head, {side * PULLED_BACK_EAR_CLEARING.x, PULLED_BACK_EAR_CLEARING.y, PULLED_BACK_EAR_CLEARING.z}, PULLED_BACK_EAR_RADII, PULLED_BACK_EAR_SOFTNESS)).sub();
        const int tail = S.layer(slot, PONYTAIL_CELL);
        const std::array<Vec3, 4> curve = ponytailCurve(tieLocal, underHat ? PONYTAIL_RISE_UNDER_HEADWEAR : PONYTAIL_RISE);
        for (const PonytailBundle& bundle : PONYTAIL_BUNDLES) ponytailBundle(tail, curve, bundle);
        combLayer(tail, curve[0], curve[3] - curve[0], S.D(r.head, {0, 0, 1}));
        const int band = S.layer(LEATHER, 0.003f);
        S.add(band, S.ell(r.head, tieLocal + Vec3{0, -0.002f, -0.012f}, {0.02f, 0.015f, 0.012f}, 0.002f)).rigid(r.head);
        sweptFringe(slot);
    }
    Layer scalpProbe(float inflate) {
        const int l = scalpLayer(HAIR, inflate, 0);
        Layer probe = S.layers[I(l)];
        S.layers.pop_back();
        probe.finish();
        return probe;
    }
    Vec3 layOnScalp(const Layer& scalp, Vec3 world) {
        const Vec3 centre = S.P(r.head, HEAD_CENTRE);
        const Vec3 dir = normalize(world - centre);
        Vec3 hit;
        return scalpAlong(scalp, centre, dir, hit) ? hit : world;
    }
    void addStrandSegment(int l, Vec3 from, Vec3 to, float fromRadius, float toRadius) {
        Shape segment = S.cone(r.head, {}, r.head, {}, fromRadius, toRadius, FRINGE_BLEND);
        segment.c = from;
        segment.b = to;
        S.add(l, segment.rigid(r.head));
    }
    void strandOverScalp(int l, const Layer& scalp, const std::array<Vec3, 4>& control, float rootRadius, float tipRadius) {
        Vec3 previous = layOnScalp(scalp, S.P(r.head, control[0]));
        float previousRadius = rootRadius;
        for (int i = 1; i <= FRINGE_SEGMENTS; ++i) {
            const float t = float(i) / float(FRINGE_SEGMENTS);
            const Vec3 point = layOnScalp(scalp, S.P(r.head, cubicBezier(control, t)));
            const float radius = rootRadius + (tipRadius - rootRadius) * t * t;
            addStrandSegment(l, previous, point, previousRadius, radius);
            previous = point;
            previousRadius = radius;
        }
    }
    void sweepToTemple(int l, const Layer& scalp, Vec3 temple, float side, float dipHeight) {
        for (int k = 0; k < FRINGE_SWEEP_STRANDS; ++k) {
            const float across = float(k) / float(FRINGE_SWEEP_STRANDS - 1);
            const Vec3 root = FRINGE_PARTING + Vec3{0, -0.004f * across, 0.042f - FRINGE_ROOT_SPAN * across};
            const Vec3 end = temple + Vec3{0, -0.004f - 0.012f * across, -0.002f - 0.034f * across};
            const Vec3 dip = temple + Vec3{-side * FRINGE_DIP_INWARD, dipHeight + 0.04f * across, 0.02f - 0.02f * across};
            strandOverScalp(l, scalp, {root, root + Vec3{side * 0.05f, 0.012f, 0.012f}, dip, end}, FRINGE_SWEEP_ROOT_RADIUS, FRINGE_SWEEP_TIP_RADIUS);
        }
    }
    void faceFramingStrand(int l, const Layer& scalp, float side, float forward, float reach) {
        const std::array<Vec3, 4> control{Vec3{side * 0.08f, 0.13f, 0.055f + forward}, Vec3{side * 0.083f, 0.07f, 0.066f + forward},
                                          Vec3{side * 0.086f, 0.0f, 0.052f + forward * 0.6f}, Vec3{side * 0.06f, reach, 0.04f + forward * 0.2f}};
        Vec3 previous = layOnScalp(scalp, S.P(r.head, control[0]));
        float previousRadius = SIDE_STRAND_ROOT_RADIUS;
        for (int i = 1; i <= FRINGE_SEGMENTS; ++i) {
            const float t = float(i) / float(FRINGE_SEGMENTS);
            const Vec3 hanging = S.P(r.head, cubicBezier(control, t));
            const Vec3 point = lerp3(layOnScalp(scalp, hanging), hanging, softStep(STRAND_LEAVES_FACE_FROM, STRAND_LEAVES_FACE_TO, t));
            const float radius = SIDE_STRAND_ROOT_RADIUS + (SIDE_STRAND_TIP_RADIUS - SIDE_STRAND_ROOT_RADIUS) * t * t;
            addStrandSegment(l, previous, point, previousRadius, radius);
            previous = point;
            previousRadius = radius;
        }
    }
    void sweptFringe(int slot) {
        const int l = S.layer(slot, FRINGE_CELL);
        const Layer scalp = scalpProbe(FRINGE_SCALP_INFLATE);
        sweepToTemple(l, scalp, FRINGE_LONG_SIDE_TEMPLE, -1, FRINGE_LONG_SIDE_DIP);
        sweepToTemple(l, scalp, FRINGE_SHORT_SIDE_TEMPLE, 1, FRINGE_SHORT_SIDE_DIP);
        for (float side : {-1.0f, 1.0f}) {
            faceFramingStrand(l, scalp, side, 0.0f, -0.07f);
            faceFramingStrand(l, scalp, side, -0.008f, -0.05f);
        }
        const Vec3 parting = S.P(r.head, FRINGE_PARTING);
        combLayer(l, parting, S.P(r.head, HEAD_CENTRE) - parting, S.D(r.head, {0, 0, -1}));
    }
    void undercut(int slot) {
        shavedScalp(slot, 0.17f, 0.06f);
        const int l = scalpLayer(slot, 0.006f, 0.0015f);
        combedLocks(l, FOREHEAD_PARTING, UNDERCUT_LOCKS, 33, 0.17f, 0.06f);
        S.add(l, S.cut(r.head, {0, 0.168f, 0}, {0, -1, 0.15f}, UNDERCUT_EDGE_ROUNDING));
        hairline(l, 0.17f, 0.06f);
    }
    void sidePart(int slot) {
        const int l = lockedCap(slot, SIDE_PARTING, PARTED_LOCKS, 0.004f, 0.16f, 0.045f);
        S.add(l, S.ell(r.head, SIDE_PARTING + Vec3{0, 0.006f, -0.03f}, {0.0025f, 0.012f, 0.06f}, 0.003f)).sub();
    }
    void curls(int slot) { lockedCap(slot, CROWN, CURLS, 0.012f, 0.16f, 0.04f); }
    void braid(int slot) {
        const int l = S.layer(slot, 0.006f);
        const Vec3 a = S.P(r.head, {0, 0.07f, -0.1f}), b = S.P(r.chest, {0, 0.02f, -0.2f});
        for (int i = 0; i < 7; ++i) {
            const float t = float(i) / 6.0f;
            Vec3 c = a + (b - a) * t;
            c.z -= 0.03f * std::sin(t * PI);
            Shape e = S.ell(r.chest, {0, 0, 0}, Vec3{0.026f, 0.032f, 0.024f} * (1 - 0.35f * t), 0.01f);
            e.c = c;
            S.add(l, e);
        }
    }
    void mohawk(int slot) {
        shavedScalp(slot, 0.17f, 0.06f);
        const int l = S.layer(slot, 0.005f);
        S.add(l, S.ell(r.head, {0, 0.205f, -0.02f}, {0.016f, 0.05f, 0.105f}, 0.01f, {-0.15f, 0, 0})).noisy(0.004f, 55, seed + 3).rigid(r.head);
        S.add(l, S.cut(r.head, {0, 0.17f, 0}, {0, -1, 0}, 0.006f));
    }
    void topknot(int slot, bool bun) {
        lockedCap(slot, CROWN, SLICKED_LOCKS, 0.002f, 0.165f, 0.05f);
        const int l = S.layer(slot, 0.005f);
        if (bun) {
            S.add(l, S.ell(r.head, {0, 0.13f, -0.12f}, {0.04f, 0.036f, 0.032f}, 0.01f)).noisy(0.002f, 60, seed + 4).rigid(r.head);
        } else {
            S.add(l, S.ell(r.head, {0, 0.225f, -0.045f}, {0.026f, 0.024f, 0.026f}, 0.01f)).noisy(0.002f, 60, seed + 4).rigid(r.head);
            S.add(l, S.cone(r.head, {0, 0.23f, -0.05f}, r.head, {0, 0.17f, -0.14f}, 0.016f, 0.008f, 0.01f)).rigid(r.head);
        }
    }
    void grownFacialHair(int slot, FacialHair kind) {
        if (kind == FacialHair::None || kind == FacialHair::Stubble) return;
        const FacialHairGrowth& growth = S.facialHairGrowth.emplace(*S.mh, kind, r.head);
        const int l = S.layer(slot, kind == FacialHair::GroomedBeard ? GROOMED_BEARD_CELL : GROWN_FACIAL_HAIR_CELL);
        S.wrap(l, bit(R_HEAD) | bit(R_NECK), growth.maxThickness());
        Shape& hair = S.layers[I(l)].shapes.back();
        hair.growth = &growth;
        hair.noisy(FACIAL_HAIR_CLUMPS, FACIAL_HAIR_CLUMP_FREQUENCY, seed + 5).rigid(r.head);
        if (kind == FacialHair::Moustache) handlebarTips(l);
    }
    void handlebarTips(int l) {
        for (float sx : {1.0f, -1.0f})
            S.add(l, S.cone(r.head, {sx * 0.022f, 0.046f, 0.1f}, r.head, {sx * 0.04f, 0.052f, 0.088f}, 0.005f, 0.0018f, 0.005f)).rigid(r.head);
    }
    void beardBase(int l) {
        S.add(l, S.ell(r.head, {0, 0.03f, 0.055f}, {0.066f, 0.07f, 0.058f})).noisy(0.0025f, 90, seed + 5);
        S.add(l, S.ell(r.head, {0, -0.004f, 0.08f}, {0.034f, 0.038f, 0.028f}, 0.02f)).noisy(0.002f, 90, seed + 6);
        S.add(l, S.cut(r.head, {0, 0.05f, 0.1f}, {0, 1, 0.25f}, 0.012f));
        S.add(l, S.cut(r.head, {0, 0, -0.005f}, {0, 0, -1}, 0.014f));
    }
    void moustache(int l, bool handlebar) {
        S.add(l, S.cone(r.head, {-0.022f, 0.047f, 0.101f}, r.head, {0.022f, 0.047f, 0.101f}, 0.0065f, 0.0065f, 0.008f));
        if (handlebar)
            for (float sx : {1.0f, -1.0f})
                S.add(l, S.cone(r.head, {sx * 0.022f, 0.046f, 0.1f}, r.head, {sx * 0.04f, 0.052f, 0.088f}, 0.005f, 0.0018f, 0.005f));
    }
    void facialHair(int slot, FacialHair kind) {
        if (S.mh) return grownFacialHair(slot, kind);
        const int l = S.layer(slot, 0.0055f);
        switch (kind) {
            case FacialHair::FullBeard:
            case FacialHair::ShortBeard:
            case FacialHair::GroomedBeard:
                beardBase(l);
                moustache(l, false);
                break;
            case FacialHair::MuttonChops:
                for (float sx : {1.0f, -1.0f}) {
                    const int c = S.layer(slot, 0.0045f);
                    S.wrap(c, bit(R_HEAD), 0.0055f);
                    for (Shape& sh : S.layers[I(c)].shapes) sh.rigid(r.head);
                    S.add(c, S.cone(r.head, {sx * 0.07f, 0.11f, 0.0f}, r.head, {sx * 0.058f, 0.03f, 0.045f}, 0.016f, 0.026f, 0.012f).noisy(0.002f, 90, seed + 5)).clip();
                    S.add(c, S.cut(r.head, {0, 0.012f, 0}, {0, -1, 0.1f}, 0.012f));
                    S.add(l, S.cone(r.head, {sx * 0.02f, 0.046f, 0.1f}, r.head, {sx * 0.05f, 0.036f, 0.07f}, 0.0065f, 0.009f, 0.008f));
                }
                moustache(l, false);
                break;
            case FacialHair::Goatee:
                S.add(l, S.ell(r.head, {0, 0.008f, 0.084f}, {0.018f, 0.024f, 0.016f}, 0.01f)).noisy(0.0018f, 90, seed + 6);
                moustache(l, false);
                break;
            case FacialHair::Moustache: moustache(l, true); break;
            default: return;
        }
        S.add(l, S.ell(r.head, {0, 0.028f, 0.11f}, {0.017f, 0.007f, 0.012f}, 0.004f)).sub();
    }

    // ---- headwear (rigid on the head)
    void ironHelm(int slot, int trimSlot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.006f);
        S.add(l, S.ell(hd, {0, 0.126f, -0.014f}, {0.098f, 0.108f, 0.117f})).shell(0.0045f).rigid(hd);
        S.add(l, S.cut(hd, {0, 0.1f, 0}, {0, -1, 0.25f}, 0.003f));
        modelShell(l, hd, slot, true, 16, 9);
        const int nasal = S.layer(slot, 0.004f);
        S.add(nasal, S.box(hd, {0, 0.1f, 0.1075f}, {0.0075f, 0.03f, 0.0028f}, 0.002f, 0.004f, {-0.37f, 0, 0})).rigid(hd);
        for (float sx : {1.0f, -1.0f}) {  // hinged cheek plates
            const int c = S.layer(slot, 0.005f);
            S.add(c, S.ell(hd, {0, 0.095f, -0.008f}, {0.086f, 0.1f, 0.104f})).shell(0.0035f).rigid(hd);
            S.add(c, S.box(hd, {sx * 0.08f, 0.075f, 0.018f}, {0.035f, 0.045f, 0.045f}, 0.02f)).clip();
            modelShell(c, hd, slot, true, 16, 9);
        }
        const int t = S.layer(trimSlot, 0.005f);
        S.add(t, S.ell(hd, {0, 0.126f, -0.014f}, {0.103f, 0.112f, 0.121f})).shell(0.005f).rigid(hd);
        S.add(t, S.cut(hd, {0, 0.135f, 0}, {0, 1, 0}, 0.002f));
        S.add(t, S.cut(hd, {0, 0.115f, 0}, {0, -1, 0}, 0.002f));
        modelShell(t, hd, trimSlot, false, 16, 64);
        const int v = S.layer(trimSlot, 0.004f);  // pressure valve on the crown
        S.add(v, S.cone(hd, {0, 0.225f, -0.01f}, hd, {0, 0.255f, -0.01f}, 0.014f, 0.01f, 0.003f)).rigid(hd);
        S.add(v, S.ell(hd, {0, 0.258f, -0.01f}, {0.022f, 0.004f, 0.022f})).rigid(hd);
    }
    void hood(int slot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.007f);
        S.add(l, S.ell(hd, {0, 0.122f, -0.018f}, {0.1f, 0.112f, 0.122f})).rigid(hd, r.neck, 0.3f);
        S.add(l, S.cone(hd, {0, 0.19f, -0.07f}, hd, {0, 0.1f, -0.17f}, 0.055f, 0.02f, 0.04f)).rigid(hd, r.neck, 0.3f);  // peak
        S.add(l, S.ell(r.chest, {0, 0.24f, -0.02f}, {0.17f + off, 0.1f, 0.15f + off}, 0.06f)).noisy(0.004f, 30, seed + 7);  // cowl
        S.add(l, S.ell(hd, {0, 0.115f, -0.012f}, {0.086f, 0.1f, 0.108f}, 0.004f)).sub();
        const float muzzle = S.rat() ? 0.045f + 0.04f * S.look.s(SL_MUZZLE) : 0;
        S.add(l, S.ell(hd, {0, 0.07f, 0.112f}, {0.058f, 0.088f, 0.06f + muzzle}, 0.012f)).sub();  // face opening
    }
    void topHat(int slot, int bandSlot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.0055f);
        S.add(l, S.cyl(hd, {0, 0.15f, -0.014f}, {0, 0.33f, -0.022f}, 0.087f, 0.004f));
        S.add(l, S.ell(hd, {0, 0.172f, -0.014f}, {0.138f, 0.008f, 0.152f})).rigid(hd);  // brim
        S.add(l, S.cut(hd, {0, 0.325f, 0}, {0, 1, 0}, 0.003f));
        S.add(l, S.cut(hd, {0, 0.163f, 0}, {0, -1, 0}, 0.002f));
        const int b = S.layer(bandSlot, 0.004f);
        S.add(b, S.cyl(hd, {0, 0.17f, -0.014f}, {0, 0.22f, -0.016f}, 0.0885f, 0.001f));
        S.add(b, S.cut(hd, {0, 0.205f, 0}, {0, 1, 0}, 0.0015f));
        S.add(b, S.cut(hd, {0, 0.178f, 0}, {0, -1, 0}, 0.0015f));
    }
    void bowler(int slot, int bandSlot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.005f);
        S.add(l, S.ell(hd, {0, 0.168f, -0.014f}, {0.09f, 0.082f, 0.104f})).rigid(hd);
        S.add(l, S.ell(hd, {0, 0.168f, -0.014f}, {0.118f, 0.008f, 0.134f}, 0.006f)).rigid(hd);  // brim
        S.add(l, S.cut(hd, {0, 0.16f, 0}, {0, -1, 0}, 0.002f));
        const int b = S.layer(bandSlot, 0.004f);
        S.add(b, S.ell(hd, {0, 0.168f, -0.014f}, {0.0925f, 0.0845f, 0.1065f})).shell(0.0018f).rigid(hd);
        S.add(b, S.cut(hd, {0, 0.19f, 0}, {0, 1, 0}, 0.0015f));
        S.add(b, S.cut(hd, {0, 0.172f, 0}, {0, -1, 0}, 0.0015f));
    }
    void flatCap(int slot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.005f);
        S.add(l, S.ell(hd, {0, 0.17f, -0.004f}, {0.095f, 0.058f, 0.114f}, 0, {0.12f, 0, 0})).noisy(0.0015f, 50, seed + 8).rigid(hd);
        S.add(l, S.ell(hd, {0, 0.158f, 0.092f}, {0.074f, 0.0065f, 0.046f}, 0.008f, {0.28f, 0, 0})).rigid(hd);  // peak
        S.add(l, S.cut(hd, {0, 0.148f, 0}, {0, -1, -0.12f}, 0.003f));
        S.add(l, S.ell(hd, {0, 0.222f, -0.01f}, V(0.008f), 0.004f)).rigid(hd);  // button
    }
    void goggles(int lensSlot, int rimSlot, int strapSlot) {
        const int hd = r.head;
        const int strap = S.layer(strapSlot, 0.003f);
        S.add(strap, S.ell(hd, {0, 0.118f, -0.016f}, {0.083f, 0.097f, 0.105f})).shell(0.0025f).rigid(hd);
        S.add(strap, S.cut(hd, {0, 0.162f, 0}, {0, 1, -0.3f}, 0.001f));
        S.add(strap, S.cut(hd, {0, 0.146f, 0}, {0, -1, 0.3f}, 0.001f));
        const int rim = S.layer(rimSlot, 0.0028f);
        const int lens = S.layer(lensSlot, 0.0025f);
        for (float sx : {1.0f, -1.0f}) {
            const Vec3 a{sx * 0.036f, 0.155f, 0.066f}, b{sx * 0.038f, 0.163f, 0.095f};
            S.add(rim, S.cyl(hd, a, b, 0.0215f, 0.002f));
            S.add(rim, S.cyl(hd, b - Vec3{0, 0.001f, 0.004f}, b + Vec3{0, 0.0005f, 0.002f}, 0.0245f, 0.0012f));
            S.add(lens, S.ell(hd, b + Vec3{0, 0.0005f, 0.002f}, {0.0185f, 0.0185f, 0.004f}, 0, {-0.28f, 0, 0})).rigid(hd);
        }
        S.add(rim, S.cone(hd, {-0.02f, 0.162f, 0.09f}, hd, {0.02f, 0.162f, 0.09f}, 0.004f, 0.004f)).rigid(hd);
    }
    void respirator(int slot, int trimSlot, int strapSlot) {
        const int hd = r.head;
        const float ml = S.rat() ? 0.045f + 0.04f * S.look.s(SL_MUZZLE) : 0;
        const Vec3 c = S.rat() ? Vec3{0, 0.066f, 0.05f + ml * 0.75f} : S.automaton() ? Vec3{0, 0.045f, 0.092f} : Vec3{0, 0.048f, 0.096f};
        const Vec3 rad = S.rat() ? Vec3{0.04f, 0.036f, 0.03f + ml * 0.45f} : Vec3{0.046f, 0.042f, 0.036f};
        const int l = S.layer(slot, 0.0035f);
        S.add(l, S.ell(hd, c, rad)).rigid(hd);
        S.add(l, S.cut(hd, {0, 0, c.z - rad.z * 0.4f}, {0, 0, -1}, 0.004f));
        S.add(l, S.cut(hd, {0, 0, c.z + rad.z * 0.55f}, {0, -0.25f, 1}, 0.006f));  // flat front plate: a mask, not a ball
        const Vec3 front = c + Vec3{0, -rad.y * 0.3f, rad.z * 0.45f};
        const int t = S.layer(trimSlot, 0.003f);
        S.add(t, S.cyl(hd, front - Vec3{0, 0, 0.006f}, front + Vec3{0, -0.012f, 0.028f}, 0.018f, 0.002f, 0.003f));  // filter
        S.add(t, S.cyl(hd, front + Vec3{0, -0.012f, 0.026f}, front + Vec3{0, -0.0125f, 0.031f}, 0.021f, 0.0012f));
        for (float sx : {1.0f, -1.0f})
            S.add(t, S.cyl(hd, c + Vec3{sx * rad.x * 0.75f, -0.005f, 0}, c + Vec3{sx * (rad.x + 0.016f), -0.009f, -0.005f}, 0.012f, 0.002f));
        const int strap = S.layer(strapSlot, 0.003f);
        S.add(strap, S.ell(hd, {0, 0.1f, -0.016f}, {0.081f, 0.11f, 0.103f}, 0, {-0.5f, 0, 0})).shell(0.0022f).rigid(hd);
        S.add(strap, S.cut(hd, {0, 0, 0.0f}, {0, 0.5f, 1}, 0.001f));
        S.add(strap, S.box(hd, {0, 0.09f, -0.02f}, {0.12f, 0.012f, 0.2f}, 0.002f, 0, {-0.5f, 0, 0})).clip();
    }

    // ---- back pieces
    /** Boiler on the back; with `hose`, a pressure hose runs from its foot round the right hip to a brass coupling at
     * the front of the hip, where the rifle's own hose stub meets it (a hose into the moving hand would stretch). */
    void boilerPack(int slot, int trimSlot, bool hose = false) {
        const float chestY = S.B[I(r.chest)].transformPoint({0, 0, 0}).y;
        const float zb = S.outerZ({0, chestY + 0.02f, Z(r.chest)}, -1) - Z(r.chest);
        const float zc = zb - 0.08f;
        const int l = S.layer(slot, 0.007f);
        S.add(l, S.cyl(r.chest, {0, -0.15f, zc}, {0, 0.17f, zc}, 0.085f, 0.03f));
        S.add(l, S.cut(r.chest, {0, -0.17f, 0}, {0, -1, 0}, 0.004f));
        const int t = S.layer(trimSlot, 0.0045f);
        for (int k = 0; k < 3; ++k) {
            const float y = -0.11f + 0.12f * float(k);
            S.add(t, S.cyl(r.chest, {0, y, zc}, {0, y + 0.014f, zc}, 0.0895f, 0.003f));
        }
        S.add(t, S.cyl(r.chest, {0.04f, 0.15f, zc}, {0.04f, 0.34f, zc - 0.01f}, 0.017f, 0.002f));  // stack
        S.add(t, S.cone(r.chest, {-0.04f, 0.2f, zc + 0.02f}, r.chest, {-0.1f, 0.26f, zb + 0.03f}, 0.009f, 0.009f)).rigid(r.chest);  // pipe to the shoulder
        S.add(t, S.cyl(r.chest, {0, 0.0f, zc - 0.08f}, {0, 0.0f, zc - 0.098f}, 0.022f, 0.003f));  // valve wheel
        const int g = S.layer(GLOW, 0.003f);
        S.add(g, S.box(r.chest, {0, -0.07f, zc - 0.084f}, {0.032f, 0.022f, 0.004f}, 0.003f)).rigid(r.chest);
        backStraps(zb);
        if (!hose) return;
        const int pv = r.pelvis;
        const float yb = Y(pv) + 0.08f, side = outerSide(yb, Z(pv), -1.0f);
        const float back = S.outerZ({side + 0.06f, yb, Z(pv)}, -1) - Z(pv);
        const Vec3 foot = S.B[I(pv)].inverse().transformPoint(S.P(r.chest, {-0.03f, -0.16f, zc + 0.03f}));
        const Vec3 a{side + 0.04f, 0.08f, back - 0.012f}, b{side - 0.012f, 0.03f, 0.0f}, c{side - 0.016f, -0.01f, 0.06f};
        const int h = S.layer(LEATHER, 0.005f);
        S.add(h, S.cone(pv, foot, pv, a, 0.011f, 0.011f, 0.006f)).rigid(pv);
        S.add(h, S.cone(pv, a, pv, b, 0.011f, 0.011f, 0.006f)).rigid(pv);
        S.add(h, S.cone(pv, b, pv, c, 0.011f, 0.011f, 0.006f)).rigid(pv);
        const int k = S.layer(trimSlot, 0.003f);
        S.add(k, S.cyl(pv, c - Vec3{0, 0.004f, 0.012f}, c + Vec3{0, 0.002f, 0.01f}, 0.017f, 0.002f)).rigid(pv);
    }
    /** Neckerchief; `tail`: an end hanging down the chest (over a jerkin; a bustier leaves the chest bare). */
    void scarf(int slot, bool tail = true) {
        const int l = S.layer(slot, 0.007f);
        S.add(l, S.cone(r.neck, {0, -0.05f, -0.005f}, r.neck, {0, 0.035f, 0.0f}, 0.078f + off, 0.066f + off, 0.02f)).noisy(0.004f, 40, seed + 12);
        const float chestY = S.B[I(r.chest)].transformPoint({0, 0, 0}).y;
        const float zf = S.outerZ({0.05f, chestY + 0.1f, Z(r.chest)}, 1) - Z(r.chest);
        if (tail) S.add(l, S.box(r.chest, {0.05f, 0.08f, zf + 0.004f}, {0.034f, 0.12f, 0.008f}, 0.006f, 0.02f, {0.1f, 0, 0.12f})).noisy(0.003f, 35, seed + 13);
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.008f}, r.neck, {0, 0.1f, 0}, 0.05f + off, 0.046f + off, 0.004f)).sub();
        if (neckline.op == Shape::Sub) S.add(l, neckline);
    }

    /** Outermost surface x of the torso's layers at world height y and depth z, marching in from `side` (+1 = left)
     * from just inside where the hanging hands are (A-pose bind), so they are not found instead. */
    float outerSide(float y, float z, float side) {
        S.outerZ({0, y, 0}, 1);  // finishes the layers
        for (float x = 0.28f * side; x * side > 0; x -= 0.002f * side) {
            const Vec3 q{x, y, z};
            for (const Layer& L : S.layers)
                if (q.x >= L.lo.x && q.x <= L.hi.x && q.y >= L.lo.y && q.y <= L.hi.y && q.z >= L.lo.z && q.z <= L.hi.z && L.eval(q, 0) < 0) return x;
        }
        return side * 0.17f;
    }
    /** Bollwerk's great helm: a closed iron dome with a narrow glowing visor slit, a breathing grille, a brass band
     * and two pipes from the nape over the crown to a pressure valve. All rigid on the head. */
    void domeHelm(int slot, int trimSlot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.006f);
        S.add(l, S.ell(hd, {0, 0.105f, 0.004f}, {0.12f, 0.148f, 0.15f})).shell(0.005f).rigid(hd);
        S.add(l, S.cut(hd, {0, -0.02f, 0}, {0, -1, -0.35f}, 0.004f));  // lower at the back
        S.add(l, S.ell(hd, {0, 0.098f, 0.16f}, {0.06f, 0.009f, 0.03f}, 0.002f)).sub();  // visor slit
        modelShell(l, hd, slot, true, 72, 56);
        {  // brass band round the dome
            const int band = S.layer(trimSlot, 0.004f);
            S.add(band, S.ell(hd, {0, 0.105f, 0.004f}, {0.125f, 0.153f, 0.155f})).shell(0.004f).rigid(hd);
            S.add(band, S.cut(hd, {0, 0.17f, 0}, {0, 1, 0}, 0.002f));
            S.add(band, S.cut(hd, {0, 0.152f, 0}, {0, -1, 0}, 0.002f));
            modelShell(band, hd, trimSlot, false, 72, 96);
        }
        const int g = S.layer(GLOW, 0.003f);  // lit from inside
        S.add(g, S.ell(hd, {0, 0.098f, 0.148f}, {0.058f, 0.008f, 0.006f})).rigid(hd);
        const int t = S.layer(trimSlot, 0.004f);
        S.layers[I(t)].hard = true;
        for (float y : {0.114f, 0.082f})  // brow and cheek bars framing the slit
            S.add(t, S.ell(hd, {0, y, 0.145f}, {0.075f, 0.0075f, 0.014f})).rigid(hd);
        for (int k = 0; k < 3; ++k)  // breathing grille
            S.add(t, S.ell(hd, {0, 0.05f - 0.014f * float(k), 0.14f - 0.008f * float(k)}, {0.032f - 0.004f * float(k), 0.004f, 0.012f})).rigid(hd);
        for (float sx : {1.0f, -1.0f}) {  // pipes from the nape over the crown, cheek valves
            S.add(t, S.cone(hd, {sx * 0.05f, 0.03f, -0.14f}, hd, {sx * 0.05f, 0.2f, -0.13f}, 0.009f, 0.009f, 0.004f)).rigid(hd);
            S.add(t, S.cone(hd, {sx * 0.05f, 0.2f, -0.13f}, hd, {sx * 0.03f, 0.265f, -0.03f}, 0.009f, 0.009f, 0.004f)).rigid(hd);
            S.add(t, S.cyl(hd, {sx * 0.112f, 0.06f, 0.05f}, {sx * 0.136f, 0.06f, 0.055f}, 0.018f, 0.002f)).rigid(hd);
        }
        S.add(t, S.cone(hd, {0, 0.24f, -0.01f}, hd, {0, 0.275f, -0.02f}, 0.016f, 0.011f, 0.003f)).rigid(hd);  // crown valve
        S.add(t, S.ell(hd, {0, 0.278f, -0.02f}, {0.024f, 0.004f, 0.024f})).rigid(hd);
    }
    /** Schuetze's wide-brimmed hat with brass goggles on the crown; the face stays free (concept lineup). */
    void wideHat(int slot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.004f);
        const Vec3 crownCentre{0, WIDE_HAT_CROWN_CENTRE, -0.012f};
        S.add(l, S.ell(hd, crownCentre, {0.098f, WIDE_HAT_CROWN_HEIGHT, 0.112f}, 0, {-0.08f, 0, 0})).rigid(hd);
        S.add(l, S.ell(hd, {0, WIDE_HAT_CROWN_CENTRE + WIDE_HAT_CROWN_HEIGHT - 0.005f, 0.0f}, {0.012f, 0.03f, 0.08f}, 0.012f)).sub();
        S.add(l, S.cut(hd, {0, 0.155f, 0}, {0, -1, 0}, 0.002f));
        S.add(l, S.ell(hd, {0, 0.163f, -0.006f}, {WIDE_BRIM_HALF_WIDTH, 0.009f, WIDE_BRIM_HALF_DEPTH}, 0.01f, {-0.1f, 0, 0})).rigid(hd);
        const int strap = S.layer(LEATHER, 0.003f);
        S.add(strap, S.ell(hd, crownCentre, {0.101f, WIDE_HAT_CROWN_HEIGHT + 0.003f, 0.115f}, 0, {-0.08f, 0, 0})).shell(0.0025f).rigid(hd);
        S.add(strap, S.cut(hd, {0, 0.2f, 0}, {0, 1, 0}, 0.001f));
        S.add(strap, S.cut(hd, {0, 0.18f, 0}, {0, -1, 0}, 0.001f));
        const int rim = S.layer(TRIM, 0.003f), lens = S.layer(METAL, 0.0025f);
        for (float sx : {1.0f, -1.0f}) {
            const Vec3 a{sx * 0.034f, 0.19f, 0.088f}, b{sx * 0.036f, 0.192f, 0.116f};
            S.add(rim, S.cyl(hd, a, b, 0.019f, 0.002f));
            S.add(lens, S.ell(hd, b, {0.015f, 0.015f, 0.003f})).rigid(hd);
        }
        S.add(rim, S.cone(hd, {-0.018f, 0.19f, 0.112f}, hd, {0.018f, 0.19f, 0.112f}, 0.004f, 0.004f)).rigid(hd);
    }
    float gunnerCrownRadius(float y) const {
        if (y <= GUNNER_CROWN_SHOULDER) {
            const float t = (y - GUNNER_CROWN_BASE) / (GUNNER_CROWN_SHOULDER - GUNNER_CROWN_BASE);
            return GUNNER_CROWN_BASE_RADIUS + (GUNNER_CROWN_SHOULDER_RADIUS - GUNNER_CROWN_BASE_RADIUS) * t;
        }
        const float d = std::min(1.0f, (y - GUNNER_CROWN_SHOULDER) / GUNNER_CROWN_DOME_HEIGHT);
        return GUNNER_CROWN_SHOULDER_RADIUS * std::sqrt(1.0f - d * d);
    }
    Vec3 gunnerCrownAxis(float y) const {
        const float t = (y - GUNNER_CROWN_BASE) / (GUNNER_CROWN_TOP - GUNNER_CROWN_BASE);
        return {0, y, -0.01f - GUNNER_CROWN_BACK_LEAN * t};
    }
    Vec3 gunnerCrownPoint(float y, float angle, float out) const {
        return gunnerCrownAxis(y) + Vec3{std::sin(angle), 0, std::cos(angle)} * (gunnerCrownRadius(y) + out);
    }
    void gunnerHat(int slot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.004f);
        S.add(l, S.cone(hd, gunnerCrownAxis(GUNNER_CROWN_BASE), hd, gunnerCrownAxis(GUNNER_CROWN_SHOULDER), GUNNER_CROWN_BASE_RADIUS,
                        GUNNER_CROWN_SHOULDER_RADIUS, 0.0f)).rigid(hd);
        S.add(l, S.ell(hd, gunnerCrownAxis(GUNNER_CROWN_SHOULDER), {GUNNER_CROWN_SHOULDER_RADIUS, GUNNER_CROWN_DOME_HEIGHT, GUNNER_CROWN_SHOULDER_RADIUS * 1.06f},
                       0.012f)).rigid(hd);
        S.add(l, S.cone(hd, gunnerCrownAxis(GUNNER_CROWN_TOP - 0.012f), hd, gunnerCrownAxis(GUNNER_CROWN_TOP + 0.03f), 0.011f, 0.002f, 0.004f)).rigid(hd);
        S.add(l, S.cut(hd, {0, GUNNER_CROWN_BASE, 0}, {0, -1, 0}, 0.002f));
        S.add(l, S.ell(hd, {0, GUNNER_BRIM_Y, -0.006f}, {GUNNER_BRIM_HALF_WIDTH, 0.008f, GUNNER_BRIM_HALF_DEPTH}, 0.01f, {-0.08f, 0, 0})).rigid(hd);
        const float ridgeLow = GUNNER_BAND_TOP + 0.005f, ridgeHigh = GUNNER_CROWN_SHOULDER + 0.025f;
        S.add(l, S.cone(hd, gunnerCrownPoint(ridgeLow, 0, 0), hd, gunnerCrownPoint(ridgeHigh, 0, 0), 0.006f, 0.004f, 0.006f)).rigid(hd);
        for (float sx : {1.0f, -1.0f}) {
            const float y = GUNNER_CROWN_SHOULDER - 0.01f;
            const Vec3 root = gunnerCrownPoint(y, sx * 1.25f, -0.004f);
            S.add(l, S.cone(hd, root, hd, root + Vec3{sx * 0.03f, 0.05f, -0.004f}, 0.011f, 0.002f, 0.004f)).rigid(hd);
        }
        const int band = S.layer(LEATHER, 0.003f);
        S.add(band, S.cone(hd, gunnerCrownAxis(GUNNER_CROWN_BASE), hd, gunnerCrownAxis(GUNNER_CROWN_SHOULDER), GUNNER_CROWN_BASE_RADIUS + 0.004f,
                           GUNNER_CROWN_SHOULDER_RADIUS + 0.004f, 0.0f)).shell(0.0028f).rigid(hd);
        S.add(band, S.cut(hd, {0, GUNNER_BAND_TOP, 0}, {0, 1, 0}, 0.001f));
        S.add(band, S.cut(hd, {0, GUNNER_BAND_BOTTOM, 0}, {0, -1, 0}, 0.001f));
        const int trim = S.layer(TRIM, 0.0025f);
        S.layers[I(trim)].hard = true;
        const float bandMid = (GUNNER_BAND_TOP + GUNNER_BAND_BOTTOM) * 0.5f;
        for (int k = 1; k < GUNNER_BAND_RIVETS; ++k) {
            const float angle = 2.0f * PI * float(k) / float(GUNNER_BAND_RIVETS);
            S.add(trim, S.ell(hd, gunnerCrownPoint(bandMid, angle, 0.006f), V(0.0045f))).rigid(hd);
        }
        const Vec3 boss = gunnerCrownPoint(bandMid, 0, 0.004f);
        S.add(trim, S.cyl(hd, boss, boss + Vec3{0, 0.002f, 0.008f}, GUNNER_BOSS_RADIUS, 0.002f)).rigid(hd);
        S.add(trim, S.cyl(hd, boss + Vec3{0, 0.001f, 0.006f}, boss + Vec3{0, 0.002f, 0.012f}, GUNNER_BOSS_RADIUS * 0.6f, 0.0015f)).sub();
        const int gem = S.layer(METAL, 0.002f);
        S.add(gem, S.ell(hd, boss + Vec3{0, 0.0015f, 0.009f}, {0.009f, 0.009f, 0.006f})).rigid(hd);
    }
    void faceMask(int slot) {
        const int hd = r.head;
        const int l = S.layer(slot, 0.003f);
        S.wrap(l, bit(R_HEAD), FACE_MASK_OFFSET);
        S.add(l, S.cone(hd, {0, 0.0f, 0.05f}, r.neck, {0, 0.02f, 0.04f}, 0.07f, 0.06f + off, 0.02f));
        S.add(l, S.cut(hd, {0, FACE_MASK_TOP, 0}, {0, 1, -0.2f}, 0.003f));
        S.add(l, S.cut(hd, {0, 0, FACE_MASK_BACK}, {0, 0, -1}, 0.004f));
        S.add(l, S.cut(r.neck, {0, -0.02f, 0}, {0, -1, 0}, 0.004f));
        const int strap = S.layer(slot, 0.003f);
        S.add(strap, S.ell(hd, {0, 0.06f, -0.016f}, {0.081f, 0.03f, 0.103f})).shell(0.0022f).rigid(hd);
        S.add(strap, S.cut(hd, {0, 0, FACE_MASK_BACK + 0.01f}, {0, 0, 1}, 0.001f));
        S.add(strap, S.cut(hd, {0, 0.07f, 0}, {0, 1, 0}, 0.001f));
        S.add(strap, S.cut(hd, {0, 0.055f, 0}, {0, -1, 0}, 0.001f));
    }
    /** Armband round the left upper arm over a sleeve of offset `over`, with a red cross on the outside. */
    void armband(int slot, int crossSlot, float over) {
        const int ua = r.upperArm[0];
        if (!armCovered(0)) return;
        const int l = S.layer(slot, 0.006f);
        S.wrap(l, bit(R_UPPERARM), over + off + 0.006f, 0);
        S.add(l, S.cut(ua, {0, -0.14f, 0}, {0, 1, 0}, 0.002f));
        S.add(l, S.cut(ua, {0, -0.20f, 0}, {0, -1, 0}, 0.002f));
        Layer& L = S.layers[I(l)];
        L.finish();
        float d = 0.15f;
        for (; d > 0; d -= 0.002f)
            if (L.eval(S.P(ua, {d, -0.17f, 0}), 0) < 0) break;
        const int c = S.layer(crossSlot, 0.003f);
        S.add(c, S.box(ua, {d, -0.17f, 0}, {0.003f, 0.018f, 0.006f}, 0.001f)).rigid(ua);
        S.add(c, S.box(ua, {d, -0.17f, 0}, {0.003f, 0.006f, 0.018f}, 0.001f)).rigid(ua);
    }
    /** Cloth sash over the belt line of garment `on`, knotted at the left hip with two trailing ends. */
    void sash(int slot, int on) {
        belt(slot, 0.05f, 0.03f, 0.04f, -1, on);
        const float y = Y(r.pelvis) + 0.04f, z = 0.03f;
        const float x = outerSide(y, Z(r.pelvis) + z, 1.0f);
        const int k = S.layer(slot, 0.005f);
        S.add(k, S.ell(r.pelvis, {x, 0.04f, z}, {0.022f, 0.026f, 0.03f}, 0.006f)).noisy(0.002f, 50, seed + 33).rigid(r.pelvis);  // knot
        for (int e = 0; e < 2; ++e) {
            const float zz = z + (e ? -0.03f : 0.025f), len = e ? 0.34f : 0.26f;
            S.add(k, S.box(r.pelvis, {x + 0.006f, 0.02f - len * 0.5f, zz}, {0.005f, len * 0.5f, 0.028f}, 0.003f, 0.006f, {0, 0, -0.08f}))
                .noisy(0.0025f, 35, seed + 34 + uint32_t(e))
                .rigid(r.pelvis, r.thigh[0], 0.35f);
        }
    }
    /** Brass medical case at the right hip, red cross on the lid, hung from the belt. */
    void medkit(int slot, int crossSlot) {
        const float y = Y(r.pelvis) - 0.03f, z = 0.0f;
        const float x = outerSide(y, Z(r.pelvis) + z, -1.0f) - 0.04f;
        const int l = S.layer(slot, 0.004f);
        S.layers[I(l)].hard = true;
        S.add(l, S.box(r.pelvis, {x, -0.03f, z}, {0.035f, 0.06f, 0.085f}, 0.012f)).rigid(r.pelvis);
        S.add(l, S.cyl(r.pelvis, {x + 0.005f, 0.04f, z - 0.03f}, {x + 0.005f, 0.04f, z + 0.03f}, 0.008f, 0.002f)).rigid(r.pelvis);  // handle
        const int c = S.layer(crossSlot, 0.003f);
        S.add(c, S.box(r.pelvis, {x - 0.035f, -0.03f, z}, {0.004f, 0.034f, 0.011f}, 0.001f)).rigid(r.pelvis);
        S.add(c, S.box(r.pelvis, {x - 0.035f, -0.03f, z}, {0.004f, 0.011f, 0.034f}, 0.001f)).rigid(r.pelvis);
    }
    /** Brass signal horn (the Kesselpfeife) hanging at the right hip, bell forward. */
    void horn(int slot) {
        const float y = Y(r.pelvis) + 0.02f;
        const float x = outerSide(y, Z(r.pelvis), -1.0f) - 0.03f;
        const int l = S.layer(slot, 0.0035f);
        S.layers[I(l)].hard = true;
        S.add(l, S.cone(r.pelvis, {x, 0.03f, -0.08f}, r.pelvis, {x - 0.01f, 0.0f, 0.03f}, 0.009f, 0.014f, 0.004f)).rigid(r.pelvis);
        S.add(l, S.cone(r.pelvis, {x - 0.01f, 0.0f, 0.03f}, r.pelvis, {x - 0.012f, 0.01f, 0.1f}, 0.014f, 0.045f, 0.004f)).shell(0.003f).rigid(r.pelvis);
        S.add(l, S.cut(r.pelvis, {0, 0, 0.1f}, {0, 0, 1}, 0.002f));
        S.add(l, S.ell(r.pelvis, {x, 0.03f, -0.086f}, V(0.012f))).rigid(r.pelvis);  // mouthpiece
    }
    /** Bandolier from the left shoulder to the right hip over garment `on`, with brass cartridge loops. */
    void crossHarness(int slot, int trimSlot, int on) {
        const int probe = solidScratchCopy(on);
        auto onSurface = [&](Vec3 q, float face, float standoff) {
            const Vec3 world = S.P(r.chest, q);
            const float surface = face > 0 ? S.frontZ(probe, world) : S.outerZ(world, -1.0f);
            return Vec3{q.x, q.y, surface - Z(r.chest) + face * standoff};
        };
        std::vector<std::array<Vec3, HARNESS_KNOTS>> straps;
        struct Buckle {
            Vec3 at, out;
        };
        std::vector<Buckle> buckles;
        for (float face : {1.0f, -1.0f}) {
            for (int s = 0; s < 2; ++s) {
                const float sx = Outfit::SX(s);
                const Vec3 a{sx * 0.11f, 0.2f, 0}, b{-sx * 0.13f, -0.26f, 0};
                std::array<Vec3, HARNESS_KNOTS> strap;
                for (size_t i = 0; i < strap.size(); ++i) strap[i] = onSurface(a + (b - a) * (float(i) / float(HARNESS_KNOTS - 1)), face, HARNESS_STANDOFF);
                straps.push_back(strap);
            }
            buckles.push_back({onSurface({0, -0.03f, 0}, face, HARNESS_STANDOFF + 0.006f), {0, 0, face * 0.012f}});
        }
        dropScratchCopy(probe, on);
        const int l = S.layer(slot, 0.006f), t = S.layer(trimSlot, 0.003f);
        for (const auto& strap : straps)
            for (size_t i = 1; i < strap.size(); ++i) S.add(l, S.cone(r.chest, strap[i - 1], r.chest, strap[i], BANDOLIER_RADIUS, BANDOLIER_RADIUS, 0.004f)).nearOnly();
        for (const Buckle& b : buckles) S.add(t, S.cyl(r.chest, b.at, b.at + b.out, 0.02f, 0.003f)).nearOnly();
    }
    void bandolier(int slot, int trimSlot, int on) {
        const int probe = solidScratchCopy(on);
        const Vec3 a{0.1f, 0.2f, 0}, b{-0.15f, -0.3f, 0};
        std::array<Vec3, 7> path;
        for (size_t i = 0; i < path.size(); ++i) {
            const Vec3 q = a + (b - a) * (float(i) / 6.0f);
            path[i] = {q.x, q.y, S.frontZ(probe, S.P(r.chest, q)) - Z(r.chest) + 0.006f};
        }
        dropScratchCopy(probe, on);
        const int l = S.layer(slot, 0.006f), t = S.layer(trimSlot, 0.003f);
        Vec3 prev;
        for (int i = 0; i <= 6; ++i) {
            const Vec3 p = path[size_t(i)];
            if (i > 0) S.add(l, S.cone(r.chest, prev, r.chest, p, BANDOLIER_RADIUS, BANDOLIER_RADIUS, 0.004f));
            if (i > 1 && i < 6) S.add(t, S.cyl(r.chest, p + Vec3{0, 0, 0.006f}, p + Vec3{0, 0, 0.024f}, 0.01f, 0.002f));
            prev = p;
        }
    }
};

struct StandIns {
    enum Kind { CLOTH_ONLY, ALL_BUT_PLATE, ALL };
    std::vector<size_t> layers;
    std::pair<size_t, size_t> rivets{0, 0};

    void replace(const Sculptor& S, EquipSlot slot, size_t from, Kind kind) {
        if (!S.garments[size_t(slot)]) return;
        for (size_t i = from; i < S.layers.size(); ++i) {
            const int s = S.layers[i].slot;
            const bool cloth = s == CLOTH || s == CLOTH2 || s == LEATHER;
            if (kind == ALL || cloth || (kind == ALL_BUT_PLATE && s == TRIM)) layers.push_back(i);
        }
    }
    bool contains(size_t layer) const { return std::find(layers.begin(), layers.end(), layer) != layers.end(); }
    template <class ShellRecord, class RivetRecord>
    void retire(Sculptor& S, std::vector<ShellRecord>& shells, std::vector<RivetRecord>& rivetRecords) const {
        for (size_t i : layers) S.layers[i].proxy = true;
        shells.erase(std::remove_if(shells.begin(), shells.end(), [&](const ShellRecord& rec) { return contains(size_t(rec.layer)); }), shells.end());
        rivetRecords.erase(rivetRecords.begin() + std::ptrdiff_t(rivets.first), rivetRecords.begin() + std::ptrdiff_t(rivets.second));
    }
};

StandIns garmentsReplacingCloth(Sculptor& S, const ItemInfo& top, const ItemInfo& hose, const ItemInfo& shoes, const ItemInfo& shoulders) {
    S.garments.fill(nullptr);
    if (S.mh) {
        const bool feminine = S.ph.fem > 0.5f;
        for (const ItemInfo* item : {&top, &hose, &shoes, &shoulders})
            if (item->id) S.garments[size_t(item->slot)] = garmentFor(S.look, item->slot, feminine, *S.mh);
    }
    return {};
}

}  // namespace

void dressOutfit(Sculptor& S) {
    const HumanoidRig& r = S.r;
    const Appearance& a = S.look;
    Outfit o{S, r, S.seed * 7919u + 17u, S.clothOffset};

    const float rim = hairRim(equippedItem(a, EQ_HEAD));
    const bool tailUnderHeadwear = wearsBrimmedHat(equippedItem(a, EQ_HEAD)) || rim != HAIR_UNCOVERED;
    const bool underBrimmedHat = wearsBrimmedHat(equippedItem(a, EQ_HEAD));
    const float hairCapMaxY = rim != HAIR_UNCOVERED ? rim : (underBrimmedHat ? BRIMMED_HAT_HAIR_TOP : 1e9f);
    const ItemInfo& headgear = equippedItem(a, EQ_HEAD);
    S.openHood = headgear.id && Headwear(headgear.piece) == Headwear::Hood;
    S.headwearRim = underBrimmedHat ? BRIMMED_HAT_HAIR_TOP : S.openHood ? HOOD_HAIR_TOP : rim;
    S.headwearRimTilt = underBrimmedHat ? BRIMMED_HAT_CUT_TILT : 0.0f;
    S.faceMasked = a.species != Species::Ratfolk && wearsFaceMask(equippedItem(a, EQ_HEAD));
    const size_t hairFrom = S.layers.size();
    switch (rim == HAIR_HIDDEN || S.carvedHead ? Hair::Bald : a.hair()) {
        case Hair::Cropped:
            if (!emitHairAsset(S, underBrimmedHat ? "hair_cropped_hat" : "hair_cropped", hairCapMaxY, false)) o.cropped(HAIR, underBrimmedHat);
            break;
        case Hair::SweptBack:
            if (!emitHairAsset(S, "hair_swept_back", hairCapMaxY, false)) o.lockedCap(HAIR, FOREHEAD_PARTING, SWEPT_LOCKS, 0.004f, 0.172f, 0.05f);
            break;
        case Hair::Mohawk: o.mohawk(HAIR); break;
        case Hair::Long: o.hairLong(HAIR, 0.32f); break;
        case Hair::Braid:
            o.lockedCap(HAIR, CROWN, SLICKED_LOCKS, 0.0f, 0.158f, 0.045f);
            o.braid(HAIR);
            break;
        case Hair::Topknot: o.topknot(HAIR, false); break;
        case Hair::Bun: o.topknot(HAIR, true); break;
        case Hair::Ponytail:
            if (!emitHairAsset(S, tailUnderHeadwear ? "hair_ponytail_hat" : "hair_ponytail", hairCapMaxY, true)) o.ponytail(HAIR, tailUnderHeadwear);
            break;
        case Hair::Undercut: o.undercut(HAIR); break;
        case Hair::SidePart: o.sidePart(HAIR); break;
        case Hair::Curls: o.curls(HAIR); break;
        case Hair::Choppy:
            if (!emitHairAsset(S, underBrimmedHat ? "hair_cropped_hat" : "hair_choppy", hairCapMaxY, false)) o.cropped(HAIR, underBrimmedHat);
            break;
        case Hair::Bob:
            if (!emitHairAsset(S, underBrimmedHat ? "hair_ponytail_hat" : "hair_bob", hairCapMaxY, underBrimmedHat)) o.hairLong(HAIR, 0.12f);
            break;
        case Hair::Tied:
            if (!emitHairAsset(S, tailUnderHeadwear ? "hair_ponytail_hat" : "hair_tied", hairCapMaxY, true)) o.ponytail(HAIR, tailUnderHeadwear);
            break;
        default: break;
    }
    if (rim != HAIR_UNCOVERED)
        for (size_t i = hairFrom; i < S.layers.size(); ++i) S.add(int(i), S.cut(r.head, {0, rim, 0}, {0, 1, -0.25f}, 0.004f));
    if (underBrimmedHat)
        for (size_t i = hairFrom; i < S.layers.size(); ++i) S.add(int(i), S.cut(r.head, {0, BRIMMED_HAT_HAIR_TOP, 0}, {0, 1, BRIMMED_HAT_CUT_TILT}, BRIMMED_HAT_CUT_SOFTNESS));
    o.combFrom(hairFrom, hairFlowOrigin(a.hair(), tailUnderHeadwear ? PONYTAIL_LOW_TIE : PONYTAIL_HIGH_TIE), HEAD_CENTRE, {0, 0, 1});
    const size_t beardFrom = S.layers.size();
    if (S.human() && !S.carvedHead && !wearsFaceMask(equippedItem(a, EQ_HEAD))) {
        const FacialHair fh = a.facialHair();
        const char* beardAsset = fh == FacialHair::GroomedBeard ? "beard_groomed"
                                 : fh == FacialHair::FullBeard  ? "beard_full"
                                 : fh == FacialHair::Goatee     ? "beard_goatee"
                                 : fh == FacialHair::ShortBeard ? "beard_short"
                                                                : nullptr;
        if (!beardAsset || !emitHairAsset(S, beardAsset)) o.facialHair(HAIR, fh);
    }
    o.combFrom(beardFrom, BEARD_FLOW_ORIGIN, BEARD_FLOW_TOWARD, BEARD_FLOW_SEAM);

    // ---- equipment, inside -> out (see LAYER_GAP); each item's layers are tagged with its slot
    const ItemInfo& head = equippedItem(a, EQ_HEAD);
    const ItemInfo& shoulders = equippedItem(a, EQ_SHOULDERS);
    const ItemInfo& top = equippedItem(a, EQ_TOP);
    o.heavy = top.id && Torso(top.piece) == Torso::Plated && (top.variant & TV_HORN);  // Bollwerk (legs come first)
    const ItemInfo& hose = equippedItem(a, EQ_TROUSERS);
    const ItemInfo& shoes = equippedItem(a, EQ_SHOES);
    const ItemInfo& pack = equippedItem(a, EQ_BACKPACK);
    // everything added since the last tag belongs to `slot`: layers, modelled plates, rivets (piece colours, layering)
    size_t from = S.layers.size(), modelledFrom = S.modelled.size(), rivetFrom = o.rivetRecs.size();
    auto tag = [&](EquipSlot slot) {
        for (size_t i = from; i < S.layers.size(); ++i) S.layers[i].equip = int8_t(slot);
        for (size_t i = modelledFrom; i < S.modelled.size(); ++i) S.modelled[i].equip = int8_t(slot);
        for (size_t i = rivetFrom; i < o.rivetRecs.size(); ++i) o.rivetRecs[i].equip = int8_t(slot);
        from = S.layers.size(), modelledFrom = S.modelled.size(), rivetFrom = o.rivetRecs.size();
    };
    const float base = S.automaton() ? 0.0f : SKIN_CLEARANCE;
    const float minHose = base + LAYER_GAP;
    StandIns standIns = garmentsReplacingCloth(S, top, hose, shoes, shoulders);

    const Torso torso = top.id ? Torso(top.piece) : Torso::None;
    const bool longGarment = torso == Torso::Robe;
    float hoseHips = base, hoseShin = base;
    const int hm = hose.material;
    const size_t hoseFrom = S.layers.size();
    switch (hose.id ? Legwear(hose.piece) : Legwear::None) {
        case Legwear::Trousers:
            if (!longGarment) o.trousers(hm, hoseHips = hoseShin = std::max(0.008f, minHose));
            break;
        case Legwear::Breeches: o.trousers(hm, hoseHips = hoseShin = 0.012f, -0.13f, 0.012f); break;
        case Legwear::Skirt: o.skirt(hm, hoseHips = 0.012f, -0.5f, 0.08f); break;
        case Legwear::Leggings:
            if (longGarment) break;
            o.trousers(hm, hoseHips = hoseShin = std::max(0.0055f, minHose), -1, 0, true);
            if (hose.variant & LV_GARTERS) o.bareUpperThighs(from);
            break;
        case Legwear::Greaves:
            o.trousers(hm, hoseHips = hoseShin = std::max(0.009f, minHose), -1, 0, true);
            o.greaves(METAL, TRIM, hoseShin);
            if (o.heavy) {
                bool covered[2] = {o.legCovered(0), o.legCovered(1)};
                heavyLegs(S, METAL, TRIM, covered);
            }
            break;
        default: break;
    }
    standIns.replace(S, EQ_TROUSERS, hoseFrom, isModelledSetItem(hose.id) ? StandIns::ALL : StandIns::CLOTH_ONLY);
    if (hose.id && (hose.variant & LV_KNEES)) kneeCops(S, METAL, TRIM, hoseShin, !(hose.variant & LV_SHINS));  // gear boss: trousers
    if (hose.id && (hose.variant & LV_SHINS)) shinLames(S, METAL, TRIM, LEATHER, hoseShin);
    if (hose.id && (hose.variant & LV_THIGHS)) thighRig(S, LEATHER, TRIM, LEATHER, hoseShin, 3);
    if (hose.id && (hose.variant & LV_GARTERS)) thighGuards(S, METAL, TRIM, LEATHER, hoseShin);
    // the top encloses the trousers above the knee: every added shape in its order and blend radius (so the smooth
    // bulge of a baggy seat is reproduced exactly), offset outwards by the top's distance to the trousers
    const uint32_t upper = S.boneMask(bit(R_HIPS) | bit(R_THIGH), -1);
    for (size_t i = from; i < S.layers.size(); ++i)
        for (Shape sh : S.layers[i].shapes) {
            if (S.layers[i].proxy || sh.isRigid || sh.shellT > 0 || sh.kind == Shape::LoftK) continue;  // only cloth, no plates
            if (sh.op != Shape::Add || sh.region == R_SHIN || sh.region == R_FOOT) continue;
            if (sh.kind == Shape::Field && !(sh.boneMask &= upper)) continue;
            S.cover.push_back(sh);
        }
    S.coverInflate = hoseHips;
    tag(EQ_TROUSERS);

    // ---- Schuhe: over the trouser legs (tucked in)
    const float shoe = hoseShin + LAYER_GAP;
    const int sm = shoes.material;
    const uint32_t fv = shoes.variant;
    BootDetail bd;
    const size_t shoesFrom = S.layers.size();
    switch (shoes.id ? Footwear(shoes.piece) : Footwear::None) {
        case Footwear::Boots:
            bd.top = fv & FV_BUCKLES ? -0.075f : Legwear(hose.piece) == Legwear::Breeches ? -0.1f : -0.16f;
            o.boots(sm, bd.top, std::max(fv & FV_BUCKLES ? 0.009f : 0.013f, shoe), false);
            bd.straps = fv & FV_BUCKLES ? 3 : 0, bd.cuff = fv & FV_BUCKLES, bd.ankleStrap = fv & FV_BUCKLES;
            break;
        case Footwear::WorkBoots:
            bd.top = -0.31f;
            // the modelled toe cap replaces the sculpted one
            o.boots(sm, bd.top, std::max(0.018f, shoe), !(fv & FV_SABATON), fv & FV_TOECAP ? -1 : METAL);
            bd.straps = fv & FV_SABATON ? 0 : 1;
            break;
        case Footwear::HighBoots: o.highBoots(sm, sm, -0.2f, std::max(0.006f, shoe)); break;  // armoured: FV_* parts below
        default: break;
    }
    standIns.replace(S, EQ_SHOES, shoesFrom, isModelledSetItem(shoes.id) ? StandIns::ALL : StandIns::ALL_BUT_PLATE);
    const bool thighBoots = shoes.id && Footwear(shoes.piece) == Footwear::HighBoots;
    if (thighBoots) bd.straps = fv & FV_BUCKLES ? 3 : 0, bd.top = -0.02f;
    if (shoes.id && !isModelledSetItem(shoes.id) && (!thighBoots || (fv & (FV_SHIN | FV_TOECAP)))) {
        bd.toeCap = fv & FV_TOECAP, bd.sabaton = fv & FV_SABATON, bd.shinPlate = fv & FV_SHIN;
        const bool covered[2] = {o.legCovered(0), o.legCovered(1)};
        bootDetail(S, covered, sm, LEATHER, TRIM, METAL, bd);
    }
    if ((thighBoots || (fv & FV_SHIN)) && (fv & FV_KNEE)) kneeCops(S, METAL, TRIM, std::max(0.006f, shoe) + LAYER_GAP, thighBoots);
    tag(EQ_SHOES);

    // ---- Oberteil: over the waistband; the whole garment moves out by `lift` when the trousers are thicker
    static constexpr float TOP_INFLATE[int(Torso::Count)] = {0, 0.0075f, 0.009f, 0.026f, 0.014f, 0.01f, 0.016f, 0.014f, 0.012f, 0.0065f, 0.026f, 0.012f, 0.026f};
    const float lift = torso == Torso::None ? 0.0f : std::max(0.0f, hoseHips + LAYER_GAP - TOP_INFLATE[int(torso)]);
    o.off = S.clothOffset + lift;
    const int tm = top.material;
    const bool shortCoat = top.variant & TV_SHORT, midriff = top.variant & TV_BARE_MIDRIFF, sleeveless = top.variant & TV_SLEEVELESS;
    auto sleevesUnless = [&](int slot, float inflate, float end, float bell = 0) {
        if (sleeveless) return 0.0f;
        o.sleeves(slot, inflate, end, bell);
        return inflate;
    };
    float outer = 0, sleeve = 0;  // how far the outermost torso / sleeve layer sits over the anatomy
    float sleeveEnd = -0.22f, sleeveBell = 0;  // the cut and the bell of the sleeves (brass cuffs sit over them)
    const size_t torsoFrom = S.layers.size(), torsoRivetsFrom = o.rivetRecs.size();
    switch (torso) {
        case Torso::Shirt:
            o.tunic(tm, 0.0075f, -0.13f, 0.02f, false);
            o.collar(tm, 0.012f, 0.006f);
            o.sleeves(tm, sleeve = 0.0075f, -0.22f);
            outer = 0.01f;
            break;
        case Torso::Waistcoat: {
            o.tunic(CLOTH2, 0.009f, -0.13f, 0.02f, false);
            o.collar(CLOTH2, 0.012f, 0.008f);
            o.sleeves(CLOTH2, sleeve = 0.01f, -0.22f);
            const int v = S.layer(tm, 0.009f);
            S.wrapCentre(v, bit(R_TORSO) | bit(R_HIPS), 0.02f + o.off);
            S.add(v, S.cut(r.pelvis, {0, 0.0f, 0}, {0, -1, 0}, 0.004f));
            S.add(v, S.cone(r.neck, {0, -0.06f, -0.008f}, r.neck, {0, 0.05f, 0}, 0.07f + o.off, 0.064f + o.off, 0.01f)).sub();
            S.add(v, S.ell(r.chest, {0, 0.17f, 0.14f}, {0.045f, 0.14f, 0.07f}, 0.01f)).sub();  // open neckline
            o.buttons(TRIM, v, 4, -0.06f, -0.2f, 0);
            const int chain = S.layer(TRIM, 0.0025f);  // pocket watch chain
            const float z = S.frontZ(v, S.P(r.spine, {0.05f, 0.05f, 0})) - o.Z(r.spine);
            S.add(chain, S.cone(r.spine, {0, 0.06f, z + 0.002f}, r.spine, {0.07f, 0.03f, z - 0.006f}, 0.0018f, 0.0018f));
            outer = 0.022f;
            break;
        }
        case Torso::Greatcoat: {
            const int c = o.tunic(tm, 0.021f, -0.74f, 0.14f, false, 0, 0.12f, COAT_SHELL);
            o.openCoat(c, -0.74f, 0.06f, 0.2f, false);
            o.collar(tm, 0.05f, 0.022f);
            o.sleeves(tm, sleeve = 0.017f, -0.24f, 0.012f);
            for (int s = 0; s < 2; ++s) {  // lapels
                const float sx = Outfit::SX(s);
                const float z = S.frontZ(c, S.P(r.chest, {sx * 0.05f, 0.12f, 0})) - o.Z(r.chest);
                S.add(c, S.box(r.chest, {sx * 0.05f, 0.12f, z - 0.004f}, {0.034f, 0.085f, 0.007f}, 0.005f, 0.008f, {0, 0, sx * 0.35f}));
            }
            o.belt(LEATHER, 0.06f, 0.024f, 0.045f, TRIM, c, true);
            for (float x : {0.045f, -0.045f}) o.buttons(TRIM, c, 3, 0.04f, -0.12f, x);
            outer = 0.029f;
            break;
        }
        case Torso::Jacket: {
            const int j = o.tunic(tm, 0.014f, -0.2f, 0.04f, false);
            o.collar(tm, 0.0f, 0.014f);
            o.sleeves(tm, sleeve = 0.018f, -0.23f);
            o.buttons(TRIM, j, 4, 0.08f, -0.16f, 0.02f);
            outer = 0.022f;
            break;
        }
        case Torso::Apron: {
            o.tunic(tm, 0.01f, -0.13f, 0.02f, false);
            o.collar(tm, 0.012f, 0.008f);
            o.sleeves(tm, sleeve = 0.012f, -0.02f);  // rolled up to the elbow
            const int ap = S.layer(LEATHER, 0.009f);
            S.wrapCentre(ap, bit(R_TORSO) | bit(R_HIPS), 0.026f + o.off);
            LoftStyle ast;  // stiff leather: hangs flat from the chest, no crotch or belly
            ast.drop = 0.08f, ast.smooth = 3;
            S.drapeTorso(ap, ast);
            S.add(ap, S.box(r.pelvis, {0, -0.3f, 0.12f}, {0.15f, 0.3f, 0.02f}, 0.012f, 0.03f, {0.08f, 0, 0}));
            S.add(ap, S.cut(r.chest, {0, 0.12f, 0}, {0, 1, 0}, 0.004f));
            S.add(ap, S.cut(r.chest, {0, 0, 0.03f}, {0, 0, -1}, 0.004f));
            S.add(ap, S.cut(r.pelvis, {0, -0.6f, 0}, {0, -1, 0}, 0.004f));
            const int strap = S.layer(LEATHER, 0.006f);
            S.add(strap, S.cone(r.neck, {0, -0.04f, -0.012f}, r.neck, {0, 0.01f, -0.005f}, 0.068f + o.off, 0.062f + o.off, 0.01f)).shell(0.004f);
            S.add(strap, S.cut(r.neck, {0, 0.0f, 0}, {0, 1, 0}, 0.002f));
            S.add(strap, S.cut(r.neck, {0, -0.03f, 0}, {0, -1, 0}, 0.002f));
            outer = 0.028f;
            break;
        }
        case Torso::Plated: {
            if (!midriff) {
                o.tunic(CLOTH, 0.016f, -0.22f, 0.03f, true);
                sleeve = sleevesUnless(CLOTH, 0.014f, -0.2f);
                outer = o.breastplate(tm, TRIM, 0.016f, false);
                o.faulds(tm, TRIM, 0.016f, !o.heavy);
                if (top.variant & TV_TABARD) o.tabard(CLOTH2, 0.0f);
                if (o.heavy && !cachedModelAsset("armour/gorget_yoke.mmm")) heavyGorget(S, tm, TRIM);
                if (!o.heavy) o.gorget(tm, TRIM, 0.016f);
                break;
            }
            sleeve = sleevesUnless(CLOTH, 0.014f, -0.2f);
            const float apex = o.bustApex();
            const int cup = o.corset(tm, CLOTH2, TRIM, true, apex + Outfit::CUP_ABOVE_APEX + 0.012f, apex, false);
            const float cy = 0.005f;
            const float cz = S.frontZ(cup, S.P(r.chest, {0, cy, 0})) - o.Z(r.chest);
            const int coreRing = S.layer(TRIM, 0.003f);
            S.add(coreRing, S.cyl(r.chest, {0, cy, cz - 0.004f}, {0, cy, cz + 0.012f}, 0.024f, 0.002f)).rigid(r.chest);
            for (float sx : {1.0f, -1.0f}) {
                const float z0 = S.frontZ(cup, S.P(r.chest, {sx * 0.02f, cy + 0.01f, 0})) - o.Z(r.chest);
                const float z1 = S.frontZ(cup, S.P(r.chest, {sx * 0.09f, cy + 0.075f, 0})) - o.Z(r.chest);
                S.add(coreRing, S.cone(r.chest, {sx * 0.02f, cy + 0.01f, z0 + 0.003f}, r.chest, {sx * 0.09f, cy + 0.075f, z1 + 0.003f}, 0.006f, 0.006f, 0.002f)).rigid(r.chest);
            }
            const int coreGlow = S.layer(GLOW, 0.0025f);
            S.add(coreGlow, S.cyl(r.chest, {0, cy, cz + 0.009f}, {0, cy, cz + 0.014f}, 0.015f, 0.001f)).rigid(r.chest);
            o.belt(LEATHER, 0.02f, 0.022f, 0.018f, TRIM);
            outer = 0.020f;
            o.faulds(tm, TRIM, 0.014f, !o.heavy);
            if (shortCoat) {
                const int tail = o.tunic(CLOTH2, 0.016f, -0.74f, 0.20f, false, 0, 0.12f, COAT_SHELL);
                o.cutFrontHigh(tail);
                if (top.variant & TV_BACK_VENT) o.backVent(tail, -0.74f, 0.0f, BACK_VENT_WIDTH);
                o.openCoat(tail, -0.74f, 0.0f, 0.30f, false);
                S.add(tail, S.cut(r.pelvis, {0, 0.02f, 0}, {0, 1, 0}, 0.004f));
            }
            if (top.variant & TV_TABARD) o.tabard(CLOTH2, 0.0f);
            break;
        }
        case Torso::Robe: {
            const int rb = o.tunic(tm, 0.014f, -0.86f, 0.16f, false, 0, 0.15f);
            o.collar(tm, 0.035f, 0.01f);
            o.sleeves(tm, sleeve = 0.014f, -0.27f, 0.045f);
            o.belt(CLOTH2, 0.07f, 0.03f, 0.03f, -1, rb);
            outer = 0.016f;
            break;
        }
        case Torso::Corset:
            o.corset(tm, LEATHER, TRIM);
            outer = 0.02f;  // draped over the bandeau: stands further off the bust than its offset
            break;
        case Torso::Rags: {
            const int rg = o.tunic(tm, 0.012f, -0.36f, 0.04f, true, 0.025f);
            o.sleeves(tm, sleeve = 0.011f, 0.03f, 0, 0.012f);
            o.belt(LEATHER, 0.05f, 0.012f, 0.03f, -1, rg, true);
            outer = 0.014f;
            break;
        }
        case Torso::FieldCoat: {
            const bool bodice = S.ph.fem > 0.5f || midriff;
            const bool waistTailOnly = midriff && shortCoat;
            if (bodice) {
                const int bodiceMat = waistTailOnly ? tm : LEATHER;
                if (waistTailOnly || (midriff && (top.variant & TV_PLUNGE))) {
                    const float apex = o.bustApex();
                    o.corset(bodiceMat, CLOTH2, TRIM, true, apex + Outfit::CUP_ABOVE_APEX + 0.014f, apex, !waistTailOnly);
                } else {
                    o.corset(bodiceMat, CLOTH2, TRIM, midriff);
                }
            }
            const float hem = waistTailOnly ? -0.76f : -0.8f;
            const float skirtInflate = waistTailOnly ? 0.015f : 0.021f;
            const float skirtFlare = waistTailOnly ? 0.17f : (shortCoat ? SHORT_FLARE : 0.2f);
            const int c = o.tunic(tm, skirtInflate, hem, skirtFlare, false, 0, waistTailOnly ? 0.12f : 0.1f, COAT_SHELL);
            if (waistTailOnly) {
                o.cutFrontHigh(c);
                o.backVent(c, hem, 0.0f, BACK_VENT_WIDTH);
                o.openCoat(c, hem, 0.0f, 0.28f, false, true);
                S.add(c, S.cut(r.pelvis, {0, 0.025f, 0}, {0, 1, 0}, 0.004f));
                const int lining = o.tunic(CLOTH2, 0.006f, hem + 0.03f, 0.11f, false, 0, 0.11f, COAT_SHELL * 0.7f);
                o.cutFrontHigh(lining);
                o.backVent(lining, hem + 0.03f, 0.0f, BACK_VENT_WIDTH * 0.7f);
                o.openCoat(lining, hem + 0.03f, 0.0f, 0.22f, false, true);
                S.add(lining, S.cut(r.pelvis, {0, 0.01f, 0}, {0, 1, 0}, 0.004f));
            } else {
                if (shortCoat) o.cutFrontHigh(c);
                o.openCoat(c, hem, 0.06f, 0.26f, bodice, midriff);
            }
            if (!waistTailOnly) {
                const int cl = o.collar(bodice ? tm : CLOTH2, 0.0f, 0.02f);
                if (bodice) S.add(cl, S.cone(r.neck, {0, -0.12f, 0.06f}, r.neck, {0, 0.08f, 0.07f}, 0.03f, 0.07f, 0.008f)).sub();
            } else {
                const int choker = S.layer(CLOTH2, 0.004f);
                S.add(choker, S.cone(r.neck, {0, -0.01f, -0.004f}, r.neck, {0, 0.025f, 0.0f}, 0.062f + o.off, 0.058f + o.off, 0.004f)).shell(0.003f).rigid(r.neck);
                const int chokerTrim = S.layer(TRIM, 0.003f);
                S.add(chokerTrim, S.ell(r.neck, {0, 0.008f, 0.058f}, {0.014f, 0.014f, 0.006f})).rigid(r.neck);
            }
            sleeve = sleevesUnless(tm, 0.017f, sleeveEnd = -0.23f, sleeveBell = 0.01f);
            if (!bodice) {
                o.tabard(CLOTH2, 0.04f);
                for (float x : {0.05f, -0.05f}) o.buttons(TRIM, c, 4, 0.1f, -0.16f, x);
            }
            if (top.variant & TV_SASH) o.sash(CLOTH2, c);
            else o.belt(LEATHER, 0.06f, 0.024f, 0.045f, TRIM, c, true);
            if (waistTailOnly) o.belt(LEATHER, 0.02f, 0.024f, 0.020f, TRIM);
            outer = 0.029f;
            break;
        }
        case Torso::LeatherArmour: {
            if (midriff) {
                if (top.variant & TV_PLUNGE) {
                    const float apex = o.bustApex();
                    o.corset(tm, CLOTH2, TRIM, true, apex + Outfit::CUP_ABOVE_APEX, apex);
                } else {
                    o.corset(tm, CLOTH2, TRIM, true);
                }
                if (shortCoat) {
                    const int tail = o.tunic(CLOTH, 0.016f, -0.74f, 0.18f, false, 0, 0.12f, COAT_SHELL);
                    o.cutFrontHigh(tail);
                    o.openCoat(tail, -0.74f, 0.0f, 0.28f, false);
                    S.add(tail, S.cut(r.pelvis, {0, 0.02f, 0}, {0, 1, 0}, 0.004f));
                }
                o.belt(LEATHER, 0.0f, 0.02f, 0.012f, TRIM);
                sleeve = sleevesUnless(tm, 0.012f, -0.22f);
                if (top.variant & TV_SASH) o.belt(CLOTH2, 0.05f, 0.03f, 0.02f, -1);
                outer = 0.012f;
                break;
            }
            const int j = o.tunic(tm, 0.012f, -0.17f, 0.03f, false);
            const bool gorget = top.variant & TV_CROSS_HARNESS;
            const int cl = o.collar(tm, gorget ? GORGET_COLLAR_HEIGHT : 0.0f, gorget ? GORGET_COLLAR_INFLATE : 0.014f);
            o.sleeves(tm, sleeve = 0.012f, -0.22f);
            const bool plunge = top.variant & TV_PLUNGE;
            if (plunge) o.vNeck(j, cl, PLUNGE_NECKLINE_BOTTOM, PLUNGE_NECKLINE_WIDTH);
            else if (S.ph.fem > 0.5f) o.vNeck(j, cl, 0.07f, 0.075f);
            o.buttons(TRIM, j, plunge ? 3 : 5, plunge ? PLUNGE_NECKLINE_BOTTOM - 0.03f : S.ph.fem > 0.5f ? 0.05f : 0.12f, -0.18f, 0.03f);
            o.belt(LEATHER, 0.0f, 0.02f, 0.03f, TRIM, j, true);
            if (top.variant & TV_SASH) o.sash(CLOTH2, j);
            outer = 0.02f;
            break;
        }
        case Torso::Duster: {  // Schuetze: long duster, high collar, split up the back
            const float hem = -0.82f;
            const bool studded = top.variant & TV_STUDS;
            const bool vest = studded && !midriff;  // the armoured duster hangs open over a buttoned leather vest
            if (midriff) {  // a steel bodice over the bust, split down the middle into two cups (the concept's armoured bra)
                const float apex = o.bustApex();
                o.corset(METAL, CLOTH2, TRIM, true, apex + Outfit::CUP_ABOVE_APEX, apex);
            }
            if (vest) {
                const int v = o.tunic(LEATHER, 0.009f, -0.12f, 0.02f, false);
                o.buttons(TRIM, v, 5, 0.13f, -0.1f, 0.0f);
            }
            const int c = o.tunic(tm, 0.021f, hem, shortCoat ? SHORT_FLARE : LONG_DUSTER_FLARE, false, 0, shortCoat ? SHORT_DUSTER_DRAPE_DROP : DUSTER_DRAPE_DROP, COAT_SHELL);
            if (shortCoat) o.cutFrontHigh(c);
            else o.clipSkirtDepth(c, hem);
            if (top.variant & TV_BACK_VENT) o.backVent(c, hem, DUSTER_BELT_HEIGHT, BACK_VENT_WIDTH);
            else S.add(c, S.box(r.pelvis, {0, -0.45f, -0.2f}, {0.016f, 0.42f, 0.12f}, 0.006f, 0.01f)).sub();
            const float opening = top.variant & TV_BACK_VENT ? WIDE_FRONT_OPENING : FRONT_OPENING;
            o.openCoat(c, hem, DUSTER_BELT_HEIGHT, opening, midriff || vest, midriff);
            if (studded) {
                o.hemStuds(c, [&](float z) { return shortCoat ? std::max(hem, Outfit::shortHemAt(z)) : hem; }, 0.03f);
                o.frontEdgeStuds(c, shortCoat ? Outfit::shortHemAt(0.12f) + 0.04f : hem + 0.06f, vest ? 0.2f : 0.0f);
            }
            const bool tailsOnly = midriff && sleeveless;  // the gunslinger's coat is a skirt of tails from the belt
            if (tailsOnly) S.add(c, S.cut(r.pelvis, {0, TAILS_TOP, 0}, {0, 1, 0}, 0.004f));
            if (!(midriff && sleeveless)) {
                const int cl = o.collar(tm, 0.0f, 0.02f);  // stand-up collar: neck-local 0 is a few cm under the jaw
                if (midriff || vest) S.add(cl, S.cone(r.neck, {0, -0.12f, 0.06f}, r.neck, {0, 0.08f, 0.07f}, 0.03f, 0.07f, 0.008f)).sub();
            }
            sleeve = sleevesUnless(tm, 0.017f, -0.24f, 0.012f);
            for (int s = 0; s < 2 && !midriff; ++s) {  // lapels: folded back wide either side of the open chest
                const float sx = Outfit::SX(s), lx = vest ? 0.085f : 0.05f, width = vest ? 0.045f : 0.036f;
                const float z = S.frontZ(c, S.P(r.chest, {sx * lx, 0.12f, 0})) - o.Z(r.chest);
                S.add(c, S.box(r.chest, {sx * lx, 0.12f, z - 0.004f}, {width, 0.1f, 0.008f}, 0.005f, 0.008f, {0, 0, sx * 0.35f}));
            }
            o.roundBuckle(TRIM, o.belt(LEATHER, DUSTER_BELT_HEIGHT, DUSTER_BELT_HALF_WIDTH, 0.045f, -1, c, true, true), DUSTER_BUCKLE_RADIUS);
            if (top.variant & TV_TABARD) o.tabard(CLOTH2, DUSTER_BELT_HEIGHT);
            if (top.variant & TV_HARNESS) o.bandolier(LEATHER, TRIM, c);
            if (top.variant & TV_CROSS_HARNESS) o.crossHarness(LEATHER, TRIM, c);
            outer = 0.029f;
            break;
        }
        default: break;
    }
    const bool clothUnderPlate = torso == Torso::Plated && !midriff;
    standIns.replace(S, EQ_TOP, torsoFrom, isModelledSetItem(top.id) ? StandIns::ALL : clothUnderPlate ? StandIns::CLOTH_ONLY : midriff ? StandIns::ALL : StandIns::ALL_BUT_PLATE);
    if (S.garments[EQ_TOP] && !clothUnderPlate) standIns.rivets = {torsoRivetsFrom, o.rivetRecs.size()};
    if ((top.variant & TV_CAPE) && !o.heavy) {
        const size_t n = S.layers.size();
        const int cp = S.layer(tm, 0.009f);
        S.wrap(cp, bit(R_TORSO) | bit(R_UPPERARM), outer + 0.012f + o.off, -1, 0.02f);
        for (size_t i = from; i < n; ++i) {
            if (S.layers[i].proxy) continue;
            for (Shape sh : S.layers[i].shapes)
                if (sh.op == Shape::Add && sh.kind == Shape::LoftK && sh.shellT <= 0) {
                    sh.r.x += 0.012f;
                    S.add(cp, sh);
                }
        }
        S.add(cp, S.cut(r.chest, {0, 0.02f, 0}, {0, -1, 0}, 0.004f));
        S.add(cp, S.cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, 0.1f, 0}, 0.066f + o.off, 0.066f + o.off, 0.01f)).sub();
        outer += 0.014f;
    }
    if (top.variant & TV_CUIRASS) leatherCuirass(S, METAL, TRIM, GLOW, LEATHER, S.ph.fem > 0.5f);
    if (top.variant & TV_POCKETS) coatPockets(S, tm, LEATHER, TRIM);
    const bool modelledTop = S.garments[EQ_TOP] != nullptr;
    if ((top.variant & TV_CROSS_HARNESS) && !modelledTop) drapedCoattails(S, CLOTH2, TRIM);
    if (!modelledTop && ((torso == Torso::FieldCoat && !(midriff && shortCoat)) || (torso == Torso::LeatherArmour && !midriff) || torso == Torso::Duster)) coatCollar(S, tm, TRIM);
    if (torso == Torso::FieldCoat || torso == Torso::LeatherArmour || torso == Torso::Duster)
        beltPouches(S, LEATHER, TRIM, GLOW, torso == Torso::FieldCoat && !midriff, a.weapon() == Weapon::Cleaver);
    if ((top.variant & TV_STRAPS) && !midriff) chestStraps(S, LEATHER, TRIM, torso == Torso::FieldCoat || (top.variant & TV_CROSS_HARNESS), top.variant & TV_CUIRASS ? 0.008f : 0.0f);
    if (top.variant & TV_TASSETS) {
        TassetSpec ts;
        if (midriff) {
            ts.a0 = 0.35f, ts.a1 = 1.45f, ts.flare = 0.007f, ts.lames = 2, ts.len = 0.14f;
        }
        tassets(S, ts);
    }
    if (o.heavy) {
        TassetSpec ts;
        ts.lames = 4, ts.top = -0.07f, ts.len = 0.23f, ts.a0 = -0.45f, ts.a1 = 1.6f;
        ts.stand = 0.006f, ts.step = 0.0055f, ts.flare = 0.014f, ts.bow = 0.004f;
        ts.firstSlot = ts.slot = tm, ts.edgeTrim = true, ts.hangers = false;
        tassets(S, ts);
    }
    if (top.variant & TV_ARMBAND) o.armband(CLOTH, CLOTH2, sleeve + lift);
    if (top.variant & TV_MEDKIT) o.medkit(TRIM, CLOTH2);
    if (top.variant & TV_HORN) o.horn(TRIM);
    if (top.variant & TV_GLOVES) o.gloves(LEATHER, -0.2f, 0.008f);
    if (top.variant & TV_GAUNTLETS) {
        o.gloves(LEATHER, -0.18f, 0.012f);
        const float armOut = std::max(0.02f, sleeve + lift + LAYER_GAP) + (o.heavy ? 0.012f : 0.0f);
        if (top.variant & TV_BRACERS) lamedBracers(S, METAL, TRIM, LEATHER, armOut, 4);
        else o.vambraces(METAL, TRIM, -0.06f, -0.21f, armOut);
        if (o.heavy) heavyArms(S, METAL, TRIM, armOut);
    }
    if ((top.variant & TV_SCARF) && !modelledTop) o.scarf(CLOTH2, !midriff && !(top.variant & TV_CUIRASS));
    if ((top.variant & TV_CUFFS) && !sleeveless) brassCuffs(S, TRIM, sleeve + lift, sleeveEnd, sleeveBell + lift);
    if ((top.variant & TV_SHOULDER) && !shoulders.id)
        lightPauldron(S, 1, torso == Torso::FieldCoat ? TRIM : LEATHER, TRIM, (1.05f + outer + lift) * S.ph.shoulders, 2);
    tag(EQ_TOP);
    S.cover.clear();
    outer += lift;
    o.off = S.clothOffset;

    switch (shoulders.id && !S.garments[EQ_SHOULDERS] ? Shoulders(shoulders.piece) : Shoulders::None) {
        case Shoulders::Pauldron: o.pauldrons(shoulders.material, 3, 1.05f + outer, TRIM, 1); break;
        case Shoulders::Pauldrons: {
            const bool asym = shoulders.variant & SV_ASYMMETRIC;
            const bool winged = shoulders.variant & SV_WINGED;
            if (o.heavy) {
                const float size = (HEAVY_PAULDRON + outer * 2) * S.ph.shoulders;
                heavyPauldrons(S, shoulders.material, TRIM, {asym ? size * FITTED_SHOULDER : size, asym ? 0.0f : size}, winged);
                if (asym) lightPauldron(S, 1, shoulders.material, TRIM, (1.12f + outer) * S.ph.shoulders, 3);
                break;
            }
            const PauldronStyle style = pauldronStyle(shoulders.variant);
            const bool rounded = style == PauldronStyle::Rounded;
            const float baseOff = torso == Torso::FieldCoat && (top.variant & TV_SLEEVELESS) ? 0.0f : outer;
            const float size = ((rounded ? ROUNDED_PAULDRON : 1.08f) + baseOff) * S.ph.shoulders;
            const int lames = rounded ? ROUNDED_PAULDRON_LAMES : (style == PauldronStyle::Crested || style == PauldronStyle::Winged) ? CRESTED_PAULDRON_LAMES : 3;
            const int pMat = (rounded && torso == Torso::FieldCoat) ? tm : shoulders.material;
            lightPauldron(S, 0, pMat, TRIM, size, asym ? 4 : lames, style);
            if (!asym) lightPauldron(S, 1, pMat, TRIM, size, lames, style);
            break;
        }
        case Shoulders::Mantle: o.mantle(shoulders.material, outer + std::max(0.021f, LAYER_GAP), 0.004f); break;
        case Shoulders::Coils: aetherCoils(S, shoulders.material, TRIM, outer); break;
        default: break;
    }
    tag(EQ_SHOULDERS);

    const bool packModelled = pack.id && emitBackAsset(S, Back(pack.piece), pack.material, TRIM, LEATHER);
    switch (pack.id && !packModelled ? Back(pack.piece) : Back::None) {
        case Back::Boiler: o.boilerPack(pack.material, TRIM, a.weapon() == Weapon::Rifle); break;
        case Back::Satchel: o.satchel(pack.material, TRIM); break;
        case Back::Quiver: o.quiver(pack.material, TRIM, midriff); break;
        case Back::AetherPack: aetherPack(S, pack.material, TRIM); break;
        case Back::Thruster: steamThruster(S, pack.material, TRIM); break;
        default: break;
    }
    tag(EQ_BACKPACK);

    const int km = head.material;
    const SetHeadgear own = classSetHeadgear(a);
    const std::optional<RelicLook> relicHead = relicIn(a, EQ_HEAD);
    const bool relicModelled = relicHead && emitHeadArmourAsset(S, relicHeadName(a, *relicHead), {METAL, TRIM, LEATHER});
    const bool headModelled = relicModelled || (head.id && (own.asset ? emitHeadArmourAsset(S, own.asset, {own.material, TRIM, LEATHER}) : emitHeadwearAsset(S, Headwear(head.piece), km, TRIM, LEATHER)));
    if (own.ornament && !relicModelled) emitHeadArmourAsset(S, own.ornament, {CLOTH, TRIM, TRIM});
    const bool hatStandIn = headModelled && clipsHairUnderHat(head);
    const size_t hatFrom = S.layers.size();
    switch (head.id && (!headModelled || hatStandIn) ? Headwear(head.piece) : Headwear::None) {
        case Headwear::Goggles: o.goggles(GLOW, TRIM, km); break;
        case Headwear::TopHat: o.topHat(km, CLOTH2); break;
        case Headwear::Bowler: o.bowler(km, CLOTH2); break;
        case Headwear::FlatCap: o.flatCap(km); break;
        case Headwear::Hood: o.hood(km); break;
        case Headwear::Respirator: o.respirator(km, TRIM, LEATHER); break;
        case Headwear::IronHelm: o.ironHelm(km, TRIM); break;
        case Headwear::DomeHelm: greatHelm(S, km, TRIM, (head.variant & HV_CRESTED) != 0); break;
        case Headwear::WideHat: o.wideHat(km); break;
        case Headwear::GunnerHat: o.gunnerHat(km); break;
        case Headwear::Circlet: valkyrieCirclet(S, km, TRIM); break;
        case Headwear::PlagueMask: plagueMask(S, km, TRIM, LEATHER); break;
        default: break;
    }
    if (hatStandIn)
        for (size_t i = hatFrom; i < S.layers.size(); ++i) S.layers[i].proxy = true;
    if (S.faceMasked) o.faceMask(classSetOf(a.item(EQ_TOP)) == ClassSet::Koenigsgold ? TRIM : LEATHER);
    tag(EQ_HEAD);
    standIns.retire(S, o.shellRecs, o.rivetRecs);
    o.finishModelledArmour();  // after every cut: the plates are trimmed by their final layers
}

namespace {
/**
 * Holster socket of a weapon type: a virtual hand placed on the body surface (bind pose) that holds
 * the weapon while it is stowed. Adding a weapon type = one row.
 */
struct StowSocket {
    StowReach reach = StowReach::None;
    bool chest = false;  // socket bone: chest (else pelvis)
    float x = 0, y = 0;  // side (+ = left) and height relative to the bone; hip sockets use sign(x) for the side
    float out = 0;       // gap to the outermost layer (hip: sideways, back: backwards)
    float z = 0;         // hip sockets: forward offset
    Vec3 euler;          // virtual hand rotation (Z * Y * X); the weapon's grip runs along the hand's +Z
    float grip = 0.06f;  // hand joint above the grip (0 for forearm-mounted shields)
};
const StowSocket WEAPON_STOW[size_t(Weapon::Count)] = {
    {},
    {StowReach::Hip, false, 1.0f, -0.03f, 0.035f, 0.07f, {PI - 0.6f, 0.15f, 0}},                    // sabre: left hip, blade back-down
    {StowReach::LowBack, false, -0.11f, 0.08f, 0.035f, 0, {0, PI / 2, 0.15f}},                        // cleaver: lower back, edge down
    {StowReach::Back, true, -0.14f, -0.22f, 0.14f, 0, {-PI / 2, PI / 2, -0.6f}},                      // hammer: across the back, head up left, flat
    {StowReach::Back, true, -0.12f, -0.4f, 0.05f, 0, {-PI / 2, PI, -0.45f}},                          // lantern staff: diagonal, lantern over the left shoulder
    {StowReach::Back, true, 0.1f, -0.3f, 0.08f, 0, {-PI / 2, PI, 0.5f}},                             // rifle: slung diagonally, muzzle over the right shoulder, scope clear of the back
    {StowReach::Back, true, -0.2f, 0.3f, 0.03f, 0, {PI / 2, PI / 2, 0.5f}},
};
const StowSocket OFFHAND_STOW[size_t(Offhand::Count)] = {
    {},
    {StowReach::Back, true, 0.0f, 0.02f, 0.03f, 0, {0, PI / 2, 0}, 0.0f},                             // riot shield: on the back
    {StowReach::LowBack, false, 0.11f, 0.08f, 0.035f, 0, {0, -PI / 2, -0.15f}},                       // offhand cleaver: mirrored
    {StowReach::Back, true, 0.0f, 0.06f, 0.04f, 0, {0, PI / 2, 0}, 0.0f},                             // tower shield: on the back
};

/** Outermost surface x of all layers at the y/z of `p`, marching from x = side * 0.6 towards the body. */
float outerX(Sculptor& S, Vec3 p, float side) {
    S.outerZ(p, 1);  // finishes the layers
    for (float x = 0.6f * side; x * side > 0; x -= 0.002f * side) {
        const Vec3 q{x, p.y, p.z};
        for (const Layer& L : S.layers)
            if (q.x >= L.lo.x && q.x <= L.hi.x && q.y >= L.lo.y && q.y <= L.hi.y && q.z >= L.lo.z && q.z <= L.hi.z && L.eval(q, 0) < 0) return x;
    }
    return 0;
}

/** Gives the parts added since `first` their holster transform. */
void stow(Sculptor& S, size_t first, const StowSocket& k) {
    if (k.reach == StowReach::None) return;
    const int bone = k.chest ? S.r.chest : S.r.pelvis;
    const Vec3 b = S.B[size_t(bone)].transformPoint({0, 0, 0});
    Vec3 at{b.x + k.x, b.y + k.y, 0};
    if (k.reach == StowReach::Hip) {
        const float side = k.x >= 0 ? 1.0f : -1.0f;
        float x = outerX(S, {0, at.y, k.z}, side);
        if (x * side < 0.08f) x = side * 0.17f;  // no layer there (e.g. rigid chassis plates): typical hip width
        at = {x + side * k.out, at.y, k.z};
    } else {
        float z = S.outerZ(at, -1);
        if (z > b.z - 0.06f) z = b.z - 0.12f;  // no layer found behind the bone: typical torso depth
        at.z = z - k.out;
    }
    const Mat4 rot = Mat4::rotate(Quat::axisAngle({0, 0, 1}, k.euler.z)) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, k.euler.y)) *
                     Mat4::rotate(Quat::axisAngle({1, 0, 0}, k.euler.x));  // X first, then Y, then Z
    const Mat4 socket = S.B[size_t(bone)].inverse() * Mat4::translate(at) * rot * Mat4::translate({0, k.grip, 0});
    for (size_t i = first; i < S.rigid.size(); ++i) {
        S.rigid[i].stowBone = bone;
        S.rigid[i].stowLocal = socket * S.rigid[i].local;
        S.rigid[i].reach = k.reach;
    }
}
}  // namespace

namespace {
/** A weapon's parts welded for simplification: the static slot meshes and the steam-driven moving parts. */
struct WeldedChain {
    mm::hs::Soup nearest;
    std::vector<mm::hs::Soup> farther;
};
struct WeldedWeapon {
    std::array<WeldedChain, SLOT_COUNT> slot;
    std::vector<WeldedChain> moving;
    size_t triangles = 0;
};
WeldedChain weldChain(const mm::hs::Soup& nearest, const std::vector<mm::hs::Soup>& farther) {
    constexpr float WELD_ERROR = 0.0004f;
    WeldedChain chain{nearest, farther};
    mm::hs::simplify(chain.nearest, WELD_ERROR);
    for (mm::hs::Soup& soup : chain.farther) mm::hs::simplify(soup, WELD_ERROR);
    return chain;
}
WeldedWeapon weld(const ModelParts& m) {
    WeldedWeapon w;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        w.slot[size_t(s)] = weldChain(m[s], m.fartherLods[size_t(s)]);
        w.triangles += w.slot[size_t(s)].nearest.triangles();
    }
    for (const MovingPart& mp : m.moving) {
        w.moving.push_back(weldChain(mp.soup, mp.fartherLods));
        w.triangles += w.moving.back().nearest.triangles();
    }
    return w;
}
constexpr float WEAPON_CREASE_DEGREES = 24.0f;

bool authoredAt(const WeldedChain& chain, int lod) { return lod > 0 && size_t(lod - 1) < chain.farther.size(); }

const mm::hs::Soup& nearestAuthored(const WeldedChain& chain, int lod) {
    return lod == 0 || chain.farther.empty() ? chain.nearest : chain.farther[std::min(size_t(lod - 1), chain.farther.size() - 1)];
}

/** A weapon part at every LOD. Authored LODs (hand-made assets) are taken as they are; the rest get `share` of each
 * LOD's weapon budget, simplified from the nearest authored level: a part whose share is a few triangles is left out
 * (needles, small gears) while the large shapes keep the silhouette. */
std::array<mm::MeshData, CHARACTER_LODS> weaponLods(const WeldedChain& part, double share, const std::array<uint32_t, CHARACTER_LODS>& budget) {
    constexpr size_t MIN_PART_TRIANGLES = 12;
    constexpr float UNCAPPED_ERROR = 1.0f;
    std::array<mm::MeshData, CHARACTER_LODS> out;
    for (int lod = 0; lod < CHARACTER_LODS; ++lod) {
        if (authoredAt(part, lod)) {
            const mm::hs::Soup& soup = part.farther[size_t(lod - 1)];
            if (!soup.idx.empty()) out[size_t(lod)] = mm::hs::toMesh(soup, WEAPON_CREASE_DEGREES);
            continue;
        }
        const bool handMade = !part.farther.empty();
        size_t target = handMade && lod == 0 ? part.nearest.triangles() : size_t(share * double(budget[size_t(lod)]));
        if (target < MIN_PART_TRIANGLES) {
            if (lod > 0) continue;
            target = MIN_PART_TRIANGLES;
        }
        mm::hs::Soup soup = nearestAuthored(part, lod);
        if (soup.triangles() > target) mm::simplifyMesh(soup.p, soup.idx, UNCAPPED_ERROR, target);
        if (!soup.idx.empty()) out[size_t(lod)] = mm::hs::toMesh(soup, WEAPON_CREASE_DEGREES);
    }
    return out;
}
}  // namespace

namespace {
void layInPalm(Sculptor& S, size_t first, int side) {
    for (size_t i = first; i < S.rigid.size(); ++i) S.rigid[i].local = Mat4::translate(gripInPalm(side)) * S.rigid[i].local;
}

const ModelAsset* scabbardOf(const char* set) {
    static const std::string SCABBARD = "great_katana_scabbard.mmm";
    const auto cached = [](const std::string& path) {
        const auto& asset = cachedModelAsset(path);
        return asset ? &*asset : nullptr;
    };
    const ModelAsset* own = set ? cached("weapons/" + std::string(set) + "_" + SCABBARD) : nullptr;
    return own ? own : cached("weapons/" + SCABBARD);
}

void attachScabbard(Sculptor& S, size_t sword, const char* set) {
    const ModelAsset* scabbard = scabbardOf(set);
    if (!scabbard || S.rigid.size() == sword) return;
    const int bone = S.rigid[sword].stowBone;
    const Mat4 socket = S.rigid[sword].stowLocal;
    for (const ModelAssetPart& part : scabbard->parts) {
        std::array<mm::MeshData, CHARACTER_LODS> lods;
        for (size_t lod = 0; lod < std::min(lods.size(), part.lods.size()); ++lod)
            if (!part.lods[lod].idx.empty()) lods[lod] = mm::hs::toMesh(part.lods[lod], WEAPON_CREASE_DEGREES);
        S.attach(bone, std::move(lods), socket, part.slot);
    }
}
}  // namespace

void attachWeapons(Sculptor& S) {
    const HumanoidRig& r = S.r;
    const int rh = r.hand[1], lh = r.hand[0];
    const std::optional<ClassSet> worn = classSetOf(S.look.item(EQ_TOP));
    const char* relic = relicWeaponPrefix(S.look);
    const char* set = relic ? relic : worn ? classSetAssetPrefix(*worn) : nullptr;
    const ModelParts mainHand = modelWeapon(S.look.weapon(), set);
    const Offhand off = S.look.offhand();
    const ModelParts offHand = modelOffhand(off, set);
    const WeldedWeapon weldedMain = weld(mainHand), weldedOff = weld(offHand);
    const double total = double(std::max<size_t>(1, weldedMain.triangles + weldedOff.triangles));
    auto share = [&](const WeldedChain& chain) { return double(chain.nearest.triangles()) / total; };
    auto attachModel = [&](int bone, const ModelParts& m, const WeldedWeapon& w, uint8_t hand) {
        const size_t first = S.rigid.size();
        for (int s = 0; s < SLOT_COUNT; ++s) {
            if (w.slot[size_t(s)].nearest.idx.empty()) continue;
            S.attach(bone, weaponLods(w.slot[size_t(s)], share(w.slot[size_t(s)]), S.weaponTriangles), Mat4{}, s);
            S.rigid.back().hand = hand;
        }
        for (size_t k = 0; k < m.moving.size(); ++k) {
            const MovingPart& mp = m.moving[k];
            if (w.moving[k].nearest.idx.empty()) continue;
            S.attach(bone, weaponLods(w.moving[k], share(w.moving[k]), S.weaponTriangles), Mat4{}, mp.slot);
            RigidPart& p = S.rigid.back();
            p.hand = hand, p.motion = uint8_t(mp.motion), p.pivot = mp.pivot, p.axis = mp.axis, p.amount = mp.amount;
        }
        if (S.rigid.size() > first)
            for (const VentSpec& v : m.vents) S.vents.push_back({int(first), v.pos, v.dir, v.size});
    };
    size_t first = S.rigid.size();
    attachModel(rh, mainHand, weldedMain, 1);
    if (size_t(S.look.weapon()) < std::size(WEAPON_STOW)) stow(S, first, WEAPON_STOW[size_t(S.look.weapon())]);
    if (S.look.weapon() != Weapon::Rifle) layInPalm(S, first, 1);
    if (S.look.weapon() == Weapon::GreatKatana) attachScabbard(S, first, set);
    first = S.rigid.size();
    attachModel(off == Offhand::Cleaver ? lh : r.foreArm[0], offHand, weldedOff, 2);
    if (size_t(off) < std::size(OFFHAND_STOW)) stow(S, first, OFFHAND_STOW[size_t(off)]);
    if (off == Offhand::Cleaver) layInPalm(S, first, 0);
    const auto attachOrnament = [&](EquipSlot slot, uint8_t hand, const char* piece, int embellishment) {
        const std::optional<RelicLook> shown = relicIn(S.look, slot);
        if (!shown || shown->embellishment < embellishment) return;
        const ModelParts ornament = modelRelicOrnament(embellishment == 0 ? relicOrnamentName(*shown) : std::string(relicCollectionName(shown->collection)) + "_" + piece);
        attachModel(r.chest, ornament, weld(ornament), hand);
    };
    if (S.look.item(EQ_BACKPACK) == ITEM_NONE) attachOrnament(EQ_SHOULDERS, RELIC_ORNAMENT_HAND, "ornament", 0);
    attachOrnament(EQ_SHOULDERS, RELIC_ORNAMENT_HAND, "finials", 1);
    attachOrnament(EQ_TOP, RELIC_MEDAL_HAND, "medal", 2);
}

}  // namespace game::sculpt
