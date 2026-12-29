#pragma once
// Internal to the character generator: signed distance shapes, layers and the sculptor that
// turns an Appearance into layered SDF surfaces (see characters.cpp for meshing).
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/math.hpp"
#include "engine/render/hardsurface.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/garment_asset.hpp"
#include "game/content/model_asset.hpp"
#include "game/content/humanbeard.hpp"
#include "game/content/humanbody.hpp"
#include "game/sim/character.hpp"

namespace game::sculpt {
using mm::Mat4;
using mm::Quat;
using mm::Vec3;

inline float smin(float a, float b, float k) {
    if (k <= 0) return std::min(a, b);
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }
/** Trilinear value noise in [-1, 1]. */
float vnoise(Vec3 p, uint32_t seed);
float roundCone(Vec3 p, Vec3 a, Vec3 b, float r1, float r2);

/** Body regions: outfits wrap and expose the anatomy by region. */
enum Region : uint8_t { R_HEAD, R_NECK, R_TORSO, R_HIPS, R_UPPERARM, R_FOREARM, R_HAND, R_THIGH, R_SHIN, R_FOOT, R_NONE };
constexpr uint32_t bit(Region r) { return 1u << r; }
constexpr uint32_t ARMS = bit(R_UPPERARM) | bit(R_FOREARM) | bit(R_HAND);
constexpr uint32_t LEGS = bit(R_THIGH) | bit(R_SHIN) | bit(R_FOOT);

/**
 * A lofted surface around an axis: radius per (ring along the axis, angle around it). Built by sampling another
 * surface (Sculptor::makeLoft) and then made garment-like: every ring convex (fabric and plate bridge the cleavage,
 * the spine furrow and the abs), the radius may only shrink slowly going down the axis (cloth falls from the
 * widest point instead of following the waist in), optionally also going up (stiff plate), plus a stand-off.
 * Angle 0 points along `az` (the front for torso lofts), +90 degrees along `ax`.
 */
struct Loft {
    Vec3 o;                                      // axis origin (t = 0)
    Vec3 ax{1, 0, 0}, ay{0, 1, 0}, az{0, 0, 1};  // ay = axis
    float t0 = 0, t1 = 1;                        // axis range of the rings
    int nt = 2, na = 64;
    std::vector<float> r;                        // nt * na radii
    /** Catmull-Rom interpolated (t clamped, angle wrapped), optionally with the derivatives along t and angle. */
    float radius(float t, float a, float* drdt = nullptr, float* drda = nullptr) const;
    float dist(Vec3 p) const;                    // approximate signed distance (flat caps at t0, t1)
    /** Surface point at axis parameter t, angle a, pushed out by `out`. */
    Vec3 point(float t, float a, float out = 0) const;
    Vec3 dir(float a) const { return ax * std::sin(a) + az * std::cos(a); }
    float maxRadius() const;
};

/** How makeLoft turns a sampled surface into a garment or plate. */
struct LoftStyle {
    float offset = 0;      // stand-off over the sampled surface
    bool convex = true;    // convex hull per ring
    float hullArc = 4;     // ... applied within this angle of the front only (radians; > pi = all round)
    float drop = 1e9f;     // max inward slope going down the axis (radius per axis metre)
    float rise = 1e9f;     // max inward slope going up the axis (plates: stiff both ways)
    int smooth = 1;        // blur passes (never below the sampled surface)
    float rmax = 0.5f;     // rays march at most this far out
    // plate forms, added after the offset
    float ridge = 0, ridgeW = 0.3f;    // crease along angle 0 (height, half width in radians)
    float flare0 = 0, flare1 = 0;      // flared rim at t0 / t1 (extra radius)
    float flareLen = 0.03f;            // ... fading out over this much axis
    float fade0 = 1e9f, fade1 = 1e9f;  // from axis t = fade0 to fade1 the loft returns to the sampled surface
};

struct Shape {
    enum Kind : uint8_t { Ellipsoid, Cone, Box, Plane, Cylinder, Field, LoftK };
    /** Hollow: keeps only the outer `shellT` of everything before it (a coat that can open: cuts after it show
     * what is inside instead of a solid wall). */
    enum Op : uint8_t { Add, Sub, Clip, Hollow };
    Kind kind = Ellipsoid;
    Op op = Add;
    Vec3 c, b;                                   // centre / cone start, cone end
    Vec3 ax{1, 0, 0}, ay{0, 1, 0}, az{0, 0, 1};  // local frame (plane normal = ay)
    Vec3 r{0.1f, 0.1f, 0.1f};                    // radii, box half extents; cone: r.x start, r.y end; cylinder: r.x; field: r.x inflation
    const BodyField* field = nullptr;            // Field: the skin of the bones in `boneMask`
    const FacialHairGrowth* growth = nullptr;
    const Loft* loft = nullptr;                  // LoftK (r.x: inflation)
    uint32_t boneMask = 0;
    float round = 0, shellT = 0, k = 0, noiseAmp = 0, noiseFreq = 1;
    uint32_t seed = 0;
    int bone = 0, bone2 = -1;
    float w2 = 0;
    bool isRigid = false;
    bool inProxy = true;
    Region region = R_NONE;
    int side = -1;
    Vec3 lo, hi;

    float dist(Vec3 p) const;
    void finish();
    float boxDist(Vec3 p) const {
        const Vec3 d{std::max({lo.x - p.x, 0.0f, p.x - hi.x}), std::max({lo.y - p.y, 0.0f, p.y - hi.y}), std::max({lo.z - p.z, 0.0f, p.z - hi.z})};
        return length(d);
    }
    Shape& sub() { op = Sub; return *this; }
    Shape& clip() { op = Clip; return *this; }
    Shape& shell(float t) { shellT = t; return *this; }
    Shape& noisy(float amp, float freq, uint32_t s) { noiseAmp = amp; noiseFreq = freq; seed = s; return *this; }
    Shape& rigid(int b0, int b1 = -1, float w = 0) { isRigid = true; bone = b0; bone2 = b1; w2 = w; return *this; }
    Shape& smooth(float kk) { k = kk; return *this; }
    Shape& nearOnly() { inProxy = false; return *this; }
};

struct HairFlow {
    bool on = false;
    Vec3 origin, axis{0, -1, 0}, seam{0, 0, 1};
    void uv(Vec3 p, float& u, float& v) const;
};
constexpr int HAIR_TILES_AROUND = 12;
constexpr float HAIR_TILE_LENGTH = 0.05f;

/** One polygonised surface (several layers can share a material slot). */
struct Layer {
    int slot = SKIN;
    float cell = 0.01f;
    bool proxy = false;  // not meshed: only shapes the field for occlusion and hidden-surface tests
    bool hard = false;   // smooth hard-surface plate: simplified more coarsely
    /** What the layer belongs to: an EquipSlot, or -1 (body, hair, prostheses). */
    int8_t equip = -1;
    HairFlow flow;
    std::vector<Shape> shapes;
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    float eval(Vec3 p, float inflate) const;
    void finish();
};

/**
 * Equipment layering (inside -> out). Every piece wraps the body field with an offset; a piece that goes over
 * another sits at least LAYER_GAP further out where they overlap, so the inner surface is buried deep enough for
 * the hidden-surface test (characters.cpp drops triangles more than 4 mm inside another layer) and never z-fights:
 *   skin (SKIN_CLEARANCE) < Hose < Schuhe (Hose tucked in) < Oberteil (over the waistband)
 *   < Schultern (over the top) < Rucksack (outermost, placed on the outer surface); Kopf sits on the head.
 * Greaves plates are the one exception: they strap over the boot shafts.
 */
constexpr float LAYER_GAP = 0.0045f;
constexpr float SKIN_CLEARANCE = 0.002f;

/** Body proportions derived from the sliders. */
struct Physique {
    float fem = 0;      // 0 masculine .. 1 feminine
    float bulk = 0;     // muscle, -1..1
    float fat = 0;      // -1..1
    float gaunt = 0;    // hollow cheeks, thin limbs (age, starvation)
    float shoulders = 1, chest = 0, waist = 1, hips = 1, arms = 1, legs = 1, neck = 1;
    static Physique of(const Appearance& a);
};

/** Head-local feature placement derived from the face sliders (human layout). */
struct Face {
    Vec3 eye{0.032f, 0.1f, 0.078f};  // right eyeball centre (x mirrored)
    float eyeR = 0.0125f, eyeTilt = 0.1f, lidOpen = 0.0046f;
    static Face of(const Appearance& a, const Physique& ph);
};

constexpr float NO_HEADWEAR_RIM = 1.0f;

class Sculptor {
public:
    explicit Sculptor(const Appearance& a);

    const HumanoidRig& r = humanoidRig();
    /** MakeHuman body (humans, when the asset is available): replaces the SDF skin, eyes and lashes. */
    std::optional<HumanBody> mh;
    std::vector<Mat4> B;  // bone world matrices of the bind pose (fitted to `mh` for MakeHuman bodies)
    Appearance look;
    Physique ph;
    Face face;
    float headScale = 1;
    bool mechArm[2] = {false, false}, mechLeg[2] = {false, false};  // [0] left, [1] right
    std::vector<Shape> body;  // anatomy: skin weights + outfit wraps
    std::vector<Layer> layers;
    std::vector<RigidPart> rigid;  // separate meshes (weapons, whiskers)
    std::vector<WeaponVent> vents;  // steam vents of the weapons (rigid part index)
    /** Hand-modelled armour in bind-pose coordinates, bound fully to `bone`: buildCharacter simplifies it per LOD and
     * merges it into the slot meshes (so it gets LODs and costs no extra draw instances). */
    struct Modelled {
        int bone, slot;
        mm::hs::Soup soup;
        float crease = ARMOUR_CREASE;
        int8_t equip = -1;
        int bone2 = -1;
        float w2a = 0, w2b = 0;
        mm::Vec3 ga{}, gb{};
        /** Authored farther LODs of a hand-made piece (LOD 1, 2, ...): used as they are, like its unsimplified LOD 0. */
        std::vector<mm::hs::Soup> fartherLods;
        bool handMade() const { return !fartherLods.empty(); }
    };
    /** The head comes from assets/models/heads (carved_head.hpp); its anatomy stays as an invisible proxy. */
    bool carvedHead = false;
    /** Tail, claws or plates come from assets/models/bodies (carved_body.hpp). */
    bool carvedBody = false;
    /** Head-local height above which headwear covers the hair (negative: all of it) and how that edge tilts with depth. */
    float headwearRim = NO_HEADWEAR_RIM, headwearRimTilt = 0;
    bool faceMasked = false;
    bool openHood = false;
    static constexpr float ARMOUR_CREASE = 54.0f;
    std::vector<Modelled> modelled;
    std::array<const GarmentAsset*, EQ_COUNT> garments{};
    std::deque<Loft> lofts;        // owned here: shapes point at them (stable addresses)
    std::optional<FacialHairGrowth> facialHairGrowth;
    uint32_t seed = 1;
    float clothOffset = 0;  // extra inflation for garments over automaton plating
    std::vector<Shape> lips;  // upper and lower lip (tinted LIPS layer)
    /** Volumes an outer garment must enclose (the trousers' loose seat/thigh shapes while the Oberteil is built):
     * wrapCentre() over the hips adds them offset by max(LAYER_GAP, inflate - coverInflate), so baggy trousers
     * never poke through the top. */
    std::vector<Shape> cover;
    float coverInflate = 0;

    static size_t I(int i) { return size_t(i); }
    static float SX(int side) { return side == 0 ? 1.0f : -1.0f; }
    Vec3 P(int bone, Vec3 l) const;  // bone-local point -> bind pose (head: scaled by headScale, or fitted to `mh`)
    Vec3 D(int bone, Vec3 d) const { return normalize(B[I(bone)].transformDir(d)); }
    float hs(int bone) const { return bone == r.head ? headScale : 1.0f; }
    bool human() const { return hasHumanBody(look.species); }
    bool rat() const { return look.species == Species::Ratfolk; }
    bool automaton() const { return look.species == Species::Automaton; }

    // ---- shape factories (positions and sizes in the bone's bind-pose frame)
    Shape frame(int bone, Vec3 euler) const;
    Shape ell(int bone, Vec3 c, Vec3 radii, float k = 0, Vec3 euler = {}) const;
    Shape cone(int boneA, Vec3 a, int boneB, Vec3 b, float r1, float r2, float k = 0) const;
    Shape box(int bone, Vec3 c, Vec3 half, float round, float k = 0, Vec3 euler = {}) const;
    /** Removes everything on the side the (bone-local) normal points to. */
    Shape cut(int bone, Vec3 point, Vec3 normal, float k = 0) const;
    /** Op Hollow: the layer so far becomes a skin of thickness `t` (add it before the openings and the hem cut). */
    static Shape hollow(float t) {
        Shape s;
        s.op = Shape::Hollow, s.shellT = t;
        return s;
    }
    /** Rigid capsule along a bone-local segment (cylinders, pipes, pistons). */
    Shape rod(int bone, Vec3 a, Vec3 b, float radius, float k = 0) const { return cone(bone, a, bone, b, radius, radius, k).rigid(bone); }
    /** Rigid flat-capped cylinder along a bone-local segment, edges rounded by `round` (canisters, lenses, stacks). */
    Shape cyl(int bone, Vec3 a, Vec3 b, float radius, float round = 0.001f, float k = 0) const;

    // ---- anatomy and layers
    void anat(Shape s, Region reg, int side = -1);
    int layer(int slot, float cell);
    Shape& add(int l, const Shape& s);
    /** Bones whose skin belongs to `regions` (side >= 0: limbs of that side; -1: all; -2: centre only). */
    uint32_t boneMask(uint32_t regions, int side) const;
    /** Copies the anatomy of `regions` (one side, or all with side -1) into a layer, offset outwards
     * (MakeHuman bodies: their skin field instead). */
    void wrap(int l, uint32_t regions, float inflate, int side = -1, float extraK = 0);
    void wrapCentre(int l, uint32_t regions, float inflate, float extraK = 0);
    /** Samples the current surface of layer `l` (shapes so far) into a loft around the axis `o` + t * `axis`
     * (t over the layer's extent within [t0, t1]), shaped by `style`. `front` = angle 0 direction. */
    const Loft& makeLoft(int l, Vec3 o, Vec3 axis, Vec3 front, float t0, float t1, const LoftStyle& style, int angles = 64);
    /** Loft shape (r.x = inflation over the loft). */
    Shape loftShape(const Loft& lf, float inflate = 0, int bone = 0) const;
    /** Replaces the shapes of layer `l` added so far by a vertical loft of their surface (torso garments): cloth
     * that bridges hollows and falls from the bust and the seat instead of shrink-wrapping the skin. */
    const Loft& drapeTorso(int l, const LoftStyle& style);
    /** Vertical loft of the centre anatomy of `regions` inflated by `inflate`, between the heights y0 < y1 (bind
     * pose world y), around an axis through the middle of the section (plates over the torso and hips). */
    const Loft& torsoLoft(uint32_t regions, float inflate, float y0, float y1, const LoftStyle& style);
    /** Loft of one limb's anatomy along `bone` (its -Y runs down the limb) between bone-local heights y0 > y1;
     * angle 0 = the bone's +Z (the front in the bind pose). */
    /** Vertical loft around the surface of layer `l` between the heights y0 < y1 (belts over a garment). */
    const Loft& layerLoft(int l, float y0, float y1, const LoftStyle& style);
    const Loft& limbLoft(uint32_t regions, int side, int bone, float y0, float y1, float inflate, const LoftStyle& style);
    /** Front surface z (bind pose) of a layer at the height of `p`, by marching along -Z. */
    float frontZ(int l, Vec3 p);
    /** Outermost surface z of all layers so far at the x/y of `p`, marching from z = dir * 0.6 towards the body. */
    float outerZ(Vec3 p, float dir);
    /** Rigid mesh attached to a bone (local transform in the bone frame). */
    void attach(int bone, std::array<mm::MeshData, CHARACTER_LODS> lods, const Mat4& local, int slot) {
        RigidPart p;
        p.bone = bone, p.lods = std::move(lods), p.local = local, p.slot = slot;
        rigid.push_back(std::move(p));
    }
    /** A small rigid detail (whiskers): drawn at the near LODs only. */
    void attach(int bone, mm::MeshData mesh, const Mat4& local, int slot) {
        std::array<mm::MeshData, CHARACTER_LODS> lods;
        lods[1] = mesh;
        lods[0] = std::move(mesh);
        attach(bone, std::move(lods), local, slot);
    }
    /** Triangles the hand-held weapons may use at each LOD (CharacterLodPolicy::weaponTriangles). */
    std::array<uint32_t, CHARACTER_LODS> weaponTriangles{84000, 6000, 1215};

    // ---- species bodies (sculpt_body.cpp)
    void buildBody();      // anatomy for every species (automatons use it as proxy for clothes and weights)
    void humanHead();
    void ratHead();
    void skin();           // visible skin/fur layers incl. head, eyes, species extras
    /** Brows, lashes / eyeliner and lip tint over the finished head surface. */
    void faceDetails(int headLayer);
    /** Point on the head surface (head-local), searching inwards from `p + dir * 0.03`; `onLayer` = layer to hit. */
    Vec3 headSurface(int onLayer, Vec3 p, Vec3 dir);
    void automatonChassis();
    void automatonHead();
    void ratFaceDetails();
    void prosthetics();
    /** Zusatzglied: spine mount plus claw arm, steam tail or manipulator (rigid, weights blended for sway). */
    void extraLimb(int model);
    void mechArmPart(int side, int model, bool fullArm);
    void mechLegPart(int side, int model, bool fullLeg);
    /** Mechanical fist around a grip along the hand's +Z (prosthetics and automatons). */
    void mechHand(int side, int slot, float size);
};

/** Heavy plate of the Bollwerk (armour_heavy.cpp), modelled into Sculptor::modelled. */
/** Left and right pauldron sizes (0 = none on that side). */
void heavyPauldrons(Sculptor& S, int slot, int trimSlot, std::array<float, 2> sizes, bool winged = false);
void heavyArms(Sculptor& S, int slot, int trimSlot, float inflate);
void greatHelm(Sculptor& S, int slot, int trimSlot, bool crested = false);
void valkyrieCirclet(Sculptor& S, int slot, int trimSlot);
void plagueMask(Sculptor& S, int slot, int trimSlot, int strapSlot);
void aetherCoils(Sculptor& S, int slot, int trimSlot, float outer);
void aetherPack(Sculptor& S, int slot, int trimSlot);
void steamThruster(Sculptor& S, int slot, int trimSlot);
void plateBelt(Sculptor& S, const Loft& lf, float t, float out, int bone, int beltSlot, int trimSlot);
void heavyChest(Sculptor& S, const Loft& lf, float yc, float out, const Loft& pl, float pBot, float pOut, int chest, int spine, int slot, int trimSlot);

/**
 * A hand-modelled armour piece (assets/models/armour/<name>.mmm, authored in the bone's local frame for the left side)
 * bound to `bone`, mirrored for side 1 and scaled about the joint; material roles resolve to `roles`. False when the
 * asset is missing, so the caller builds its code placeholder instead.
 */
bool emitArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, float scale);
bool emitHeadArmourAsset(Sculptor& S, const std::string& name, const MaterialRoles& roles, float scale = 1.0f);
bool emitHairAsset(Sculptor& S, const std::string& name, float maxY = 1e9f, bool dualBoneTail = false);
bool emitHeadwearAsset(Sculptor& S, Headwear head, int material, int trimSlot, int strapSlot);
bool emitBackAsset(Sculptor& S, Back back, int material, int trimSlot, int strapSlot);
bool emitFittedArmourAsset(Sculptor& S, const std::string& name, int bone, const MaterialRoles& roles,
                           const std::function<mm::Vec3(mm::Vec3)>& ontoBody);
bool emitLoftArmourAsset(Sculptor& S, const std::string& name, int bone, const MaterialRoles& roles, const Loft& loft, float axisOrigin, float nominalRadius,
                         float lift);

constexpr float NOMINAL_LIMB_RADIUS = 0.05f;
constexpr float HEAVY_BREASTPLATE_TOP = 0.10f;

/** Moves a point authored around the nominal limb onto `limb`: same axis position and angle, same height above the
 * surface (the nominal cylinder of NOMINAL_LIMB_RADIUS there, the limb's real radius here). */
Vec3 wrapAroundLimb(const Loft& limb, Vec3 nominal);

/**
 * A hand-modelled piece that wraps a limb (knee cop, bracer), authored around a cylinder of NOMINAL_LIMB_RADIUS on the
 * bone's Y axis and moved onto the limb's real surface (`limb`, from Sculptor::limbLoft) with wrapAroundLimb, so the
 * piece hugs thin and heavy bodies alike.
 */
bool emitFootArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles);
bool emitWrappedArmourAsset(Sculptor& S, const std::string& name, int bone, int side, const MaterialRoles& roles, const Loft& limb);

/** Light modelled armour of the Klinge, Schuetze and Feldscherin (armour_light.cpp), into Sculptor::modelled. */
enum class PauldronStyle { Spiked, Rounded, Crested, Winged };
void lightPauldron(Sculptor& S, int side, int slot, int trimSlot, float size, int lames, PauldronStyle style = PauldronStyle::Spiked);
void lamedBracers(Sculptor& S, int slot, int trimSlot, int strapSlot, float inflate, int lames);
/** Over sleeves that end at forearm-local y `end`, with Outfit::sleeves' `bell`. */
void brassCuffs(Sculptor& S, int slot, float inflate, float end, float bell);
void kneeCops(Sculptor& S, int slot, int trimSlot, float over, bool gear);
void shinLames(Sculptor& S, int slot, int trimSlot, int strapSlot, float over);
/** Buckled straps from the shoulders across the chest (and down the back): one diagonal, or crossed with a ring. */
void chestStraps(Sculptor& S, int strapSlot, int trimSlot, bool cross, float lift = 0);


/** Lamed tassets hanging from the belt over the front and outside of each thigh (armour_hips.cpp). */
struct TassetSpec {
    int lames = 3;
    float top = -0.02f;              // pelvis-local height of the top edge (just under the belt)
    float len = 0.19f;               // down the thigh
    float a0 = -0.3f, a1 = 1.45f;    // angular extent round the thigh (0 = front, > 0 = outside)
    float stand = 0.003f, step = 0.004f, flare = 0.006f, bow = 0.003f;  // stand-off, per lame, lower edge, across
    int firstSlot = LEATHER, slot = METAL, trimSlot = TRIM, strapSlot = LEATHER;  // the top lame may be leather
    bool edgeTrim = false;           // brass bars along the lames' visible edges
    bool hangers = true;             // buckled straps from the belt
};
void tassets(Sculptor& S, const TassetSpec& t);
/** Two buckled straps round each thigh over trousers of inflate `over`; a pouch on the sides in `pouchSides`. */
void thighRig(Sculptor& S, int strapSlot, int trimSlot, int pouchSlot, float over, unsigned pouchSides);
constexpr float THIGH_GUARD_TOP = 0.2f;
void thighGuards(Sculptor& S, int slot, int trimSlot, int strapSlot, float over);
/** The Klinge's cuirass over the jerkin: pectoral plates, belly lames, a gauge on the sternum; a back plate with a
 * spine bar and lames, buckled flank straps (strapSlot) joining the halves. `neckline`: the pectoral plates leave
 * the jerkin's V neckline free and the gauge sits lower. */
void leatherCuirass(Sculptor& S, int slot, int trimSlot, int glowSlot, int strapSlot, bool neckline = false);
/** The Bollwerk's gorget: four shingled steel lames from the breastplate's shoulder line up under the great helm,
 * fitted round whatever the probe finds (breastplate, collar, neck), brass-edged and riveted. */
void heavyGorget(Sculptor& S, int slot, int trimSlot);
/** The Bollwerk's greaves in detail: rivet rows, a knee lame, gear bosses on the knee cops, greave rims and keels
 * (`covered`: legs that are not prosthetic). */
void heavyLegs(Sculptor& S, int slot, int trimSlot, bool covered[2]);
/** Patch pockets with a flap (flapSlot) and a brass button on the hips of a long coat. */
void coatPockets(Sculptor& S, int slot, int flapSlot, int trimSlot);
void drapedCoattails(Sculptor& S, int slot, int trimSlot);
void coatCollar(Sculptor& S, int slot, int trimSlot);
void beltPouches(Sculptor& S, int slot, int trimSlot, int glowSlot, bool vials, bool holsters = false);

/** Modelled boot detail (armour_gear.cpp) over the sculpted boots, shaft top at shin-local y `top`. */
struct BootDetail {
    float top = -0.16f;
    int straps = 0;          // buckled straps up the shaft
    bool ankleStrap = false; // one more round the ankle
    bool cuff = false;       // turned cuff at the top of the shaft
    bool toeCap = false;     // riveted plate over the toe box
    bool sabaton = false;    // plated instep
    bool shinPlate = false;  // keeled plate down the front of the shaft (straps ride over it)
};
/** Sole, welt and the BootDetail parts on both feet; `covered[s]` = that leg wears the boot (no prosthesis). */
void bootDetail(Sculptor& S, const bool covered[2], int slot, int strapSlot, int trimSlot, int plateSlot, const BootDetail& d);

/** Hair and the equipped items in layer order (sculpt_outfit.cpp); tags each item's layers with its slot. */
void dressOutfit(Sculptor& S);
void attachWeapons(Sculptor& S);
/** The whole sculpting sequence of buildCharacter (body, chassis, outfit, prostheses, weapons),
 * every layer finished; tests use it to inspect the layers without meshing. */
void sculptCharacter(Sculptor& S);

}  // namespace game::sculpt
