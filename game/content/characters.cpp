#include "game/content/characters.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

#include "engine/render/isosurface.hpp"
#include "engine/render/simplify.hpp"
#include "game/content/meshes.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {

// ------------------------------------------------------------------ SDF toolkit

float smin(float a, float b, float k) {
    if (k <= 0) return std::min(a, b);
    const float h = std::max(k - std::abs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}
float smax(float a, float b, float k) { return -smin(-a, -b, k); }

uint32_t hashi(int x, int y, int z, uint32_t s) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ (s + 1) * 0x9e3779b9u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

/** Trilinear value noise in [-1, 1]. */
float vnoise(Vec3 p, uint32_t seed) {
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const int ix = int(fx), iy = int(fy), iz = int(fz);
    auto fade = [](float t) { return t * t * (3 - 2 * t); };
    const float tx = fade(p.x - fx), ty = fade(p.y - fy), tz = fade(p.z - fz);
    auto v = [&](int dx, int dy, int dz) { return float(hashi(ix + dx, iy + dy, iz + dz, seed) & 0xffff) / 32767.5f - 1.0f; };
    auto l = [](float a, float b, float t) { return a + (b - a) * t; };
    return l(l(l(v(0, 0, 0), v(1, 0, 0), tx), l(v(0, 1, 0), v(1, 1, 0), tx), ty),
             l(l(v(0, 0, 1), v(1, 0, 1), tx), l(v(0, 1, 1), v(1, 1, 1), tx), ty), tz);
}

float roundCone(Vec3 p, Vec3 a, Vec3 b, float r1, float r2) {
    const Vec3 ba = b - a;
    const float l2 = dot(ba, ba);
    if (l2 < 1e-10f) return length(p - a) - std::max(r1, r2);
    const float rr = r1 - r2, a2 = l2 - rr * rr, il2 = 1.0f / l2;
    const Vec3 pa = p - a;
    const float y = dot(pa, ba), z = y - l2;
    const Vec3 xv = pa * l2 - ba * y;
    const float x2 = dot(xv, xv), y2 = y * y * l2, z2 = z * z * l2;
    auto sgn = [](float v) { return v > 0 ? 1.0f : v < 0 ? -1.0f : 0.0f; };
    const float k = sgn(rr) * rr * rr * x2;
    if (sgn(z) * a2 * z2 > k) return std::sqrt(x2 + z2) * il2 - r2;
    if (sgn(y) * a2 * y2 < k) return std::sqrt(x2 + y2) * il2 - r1;
    return (std::sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

/** Body regions: outfits wrap and expose the anatomy by region. */
enum Region : uint8_t { R_HEAD, R_NECK, R_TORSO, R_HIPS, R_UPPERARM, R_FOREARM, R_HAND, R_THIGH, R_SHIN, R_FOOT, R_NONE };
constexpr uint32_t bit(Region r) { return 1u << r; }
constexpr uint32_t ARMS = bit(R_UPPERARM) | bit(R_FOREARM) | bit(R_HAND);
constexpr uint32_t LEGS = bit(R_THIGH) | bit(R_SHIN) | bit(R_FOOT);

struct Shape {
    enum Kind : uint8_t { Ellipsoid, Cone, Box, Plane };
    enum Op : uint8_t { Add, Sub, Clip };
    Kind kind = Ellipsoid;
    Op op = Add;
    Vec3 c, b;                                   // centre / cone start, cone end
    Vec3 ax{1, 0, 0}, ay{0, 1, 0}, az{0, 0, 1};  // local frame (plane normal = ay)
    Vec3 r{0.1f, 0.1f, 0.1f};                    // radii, box half extents; cone: r.x start, r.y end
    float round = 0, shellT = 0, k = 0, noiseAmp = 0, noiseFreq = 1;
    uint32_t seed = 0;
    int bone = 0, bone2 = -1;
    float w2 = 0;
    bool isRigid = false;
    Region region = R_NONE;
    int side = -1;
    Vec3 lo, hi;

    float dist(Vec3 p) const {
        const Vec3 d = p - c;
        const Vec3 q{dot(d, ax), dot(d, ay), dot(d, az)};
        float v = 0;
        switch (kind) {
            case Ellipsoid: {
                const Vec3 k0v{q.x / r.x, q.y / r.y, q.z / r.z}, k1v{q.x / (r.x * r.x), q.y / (r.y * r.y), q.z / (r.z * r.z)};
                const float k0 = length(k0v), k1 = length(k1v);
                v = k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -std::min({r.x, r.y, r.z});
                break;
            }
            case Cone: v = roundCone(p, c, b, r.x, r.y); break;
            case Box: {
                const Vec3 e{std::abs(q.x) - (r.x - round), std::abs(q.y) - (r.y - round), std::abs(q.z) - (r.z - round)};
                const Vec3 m{std::max(e.x, 0.0f), std::max(e.y, 0.0f), std::max(e.z, 0.0f)};
                v = length(m) + std::min(std::max(e.x, std::max(e.y, e.z)), 0.0f) - round;
                break;
            }
            case Plane: v = q.y; break;
        }
        if (shellT > 0) v = std::abs(v) - shellT;
        if (noiseAmp > 0) v += noiseAmp * vnoise(p * noiseFreq, seed);
        return v;
    }
    void finish() {
        float e = 0;
        switch (kind) {
            case Ellipsoid: e = std::max({r.x, r.y, r.z}); lo = c - Vec3{e, e, e}; hi = c + Vec3{e, e, e}; break;
            case Cone: {
                e = std::max(r.x, r.y);
                lo = Vec3{std::min(c.x, b.x), std::min(c.y, b.y), std::min(c.z, b.z)} - Vec3{e, e, e};
                hi = Vec3{std::max(c.x, b.x), std::max(c.y, b.y), std::max(c.z, b.z)} + Vec3{e, e, e};
                break;
            }
            case Box: {
                const Vec3 x{std::abs(ax.x), std::abs(ax.y), std::abs(ax.z)}, y{std::abs(ay.x), std::abs(ay.y), std::abs(ay.z)},
                    z{std::abs(az.x), std::abs(az.y), std::abs(az.z)};
                const Vec3 h = x * r.x + y * r.y + z * r.z;
                lo = c - h;
                hi = c + h;
                break;
            }
            case Plane: lo = {-1e9f, -1e9f, -1e9f}; hi = {1e9f, 1e9f, 1e9f}; break;
        }
        const float m = k + shellT + noiseAmp;
        lo -= Vec3{m, m, m};
        hi += Vec3{m, m, m};
    }
    float boxDist(Vec3 p) const {
        const Vec3 d{std::max({lo.x - p.x, 0.0f, p.x - hi.x}), std::max({lo.y - p.y, 0.0f, p.y - hi.y}), std::max({lo.z - p.z, 0.0f, p.z - hi.z})};
        return length(d);
    }

    // fluent modifiers
    Shape& sub() { op = Sub; return *this; }
    Shape& clip() { op = Clip; return *this; }
    Shape& shell(float t) { shellT = t; return *this; }
    Shape& noisy(float amp, float freq, uint32_t s) { noiseAmp = amp; noiseFreq = freq; seed = s; return *this; }
    Shape& rigid(int b0, int b1 = -1, float w = 0) { isRigid = true; bone = b0; bone2 = b1; w2 = w; return *this; }
    Shape& smooth(float kk) { k = kk; return *this; }
};

/** One polygonised surface (several layers can share a material slot). */
struct Layer {
    int slot = SKIN;
    float cell = 0.01f;
    std::vector<Shape> shapes;
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};

    float eval(Vec3 p, float inflate) const {
        float d = 1e9f;
        for (const Shape& s : shapes) {
            switch (s.op) {
                case Shape::Add:
                    if (d < 1e8f && s.boxDist(p) > d + s.k) continue;
                    d = smin(d, s.dist(p), s.k);
                    break;
                case Shape::Sub:
                    if (s.boxDist(p) > s.k) continue;
                    d = smax(d, -s.dist(p), s.k);
                    break;
                case Shape::Clip: d = smax(d, s.dist(p), s.k); break;
            }
        }
        return d - inflate;
    }
    void finish() {
        for (Shape& s : shapes) {
            s.finish();
            if (s.op != Shape::Add) continue;
            lo = {std::min(lo.x, s.lo.x), std::min(lo.y, s.lo.y), std::min(lo.z, s.lo.z)};
            hi = {std::max(hi.x, s.hi.x), std::max(hi.y, s.hi.y), std::max(hi.z, s.hi.z)};
        }
    }
};

struct Physique {
    float fem = 0;    // 0 = male, 1 = female build
    float bulk = 0;   // -1 lean .. 1 hulking
    float gaunt = 0;  // undead: hollow cheeks, thin limbs
};

// ------------------------------------------------------------------ sculptor

/** Right eyeball centre (head-local; the left one is mirrored) and radius. */
constexpr Vec3 EYE_CENTRE{0.032f, 0.1f, 0.078f};
constexpr float EYE_RADIUS = 0.0125f;

class Sculptor {
public:
    explicit Sculptor(Physique p) : ph(p) {}

    const HumanoidRig& r = humanoidRig();
    const std::vector<Mat4>& B = characterBindPose();
    Physique ph;
    std::vector<Shape> body;  // anatomy: skin weights + outfit wraps
    std::vector<Layer> layers;

    static size_t I(int i) { return size_t(i); }
    Vec3 P(int bone, Vec3 l) const { return B[I(bone)].transformPoint(l); }
    Vec3 D(int bone, Vec3 d) const { return normalize(B[I(bone)].transformDir(d)); }
    Vec3 J(int bone) const { return P(bone, {0, 0, 0}); }

    // ---- shape factories (positions in the bone's bind-pose frame)
    Shape frame(int bone, Vec3 euler) const {
        Shape s;
        const Quat q = Quat::euler(euler.x, euler.y, euler.z);
        s.ax = D(bone, q.rotate({1, 0, 0}));
        s.ay = D(bone, q.rotate({0, 1, 0}));
        s.az = D(bone, q.rotate({0, 0, 1}));
        s.bone = bone;
        return s;
    }
    Shape ell(int bone, Vec3 c, Vec3 radii, float k = 0, Vec3 euler = {}) const {
        Shape s = frame(bone, euler);
        s.kind = Shape::Ellipsoid;
        s.c = P(bone, c);
        s.r = radii;
        s.k = k;
        return s;
    }
    Shape cone(int boneA, Vec3 a, int boneB, Vec3 b, float r1, float r2, float k = 0) const {
        Shape s;
        s.kind = Shape::Cone;
        s.c = P(boneA, a);
        s.b = P(boneB, b);
        s.r = {r1, r2, 0};
        s.k = k;
        s.bone = boneA;
        return s;
    }
    Shape box(int bone, Vec3 c, Vec3 half, float round, float k = 0, Vec3 euler = {}) const {
        Shape s = frame(bone, euler);
        s.kind = Shape::Box;
        s.c = P(bone, c);
        s.r = half;
        s.round = std::min(round, std::min({half.x, half.y, half.z}));
        s.k = k;
        return s;
    }
    /** Removes everything on the side the (bone-local) normal points to. */
    Shape cut(int bone, Vec3 point, Vec3 normal, float k = 0) const {
        Shape s;
        s.kind = Shape::Plane;
        s.op = Shape::Clip;
        s.c = P(bone, point);
        s.ay = D(bone, normalize(normal));
        s.k = k;
        s.bone = bone;
        return s;
    }

    // ---- anatomy
    void anat(Shape s, Region reg, int side = -1) {
        s.region = reg;
        s.side = side;
        body.push_back(s);
    }

    // ---- layers
    int layer(int slot, float cell) {
        layers.push_back({});
        layers.back().slot = slot;
        layers.back().cell = cell;
        return int(layers.size()) - 1;
    }
    Shape& add(int l, Shape s) {
        layers[I(l)].shapes.push_back(s);
        return layers[I(l)].shapes.back();
    }
    /** Copies the anatomy of `regions` (optionally one side) into a layer, offset outwards by `inflate`. */
    void wrap(int l, uint32_t regions, float inflate, int side = -1, float extraK = 0) {
        for (Shape s : body) {
            if (s.op != Shape::Add || !(regions & bit(s.region))) continue;
            if (side >= 0 && s.side >= 0 && s.side != side) continue;
            if (side >= 0 && s.side < 0) continue;
            switch (s.kind) {
                case Shape::Ellipsoid: s.r += Vec3{inflate, inflate, inflate}; break;
                case Shape::Cone: s.r.x += inflate; s.r.y += inflate; break;
                case Shape::Box: s.r += Vec3{inflate, inflate, inflate}; s.round += inflate; break;
                case Shape::Plane: break;
            }
            s.k += extraK;
            add(l, s);
        }
    }
    /** wrap() for the centre (side -1) regions. */
    void wrapCentre(int l, uint32_t regions, float inflate, float extraK = 0) {
        for (Shape s : body) {
            if (s.op != Shape::Add || !(regions & bit(s.region)) || s.side >= 0) continue;
            switch (s.kind) {
                case Shape::Ellipsoid: s.r += Vec3{inflate, inflate, inflate}; break;
                case Shape::Cone: s.r.x += inflate; s.r.y += inflate; break;
                case Shape::Box: s.r += Vec3{inflate, inflate, inflate}; s.round += inflate; break;
                case Shape::Plane: break;
            }
            s.k += extraK;
            add(l, s);
        }
    }

    void buildBody();
    void skinLayer(uint32_t regions, float cell = 0.011f);
    void headLayer(bool eyes = true);
};

void Sculptor::buildBody() {
    const float f = ph.fem, m = 1 + 0.22f * ph.bulk - 0.18f * ph.gaunt, g = ph.gaunt;
    const float shoulderM = m * (1 - 0.12f * f);
    // ---- torso (front = +Z)
    anat(ell(r.pelvis, {0, -0.01f, -0.005f}, {0.152f + 0.03f * f, 0.105f, 0.108f + 0.006f * f}), R_HIPS);
    anat(ell(r.spine, {0, 0.0f, 0.008f}, {(0.135f - 0.018f * f) * (1 + 0.1f * ph.bulk) - 0.02f * g, 0.12f, 0.1f + 0.012f * ph.bulk - 0.015f * g}, 0.07f),
         R_TORSO);
    anat(ell(r.chest, {0, 0.025f, 0.0f}, {0.158f * shoulderM, 0.175f, 0.112f * (1 + 0.1f * ph.bulk)}, 0.07f), R_TORSO);
    anat(ell(r.chest, {0, 0.06f, -0.03f}, {0.178f * shoulderM, 0.12f, 0.09f * m}, 0.05f), R_TORSO);  // lats / upper back
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        if (f < 0.5f)
            anat(ell(r.chest, {sx * 0.068f, 0.075f, 0.06f}, Vec3{0.075f, 0.055f, 0.045f} * m, 0.045f), R_TORSO);  // pectorals
        else
            anat(ell(r.chest, {sx * 0.072f, 0.04f, 0.072f}, {0.066f, 0.064f, 0.058f}, 0.05f), R_TORSO);
        // trapezius: neck to shoulder
        anat(cone(r.neck, {0, 0.01f, -0.025f}, r.shoulder[I(s)], {-sx * 0.02f, -0.005f, -0.015f}, 0.048f * shoulderM, 0.04f * shoulderM, 0.06f),
             R_TORSO);
        anat(ell(r.pelvis, {sx * 0.068f, -0.075f, -0.06f}, {0.074f + 0.01f * f, 0.085f, 0.068f + 0.006f * f}, 0.04f), R_HIPS);  // glutes
    }
    anat(cone(r.neck, {0, -0.05f, -0.008f}, r.head, {0, 0.035f, 0.0f}, 0.056f * (1 + 0.18f * ph.bulk - 0.15f * f) - 0.006f * g, 0.047f - 0.004f * f,
              0.035f),
         R_NECK);

    // ---- limbs
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        const size_t i = I(s);
        anat(ell(r.upperArm[i], {sx * 0.012f, -0.045f, 0}, Vec3{0.058f, 0.08f, 0.06f} * shoulderM, 0.045f), R_UPPERARM, s);  // deltoid
        anat(cone(r.upperArm[i], {0, 0, 0}, r.foreArm[i], {0, 0, 0}, 0.048f * m, 0.039f * m, 0.03f), R_UPPERARM, s);
        anat(ell(r.upperArm[i], {0, -0.14f, 0.016f}, Vec3{0.04f, 0.075f, 0.038f} * m, 0.03f), R_UPPERARM, s);   // biceps
        anat(ell(r.upperArm[i], {0, -0.12f, -0.018f}, Vec3{0.04f, 0.085f, 0.036f} * m, 0.03f), R_UPPERARM, s);  // triceps
        anat(cone(r.foreArm[i], {0, 0, 0}, r.hand[i], {0, 0, 0}, 0.042f * m, 0.028f, 0.03f), R_FOREARM, s);
        anat(ell(r.foreArm[i], {0, -0.075f, 0.004f}, Vec3{0.044f, 0.075f, 0.038f} * m, 0.035f), R_FOREARM, s);
        // fist (closed around a grip along the hand's +Z), knuckles, thumb
        const int h = r.hand[i];
        anat(box(h, {0, -0.056f, 0.006f}, {0.025f, 0.043f, 0.045f}, 0.019f, 0.022f), R_HAND, s);
        anat(cone(h, {0, -0.092f, -0.034f}, h, {0, -0.092f, 0.042f}, 0.016f, 0.016f, 0.012f), R_HAND, s);
        anat(cone(h, {-sx * 0.019f, -0.035f, 0.03f}, h, {-sx * 0.012f, -0.062f, 0.052f}, 0.013f, 0.011f, 0.01f), R_HAND, s);

        anat(cone(r.thigh[i], {0, 0.02f, 0}, r.shin[i], {0, 0, 0}, 0.086f * m * (1 + 0.06f * f), 0.054f, 0.04f), R_THIGH, s);
        anat(ell(r.thigh[i], {0, -0.17f, 0.024f}, Vec3{0.066f, 0.15f, 0.058f} * m, 0.045f), R_THIGH, s);    // quadriceps
        anat(ell(r.thigh[i], {0, -0.2f, -0.028f}, Vec3{0.058f, 0.14f, 0.05f} * m, 0.04f), R_THIGH, s);      // hamstrings
        anat(ell(r.shin[i], {0, -0.005f, 0.03f}, {0.044f, 0.048f, 0.036f}, 0.03f), R_SHIN, s);               // knee
        anat(cone(r.shin[i], {0, 0, 0}, r.foot[i], {0, 0, 0}, 0.054f, 0.035f, 0.03f), R_SHIN, s);
        anat(ell(r.shin[i], {0, -0.11f, -0.026f}, Vec3{0.048f, 0.1f, 0.046f} * m, 0.035f), R_SHIN, s);      // calf
        anat(box(r.foot[i], {0, -0.046f, 0.048f}, {0.044f, 0.034f, 0.112f}, 0.03f, 0.03f), R_FOOT, s);
        anat(ell(r.foot[i], {0, -0.045f, -0.02f}, {0.036f, 0.036f, 0.042f}, 0.02f), R_FOOT, s);
    }

    // ---- head (head joint = top of the neck; face towards +Z). Adult proportions: chin y -0.01,
    // crown 0.208, eyes at half height, facial thirds brow 0.115 / nose base 0.053 / chin; the mouth a
    // third of the way from nose to chin. Profile: brow 0.097 in front of the eye (0.0905), nose tip
    // 0.118, lips 0.1, chin 0.093.
    const int hd = r.head;
    const Vec3 eyeC = EYE_CENTRE;
    anat(ell(hd, {0, 0.118f, -0.016f}, {0.075f - 0.003f * f, 0.09f, 0.099f}), R_HEAD);                         // cranium
    anat(ell(hd, {0, 0.074f, 0.022f}, {0.062f - 0.005f * f - 0.005f * g, 0.074f, 0.068f}, 0.03f), R_HEAD);     // face mass
    anat(ell(hd, {0, 0.03f, 0.068f}, {0.029f - 0.002f * f, 0.024f, 0.024f}, 0.02f), R_HEAD);                   // dental arch
    const float brow = 0.0115f * (1 - 0.35f * f) + 0.004f * g;
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        const float jaw = 0.016f * (1 + 0.3f * ph.bulk - 0.25f * f) - 0.003f * g;
        anat(cone(hd, {sx * 0.047f, 0.04f, -0.012f}, hd, {sx * 0.014f, 0.003f, 0.068f}, jaw, 0.015f - 0.003f * f, 0.022f), R_HEAD);  // jaw
        anat(ell(hd, {sx * 0.045f, 0.082f, 0.064f}, {0.023f, 0.013f + 0.003f * g, 0.019f}, 0.02f), R_HEAD);  // cheekbones
        anat(ell(hd, {sx * 0.0115f, 0.056f, 0.1f}, {0.0085f, 0.0075f, 0.0075f}, 0.006f), R_HEAD);           // nostril wings
        anat(ell(hd, {sx * 0.077f, 0.09f, -0.008f}, {0.01f, 0.028f, 0.018f}, 0.008f, {0, sx * 0.25f, 0}), R_HEAD);  // ears
        anat(ell(hd, {sx * 0.04f, 0.052f, 0.058f}, {0.024f - 0.004f * g, 0.024f, 0.022f}, 0.025f), R_HEAD);  // cheeks
        anat(ell(hd, {sx * 0.056f, 0.106f, 0.042f}, {0.02f, 0.026f, 0.03f}, 0.02f), R_HEAD);  // temples
        // brow ridge, curving back towards the temples
        anat(cone(hd, {0, 0.115f, 0.097f - brow}, hd, {sx * 0.05f, 0.117f, 0.078f - brow}, brow, brow * 0.8f, 0.016f), R_HEAD);
    }
    anat(ell(hd, {0, 0.006f, 0.076f}, {0.02f - 0.003f * f, 0.016f, 0.017f}, 0.018f), R_HEAD);  // chin
    anat(cone(hd, {0, 0.108f, 0.093f}, hd, {0, 0.062f, 0.11f}, 0.0055f, 0.0085f - 0.0015f * f, 0.01f), R_HEAD);   // nose bridge
    anat(ell(hd, {0, 0.06f, 0.108f}, {0.0095f - 0.0015f * f, 0.0082f, 0.0088f}, 0.006f), R_HEAD);                    // nose tip
    const float lip = 1 + 0.25f * f - 0.3f * g;
    anat(ell(hd, {0, 0.0345f, 0.0925f}, {0.0185f, 0.0055f * lip, 0.0075f}, 0.007f), R_HEAD);  // upper lip
    anat(ell(hd, {0, 0.0215f, 0.0905f}, {0.016f, 0.0065f * lip, 0.0078f}, 0.007f), R_HEAD);   // lower lip
    anat(cone(hd, {-0.02f, 0.028f, 0.0985f}, hd, {0.02f, 0.028f, 0.0985f}, 0.0014f, 0.0014f, 0.0025f).sub(), R_HEAD);  // mouth line
    anat(ell(hd, {0, 0.0135f, 0.097f}, {0.012f, 0.004f, 0.006f}, 0.006f).sub(), R_HEAD);   // dimple under the lower lip
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        anat(ell(hd, {sx * eyeC.x, eyeC.y, eyeC.z + 0.014f}, {0.016f, 0.0105f + 0.003f * g, 0.0075f}, 0.01f).sub(), R_HEAD);  // eye sockets
        if (g > 0) anat(ell(hd, {sx * 0.05f, 0.045f, 0.07f}, {0.018f, 0.025f, 0.02f}, 0.02f).sub(), R_HEAD);         // hollow cheeks
    }
    // eyelids: a skin shell around each eyeball with an almond-shaped opening (outer corner a little higher)
    for (int s = 0; s < 2; ++s) {
        const float sx = s == 0 ? 1.0f : -1.0f;
        const Vec3 c{sx * eyeC.x, eyeC.y, eyeC.z};
        anat(ell(hd, c, Vec3{1, 1, 1} * (EYE_RADIUS + 0.0026f), 0.005f), R_HEAD);
        anat(ell(hd, c + Vec3{0, -0.0006f, 0.0125f}, {0.0135f, 0.0046f + 0.0008f * f, 0.0095f}, 0.0015f, {0, 0, sx * 0.1f}).sub(), R_HEAD);
    }
    if (g > 0.5f)  // ribs showing through dried skin
        for (int i = 0; i < 4; ++i)
            for (int s = 0; s < 2; ++s) {
                const float sx = s == 0 ? 1.0f : -1.0f, y = 0.08f - 0.045f * float(i);
                anat(cone(r.chest, {sx * 0.035f, y, 0.1f - 0.004f * float(i)}, r.chest, {sx * 0.13f, y - 0.03f, 0.05f}, 0.009f, 0.007f, 0.012f), R_TORSO);
            }
}

void Sculptor::skinLayer(uint32_t regions, float cell) {
    const int l = layer(SKIN, cell);
    for (const Shape& s : body)
        if (regions & bit(s.region)) add(l, s);
}

void Sculptor::headLayer(bool eyes) {
    const int l = layer(SKIN, 0.003f);
    for (const Shape& s : body)
        if (s.region == R_HEAD || s.region == R_NECK) add(l, s);
    if (!eyes) return;
    const int e = layer(EYES, 0.0035f);
    for (float sx : {1.0f, -1.0f}) add(e, ell(r.head, {sx * EYE_CENTRE.x, EYE_CENTRE.y, EYE_CENTRE.z}, Vec3{1, 1, 1} * EYE_RADIUS));
}

// ------------------------------------------------------------------ outfit pieces

struct Outfit {
    Sculptor& S;
    const HumanoidRig& r;
    uint32_t seed;
    static size_t I(int i) { return size_t(i); }

    /** Torso garment down to `hem` (pelvis-local y) with a skirt split front/back (and at the sides if `strips`). */
    void tunic(int slot, float inflate, float hem, float flare, bool strips, float ragged = 0) {
        const int l = S.layer(slot, 0.011f);
        S.wrapCentre(l, bit(R_TORSO) | bit(R_HIPS), inflate);
        if (hem < -0.05f) {
            S.add(l, S.cone(r.pelvis, {0, 0.02f, 0}, r.pelvis, {0, hem + 0.05f, -0.01f}, 0.17f + inflate, 0.17f + inflate + flare, 0.06f));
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
    }
    /** Collar ring around the neck base. */
    void collar(int slot, float height, float inflate) {
        const int l = S.layer(slot, 0.008f);
        S.add(l, S.cone(r.neck, {0, -0.06f, -0.01f}, r.neck, {0, height, 0}, 0.075f + inflate, 0.062f + inflate, 0.02f));
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, height + 0.05f, 0}, 0.05f, 0.05f, 0.005f)).sub();
    }
    /** Sleeves from the shoulder to `end` (forearm-local y, <= 0; below -0.26 = to the wrist). */
    void sleeves(int slot, float inflate, float end, float bell = 0) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.01f);
            S.wrap(l, bit(R_UPPERARM) | (end < 0 ? bit(R_FOREARM) : 0), inflate, s);
            if (bell > 0) S.add(l, S.cone(r.foreArm[I(s)], {0, 0.0f, 0}, r.hand[I(s)], {0, 0.03f, 0}, 0.05f + inflate, 0.05f + bell, 0.04f));
            S.add(l, S.cut(r.foreArm[I(s)], {0, end, 0}, {0, -1, 0}, 0.003f));
        }
    }
    void trousers(int slot, float inflate) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.011f);
            S.wrap(l, bit(R_THIGH) | bit(R_SHIN), inflate, s);
            S.add(l, S.cone(r.thigh[I(s)], {0, 0.06f, 0}, r.thigh[I(s)], {0, -0.1f, 0}, 0.1f + inflate, 0.09f + inflate, 0.04f));
        }
        const int l = S.layer(slot, 0.011f);  // seat
        S.wrapCentre(l, bit(R_HIPS), inflate);
    }
    /** Boots up to `top` (shin-local y), with a folded cuff. */
    void boots(int slot, float top, float inflate, bool cuff) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.009f);
            S.wrap(l, bit(R_SHIN) | bit(R_FOOT), inflate, s);
            S.add(l, S.box(r.foot[I(s)], {0, -0.07f, 0.045f}, {0.05f + inflate, 0.012f, 0.122f + inflate}, 0.01f, 0.01f));  // sole
            S.add(l, S.cut(r.shin[I(s)], {0, top, 0}, {0, 1, 0}, 0.003f));
            if (cuff) S.add(l, S.cone(r.shin[I(s)], {0, top + 0.012f, 0.004f}, r.shin[I(s)], {0, top - 0.05f, 0.004f}, 0.07f + inflate, 0.064f + inflate, 0.01f));
        }
    }
    /** Gloves with a cuff reaching `cuff` up the forearm (forearm-local y). */
    void gloves(int slot, float cuff, float flare) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.0075f);
            S.wrap(l, bit(R_HAND), 0.004f, s);
            S.add(l, S.cone(r.foreArm[I(s)], {0, cuff, 0}, r.hand[I(s)], {0, -0.005f, 0}, 0.038f + flare, 0.034f, 0.012f));
        }
    }
    void belt(int slot, float y, float width, float inflate, int buckleSlot) {
        const int l = S.layer(slot, 0.008f);
        S.wrapCentre(l, bit(R_TORSO) | bit(R_HIPS), inflate);
        S.add(l, S.cut(r.pelvis, {0, y + width, 0}, {0, 1, 0}, 0.003f));
        S.add(l, S.cut(r.pelvis, {0, y - width, 0}, {0, -1, 0}, 0.003f));
        if (buckleSlot >= 0) {
            const int b = S.layer(buckleSlot, 0.005f);
            const float z = frontZ(l, S.P(r.pelvis, {0, y, 0}));
            S.add(b, S.box(r.pelvis, {0, y, z - 0.002f}, {0.026f, width * 1.1f, 0.009f}, 0.006f));
        }
    }
    /** Breast- and backplate from the waist (spine-local y) to the shoulders. */
    int cuirass(int slot, float inflate, float waist) {
        const int l = S.layer(slot, 0.01f);
        S.wrapCentre(l, bit(R_TORSO), inflate);
        S.add(l, S.cut(r.spine, {0, waist, 0}, {0, -1, 0}, 0.004f));
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.012f}, r.neck, {0, 0.1f, 0}, 0.06f + inflate * 0.6f, 0.06f + inflate * 0.6f, 0.012f)).sub();
        return l;
    }
    /** Trim band around a wrapped torso layer between two spine-local heights. */
    void band(int slot, uint32_t regions, float inflate, int bone, float y0, float y1) {
        const int l = S.layer(slot, 0.007f);
        S.wrapCentre(l, regions, inflate);
        S.add(l, S.cut(bone, {0, y1, 0}, {0, 1, 0}, 0.002f));
        S.add(l, S.cut(bone, {0, y0, 0}, {0, -1, 0}, 0.002f));
    }
    /** Domed shoulder plate with overlapping lames below it (rigidly following upper arm and chest). */
    void pauldrons(int slot, int lames, float size, int trimSlot = -1, bool spikes = false) {
        for (int s = 0; s < 2; ++s) {
            const float sx = s == 0 ? 1.0f : -1.0f;
            const int ua = r.upperArm[I(s)];
            const Vec3 tilt{0, 0, -sx * 0.35f};  // follow the slope of the shoulder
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
                if (trimSlot >= 0) {  // rolled edge along the rim
                    const int t = S.layer(trimSlot, 0.0055f);
                    S.add(t, S.ell(ua, c, rad + Vec3{0.003f, 0.003f, 0.003f}, 0, tilt)).shell(0.0068f).rigid(ua, r.chest, 0.4f);
                    S.add(t, S.cut(ua, {0, lo, 0}, {0, -1, 0}, 0.002f));
                    S.add(t, S.cut(ua, {0, lo + 0.013f, 0}, {0, 1, 0}, 0.002f));
                    S.add(t, S.cut(ua, {-sx * 0.045f, 0, 0}, {-sx, 0, 0}, 0.004f));
                }
            }
            if (spikes) {
                const int l = S.layer(slot, 0.006f);
                for (int i = 0; i < 3; ++i) {
                    const float z = -0.045f + 0.045f * float(i);
                    S.add(l, S.cone(ua, {sx * 0.04f, 0.07f * size, z}, ua, {sx * 0.08f, 0.17f * size, z * 1.3f}, 0.02f, 0.003f, 0.01f)).rigid(ua, r.chest, 0.4f);
                }
            }
        }
    }
    /** Forearm guards between `y0` and `y1` (forearm-local, y0 > y1). */
    void vambraces(int slot, float y0, float y1, float inflate) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.008f);
            S.wrap(l, bit(R_FOREARM), inflate, s);
            S.add(l, S.cut(r.foreArm[I(s)], {0, y0, 0}, {0, 1, 0}, 0.003f));
            S.add(l, S.cut(r.foreArm[I(s)], {0, y1, 0}, {0, -1, 0}, 0.003f));
        }
    }
    void greaves(int slot, float inflate) {
        for (int s = 0; s < 2; ++s) {
            const int l = S.layer(slot, 0.008f);
            S.wrap(l, bit(R_SHIN), inflate, s);
            S.add(l, S.cut(r.shin[I(s)], {0, 0.0f, -0.012f}, {0, 0, -1}, 0.004f));  // front half only
            S.add(l, S.cut(r.shin[I(s)], {0, -0.36f, 0}, {0, -1, 0}, 0.003f));
            const int k = S.layer(slot, 0.006f);  // knee cop
            S.add(k, S.ell(r.shin[I(s)], {0, 0.0f, 0.045f}, {0.052f, 0.058f, 0.04f}, 0, {-0.2f, 0, 0})).shell(0.008f).rigid(r.shin[I(s)], r.thigh[I(s)], 0.5f);
            S.add(k, S.cut(r.shin[I(s)], {0, 0, 0.035f}, {0, 0, -1}, 0.003f));
        }
    }
    /** Hanging cloth panels in front of and behind the legs (from the belt down to `hem`). */
    void tabardFlaps(int slot, float width, float hem, float ragged) {
        for (float z : {1.0f, -1.0f}) {
            const int l = S.layer(slot, 0.008f);
            const float top = 0.06f, h = (top - hem) * 0.5f;
            S.add(l, S.box(r.pelvis, {0, top - h, z * 0.152f}, {width, h, 0.01f}, 0.008f, 0, {z * 0.12f, 0, 0}));
            if (ragged > 0) {
                Shape c = S.cut(r.pelvis, {0, hem + 0.02f, 0}, {0, -1, 0}, 0.004f);
                S.add(l, c.noisy(ragged, 22, seed + uint32_t(z > 0 ? 3 : 4)));
            }
        }
    }
    /** Cloth over the chest and back (sides open), above `waist` (spine-local). */
    void tabardTop(int slot, float inflate, float halfWidth, float waist) {
        const int l = S.layer(slot, 0.009f);
        S.wrapCentre(l, bit(R_TORSO), inflate);
        S.add(l, S.cut(r.spine, {0, waist, 0}, {0, -1, 0}, 0.003f));
        S.add(l, S.cut(r.chest, {halfWidth, 0, 0}, {1, 0, 0}, 0.004f));
        S.add(l, S.cut(r.chest, {-halfWidth, 0, 0}, {-1, 0, 0}, 0.004f));
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.012f}, r.neck, {0, 0.1f, 0}, 0.075f, 0.075f, 0.01f)).sub();
    }
    /** Shaped plate skirt (faulds + tassets) split at the sides. */
    void faulds(int slot, float top, float hem, float r0, float r1) {
        const int l = S.layer(slot, 0.009f);
        S.add(l, S.cone(r.pelvis, {0, top, -0.005f}, r.pelvis, {0, hem - 0.1f, -0.005f}, r0, r1, 0)).shell(0.009f);
        S.add(l, S.cut(r.pelvis, {0, top, 0}, {0, 1, 0}, 0.003f));
        S.add(l, S.cut(r.pelvis, {0, hem, 0}, {0, -1, 0}, 0.003f));
        for (float sx : {1.0f, -1.0f})  // open at the sides up to just below the waist
            S.add(l, S.box(r.pelvis, {sx * 0.24f, hem - 0.1f, 0}, {0.06f, top - hem + 0.02f, 0.03f}, 0.01f, 0.01f)).sub();
    }

    // ---- head gear
    void hairShort(int slot, float volume) {
        const int l = S.layer(slot, 0.0055f);
        S.add(l, S.ell(r.head, {0, 0.123f, -0.016f}, Vec3{0.083f, 0.096f, 0.104f} + Vec3{volume, volume, volume})).noisy(0.0035f, 70, seed);
        S.add(l, S.cut(r.head, {0, 0.158f, 0.066f}, {0, -0.8f, 1}, 0.006f));  // hairline
        S.add(l, S.cut(r.head, {0, 0.045f, 0}, {0, -1, 0}, 0.006f));
        for (float sx : {1.0f, -1.0f}) S.add(l, S.ell(r.head, {sx * 0.08f, 0.075f, 0.0f}, {0.03f, 0.04f, 0.035f}, 0.008f)).sub();  // free the ears
    }
    void hairLong(int slot, float length) {
        hairShort(slot, 0.006f);
        const int l = S.layer(slot, 0.007f);
        S.add(l, S.cone(r.head, {0, 0.11f, -0.07f}, r.chest, {0, 0.24f - length, -0.13f}, 0.075f, 0.06f, 0.03f)).noisy(0.005f, 45, seed + 1);
        for (float sx : {1.0f, -1.0f})
            S.add(l, S.cone(r.head, {sx * 0.075f, 0.1f, -0.03f}, r.chest, {sx * 0.1f, 0.25f - length * 0.6f, -0.06f}, 0.03f, 0.022f, 0.03f)).noisy(0.004f, 45, seed + 2);
        S.add(l, S.cut(r.head, {0, 0.142f, 0.06f}, {0, -0.3f, 1}, 0.01f));
    }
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
    void beard(int slot) {
        const int l = S.layer(slot, 0.0055f);
        S.add(l, S.ell(r.head, {0, 0.03f, 0.055f}, {0.066f, 0.07f, 0.058f})).noisy(0.0025f, 90, seed + 5);
        S.add(l, S.ell(r.head, {0, -0.004f, 0.08f}, {0.034f, 0.038f, 0.028f}, 0.02f)).noisy(0.002f, 90, seed + 6);  // full chin
        S.add(l, S.cut(r.head, {0, 0.05f, 0.1f}, {0, 1, 0.25f}, 0.008f));
        S.add(l, S.cut(r.head, {0, 0, -0.005f}, {0, 0, -1}, 0.01f));
        S.add(l, S.cone(r.head, {-0.024f, 0.05f, 0.1f}, r.head, {0.024f, 0.05f, 0.1f}, 0.007f, 0.007f, 0.008f));  // moustache
        S.add(l, S.ell(r.head, {0, 0.028f, 0.11f}, {0.017f, 0.007f, 0.012f}, 0.004f)).sub();                      // keep the lips free
    }
    void openHelm(int slot, int trimSlot, bool horns, bool cheeks) {
        const int l = S.layer(slot, 0.006f);
        // bowl: a thin shell whose rim runs just above the brows and drops towards the nape
        S.add(l, S.ell(r.head, {0, 0.126f, -0.014f}, {0.098f, 0.108f, 0.117f})).shell(0.0045f).rigid(r.head);
        S.add(l, S.cut(r.head, {0, 0.1f, 0}, {0, -1, 0.25f}, 0.003f));
        // nasal bar lying along the nose
        S.add(l, S.box(r.head, {0, 0.1f, 0.1075f}, {0.0075f, 0.03f, 0.0028f}, 0.002f, 0.004f, {-0.37f, 0, 0})).rigid(r.head);
        if (cheeks)  // hinged plates curving along the cheeks, one layer each so the clip keeps only its side
            for (float sx : {1.0f, -1.0f}) {
                const int c = S.layer(slot, 0.005f);
                S.add(c, S.ell(r.head, {0, 0.095f, -0.008f}, {0.086f, 0.1f, 0.104f})).shell(0.0035f).rigid(r.head);
                S.add(c, S.box(r.head, {sx * 0.08f, 0.075f, 0.018f}, {0.035f, 0.045f, 0.045f}, 0.02f)).clip();
            }
        if (trimSlot >= 0) {
            const int t = S.layer(trimSlot, 0.005f);
            S.add(t, S.box(r.head, {0, 0.214f, -0.012f}, {0.009f, 0.02f, 0.11f}, 0.008f)).rigid(r.head);  // crest
            S.add(t, S.ell(r.head, {0, 0.126f, -0.014f}, {0.103f, 0.112f, 0.121f})).shell(0.005f).rigid(r.head);
            S.add(t, S.cut(r.head, {0, 0.135f, 0}, {0, 1, 0}, 0.002f));
            S.add(t, S.cut(r.head, {0, 0.115f, 0}, {0, -1, 0}, 0.002f));
        }
        if (horns) {
            const int h = S.layer(trimSlot >= 0 ? trimSlot : slot, 0.006f);
            for (float sx : {1.0f, -1.0f}) {
                Vec3 a{sx * 0.08f, 0.16f, -0.01f};
                float rad = 0.026f;
                for (int i = 0; i < 4; ++i) {
                    const Vec3 b = a + Vec3{sx * (0.05f - 0.012f * float(i)), 0.012f + 0.03f * float(i), 0.012f * float(i)};
                    S.add(h, S.cone(r.head, a, r.head, b, rad, rad * 0.72f, 0.006f)).rigid(r.head);
                    a = b;
                    rad *= 0.72f;
                }
            }
        }
    }
    void crown(int slot) {
        const int l = S.layer(slot, 0.005f);
        S.add(l, S.ell(r.head, {0, 0.135f, -0.012f}, {0.088f, 0.1f, 0.107f})).shell(0.006f).rigid(r.head);
        S.add(l, S.cut(r.head, {0, 0.16f, 0}, {0, 1, 0}, 0.002f));
        S.add(l, S.cut(r.head, {0, 0.13f, 0}, {0, -1, 0}, 0.002f));
        for (int i = 0; i < 9; ++i) {
            const float a = -1.6f + 3.2f * float(i) / 8.0f, len = i == 4 ? 0.13f : 0.06f + 0.04f * std::abs(std::cos(a * 2.0f));
            const Vec3 base{std::sin(a) * 0.09f, 0.155f, -0.012f + std::cos(a) * 0.108f};
            S.add(l, S.cone(r.head, base, r.head, base + Vec3{std::sin(a) * 0.02f, len, std::cos(a) * 0.01f - 0.01f}, 0.011f, 0.002f, 0.004f)).rigid(r.head);
        }
    }
    void hood(int slot) {
        const int l = S.layer(slot, 0.007f);
        // loose cloth over the whole skull, a peak falling back, the cowl draped on the shoulders
        S.add(l, S.ell(r.head, {0, 0.122f, -0.018f}, {0.1f, 0.112f, 0.122f})).rigid(r.head, r.neck, 0.3f);
        S.add(l, S.cone(r.head, {0, 0.19f, -0.07f}, r.head, {0, 0.1f, -0.17f}, 0.055f, 0.02f, 0.04f)).rigid(r.head, r.neck, 0.3f);  // peak
        S.add(l, S.ell(r.chest, {0, 0.24f, -0.02f}, {0.17f, 0.1f, 0.15f}, 0.06f)).noisy(0.004f, 30, seed + 7);  // cowl
        S.add(l, S.ell(r.head, {0, 0.115f, -0.012f}, {0.086f, 0.1f, 0.108f}, 0.004f)).sub();                   // room for the head
        S.add(l, S.ell(r.head, {0, 0.07f, 0.112f}, {0.058f, 0.088f, 0.06f}, 0.012f)).sub();                     // face opening
    }
    /** Short shoulder cape following the shoulders (over armour with a larger `inflate`). */
    void mantle(int slot, float inflate, float ragged) {
        const int l = S.layer(slot, 0.009f);
        S.wrap(l, bit(R_TORSO) | bit(R_UPPERARM), inflate, -1, 0.02f);
        Shape c = S.cut(r.chest, {0, 0.06f, 0}, {0, -1, 0}, 0.004f);
        if (ragged > 0) c.noisy(ragged, 25, seed + 9);
        S.add(l, c);
        S.add(l, S.cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, 0.1f, 0}, 0.062f, 0.062f, 0.01f)).sub();
    }
    /** Emblem plate on the chest front of layer `on`. */
    void emblem(int slot, int on, float y) {
        const float z = frontZ(on, S.P(r.chest, {0, y, 0}));
        const int l = S.layer(slot, 0.004f);
        S.add(l, S.box(r.chest, {0, y, z - 0.003f}, {0.032f, 0.032f, 0.006f}, 0.004f, 0, {0, 0, PI / 4}));
    }

    /** Front surface z (bind pose) of a layer at the height of `p`, by marching along -Z. */
    float frontZ(int l, Vec3 p) {
        Layer& L = S.layers[I(l)];
        L.finish();
        float z = 0.5f;
        for (int i = 0; i < 400 && z > -0.2f; ++i) {
            if (L.eval({p.x, p.y, z}, 0) < 0) break;
            z -= 0.002f;
        }
        L.lo = {1e9f, 1e9f, 1e9f};  // finish() is called again for the real build
        L.hi = {-1e9f, -1e9f, -1e9f};
        return z;  // torso bones are axis aligned in the bind pose: local z == world z
    }
};

// ------------------------------------------------------------------ weapons

void sword(CharacterModel& m, int hand, float len, int bladeSlot, int inlaySlot) {
    auto T = [](float x, float y, float z) { return Mat4::translate({x, y, z}); };
    m.rigid.push_back({hand, makeCylinder(0.017f, 0.2f, 10), T(0, -0.06f, -0.12f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2)), LEATHER});
    m.rigid.push_back({hand, makeBlob({0.11f, 0.018f, 0.022f}, 0.6f, 12), T(0, -0.06f, 0.09f), TRIM});
    m.rigid.push_back({hand, makeBlob({0.026f, 0.026f, 0.026f}, 0.9f, 10), T(0, -0.06f, -0.135f), TRIM});
    m.rigid.push_back({hand, makeBlade(len, 0.052f), T(0, -0.06f, 0.1f), bladeSlot});
    if (inlaySlot >= 0) m.rigid.push_back({hand, makeBlob({0.006f, 0.0075f, len * 0.36f}, 0.8f, 10), T(0, -0.06f, 0.1f + len * 0.42f), inlaySlot});
}

void staff(CharacterModel& m, int hand) {
    auto T = [](float x, float y, float z) { return Mat4::translate({x, y, z}); };
    const Mat4 along = Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2));
    m.rigid.push_back({hand, makeCylinder(0.017f, 1.6f, 10), T(0, -0.06f, -0.5f) * along, LEATHER});
    m.rigid.push_back({hand, makeCylinder(0.021f, 0.16f, 10), T(0, -0.06f, -0.08f) * along, CLOTH});
    for (int i = 0; i < 3; ++i)  // claw holding the crystal
        m.rigid.push_back({hand, makeLimb(0.012f, 0.005f, 0.13f, 8),
                           T(0, -0.06f, 1.08f) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, float(i) * 2.094f)) *
                               Mat4::rotate(Quat::axisAngle({1, 0, 0}, -PI / 2 - 0.35f)),
                           METAL});
    m.rigid.push_back({hand, makeBlob({0.03f, 0.03f, 0.075f}, 1.0f, 12), T(0, -0.06f, 1.17f), TRIM});
}

void shield(CharacterModel& m, int forearm, float sx) {
    auto T = [](float x, float y, float z) { return Mat4::translate({x, y, z}); };
    const Mat4 tilt = Mat4::rotate(Quat::axisAngle({0, 0, 1}, sx * 0.05f));
    m.rigid.push_back({forearm, makeBlob({0.02f, 0.33f, 0.24f}, 0.42f, 24), T(sx * 0.085f, -0.12f, 0.02f) * tilt, TRIM});
    m.rigid.push_back({forearm, makeBlob({0.026f, 0.305f, 0.215f}, 0.42f, 24), T(sx * 0.088f, -0.12f, 0.02f) * tilt, CLOTH});
    m.rigid.push_back({forearm, makeBlob({0.035f, 0.06f, 0.06f}, 0.8f, 16), T(sx * 0.11f, -0.12f, 0.02f), METAL});  // boss
}

void axe(CharacterModel& m, int hand) {
    auto T = [](float x, float y, float z) { return Mat4::translate({x, y, z}); };
    const Mat4 along = Mat4::rotate(Quat::axisAngle({1, 0, 0}, PI / 2));
    m.rigid.push_back({hand, makeCylinder(0.022f, 1.05f, 10), T(0, -0.06f, -0.25f) * along, LEATHER});
    m.rigid.push_back({hand, makeBlob({0.016f, 0.17f, 0.12f}, 0.5f, 16), T(0, 0.08f, 0.68f), METAL});
    m.rigid.push_back({hand, makeBlob({0.03f, 0.04f, 0.05f}, 0.6f, 12), T(0, -0.06f, 0.7f), METAL});
}

// ------------------------------------------------------------------ archetypes

Physique physiqueOf(Archetype a) {
    switch (a) {
        case Archetype::Hero: return {0, 0.25f, 0};
        case Archetype::Vanguard: return {1, 0.35f, 0};
        case Archetype::Mender: return {1, -0.25f, 0};
        case Archetype::Striker: return {0, 0.05f, 0};
        case Archetype::Draugr: return {0, -0.4f, 1};
        case Archetype::Brute: return {0, 1.0f, 0.4f};
        case Archetype::Boss: return {1, 0.25f, 0.35f};
        default: return {};
    }
}

void dress(Archetype a, Sculptor& S, CharacterModel& m) {
    const HumanoidRig& r = S.r;
    Outfit o{S, r, uint32_t(a) * 7919u + 17u};
    const int rh = r.hand[1], lfa = r.foreArm[0];
    switch (a) {
        case Archetype::Hero: {  // knight-errant: gambeson, cuirass, layered pauldrons, gold trim
            S.headLayer();
            o.hairShort(HAIR, 0.0f);
            o.tunic(CLOTH, 0.016f, -0.4f, 0.06f, false);
            o.collar(CLOTH, 0.02f, 0.012f);
            o.sleeves(CLOTH, 0.013f, -0.17f);
            o.trousers(LEATHER, 0.008f);
            o.boots(LEATHER, -0.18f, 0.014f, true);
            o.gloves(LEATHER, -0.17f, 0.012f);
            o.belt(LEATHER, 0.06f, 0.026f, 0.036f, TRIM);
            o.cuirass(METAL, 0.032f, -0.03f);
            o.band(TRIM, bit(R_TORSO), 0.036f, r.spine, -0.03f, -0.01f);
            o.pauldrons(METAL, 3, 1.0f, TRIM);
            o.vambraces(METAL, -0.05f, -0.2f, 0.016f);
            sword(m, rh, 0.88f, METAL, -1);
            break;
        }
        case Archetype::Vanguard: {  // shield maiden in plate with a red tabard
            S.headLayer();
            o.hairShort(HAIR, 0.0f);
            o.braid(HAIR);
            o.openHelm(METAL, TRIM, false, true);
            o.trousers(LEATHER, 0.008f);
            o.boots(LEATHER, -0.16f, 0.014f, false);
            o.greaves(METAL, 0.02f);
            o.gloves(METAL, -0.18f, 0.016f);
            o.cuirass(METAL, 0.03f, -0.03f);
            o.faulds(METAL, 0.04f, -0.24f, 0.2f, 0.245f);
            o.tabardTop(CLOTH, 0.044f, 0.1f, -0.02f);
            const int tabard = int(S.layers.size()) - 1;
            o.tabardFlaps(CLOTH, 0.095f, -0.52f, 0);
            o.belt(LEATHER, 0.05f, 0.022f, 0.05f, TRIM);
            o.emblem(TRIM, tabard, -0.09f);
            o.pauldrons(METAL, 3, 1.18f, TRIM);
            o.sleeves(LEATHER, 0.012f, -0.05f);
            o.vambraces(METAL, -0.04f, -0.2f, 0.018f);
            sword(m, rh, 0.8f, METAL, -1);
            shield(m, lfa, 1.0f);
            break;
        }
        case Archetype::Mender: {  // healer: long split robe, mantle, glowing sash, staff
            S.headLayer();
            o.hairLong(HAIR, 0.32f);
            o.tunic(CLOTH, 0.014f, -0.86f, 0.16f, false);
            o.collar(CLOTH, 0.035f, 0.01f);
            o.sleeves(CLOTH, 0.014f, -0.27f, 0.045f);
            S.skinLayer(bit(R_HAND), 0.007f);
            o.mantle(METAL, 0.018f, 0.004f);  // (the healer has no metal: this slot is her moss-green mantle)
            o.belt(TRIM, 0.07f, 0.02f, 0.03f, -1);
            o.boots(LEATHER, -0.28f, 0.01f, false);
            staff(m, rh);
            break;
        }
        case Archetype::Striker: {  // hooded skirmisher: leather jerkin, bare forearms, bracers
            S.headLayer();
            o.beard(HAIR);
            o.hood(CLOTH);
            o.tunic(LEATHER, 0.02f, -0.3f, 0.05f, true);
            o.sleeves(CLOTH, 0.012f, 0.02f);
            S.skinLayer(bit(R_FOREARM) | bit(R_HAND), 0.008f);
            o.vambraces(LEATHER, -0.05f, -0.22f, 0.011f);
            o.trousers(CLOTH, 0.008f);
            o.boots(LEATHER, -0.08f, 0.013f, true);
            o.belt(LEATHER, 0.05f, 0.02f, 0.04f, METAL);
            sword(m, rh, 0.82f, METAL, -1);
            break;
        }
        case Archetype::Draugr: {  // risen dead: bare grey skin, rags, a rusted half-helm
            S.headLayer();
            S.skinLayer(bit(R_TORSO) | bit(R_HIPS) | ARMS | LEGS);
            o.tunic(CLOTH, 0.012f, -0.42f, 0.04f, true, 0.025f);
            S.layers.back().shapes.push_back(S.cut(r.spine, {0, 0.04f, 0}, {0, 1, 0}, 0.004f));  // rags start at the waist
            o.mantle(CLOTH, 0.02f, 0.02f);
            o.openHelm(METAL, -1, false, false);
            for (int s = 0; s < 2; ++s) {  // leg wrappings
                const int l = S.layer(LEATHER, 0.008f);
                S.wrap(l, bit(R_SHIN), 0.007f, s);
                S.layers[size_t(l)].shapes.back().noisy(0.004f, 40, 3u + uint32_t(s));
                S.add(l, S.cut(r.shin[size_t(s)], {0, -0.06f, 0}, {0, 1, 0}, 0.004f));
            }
            o.vambraces(LEATHER, -0.08f, -0.22f, 0.008f);
            sword(m, rh, 0.84f, METAL, -1);
            break;
        }
        case Archetype::Brute: {  // hulking dead: horned helm, spiked plates, axe
            S.headLayer();
            S.skinLayer(bit(R_TORSO) | ARMS | LEGS);
            o.cuirass(METAL, 0.026f, 0.06f);
            S.layers.back().shapes.push_back(S.cut(r.chest, {0, 0.0f, 0.02f}, {0, 0, -1}, 0.004f));  // breastplate only
            o.tunic(CLOTH, 0.02f, -0.44f, 0.08f, true, 0.03f);
            S.layers.back().shapes.push_back(S.cut(r.spine, {0, 0.0f, 0}, {0, 1, 0}, 0.004f));
            o.belt(LEATHER, 0.05f, 0.035f, 0.045f, METAL);
            o.pauldrons(METAL, 2, 1.35f, -1, true);
            o.openHelm(METAL, -1, true, true);
            o.vambraces(METAL, -0.04f, -0.22f, 0.02f);
            o.boots(LEATHER, -0.2f, 0.016f, true);
            axe(m, rh);
            break;
        }
        case Archetype::Boss: {  // the rune warden: ornate plate, long skirt, rune crown
            S.headLayer();
            o.hairLong(HAIR, 0.46f);
            o.crown(TRIM);
            o.tunic(CLOTH, 0.016f, -0.88f, 0.2f, false, 0.012f);
            const int c = o.cuirass(METAL, 0.032f, -0.03f);
            o.band(TRIM, bit(R_TORSO), 0.037f, r.spine, -0.03f, -0.012f);
            o.emblem(TRIM, c, -0.09f);
            o.faulds(METAL, 0.04f, -0.2f, 0.2f, 0.24f);
            o.pauldrons(METAL, 3, 1.25f, TRIM, true);
            o.gloves(METAL, -0.18f, 0.018f);
            o.vambraces(METAL, -0.04f, -0.2f, 0.018f);
            o.sleeves(CLOTH, 0.012f, -0.05f);
            o.mantle(CLOTH, 0.09f, 0.006f);
            o.boots(METAL, -0.2f, 0.016f, false);
            sword(m, rh, 1.0f, METAL, TRIM);
            break;
        }
        default: break;
    }
}

// ------------------------------------------------------------------ meshing

SkinInfluence quantize(const std::vector<float>& w) {
    SkinInfluence out;
    int idx[4] = {0, 0, 0, 0};
    float val[4] = {0, 0, 0, 0};
    for (size_t b = 0; b < w.size(); ++b) {
        if (w[b] <= val[3]) continue;
        int j = 3;
        while (j > 0 && w[b] > val[j - 1]) {
            val[j] = val[j - 1];
            idx[j] = idx[j - 1];
            --j;
        }
        val[j] = w[b];
        idx[j] = int(b);
    }
    const float sum = val[0] + val[1] + val[2] + val[3];
    int total = 0;
    for (int j = 0; j < 4; ++j) {
        out.bone[j] = uint8_t(idx[j]);
        out.weight[j] = uint8_t(std::lround(val[j] / std::max(sum, 1e-9f) * 255.0f));
        total += out.weight[j];
    }
    out.weight[0] = uint8_t(int(out.weight[0]) + (255 - total));
    return out;
}

void meshCharacter(const Sculptor& S, CharacterModel& model) {
    const std::vector<Layer>& layers = S.layers;
    const size_t nb = S.r.skel.size();
    // every layer except `skip`, for occlusion and hidden-surface tests
    auto field = [&](Vec3 p, const Layer* skip) {
        float d = 1e9f;
        for (const Layer& L : layers) {
            if (&L == skip) continue;
            const Vec3 q{std::max({L.lo.x - p.x, 0.0f, p.x - L.hi.x}), std::max({L.lo.y - p.y, 0.0f, p.y - L.hi.y}),
                         std::max({L.lo.z - p.z, 0.0f, p.z - L.hi.z})};
            if (length(q) > d) continue;
            d = std::min(d, L.eval(p, 0));
        }
        return d;
    };
    std::vector<float> w(nb), dist;
    for (const Layer& L : layers) {
        if (L.shapes.empty()) continue;
        auto sdf = [&](Vec3 p) { return L.eval(p, 0); };
        const Vec3 pad{L.cell * 2, L.cell * 2, L.cell * 2};
        const IsoMesh iso = polygonize(sdf, L.lo - pad, L.hi + pad, L.cell);
        for (int lod = 0; lod < CharacterModel::LODS; ++lod) {
            std::vector<Vec3> pos = iso.positions;
            std::vector<uint32_t> idx = iso.indices;
            // LOD 0 keeps ~1 mm of detail (less on the face), LOD 1 is for mid distance, LOD 2 for crowds far away
            static constexpr float MAX_ERR[CharacterModel::LODS] = {0.0005f, 0.0025f, 0.008f}, CELL_ERR[CharacterModel::LODS] = {0.06f, 0.35f, 1.0f};
            simplifyMesh(pos, idx, std::min(MAX_ERR[lod], L.cell * CELL_ERR[lod]));
            const float h = L.cell * 0.25f;
            auto grad = [&](Vec3 p) {
                return Vec3{sdf(p + Vec3{h, 0, 0}) - sdf(p - Vec3{h, 0, 0}), sdf(p + Vec3{0, h, 0}) - sdf(p - Vec3{0, h, 0}),
                            sdf(p + Vec3{0, 0, h}) - sdf(p - Vec3{0, 0, h})} *
                       (0.5f / h);
            };
            // back onto the true surface, then drop triangles buried inside other layers
            std::vector<uint8_t> hidden(pos.size());
            for (size_t i = 0; i < pos.size(); ++i) {
                const Vec3 g = grad(pos[i]);
                const float g2 = dot(g, g);
                if (g2 > 1e-8f) {
                    const Vec3 step = g * (sdf(pos[i]) / g2);
                    if (length(step) < L.cell) pos[i] -= step;
                }
                hidden[i] = field(pos[i], &L) < -0.004f;
            }
            MeshData& md = model.lods[size_t(lod)].slots[size_t(L.slot)];
            const auto base = uint32_t(md.vertices.size());
            std::vector<uint32_t> remap(pos.size(), UINT32_MAX);
            for (size_t t = 0; t + 2 < idx.size(); t += 3) {
                if (hidden[idx[t]] && hidden[idx[t + 1]] && hidden[idx[t + 2]]) continue;
                for (int k = 0; k < 3; ++k) {
                    const uint32_t v = idx[t + size_t(k)];
                    if (remap[v] == UINT32_MAX) {
                        remap[v] = uint32_t(md.vertices.size()) - base;
                        const Vec3 p = pos[v], n = normalize(grad(p));
                        // ambient occlusion from the whole character along the normal
                        float occ = 0;
                        for (float hh : {0.012f, 0.025f, 0.05f, 0.1f})
                            occ += std::clamp((hh - std::min(field(p + n * hh, nullptr), sdf(p + n * hh))) / hh, 0.0f, 1.0f);
                        // the shape this vertex belongs to: rigid binding, and its frame as UV (eyes: iris at the centre)
                        const Shape* own = nullptr;
                        float ownD = 1e9f;
                        for (const Shape& s : L.shapes)
                            if (s.op == Shape::Add) {
                                const float d = std::abs(s.dist(p));
                                if (d < ownD) ownD = d, own = &s;
                            }
                        const Vec3 rel = own ? p - own->c : Vec3{};
                        const float u = own ? dot(rel, own->ax) / std::max(own->r.x, 1e-3f) : 0.0f;
                        const float v2 = own ? dot(rel, own->ay) / std::max(own->r.y, 1e-3f) : 0.0f;
                        md.vertex(p, n, u, v2, uint8_t(L.slot), 0, 0, 1.0f - 0.85f * occ / 4.0f);
                        // skin weights: rigid pieces follow their bones, everything else the anatomy
                        std::fill(w.begin(), w.end(), 0.0f);
                        if (own && own->isRigid) {
                            w[size_t(own->bone)] += 1 - own->w2;
                            if (own->bone2 >= 0) w[size_t(own->bone2)] += own->w2;
                        } else {
                            dist.clear();
                            float dmin = 1e9f;
                            for (const Shape& s : S.body) {
                                const float d = s.op == Shape::Add ? s.dist(p) : 1e9f;
                                dist.push_back(d);
                                dmin = std::min(dmin, d);
                            }
                            constexpr float sigma = 0.016f;
                            for (size_t k2 = 0; k2 < S.body.size(); ++k2)
                                if (dist[k2] < dmin + sigma * 8) w[size_t(S.body[k2].bone)] += std::exp(-(dist[k2] - dmin) / sigma);
                        }
                        md.skin.push_back(quantize(w));
                    }
                    md.indices.push_back(base + remap[v]);
                }
            }
        }
    }
}

}  // namespace

const char* archetypeName(Archetype a) {
    switch (a) {
        case Archetype::Hero: return "Held";
        case Archetype::Vanguard: return "Vorhut";
        case Archetype::Mender: return "Heilerin";
        case Archetype::Striker: return "Klinge";
        case Archetype::Draugr: return "Draugr";
        case Archetype::Brute: return "Grabschlaeger";
        case Archetype::Boss: return "Runenwaechterin";
        default: return "?";
    }
}

size_t CharacterLod::triangles() const {
    size_t n = 0;
    for (const MeshData& m : slots) n += m.indices.size() / 3;
    return n;
}

const std::vector<Mat4>& characterBindPose() {
    static const std::vector<Mat4> bind = [] {
        const HumanoidRig& r = humanoidRig();
        Pose p(r.skel.size());
        // A-pose: arms 24 degrees out and legs slightly apart keep limbs clear of the torso while sculpting
        for (int s = 0; s < 2; ++s) {
            const float sx = s == 0 ? 1.0f : -1.0f;
            p.rotation[size_t(r.upperArm[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * 0.42f);
            p.rotation[size_t(r.thigh[size_t(s)])] = Quat::axisAngle({0, 0, 1}, sx * 0.05f);
            p.rotation[size_t(r.foot[size_t(s)])] = Quat::axisAngle({0, 0, 1}, -sx * 0.05f);
        }
        std::vector<Mat4> world;
        computeWorld(r.skel, p, Mat4{}, world);
        return world;
    }();
    return bind;
}

const std::vector<Mat4>& characterInverseBind() {
    static const std::vector<Mat4> inv = [] {
        std::vector<Mat4> v;
        for (const Mat4& m : characterBindPose()) v.push_back(m.inverse());
        return v;
    }();
    return inv;
}

CharacterModel buildCharacter(Archetype a) {
    CharacterModel m;
    Sculptor S(physiqueOf(a));
    S.buildBody();
    dress(a, S, m);
    for (Layer& L : S.layers) L.finish();
    meshCharacter(S, m);
    return m;
}

}  // namespace game
