// Character anatomy for every species: SDF toolkit, body and face shaped by the Appearance sliders,
// the automaton chassis and the steam prosthetics.
#include <algorithm>
#include <cmath>

#include "game/content/meshes.hpp"
#include "game/content/sculpt.hpp"

namespace game::sculpt {
using mm::PI;

namespace {

uint32_t hashi(int x, int y, int z, uint32_t s) {
    uint32_t h = uint32_t(x) * 0x8da6b343u ^ uint32_t(y) * 0xd8163841u ^ uint32_t(z) * 0xcb1ab31fu ^ (s + 1) * 0x9e3779b9u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

float pos(float v) { return std::max(v, 0.0f); }
float mix(float a, float b, float t) { return a + (b - a) * t; }
Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
Vec3 V(float v) { return {v, v, v}; }

/** Rotation taking -Y (the direction makeLimb grows in) onto `d`. */
Quat downTo(Vec3 d) {
    const Vec3 from{0, -1, 0};
    d = normalize(d);
    const float c = std::clamp(dot(from, d), -1.0f, 1.0f);
    const Vec3 axis = cross(from, d);
    if (length(axis) < 1e-6f) return c > 0 ? Quat::axisAngle({0, 1, 0}, 0) : Quat::axisAngle({1, 0, 0}, PI);
    return Quat::axisAngle(normalize(axis), std::acos(c));
}

}  // namespace

// ------------------------------------------------------------------ SDF toolkit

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

float Shape::dist(Vec3 p) const {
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
        case Field: v = field->sample(p, boneMask, r.x + field->cell * 1.5f) - r.x; break;
        case LoftK: v = loft->dist(p) - r.x; break;
        case Cylinder: {
            // rounded capped cylinder: radius and half length shrunk by the rounding, then inflated by it
            const Vec3 ba = b - c, pa = p - c;
            const float len = length(ba);
            const Vec3 axis = len > 1e-7f ? ba * (1.0f / len) : Vec3{0, 1, 0};
            const float t = dot(pa, axis);
            const float radial = length(pa - axis * t) - (r.x - round);
            const float along = std::abs(t - len * 0.5f) - (len * 0.5f - round);
            v = std::min(std::max(radial, along), 0.0f) + length(Vec3{std::max(radial, 0.0f), std::max(along, 0.0f), 0}) - round;
            break;
        }
    }
    if (shellT > 0) v = std::abs(v) - shellT;
    if (noiseAmp > 0) v += noiseAmp * vnoise(p * noiseFreq, seed);
    return v;
}

void Shape::finish() {
    float e = 0;
    switch (kind) {
        case Ellipsoid: e = std::max({r.x, r.y, r.z}); lo = c - V(e); hi = c + V(e); break;
        case Cone:
        case Cylinder: {
            e = kind == Cone ? std::max(r.x, r.y) : r.x;
            lo = Vec3{std::min(c.x, b.x), std::min(c.y, b.y), std::min(c.z, b.z)} - V(e);
            hi = Vec3{std::max(c.x, b.x), std::max(c.y, b.y), std::max(c.z, b.z)} + V(e);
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
        case Plane: lo = V(-1e9f); hi = V(1e9f); break;
        case LoftK: {
            const Vec3 c0 = loft->o + loft->ay * ((loft->t0 + loft->t1) * 0.5f);
            auto ab = [](Vec3 v) { return Vec3{std::abs(v.x), std::abs(v.y), std::abs(v.z)}; };
            const Vec3 h = ab(loft->ay) * ((loft->t1 - loft->t0) * 0.5f) + (ab(loft->ax) + ab(loft->az)) * (loft->maxRadius() + r.x);
            lo = c0 - h;
            hi = c0 + h;
            break;
        }
        case Field:
            field->bounds(boneMask, lo, hi);
            lo -= V(r.x + field->cell * 2);
            hi += V(r.x + field->cell * 2);
            break;
    }
    const float m = k + shellT + noiseAmp;
    lo -= V(m);
    hi += V(m);
}

void HairFlow::uv(Vec3 p, float& u, float& v) const {
    const Vec3 a = normalize(axis);
    const Vec3 away = seam * -1.0f;
    const Vec3 e1 = normalize(away - a * dot(away, a)), e2 = cross(a, e1);
    const Vec3 d = p - origin;
    u = std::atan2(dot(d, e2), dot(d, e1)) / (2 * PI) * float(HAIR_TILES_AROUND);
    v = length(d) / HAIR_TILE_LENGTH;
}

float Layer::eval(Vec3 p, float inflate) const {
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
            case Shape::Hollow: d = std::max(d, -d - s.shellT); break;
        }
    }
    return d - inflate;
}

void Layer::finish() {
    // Surface nets puts one vertex per cell: a cell spanning both sides of a shell merges them and the
    // projection onto the surface folds triangles over. Thin shells therefore get a finer grid (and a
    // minimum thickness), so that the full thickness 2 * shellT exceeds the cell diagonal.
    constexpr float MIN_CELL = 0.0025f;
    for (const Shape& s : shapes)
        if (s.shellT > 0) cell = std::min(cell, std::max(s.op == Shape::Hollow ? s.shellT * 0.55f : s.shellT, MIN_CELL));
    for (Shape& s : shapes)
        if (s.shellT > 0 && s.op != Shape::Hollow) s.shellT = std::max(s.shellT, cell);
    for (Shape& s : shapes) {
        if (s.op == Shape::Hollow) continue;
        s.finish();
        if (s.op != Shape::Add) continue;
        lo = {std::min(lo.x, s.lo.x), std::min(lo.y, s.lo.y), std::min(lo.z, s.lo.z)};
        hi = {std::max(hi.x, s.hi.x), std::max(hi.y, s.hi.y), std::max(hi.z, s.hi.z)};
    }
}

// ------------------------------------------------------------------ lofts (draped garments, plates)

float Loft::radius(float t, float a, float* drdt, float* drda) const {
    // Catmull-Rom in both directions: C1 radii, so the distance gradient (the shading normal) has no creases
    const float span = std::max(t1 - t0, 1e-6f);
    const float uRaw = (t - t0) / span * float(nt - 1), u = std::clamp(uRaw, 0.0f, float(nt - 1));
    float v = a / (2 * PI) * float(na);
    v -= std::floor(v / float(na)) * float(na);
    const int i0 = std::min(int(u), std::max(nt - 2, 0)), j0 = int(v) % na;
    const float fu = u - float(i0), fv = v - std::floor(v);
    auto cr = [](const float* p, float x) {
        return p[1] + 0.5f * x * (p[2] - p[0] + x * (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3] + x * (3 * (p[1] - p[2]) + p[3] - p[0])));
    };
    auto crd = [](const float* p, float x) {
        return 0.5f * (p[2] - p[0] + 2 * x * (2 * p[0] - 5 * p[1] + 4 * p[2] - p[3]) + 3 * x * x * (3 * (p[1] - p[2]) + p[3] - p[0]));
    };
    float row[4], drow[4];
    for (int k = 0; k < 4; ++k) {
        const size_t i = size_t(std::clamp(i0 - 1 + k, 0, nt - 1)) * size_t(na);
        float p[4];
        for (int q = 0; q < 4; ++q) p[q] = r[i + size_t((((j0 - 1 + q) % na) + na) % na)];
        row[k] = cr(p, fv);
        drow[k] = crd(p, fv);
    }
    if (drdt) *drdt = uRaw >= 0 && uRaw <= float(nt - 1) ? crd(row, fu) * float(nt - 1) / span : 0.0f;
    if (drda) *drda = cr(drow, fu) * float(na) / (2 * PI);
    return cr(row, fu);
}

float Loft::maxRadius() const {
    float m = 0;
    for (float x : r) m = std::max(m, x);
    return m;
}

Vec3 Loft::point(float t, float a, float out) const { return o + ay * t + dir(a) * (radius(t, a) + out); }

float Loft::dist(Vec3 p) const {
    const Vec3 q = p - o;
    const float t = dot(q, ay), x = dot(q, ax), z = dot(q, az);
    const float rho = std::sqrt(x * x + z * z), a = std::atan2(x, z);
    float drdt = 0, dra = 0;
    const float rr = radius(t, a, &drdt, &dra);
    const float drda = dra / std::max(rho, 0.03f);
    const float radial = (rho - rr) / std::sqrt(1 + std::min(drdt * drdt + drda * drda, 3.0f));
    const float along = std::max(t0 - t, t - t1);
    if (radial > 0 && along > 0) return std::sqrt(radial * radial + along * along);
    return std::max(radial, along);
}

// ------------------------------------------------------------------ appearance -> proportions

Physique Physique::of(const Appearance& a) {
    Physique p;
    p.fem = std::clamp((a.s(SL_BUILD) - 0.2f) / 0.6f, 0.0f, 1.0f);
    p.bulk = a.c(SL_MUSCLE);
    p.fat = a.c(SL_WEIGHT);
    if (a.species != Species::Automaton) p.gaunt = std::clamp(-p.fat * 0.9f, 0.0f, 1.0f) * 0.85f + 0.25f * pos(a.c(SL_AGE));
    p.shoulders = 1 + 0.12f * a.c(SL_SHOULDERS);
    p.chest = a.c(SL_CHEST);
    p.waist = 1 + 0.15f * a.c(SL_WAIST);
    p.hips = 1 + 0.12f * a.c(SL_HIPS);
    p.arms = 1 + 0.15f * a.c(SL_ARMS);
    p.legs = 1 + 0.12f * a.c(SL_LEGS);
    p.neck = 1 + 0.2f * a.c(SL_NECK);
    return p;
}

Face Face::of(const Appearance& a, const Physique& ph) {
    Face f;
    switch (a.species) {
        case Species::Ratfolk:  // beads set wide on the sides of the muzzle root
            f.eye = {0.036f + 0.004f * a.c(SL_EYE_SPACING), 0.102f + 0.004f * a.c(SL_EYE_HEIGHT), 0.07f - 0.003f * a.c(SL_EYE_DEPTH)};
            f.eyeR = (0.0128f + 0.0008f * ph.fem) * (1 + 0.15f * a.c(SL_EYE_SIZE));
            f.eyeTilt = 0.15f + 0.14f * a.c(SL_EYE_TILT);
            f.lidOpen = f.eyeR * 0.62f * (1 + 0.2f * a.c(SL_EYE_OPEN));
            break;
        case Species::Automaton:  // lenses
            f.eye = {0.031f + 0.005f * a.c(SL_EYE_SPACING), 0.095f + 0.004f * a.c(SL_EYE_HEIGHT), 0.088f};
            f.eyeR = 0.0155f * (1 + 0.15f * a.c(SL_EYE_SIZE));
            break;
        default:
            f.eye = {0.032f + 0.0035f * a.c(SL_EYE_SPACING), 0.1f + 0.004f * a.c(SL_EYE_HEIGHT), 0.078f - 0.0035f * a.c(SL_EYE_DEPTH)};
            f.eyeR = (0.0128f + 0.0006f * ph.fem) * (1 + 0.09f * a.c(SL_EYE_SIZE));
            f.eyeTilt = 0.12f + 0.06f * ph.fem + 0.14f * a.c(SL_EYE_TILT);
            f.lidOpen = std::min((0.0049f + 0.0011f * ph.fem) * (1 + 0.22f * a.c(SL_EYE_OPEN)), f.eyeR * 0.58f);
            break;
    }
    return f;
}

// ------------------------------------------------------------------ sculptor basics

Sculptor::Sculptor(const Appearance& a) : look(a) {
    look.sanitize();
    if (human() && humanBodyAvailable()) {
        mh = buildHumanBody(look);
        B = mh->bind;
    } else {
        B = characterBindPose();
    }
    ph = Physique::of(look);
    face = Face::of(look, ph);
    const float base = rat() ? 1.04f : automaton() ? 1.02f : 1.0f;
    headScale = base * (1 + 0.07f * look.c(SL_HEAD)) * (1 - 0.025f * ph.fem);
    if (mh) headScale = mh->headScale();
    for (int s = 0; s < 2; ++s) {
        mechArm[s] = automaton() || look.prosthetic(ProstheticSlot(P_ARM_L + s)) > 0;
        mechLeg[s] = automaton() || look.prosthetic(ProstheticSlot(P_LEG_L + s)) > 0;
    }
    const uint64_t h = look.hash();
    seed = uint32_t(h ^ (h >> 32)) | 1u;
}

Vec3 Sculptor::P(int bone, Vec3 l) const {
    if (bone != r.head) return B[I(bone)].transformPoint(l);
    return B[I(bone)].transformPoint(mh ? mh->headPoint(l) : l * headScale);
}

Shape Sculptor::frame(int bone, Vec3 euler) const {
    Shape s;
    const Quat q = Quat::euler(euler.x, euler.y, euler.z);
    s.ax = D(bone, q.rotate({1, 0, 0}));
    s.ay = D(bone, q.rotate({0, 1, 0}));
    s.az = D(bone, q.rotate({0, 0, 1}));
    s.bone = bone;
    return s;
}

Shape Sculptor::ell(int bone, Vec3 c, Vec3 radii, float k, Vec3 euler) const {
    Shape s = frame(bone, euler);
    s.kind = Shape::Ellipsoid;
    s.c = P(bone, c);
    s.r = radii * hs(bone);
    s.k = k * hs(bone);
    return s;
}

Shape Sculptor::cone(int boneA, Vec3 a, int boneB, Vec3 b, float r1, float r2, float k) const {
    Shape s;
    s.kind = Shape::Cone;
    s.c = P(boneA, a);
    s.b = P(boneB, b);
    s.r = {r1 * hs(boneA), r2 * hs(boneB), 0};
    s.k = k * std::max(hs(boneA), hs(boneB));
    s.bone = boneA;
    return s;
}

Shape Sculptor::cyl(int bone, Vec3 a, Vec3 b, float radius, float round, float k) const {
    Shape s = cone(bone, a, bone, b, radius, radius, k);
    s.kind = Shape::Cylinder;
    s.round = std::min(round, radius) * hs(bone);
    return s.rigid(bone);
}

Shape Sculptor::box(int bone, Vec3 c, Vec3 half, float round, float k, Vec3 euler) const {
    Shape s = frame(bone, euler);
    s.kind = Shape::Box;
    s.c = P(bone, c);
    s.r = half * hs(bone);
    s.round = std::min(round * hs(bone), std::min({s.r.x, s.r.y, s.r.z}));
    s.k = k * hs(bone);
    return s;
}

Shape Sculptor::cut(int bone, Vec3 point, Vec3 normal, float k) const {
    Shape s;
    s.kind = Shape::Plane;
    s.op = Shape::Clip;
    s.c = P(bone, point);
    s.ay = D(bone, normalize(normal));
    s.k = k;
    s.bone = bone;
    return s;
}

void Sculptor::anat(Shape s, Region reg, int side) {
    s.region = reg;
    s.side = side;
    body.push_back(s);
}

int Sculptor::layer(int slot, float cell) {
    layers.push_back({});
    layers.back().slot = slot;
    layers.back().cell = cell;
    return int(layers.size()) - 1;
}

Shape& Sculptor::add(int l, Shape s) {
    layers[I(l)].shapes.push_back(s);
    return layers[I(l)].shapes.back();
}

namespace {
void inflateShape(Shape& s, float inflate) {
    switch (s.kind) {
        case Shape::Ellipsoid: s.r += V(inflate); break;
        case Shape::Cone: s.r.x += inflate; s.r.y += inflate; break;
        case Shape::Box: s.r += V(inflate); s.round += inflate; break;
        case Shape::Cylinder: {
            const Vec3 axis = normalize(s.b - s.c) * inflate;
            s.c -= axis;
            s.b += axis;
            s.r.x += inflate;
            s.round += inflate;
            break;
        }
        case Shape::Plane: break;
        case Shape::Field:
        case Shape::LoftK: s.r.x += inflate; break;
    }
}
}  // namespace

uint32_t Sculptor::boneMask(uint32_t regions, int side) const {
    uint32_t m = 0;
    auto take = [&](int bone, Region reg, int boneSide) {
        if (!(regions & bit(reg))) return;
        if (side == -2 ? boneSide >= 0 : side >= 0 && boneSide != side) return;
        m |= 1u << bone;
    };
    take(r.head, R_HEAD, -1), take(r.neck, R_NECK, -1), take(r.chest, R_TORSO, -1), take(r.spine, R_TORSO, -1), take(r.pelvis, R_HIPS, -1);
    for (int s = 0; s < 2; ++s) {
        take(r.shoulder[I(s)], R_TORSO, -1);
        take(r.upperArm[I(s)], R_UPPERARM, s), take(r.foreArm[I(s)], R_FOREARM, s), take(r.hand[I(s)], R_HAND, s);
        take(r.thigh[I(s)], R_THIGH, s), take(r.shin[I(s)], R_SHIN, s), take(r.foot[I(s)], R_FOOT, s);
    }
    return m;
}

namespace {
Shape fieldShape(const BodyField& f, uint32_t mask, float inflate, int bone) {
    Shape s;
    s.kind = Shape::Field;
    s.field = &f;
    s.boneMask = mask;
    s.r = {inflate, 0, 0};
    s.bone = bone;
    return s;
}
}  // namespace

void Sculptor::wrap(int l, uint32_t regions, float inflate, int side, float extraK) {
    if (mh) {
        if (const uint32_t m = boneMask(regions, side)) add(l, fieldShape(mh->field, m, inflate, r.chest)).k = extraK;
        return;
    }
    for (Shape s : body) {
        if (s.op != Shape::Add || !(regions & bit(s.region))) continue;
        if (side >= 0 && s.side != side) continue;
        inflateShape(s, inflate);
        s.k += extraK;
        add(l, s);
    }
}

void Sculptor::wrapJoined(int l, uint32_t centre, uint32_t limb, int side, float inflate) {
    if (mh) add(l, fieldShape(mh->field, boneMask(centre, -2) | boneMask(limb, side), inflate, r.chest));
    else wrap(l, limb, inflate, side);
}

void Sculptor::wrapCentre(int l, uint32_t regions, float inflate, float extraK) {
    if (regions & bit(R_HIPS))
        for (Shape c : cover) {  // the layer below must stay inside (see `cover`)
            inflateShape(c, std::max(LAYER_GAP, inflate - coverInflate));
            add(l, c);
        }
    if (mh) {
        if (const uint32_t m = boneMask(regions, -2)) add(l, fieldShape(mh->field, m, inflate, r.chest)).k = extraK;
        return;
    }
    for (Shape s : body) {
        if (s.op != Shape::Add || !(regions & bit(s.region)) || s.side >= 0) continue;
        inflateShape(s, inflate);
        s.k += extraK;
        add(l, s);
    }
}

float Sculptor::frontZ(int l, Vec3 p) {
    Layer& L = layers[I(l)];
    L.finish();
    float z = 0.5f;
    for (int i = 0; i < 400 && z > -0.2f; ++i) {
        if (L.eval({p.x, p.y, z}, 0) < 0) break;
        z -= 0.002f;
    }
    return z;  // torso bones are axis aligned in the bind pose: local z == world z
}

float Sculptor::outerZ(Vec3 p, float dir) {
    for (Layer& L : layers) L.finish();
    float z = 0.6f * dir;
    for (int i = 0; i < 300; ++i, z -= 0.002f * dir) {
        const Vec3 q{p.x, p.y, z};
        for (const Layer& L : layers)
            if (q.x >= L.lo.x && q.x <= L.hi.x && q.y >= L.lo.y && q.y <= L.hi.y && q.z >= L.lo.z && q.z <= L.hi.z && L.eval(q, 0) < 0) return z;
    }
    return z;
}

const Loft& Sculptor::makeLoft(int l, Vec3 o, Vec3 axis, Vec3 front, float t0, float t1, const LoftStyle& st, int angles) {
    Layer src = layers[I(l)];
    src.finish();
    Loft lf;
    lf.o = o;
    lf.ay = normalize(axis);
    lf.az = normalize(front - lf.ay * dot(front, lf.ay));
    lf.ax = cross(lf.ay, lf.az);
    // the layer's extent along the axis
    float lo = 1e9f, hi = -1e9f;
    for (int k = 0; k < 8; ++k) {
        const Vec3 c{k & 1 ? src.hi.x : src.lo.x, k & 2 ? src.hi.y : src.lo.y, k & 4 ? src.hi.z : src.lo.z};
        const float t = dot(c - o, lf.ay);
        lo = std::min(lo, t), hi = std::max(hi, t);
    }
    t0 = std::max(t0, lo), t1 = std::min(t1, hi);
    const int nt = std::max(2, int(std::ceil((t1 - t0) / 0.01f)) + 1), na = angles;
    std::vector<float> R(size_t(nt) * size_t(na), 0.0f);
    std::vector<uint8_t> hit(size_t(nt), 0);
    // rays march outwards from the axis to the first exit (arms and legs beside the torso are not part of it); each
    // ring takes the largest radius over its footprint along the axis, so bumps between rings stay inside
    const float dt0 = (t1 - t0) / float(nt - 1);
    for (int i = 0; i < nt; ++i) {
        int hits = 0;
        for (int j = 0; j < na; ++j) {
            const Vec3 d = lf.dir(2 * PI * float(j) / float(na));
            float best = -1;
            for (float sub : {-0.5f, 0.0f, 0.5f}) {
                const Vec3 c = o + lf.ay * (t0 + dt0 * (float(i) + sub));
                if (src.eval(c, 0) >= 0) continue;  // the axis is outside the surface here
                float rho = 0, next = 0.004f;
                while (next < st.rmax && src.eval(c + d * next, 0) < 0) rho = next, next += 0.004f;
                float a = rho, b = next;  // inside, outside
                for (int k = 0; k < 6; ++k) {
                    const float m = (a + b) * 0.5f;
                    (src.eval(c + d * m, 0) < 0 ? a : b) = m;
                }
                best = std::max(best, (a + b) * 0.5f);
            }
            if (best < 0) continue;
            R[size_t(i) * size_t(na) + size_t(j)] = best;
            ++hits;
        }
        hit[size_t(i)] = hits == na;
    }
    // keep the rings that hit the surface
    int first = 0, last = nt - 1;
    while (first < nt - 1 && !hit[size_t(first)]) ++first;
    while (last > first && !hit[size_t(last)]) --last;
    if (last - first < 1) last = std::min(first + 1, nt - 1), first = std::max(0, last - 1);
    const float ft0 = t0 + (t1 - t0) * float(first) / float(nt - 1), ft1 = t0 + (t1 - t0) * float(last) / float(nt - 1);
    lf.nt = last - first + 1;
    lf.na = na;
    lf.t0 = ft0, lf.t1 = ft1;
    lf.r.assign(R.begin() + ptrdiff_t(first) * na, R.begin() + ptrdiff_t(last + 1) * na);
    auto at = [&](int i, int j) -> float& { return lf.r[size_t(i) * size_t(na) + size_t((j % na + na) % na)]; };
    for (int j = 0; j < na; ++j)  // rays that missed (the axis left the surface): nearest ring that hit
        for (int i = 0; i < lf.nt; ++i) {
            if (at(i, j) > 0) continue;
            for (int k = 1; k < lf.nt; ++k) {
                if (i - k >= 0 && at(i - k, j) > 0) { at(i, j) = at(i - k, j); break; }
                if (i + k < lf.nt && at(i + k, j) > 0) { at(i, j) = at(i + k, j); break; }
            }
        }
    const std::vector<float> raw = lf.r;
    // convex rings: radius of the 2D hull along each ray (rays leave the axis, which lies inside the section)
    if (st.convex)
        for (int i = 0; i < lf.nt; ++i) {
            std::vector<std::pair<float, float>> pts;
            for (int j = 0; j < na; ++j) {
                const float a = 2 * PI * float(j) / float(na), rr = at(i, j);
                pts.push_back({rr * std::sin(a), rr * std::cos(a)});
            }
            std::sort(pts.begin(), pts.end());
            std::vector<std::pair<float, float>> h(pts.size() * 2);
            size_t k = 0;
            auto crossz = [](std::pair<float, float> O, std::pair<float, float> A, std::pair<float, float> Bp) {
                return (A.first - O.first) * (Bp.second - O.second) - (A.second - O.second) * (Bp.first - O.first);
            };
            for (size_t q = 0; q < pts.size(); ++q) {
                while (k >= 2 && crossz(h[k - 2], h[k - 1], pts[q]) <= 0) --k;
                h[k++] = pts[q];
            }
            for (size_t q = pts.size() - 1, lower = k + 1; q > 0; --q) {
                while (k >= lower && crossz(h[k - 2], h[k - 1], pts[q - 1]) <= 0) --k;
                h[k++] = pts[q - 1];
            }
            h.resize(k > 0 ? k - 1 : 0);
            if (h.size() < 3) continue;
            for (int j = 0; j < na; ++j) {
                const float a = 2 * PI * float(j) / float(na), dx = std::sin(a), dz = std::cos(a);
                if (std::min(a, 2 * PI - a) > st.hullArc) continue;
                float best = 1e9f;
                for (size_t e = 0; e < h.size(); ++e) {
                    const auto A = h[e], Bq = h[(e + 1) % h.size()];
                    const float nx = Bq.second - A.second, nz = -(Bq.first - A.first);  // outward for a ccw hull
                    const float nd = nx * dx + nz * dz;
                    if (std::abs(nd) < 1e-9f) continue;
                    const float tt = (nx * A.first + nz * A.second) / nd;
                    if (tt > 0) best = std::min(best, tt);
                }
                if (best < 1e8f) at(i, j) = std::max(at(i, j), best);
            }
        }
    // fall: going down the axis the radius shrinks at most `drop` per metre (and going up at most `rise`)
    const float dt = (lf.t1 - lf.t0) / float(lf.nt - 1);
    for (int i = lf.nt - 2; i >= 0; --i)
        for (int j = 0; j < na; ++j) at(i, j) = std::max(at(i, j), at(i + 1, j) - st.drop * dt);
    for (int i = 1; i < lf.nt; ++i)
        for (int j = 0; j < na; ++j) at(i, j) = std::max(at(i, j), at(i - 1, j) - st.rise * dt);
    const std::vector<float> sampled = lf.r;
    for (int pass = 0; pass < st.smooth; ++pass) {
        const std::vector<float> o2 = lf.r;
        auto oa = [&](int i, int j) { return o2[size_t(std::clamp(i, 0, lf.nt - 1)) * size_t(na) + size_t((j % na + na) % na)]; };
        for (int i = 0; i < lf.nt; ++i)
            for (int j = 0; j < na; ++j) {
                float sum = 0;
                for (int di = -1; di <= 1; ++di)
                    for (int dj = -1; dj <= 1; ++dj) sum += oa(i + di, j + dj);
                at(i, j) = sum / 9.0f;
            }
    }
    // the blur must not cut into the sampled surface: lift each ring by its largest deficit (itself smoothed
    // along the axis), which keeps the blurred shape instead of reintroducing the creases with a max()
    if (st.smooth > 0) {
        std::vector<float> lift(size_t(lf.nt), 0.0f);
        for (int i = 0; i < lf.nt; ++i)
            for (int j = 0; j < na; ++j) lift[size_t(i)] = std::max(lift[size_t(i)], sampled[size_t(i) * size_t(na) + size_t(j)] - at(i, j));
        std::vector<float> l2 = lift;
        for (int i = 0; i < lf.nt; ++i)
            for (int k = -2; k <= 2; ++k) l2[size_t(i)] = std::max(l2[size_t(i)], lift[size_t(std::clamp(i + k, 0, lf.nt - 1))] * (1 - 0.3f * float(std::abs(k))));
        for (int i = 0; i < lf.nt; ++i)
            for (int j = 0; j < na; ++j) at(i, j) += l2[size_t(i)];
    }
    for (int i = 0; i < lf.nt; ++i) {
        const float t = float(i) * dt, fl = st.flareLen > 0 ? st.flareLen : 1;
        const float flare = st.flare0 * std::max(0.0f, 1 - t / fl) * std::max(0.0f, 1 - t / fl) +
                            st.flare1 * std::max(0.0f, 1 - (lf.t1 - lf.t0 - t) / fl) * std::max(0.0f, 1 - (lf.t1 - lf.t0 - t) / fl);
        for (int j = 0; j < na; ++j) {
            const float a = 2 * PI * float(j) / float(na), off = std::min(a, 2 * PI - a);
            const float ridge = st.ridge > 0 ? st.ridge * std::max(0.0f, 1 - off / st.ridgeW) : 0;
            at(i, j) += st.offset + flare + ridge;
        }
        const float ta = lf.t0 + t;
        if (ta > st.fade0) {
            const float f = std::clamp((ta - st.fade0) / std::max(st.fade1 - st.fade0, 1e-4f), 0.0f, 1.0f), w = f * f * (3 - 2 * f);
            for (int j = 0; j < na; ++j) at(i, j) = mix(at(i, j), raw[size_t(i) * size_t(na) + size_t(j)] + st.offset, w);
        }
    }
    lofts.push_back(std::move(lf));
    return lofts.back();
}

Shape Sculptor::loftShape(const Loft& lf, float inflate, int bone) const {
    Shape s;
    s.kind = Shape::LoftK;
    s.loft = &lf;
    s.r = {inflate, 0, 0};
    s.c = lf.o + lf.ay * ((lf.t0 + lf.t1) * 0.5f);
    s.ax = lf.ax, s.ay = lf.ay, s.az = lf.az;
    s.bone = bone;
    return s;
}

namespace {
/** Middle of a torso layer's section (the bones lie near the back): average front/back midpoint at x = 0. */
float sectionCentreZ(Layer& L, float y0, float y1, float fallback) {
    L.finish();
    float zs = 0;
    int n = 0;
    for (int k = 0; k < 5; ++k) {
        const float y = mix(y0, y1, float(k) / 4.0f);
        float zf = 0.4f, zb = -0.4f;
        while (zf > -0.4f && L.eval({0, y, zf}, 0) >= 0) zf -= 0.003f;
        while (zb < zf && L.eval({0, y, zb}, 0) >= 0) zb += 0.003f;
        if (zf > zb) zs += (zf + zb) * 0.5f, ++n;
    }
    return n ? zs / float(n) : fallback;
}
}  // namespace

const Loft& Sculptor::drapeTorso(int l, const LoftStyle& style) {
    const Vec3 pv = B[I(r.pelvis)].transformPoint({0, 0, 0}), ch = B[I(r.chest)].transformPoint({0, 0, 0});
    const Vec3 o{0, 0, sectionCentreZ(layers[I(l)], pv.y, ch.y + 0.08f, (pv.z + ch.z) * 0.5f)};
    // over the shoulders the garment returns to the shape it wraps (a hull there would make a box of the
    // trapezius and the neck): the loft fades back to the sampled surface, the original shapes take over above
    LoftStyle st = style;
    const float sh = B[I(r.upperArm[0])].transformPoint({0, 0, 0}).y;  // shoulder joint
    st.fade0 = std::min(st.fade0, sh - 0.09f), st.fade1 = std::min(st.fade1, sh + 0.01f);
    const Loft& lf = makeLoft(l, o, {0, 1, 0}, {0, 0, 1}, -1e9f, 1e9f, st);
    std::vector<Shape> keep = std::move(layers[I(l)].shapes);
    layers[I(l)].shapes.assign(1, loftShape(lf, 0, r.chest));
    for (const Shape& k : keep)
        if (k.op == Shape::Add) layers[I(l)].shapes.push_back(k);
    for (const Shape& k : keep)  // a layer may carry cuts already
        if (k.op != Shape::Add) layers[I(l)].shapes.push_back(k);
    layers[I(l)].lo = Vec3{1e9f, 1e9f, 1e9f}, layers[I(l)].hi = Vec3{-1e9f, -1e9f, -1e9f};
    return lf;
}

const Loft& Sculptor::torsoLoft(uint32_t regions, float inflate, float y0, float y1, const LoftStyle& style) {
    const Vec3 pv = B[I(r.pelvis)].transformPoint({0, 0, 0}), ch = B[I(r.chest)].transformPoint({0, 0, 0});
    const int l = layer(SKIN, 0.01f);  // scratch layer
    wrapCentre(l, regions, inflate);
    const float a = std::max(y0, pv.y), b = std::min(y1, ch.y + 0.08f);
    const Vec3 o{0, 0, sectionCentreZ(layers[I(l)], a, std::max(a, b), (pv.z + ch.z) * 0.5f)};
    const Loft& lf = makeLoft(l, o, {0, 1, 0}, {0, 0, 1}, y0, y1, style);
    layers.pop_back();
    return lf;
}

const Loft& Sculptor::layerLoft(int l, float y0, float y1, const LoftStyle& style) {
    const Vec3 pv = B[I(r.pelvis)].transformPoint({0, 0, 0});
    const Vec3 o{0, 0, sectionCentreZ(layers[I(l)], y0, y1, pv.z)};
    return makeLoft(l, o, {0, 1, 0}, {0, 0, 1}, y0, y1, style);
}

const Loft& Sculptor::limbLoft(uint32_t regions, int side, int bone, float y0, float y1, float inflate, const LoftStyle& style) {
    const int l = layer(SKIN, 0.01f);  // scratch layer
    wrap(l, regions, inflate, side);
    const Vec3 o = P(bone, {0, 0, 0});
    const Loft& lf = makeLoft(l, o, D(bone, {0, -1, 0}), D(bone, {0, 0, 1}), -y0, -y1, style);
    layers.pop_back();
    return lf;
}

// ------------------------------------------------------------------ anatomy

void Sculptor::buildBody() {
    const float f = ph.fem, g = ph.gaunt, fat = ph.fat, fp = pos(fat);
    const float m = 1 + 0.22f * ph.bulk - 0.18f * g;
    const float shoulderM = m * (1 - 0.12f * f) * ph.shoulders;
    const float am = m * ph.arms, lm = m * ph.legs, girth = 1 + 0.1f * fat;
    const float femT = std::clamp((f - 0.3f) / 0.4f, 0.0f, 1.0f);
    // ---- torso (front = +Z)
    anat(ell(r.pelvis, {0, -0.01f, -0.005f}, {(0.152f + 0.036f * f) * ph.hips * (1 + 0.06f * fp), 0.105f, (0.108f + 0.006f * f) * girth}), R_HIPS);
    anat(ell(r.spine, {0, 0.0f, 0.008f},
             {((0.13f - 0.024f * f) * (1 + 0.1f * ph.bulk) - 0.02f * g) * ph.waist * (1 + 0.12f * fp), 0.12f, (0.1f + 0.012f * ph.bulk - 0.015f * g) * girth},
             0.07f),
         R_TORSO);
    if (fat > 0.1f) anat(ell(r.spine, {0, -0.03f, 0.03f + 0.03f * fat}, {0.11f * ph.waist, 0.1f, 0.075f}, 0.06f), R_TORSO);  // belly
    anat(ell(r.chest, {0, 0.025f, 0.0f}, {0.158f * shoulderM, 0.175f, 0.112f * (1 + 0.1f * ph.bulk) * girth}, 0.07f), R_TORSO);
    anat(ell(r.chest, {0, 0.06f, -0.03f}, {(0.184f - 0.01f * f) * shoulderM, 0.12f, 0.09f * m}, 0.05f), R_TORSO);  // lats / upper back
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        // pectorals blending into breasts along the build slider
        const float chestK = 1 + (0.2f + 0.15f * femT) * ph.chest + 0.15f * fp;
        const Vec3 c = mix(Vec3{sx * 0.068f, 0.075f, 0.06f}, Vec3{sx * 0.071f, 0.047f, 0.074f}, femT);
        const Vec3 rad = mix(Vec3{0.075f, 0.055f, 0.045f} * m, Vec3{0.066f, 0.064f, 0.058f}, femT) * chestK;
        anat(ell(r.chest, c, rad, mix(0.045f, 0.05f, femT)), R_TORSO);
        // trapezius: neck to shoulder
        anat(cone(r.neck, {0, 0.01f, -0.025f}, r.shoulder[I(s)], {-sx * 0.02f, -0.005f, -0.015f}, 0.048f * shoulderM, 0.04f * shoulderM, 0.06f), R_TORSO);
        anat(ell(r.pelvis, {sx * 0.068f * ph.hips, -0.072f, -0.062f - 0.004f * f}, Vec3{0.074f + 0.012f * f, 0.085f, 0.068f + 0.01f * f} * girth, 0.04f), R_HIPS);  // glutes
    }
    anat(cone(r.neck, {0, -0.05f, -0.008f}, r.head, {0, 0.035f, 0.0f}, (0.056f * (1 + 0.18f * ph.bulk - 0.15f * f) - 0.006f * g) * ph.neck,
              (0.047f - 0.007f * f) * ph.neck, 0.035f),
         R_NECK);

    // ---- limbs
    const float footLen = rat() ? 0.124f : 0.112f;
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        const size_t i = I(s);
        anat(ell(r.upperArm[i], {sx * 0.012f, -0.045f, 0}, Vec3{0.058f, 0.08f, 0.06f} * shoulderM, 0.045f), R_UPPERARM, s);  // deltoid
        anat(cone(r.upperArm[i], {0, 0, 0}, r.foreArm[i], {0, 0, 0}, 0.048f * am * girth, 0.039f * am, 0.03f), R_UPPERARM, s);
        anat(ell(r.upperArm[i], {0, -0.14f, 0.016f}, Vec3{0.04f, 0.075f, 0.038f} * am, 0.03f), R_UPPERARM, s);   // biceps
        anat(ell(r.upperArm[i], {0, -0.12f, -0.018f}, Vec3{0.04f, 0.085f, 0.036f} * (am * girth), 0.03f), R_UPPERARM, s);  // triceps
        anat(cone(r.foreArm[i], {0, 0, 0}, r.hand[i], {0, 0, 0}, 0.042f * am, 0.028f * ph.arms, 0.03f), R_FOREARM, s);
        anat(ell(r.foreArm[i], {0, -0.075f, 0.004f}, Vec3{0.044f, 0.075f, 0.038f} * am, 0.035f), R_FOREARM, s);
        // fist (closed around a grip along the hand's +Z), knuckles, thumb
        const int h = r.hand[i];
        anat(box(h, {0, -0.056f, 0.006f}, {0.025f, 0.043f, 0.045f}, 0.019f, 0.022f), R_HAND, s);
        anat(cone(h, {0, -0.092f, -0.034f}, h, {0, -0.092f, 0.042f}, 0.016f, 0.016f, 0.012f), R_HAND, s);
        anat(cone(h, {-sx * 0.019f, -0.035f, 0.03f}, h, {-sx * 0.012f, -0.062f, 0.052f}, 0.013f, 0.011f, 0.01f), R_HAND, s);

        anat(cone(r.thigh[i], {0, 0.02f, 0}, r.shin[i], {0, 0, 0}, 0.086f * lm * (1 + 0.06f * f) * girth, 0.054f * ph.legs, 0.04f), R_THIGH, s);
        anat(ell(r.thigh[i], {0, -0.17f, 0.024f}, Vec3{0.066f, 0.15f, 0.058f} * lm, 0.045f), R_THIGH, s);  // quadriceps
        anat(ell(r.thigh[i], {0, -0.2f, -0.028f}, Vec3{0.058f, 0.14f, 0.05f} * lm, 0.04f), R_THIGH, s);    // hamstrings
        anat(ell(r.shin[i], {0, -0.005f, 0.03f}, {0.044f, 0.048f, 0.036f}, 0.03f), R_SHIN, s);             // knee
        anat(cone(r.shin[i], {0, 0, 0}, r.foot[i], {0, 0, 0}, 0.054f * ph.legs, 0.035f, 0.03f), R_SHIN, s);
        anat(ell(r.shin[i], {0, -0.11f, -0.026f}, Vec3{0.048f, 0.1f, 0.046f} * lm, 0.035f), R_SHIN, s);  // calf
        anat(box(r.foot[i], {0, -0.046f, footLen - 0.064f}, {0.044f, 0.034f, footLen}, 0.03f, 0.03f), R_FOOT, s);
        anat(ell(r.foot[i], {0, -0.045f, -0.02f}, {0.036f, 0.036f, 0.042f}, 0.02f), R_FOOT, s);
    }
    if (g > 0.5f)  // ribs showing through
        for (int i = 0; i < 4; ++i)
            for (int s = 0; s < 2; ++s) {
                const float sx = SX(s), y = 0.08f - 0.045f * float(i);
                anat(cone(r.chest, {sx * 0.035f, y, 0.1f - 0.004f * float(i)}, r.chest, {sx * 0.13f, y - 0.03f, 0.05f}, 0.009f, 0.007f, 0.012f), R_TORSO);
            }

    switch (look.species) {
        case Species::Ratfolk: ratHead(); break;
        case Species::Automaton:  // proxy skull for skin weights; the visible head is part of the chassis
            anat(ell(r.head, {0, 0.115f, -0.005f}, {0.078f, 0.095f, 0.1f}), R_HEAD);
            break;
        default: humanHead(); break;
    }
}

void Sculptor::humanHead() {
    // Head joint = top of the neck; face towards +Z. Adult proportions at the average sliders: chin
    // y -0.01, crown 0.208, eyes at half height, facial thirds brow 0.115 / nose base 0.053 / chin; the
    // mouth a third of the way from nose to chin.
    const Appearance& a = look;
    const float f = ph.fem, g = ph.gaunt, fp = pos(ph.fat);
    const float age = a.s(SL_AGE), old = pos(age - 0.5f) * 2, young = pos(0.5f - age) * 2;
    const int hd = r.head;
    const float fw = 1 + 0.07f * a.c(SL_FACE_WIDTH);
    const float low = -0.006f * a.c(SL_FACE_LENGTH);                  // lower face shift
    const float chinY = low - 0.005f * a.c(SL_CHIN_LENGTH), chinZ = 0.006f * a.c(SL_CHIN_JUT);
    const float jawC = a.c(SL_JAW), cb = a.c(SL_CHEEKBONES);
    const float cheeks = 1 + 0.15f * a.c(SL_CHEEKS) + 0.15f * fp + 0.08f * young;
    const float browH = 0.004f * a.c(SL_BROW_HEIGHT), browD = a.c(SL_BROW_DEPTH);
    const float nl = a.c(SL_NOSE_LENGTH), nw = a.c(SL_NOSE_WIDTH), nb = a.c(SL_NOSE_BRIDGE), nt = a.c(SL_NOSE_TIP);
    const float mw = 1 + 0.15f * a.c(SL_MOUTH_WIDTH), my = 0.003f * a.c(SL_MOUTH_HEIGHT) + low * 0.6f;
    const float lipU = a.c(SL_LIP_UPPER), lipL = a.c(SL_LIP_LOWER);
    const float es = 1 + 0.2f * a.c(SL_EAR_SIZE), point = pos(a.c(SL_EAR_POINT));
    const float fh = a.c(SL_FOREHEAD);
    const Vec3 eyeC = face.eye;
    const float eyeK = face.eyeR / 0.0125f;

    anat(ell(hd, {0, 0.118f, -0.016f}, {0.075f - 0.003f * f, 0.09f, 0.099f + 0.003f * fh}), R_HEAD);  // cranium
    if (fh > 0) anat(ell(hd, {0, 0.142f, 0.034f}, {0.058f, 0.05f, 0.034f + 0.012f * fh}, 0.012f), R_HEAD);  // prominent forehead
    anat(ell(hd, {0, 0.074f + low * 0.5f, 0.022f}, {(0.062f - 0.005f * f - 0.005f * g) * fw, 0.074f, 0.068f}, 0.03f), R_HEAD);  // face mass
    anat(ell(hd, {0, 0.03f + low * 0.6f, 0.068f}, {0.029f - 0.002f * f, 0.024f, 0.024f}, 0.02f), R_HEAD);  // dental arch
    const float brow = (0.0098f * (1 - 0.5f * f) + 0.004f * g) * (1 + 0.35f * browD) * (1 - 0.2f * young);
    const float browZ = 0.097f + 0.003f * browD;
    const float jaw = (0.016f * (1 + 0.3f * ph.bulk - 0.32f * f) - 0.003f * g) * (1 + 0.25f * jawC);
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        anat(cone(hd, {sx * (0.048f + 0.004f * jawC - 0.004f * f) * fw, 0.04f + low * 0.5f, -0.012f}, hd, {sx * (0.014f - 0.003f * f) * fw, 0.003f + chinY, 0.068f + chinZ * 0.5f}, jaw,
                  0.015f - 0.004f * f, 0.022f - 0.006f * (1 - f)),
             R_HEAD);  // jaw
        anat(ell(hd, {sx * 0.046f * fw, 0.084f, 0.066f + 0.003f * cb}, Vec3{0.023f, 0.012f + 0.003f * g, 0.019f} * (1.12f + 0.25f * cb), 0.018f), R_HEAD);  // cheekbones
        anat(ell(hd, {sx * (0.011f - 0.0012f * f) * (1 + 0.25f * nw), 0.056f - 0.004f * nl, 0.1f + 0.002f * nl}, {(0.0079f - 0.0008f * f) * (1 + 0.15f * nw), 0.007f, 0.0072f}, 0.006f),
             R_HEAD);  // nostril wings
        anat(ell(hd, {sx * 0.077f, 0.09f, -0.008f}, Vec3{0.01f, 0.028f, 0.018f} * es, 0.008f, {0, sx * 0.25f, 0}), R_HEAD);  // ears
        if (point > 0.05f)
            anat(cone(hd, {sx * 0.079f, 0.105f * es, -0.014f}, hd, {sx * 0.088f, (0.115f + 0.028f * point) * es, -0.03f}, 0.0065f, 0.0015f, 0.006f), R_HEAD);
        anat(ell(hd, {sx * 0.04f * fw, 0.052f + low * 0.3f, 0.058f}, Vec3{0.023f - 0.004f * g, 0.023f, 0.021f} * cheeks, 0.025f), R_HEAD);  // cheeks
        anat(ell(hd, {sx * 0.056f, 0.106f, 0.042f}, {0.02f, 0.026f, 0.03f}, 0.02f), R_HEAD);  // temples
        // brow ridge, curving back towards the temples
        anat(cone(hd, {0, 0.115f + browH, browZ - brow}, hd, {sx * 0.05f, 0.117f + browH, browZ - 0.019f - brow}, brow, brow * 0.8f, 0.016f), R_HEAD);
        if (old > 0.3f)  // jowls
            anat(ell(hd, {sx * 0.04f * fw, 0.012f + chinY, 0.048f}, Vec3{0.018f, 0.015f, 0.02f} * old, 0.02f), R_HEAD);
        if (old > 0.15f)  // bags under the eyes
            anat(ell(hd, {sx * eyeC.x, eyeC.y - 0.0135f * eyeK, eyeC.z + 0.0085f}, Vec3{0.012f, 0.0042f, 0.006f} * eyeK, 0.006f), R_HEAD);
    }
    anat(ell(hd, {0, 0.006f + chinY, 0.076f + chinZ}, {0.02f - 0.0055f * f, 0.016f * (1 + 0.15f * a.c(SL_CHIN_LENGTH)), 0.017f}, 0.018f), R_HEAD);  // chin
    if (fp > 0.2f) anat(ell(hd, {0, -0.012f + chinY, 0.05f}, Vec3{0.036f, 0.02f, 0.03f} * fp, 0.03f), R_HEAD);  // double chin
    // nose: bridge, optional hump, tip
    const Vec3 tip{0, 0.06f - 0.005f * nl + 0.002f * nt, 0.108f + 0.004f * nl};
    anat(cone(hd, {0, 0.108f, 0.093f}, hd, tip + Vec3{0, 0.002f, 0.002f}, 0.0048f * (1 + 0.25f * nb), (0.0079f - 0.0017f * f) * (1 + 0.15f * nw), 0.01f),
         R_HEAD);
    if (nb > 0.05f) anat(ell(hd, {0, 0.088f, 0.1025f + 0.0015f * nl}, {0.0055f, 0.011f, 0.0035f + 0.003f * nb}, 0.006f), R_HEAD);
    anat(ell(hd, tip, {(0.0088f - 0.0018f * f) * (1 + 0.2f * nw), (0.0078f - 0.0008f * f) * (1 + 0.12f * nt), 0.0084f}, 0.006f), R_HEAD);
    // mouth
    const float lip = (1.02f + 0.24f * f - 0.3f * g) * (1 - 0.25f * old);
    lips.clear();
    lips.push_back(ell(hd, {0, 0.0345f + my, 0.0928f}, {0.0185f * mw, 0.0055f * lip * (1 + 0.35f * lipU), 0.0076f * (1 + 0.15f * lipU)}, 0.007f));  // upper lip
    lips.push_back(ell(hd, {0, 0.0212f + my, 0.0908f}, {0.0162f * mw, 0.0066f * lip * (1 + 0.35f * lipL), 0.008f * (1 + 0.15f * lipL)}, 0.007f));  // lower lip
    for (const Shape& l : lips) anat(l, R_HEAD);
    lips.push_back(cone(hd, {-0.02f * mw, 0.028f + my, 0.0985f}, hd, {0.02f * mw, 0.028f + my, 0.0985f}, 0.0014f, 0.0014f, 0.0025f).sub());  // mouth line
    anat(lips.back(), R_HEAD);
    anat(ell(hd, {0, 0.0135f + (my + chinY) * 0.5f, 0.097f}, {0.012f, 0.004f, 0.006f}, 0.006f).sub(), R_HEAD);  // dimple under the lower lip
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        anat(ell(hd, {sx * eyeC.x, eyeC.y, eyeC.z + 0.014f}, Vec3{0.016f, 0.0105f + 0.003f * g + 0.0015f * old, 0.0075f} * eyeK, 0.01f).sub(), R_HEAD);  // sockets
        if (g > 0) anat(ell(hd, {sx * 0.05f, 0.045f, 0.07f}, Vec3{0.018f, 0.025f, 0.02f} * std::min(g * 1.5f, 1.0f), 0.02f).sub(), R_HEAD);  // hollow cheeks
        if (old > 0.1f)  // nasolabial folds
            anat(cone(hd, {sx * 0.017f * (1 + 0.2f * nw), 0.055f, 0.099f}, hd, {sx * 0.025f * mw, 0.022f + my, 0.088f}, 0.0018f * old, 0.0012f * old, 0.004f)
                     .sub(),
                 R_HEAD);
    }
    // eyelids: a skin shell around each eyeball with an almond-shaped opening (outer corner a little higher)
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        const Vec3 c{sx * eyeC.x, eyeC.y, eyeC.z};
        anat(ell(hd, c, V(face.eyeR + 0.0026f), 0.005f), R_HEAD);
        anat(ell(hd, c + Vec3{0, -0.0006f, 0.0125f * eyeK}, {0.0135f * eyeK, face.lidOpen, 0.0095f * eyeK}, 0.0015f, {0, 0, sx * face.eyeTilt}).sub(), R_HEAD);
    }
}

void Sculptor::ratHead() {
    // Rodent skull: rounded cranium, long tapering muzzle with whisker pads, small lower jaw. The ears,
    // nose, teeth and whiskers are separate layers (skin()).
    const Appearance& a = look;
    const int hd = r.head;
    const float ml = 0.045f + 0.04f * a.s(SL_MUZZLE);
    const float fw = 1 + 0.07f * a.c(SL_FACE_WIDTH), fl = a.c(SL_FACE_LENGTH), jawC = a.c(SL_JAW), cheeks = 1 + 0.15f * a.c(SL_CHEEKS) + 0.12f * pos(ph.fat);
    anat(ell(hd, {0, 0.116f, -0.024f}, {0.068f * fw, 0.082f, 0.09f}), R_HEAD);                              // cranium
    anat(ell(hd, {0, 0.084f, 0.02f}, {0.056f * fw, 0.06f, 0.062f}, 0.03f), R_HEAD);                         // face mass
    anat(cone(hd, {0, 0.088f, 0.035f}, hd, {0, 0.07f - 0.004f * fl, 0.072f + ml}, 0.046f * fw, 0.016f, 0.03f), R_HEAD);  // muzzle
    anat(cone(hd, {0, 0.06f, 0.0f}, hd, {0, 0.046f - 0.004f * fl, 0.05f + ml * 0.85f}, 0.03f * (1 + 0.2f * jawC), 0.011f, 0.02f), R_HEAD);  // lower jaw
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        anat(ell(hd, {sx * 0.019f, 0.066f - 0.003f * fl, 0.058f + ml * 0.8f}, Vec3{0.018f, 0.015f, 0.02f} * cheeks, 0.012f), R_HEAD);  // whisker pads
        anat(ell(hd, {sx * 0.04f * fw, 0.07f, 0.03f}, Vec3{0.03f, 0.03f, 0.035f} * cheeks, 0.025f), R_HEAD);                          // cheeks
        anat(ell(hd, {sx * face.eye.x, face.eye.y + 0.014f + 0.004f * a.c(SL_BROW_HEIGHT), face.eye.z - 0.008f},
                 Vec3{0.022f, 0.012f, 0.02f} * (1 + 0.3f * a.c(SL_BROW_DEPTH)), 0.018f),
             R_HEAD);  // brow
        // bead eyes in shallow sockets, with lids
        const Vec3 c{sx * face.eye.x, face.eye.y, face.eye.z};
        const Vec3 out = normalize(Vec3{sx * 0.55f, 0.05f, 1.0f});
        anat(ell(hd, c + out * 0.008f, V(face.eyeR * 1.15f), 0.008f).sub(), R_HEAD);
        anat(ell(hd, c, V(face.eyeR + 0.0022f), 0.004f), R_HEAD);
        anat(ell(hd, c + out * (face.eyeR * 0.95f), {face.eyeR * 1.05f, face.lidOpen, face.eyeR * 0.75f}, 0.0015f, {0, sx * 0.5f, sx * face.eyeTilt}).sub(), R_HEAD);
    }
    anat(cone(hd, {-0.012f, 0.052f - 0.004f * fl, 0.05f + ml * 0.8f}, hd, {0.012f, 0.052f - 0.004f * fl, 0.05f + ml * 0.8f}, 0.002f, 0.002f, 0.003f).sub(),
         R_HEAD);  // mouth line
}

void Sculptor::skin() {
    if (automaton()) return;  // everything visible is chassis
    if (mh) {  // the MakeHuman mesh is the skin; its field stays as an invisible proxy for occlusion
        const int px = layer(SKIN, 0.011f);
        layers[I(px)].proxy = true;
        add(px, fieldShape(mh->field, 0xffffffffu, 0, r.chest));
        return;
    }
    const int hd = r.head;
    // head and neck at a fine resolution
    const int h = layer(SKIN, rat() ? 0.0035f : 0.003f);
    for (const Shape& s : body)
        if (s.region == R_HEAD || s.region == R_NECK) add(h, s);
    const int e = layer(EYES, rat() ? 0.003f : 0.0035f);
    for (int s = 0; s < 2; ++s) add(e, ell(hd, {SX(s) * face.eye.x, face.eye.y, face.eye.z}, V(face.eyeR)));
    faceDetails(h);

    // body: one surface so the joints blend; mechanical limbs are cut off at their sockets
    const int b = layer(SKIN, 0.011f);
    for (const Shape& s : body) {
        if (s.region == R_HEAD || s.region == R_NECK) continue;
        if (s.side >= 0) {
            const uint32_t rb = bit(s.region);
            if (mechArm[s.side] && (rb & (bit(R_FOREARM) | bit(R_HAND)))) continue;
            if (mechLeg[s.side] && (rb & bit(R_FOOT))) continue;
            if (rat() && (rb & (bit(R_HAND) | bit(R_FOOT)))) continue;  // bare paws
        }
        add(b, s);
    }
    for (int s = 0; s < 2; ++s) {
        if (mechArm[s]) add(b, box(r.upperArm[I(s)], {0, -0.4f, 0}, {0.075f, 0.27f, 0.08f}, 0.01f, 0.004f)).sub();
        if (mechLeg[s]) add(b, box(r.shin[I(s)], {0, -0.33f, 0.04f}, {0.085f, 0.27f, 0.2f}, 0.01f, 0.004f)).sub();
    }
    if (!rat()) return;

    // ---- ratfolk extras
    const Appearance& a = look;
    const float ml = 0.045f + 0.04f * a.s(SL_MUZZLE), fl = a.c(SL_FACE_LENGTH);
    // paws
    for (int s = 0; s < 2; ++s) {
        if (!mechArm[s]) {
            const int l = layer(FLESH, 0.0075f);
            wrap(l, bit(R_HAND), -0.002f, s);
            const int c = layer(TRIM, 0.003f);  // claws
            for (int k = 0; k < 4; ++k)
                add(c, cone(r.hand[I(s)], {0, -0.1f, -0.03f + 0.02f * float(k)}, r.hand[I(s)], {0, -0.078f, -0.026f + 0.02f * float(k)}, 0.0035f, 0.001f, 0))
                    .rigid(r.hand[I(s)]);
        }
        if (!mechLeg[s]) {
            const int l = layer(FLESH, 0.008f);
            wrap(l, bit(R_FOOT), -0.002f, s);
        }
    }
    // big round ears: a cupped fur disc with a pink inner ear
    const float es = 1 + 0.25f * a.c(SL_EAR_SIZE), tall = 1 + 0.3f * pos(a.c(SL_EAR_POINT));
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        const Vec3 euler{-0.1f, sx * 0.55f, -sx * 0.3f};
        const Vec3 n = Quat::euler(euler.x, euler.y, euler.z).rotate({0, 0, 1});
        const Vec3 c{sx * 0.058f, 0.168f + 0.01f * (es - 1), -0.03f};
        const Vec3 rad = Vec3{0.046f * es, 0.05f * es * tall, 0.012f};
        const int l = layer(SKIN, 0.0035f);
        add(l, ell(hd, c, rad, 0, euler)).rigid(hd);
        add(l, ell(hd, c + n * 0.012f, {rad.x * 0.8f, rad.y * 0.82f, 0.008f}, 0.003f, euler)).sub();
        add(l, ell(hd, c - Vec3{sx * 0.012f, 0.03f, 0}, {0.02f, 0.025f, 0.018f}, 0.02f)).rigid(hd);  // ear base
        const int in = layer(FLESH, 0.003f);
        add(in, ell(hd, c + n * 0.0055f, {rad.x * 0.78f, rad.y * 0.8f, 0.0035f}, 0, euler)).rigid(hd);
    }
    // nose, brass-capped incisors
    const Vec3 tip{0, 0.072f - 0.004f * fl, 0.084f + ml};
    const int nose = layer(FLESH, 0.0025f);
    add(nose, ell(hd, tip, {0.0125f, 0.01f, 0.01f}, 0)).rigid(hd);
    for (int s = 0; s < 2; ++s) add(nose, ell(hd, tip + Vec3{SX(s) * 0.005f, -0.002f, 0.009f}, {0.0026f, 0.002f, 0.003f}, 0.002f)).sub();  // nostrils
    const int teeth = layer(TRIM, 0.0022f);
    for (int s = 0; s < 2; ++s)
        add(teeth, box(hd, {SX(s) * 0.0042f, 0.046f - 0.004f * fl, 0.067f + ml}, {0.0038f, 0.0085f, 0.0028f}, 0.0012f, 0, {0.25f, 0, 0})).rigid(hd);
    // whiskers: thin rigid strands fanning out from the pads
    const int count = int(a.s(SL_WHISKERS) * 4.99f);
    for (int s = 0; s < 2; ++s)
        for (int k = 0; k < count; ++k) {
            const float sx = SX(s), t = count > 1 ? float(k) / float(count - 1) : 0.5f;
            const Vec3 root{sx * 0.03f, 0.069f - 0.004f * fl - 0.01f * t, 0.062f + ml * 0.8f + 0.008f * t};
            const Vec3 dir{sx * 1.0f, 0.25f - 0.5f * t, 0.35f - 0.2f * t};
            attach(hd, makeLimb(0.0011f, 0.0003f, (0.075f + 0.03f * std::sin(t * 3.0f)) * headScale, 4),
                   Mat4::translate(root * headScale) * Mat4::rotate(downTo(dir)), HAIR);
        }
    // naked tail, curving down and trailing behind (rigid to the pelvis)
    const float L = 0.5f + 0.6f * a.s(SL_TAIL);
    const int tail = layer(FLESH, 0.006f);
    const Vec3 p0{0, -0.03f, -0.1f}, p1{0, -0.12f, -0.12f - 0.4f * L}, p2{0.05f * L, -0.93f, -0.16f - 0.55f * L};
    auto bez = [&](float t) { return p0 * ((1 - t) * (1 - t)) + p1 * (2 * t * (1 - t)) + p2 * (t * t); };
    constexpr int SEG = 9;
    for (int k = 0; k < SEG; ++k) {
        const float t0 = float(k) / SEG, t1 = float(k + 1) / SEG;
        add(tail, cone(r.pelvis, bez(t0), r.pelvis, bez(t1), 0.026f * (1 - t0) + 0.005f, 0.026f * (1 - t1) + 0.005f, 0.01f)).rigid(r.pelvis);
    }
}

Vec3 Sculptor::headSurface(int onLayer, Vec3 p, Vec3 dir) {
    Layer& L = layers[I(onLayer)];
    L.finish();
    Vec3 q = p + dir * 0.03f;
    for (int i = 0; i < 160; ++i, q -= dir * 0.0005f)
        if (L.eval(P(r.head, q), 0) < 0) return q;
    return p;
}

namespace {
/** Point where a ray from the eye centre (head-local) leaves the lid opening, by bisection on its spread. */
Vec3 lidEdge(const Sculptor& S, const Shape& opening, Vec3 c, float R, Vec3 fwd, Vec3 right, Vec3 up, float theta) {
    float lo = 0, hi = 4;
    auto at = [&](float rho) { return c + normalize(fwd + (right * std::cos(theta) + up * std::sin(theta)) * rho) * R; };
    for (int i = 0; i < 24; ++i) {
        const float mid = (lo + hi) * 0.5f;
        (opening.dist(S.P(S.r.head, at(mid))) < 0 ? lo : hi) = mid;
    }
    return at(lo);
}
}  // namespace

void Sculptor::faceDetails(int headLayer) {
    const Appearance& a = look;
    const int hd = r.head;
    const float f = ph.fem;
    const float eyeK = face.eyeR / 0.0125f;

    // ---- lashes / eyeliner along the upper lid edge, thicker towards the outer corner, a flick on bold settings
    const float lashes = a.s(SL_LASHES);
    if (lashes > 0.04f) {
        const int l = layer(LASH, 0.0008f);
        for (int s = 0; s < 2; ++s) {
            const float sx = SX(s);
            const Vec3 c{sx * face.eye.x, face.eye.y, face.eye.z};
            Shape opening;
            Vec3 fwd{0, 0, 1};
            float R;
            if (rat()) {
                fwd = normalize(Vec3{sx * 0.55f, 0.05f, 1.0f});
                opening = ell(hd, c + fwd * (face.eyeR * 0.95f), {face.eyeR * 1.05f, face.lidOpen, face.eyeR * 0.75f}, 0.0015f, {0, sx * 0.5f, sx * face.eyeTilt});
                R = face.eyeR + 0.0022f;
            } else {
                opening = ell(hd, c + Vec3{0, -0.0006f, 0.0125f * eyeK}, {0.0135f * eyeK, face.lidOpen, 0.0095f * eyeK}, 0.0015f, {0, 0, sx * face.eyeTilt});
                R = face.eyeR + 0.0026f;
            }
            const Vec3 right = normalize(cross(Vec3{0, 1, 0}, fwd)), up = cross(fwd, right);
            constexpr int N = 9;
            Vec3 prev{};
            float prevR = 0;
            for (int k = 0; k < N; ++k) {
                const float t = float(k) / float(N - 1);               // 0 inner .. 1 outer corner
                const float theta = PI * (sx > 0 ? 0.9f - 0.8f * t : 0.1f + 0.8f * t);
                const Vec3 e = lidEdge(*this, opening, c, R, fwd, right, up, theta);
                const Vec3 p = e + normalize(e - c) * 0.0003f;
                const float rad = (0.0006f + 0.0009f * lashes) * (0.55f + 0.75f * t) * (0.6f + 0.55f * f);
                if (k > 0) add(l, cone(hd, prev, hd, p, prevR, rad, 0.0008f)).rigid(hd);
                prev = p;
                prevR = rad;
            }
            if (lashes > 0.55f || (f > 0.5f && lashes > 0.3f)) {  // winged flick
                const Vec3 tipP = prev + (right * sx * 0.006f + up * 0.0028f - fwd * 0.002f) * (0.6f + 0.6f * lashes);
                add(l, cone(hd, prev, hd, tipP, prevR, 0.00035f, 0.0008f)).rigid(hd);
            }
        }
    }
    if (rat()) return;

    // ---- brows: arched (feminine) to straight and heavier (masculine), following the skin
    const float brows = a.s(SL_BROWS);
    if (brows > 0.06f) {
        const int l = layer(HAIR, 0.0014f);
        const float bh = 0.004f * a.c(SL_BROW_HEIGHT), dx = face.eye.x - 0.032f;
        const float thick = (0.35f + 1.3f * brows) * (1.15f - 0.4f * f);
        static constexpr Vec3 FEM[5] = {{0.011f, 0.117f, 0}, {0.024f, 0.1225f, 0}, {0.038f, 0.1265f, 0}, {0.048f, 0.125f, 0}, {0.058f, 0.118f, 0}};
        static constexpr Vec3 MASC[5] = {{0.011f, 0.115f, 0}, {0.025f, 0.119f, 0}, {0.04f, 0.1205f, 0}, {0.05f, 0.119f, 0}, {0.06f, 0.114f, 0}};
        static constexpr float RAD[5] = {0.0034f, 0.0031f, 0.0026f, 0.002f, 0.0011f};
        for (int s = 0; s < 2; ++s) {
            const float sx = SX(s);
            Vec3 prev{};
            for (int k = 0; k < 5; ++k) {
                const Vec3 b = mix(MASC[k], FEM[k], f);
                const Vec3 dir = normalize(Vec3{sx * (b.x + dx) * 9.0f, 0.15f, 1.0f});
                const Vec3 onSkin = headSurface(headLayer, {sx * (b.x + dx * (k > 0)), b.y + bh, 0.07f}, dir);
                const Vec3 p = onSkin - dir * 0.0006f;
                if (k > 0) add(l, cone(hd, prev, hd, p, RAD[k - 1] * thick, RAD[k] * thick, 0.0015f)).rigid(hd);
                prev = p;
            }
        }
    }

    // ---- lip tint: the lip volumes just above the skin, with the mouth line carved in
    if (!lips.empty()) {
        const int l = layer(LIPS, 0.0013f);
        for (Shape s : lips) {
            if (s.op == Shape::Add) inflateShape(s, 0.0004f);
            add(l, s).rigid(hd);
        }
    }
}

// ------------------------------------------------------------------ automaton chassis

void Sculptor::automatonChassis() {
    const Appearance& a = look;
    const int hd = r.head;
    const float p = a.s(SL_PLATING), pl = 0.004f + 0.012f * p;
    clothOffset = pl + 0.005f;
    // ---- chest plating (follows the proxy torso so clothes fit over it), furnace grille
    const int chest = layer(SKIN, 0.009f);
    wrapCentre(chest, bit(R_TORSO), pl);
    add(chest, cut(r.spine, {0, 0.06f, 0}, {0, -1, 0}, 0.006f));
    add(chest, cone(r.neck, {0, -0.1f, -0.012f}, r.neck, {0, 0.1f, 0}, 0.05f, 0.05f, 0.012f)).sub();
    const float zf = frontZ(chest, P(r.chest, {0, -0.03f, 0}));
    add(chest, box(r.chest, {0, -0.03f, zf}, {0.05f, 0.04f, 0.022f}, 0.006f, 0.004f)).sub();
    const int glow = layer(GLOW, 0.005f);
    add(glow, box(r.chest, {0, -0.03f, zf - 0.017f}, {0.048f, 0.038f, 0.006f}, 0.004f)).rigid(r.chest);
    const int bars = layer(METAL, 0.003f);
    for (int k = 0; k < 4; ++k) add(bars, box(r.chest, {-0.03f + 0.02f * float(k), -0.03f, zf - 0.007f}, {0.0042f, 0.041f, 0.0042f}, 0.0018f)).rigid(r.chest);
    const int frameL = layer(TRIM, 0.0035f);
    add(frameL, box(r.chest, {0, -0.03f, zf - 0.002f}, {0.058f, 0.048f, 0.006f}, 0.004f)).rigid(r.chest);
    add(frameL, box(r.chest, {0, -0.03f, zf}, {0.049f, 0.039f, 0.03f}, 0.003f)).sub();
    // riveted lower edge and collar
    const int band = layer(TRIM, 0.006f);
    wrapCentre(band, bit(R_TORSO), pl + 0.004f);
    add(band, cut(r.spine, {0, 0.06f, 0}, {0, -1, 0}, 0.002f));
    add(band, cut(r.spine, {0, 0.085f, 0}, {0, 1, 0}, 0.002f));
    add(band, box(r.chest, {0, -0.03f, zf + 0.02f}, {0.06f, 0.06f, 0.05f}, 0.01f)).sub();
    const int collar = layer(TRIM, 0.006f);
    add(collar, cone(r.neck, {0, -0.05f, -0.01f}, r.neck, {0, 0.0f, -0.005f}, 0.072f, 0.06f, 0.01f));
    add(collar, cone(r.neck, {0, -0.1f, -0.01f}, r.neck, {0, 0.05f, 0}, 0.044f, 0.044f, 0.004f)).sub();
    // ---- bellows waist and pelvis plate
    const float wm = ph.waist * (1 + 0.1f * ph.bulk) * (1 + 0.1f * ph.fat);
    const int bellows = layer(FLESH, 0.0065f);
    add(bellows, ell(r.spine, {0, -0.02f, 0.005f}, {0.1f * wm, 0.13f, 0.078f * wm}));
    for (int k = 0; k < 5; ++k) add(bellows, ell(r.spine, {0, -0.1f + 0.04f * float(k), 0.005f}, {0.114f * wm, 0.017f, 0.09f * wm}, 0.012f));
    const int pelvis = layer(SKIN, 0.009f);
    wrapCentre(pelvis, bit(R_HIPS), pl);
    add(pelvis, cut(r.pelvis, {0, 0.05f, 0}, {0, 1, 0}, 0.006f));
    // ---- neck hose
    const int neck = layer(FLESH, 0.005f);
    add(neck, cone(r.neck, {0, -0.04f, -0.008f}, hd, {0, 0.03f, 0}, 0.033f * ph.neck, 0.029f * ph.neck, 0));
    const int rings = layer(TRIM, 0.004f);
    for (int k = 0; k < 3; ++k) add(rings, ell(r.neck, {0, -0.01f + 0.03f * float(k), -0.006f}, {0.038f * ph.neck, 0.006f, 0.037f * ph.neck}));

    // ---- head: domed casing, faceplate with lenses and a mouth grille
    const float fw = 1 + 0.07f * a.c(SL_FACE_WIDTH), mw = 1 + 0.15f * a.c(SL_MOUTH_WIDTH), jawC = a.c(SL_JAW);
    const int head = layer(SKIN, 0.0035f);
    add(head, ell(hd, {0, 0.118f, -0.012f}, {0.076f * fw, 0.09f, 0.094f})).rigid(hd);
    add(head, box(hd, {0, 0.072f, 0.04f}, {0.06f * fw, 0.068f, 0.052f}, 0.028f, 0.02f)).rigid(hd);
    add(head, box(hd, {0, 0.112f + 0.003f * a.c(SL_BROW_HEIGHT), 0.083f}, {0.07f * fw, 0.011f, 0.018f + 0.004f * a.c(SL_BROW_DEPTH)}, 0.008f, 0.01f)).rigid(hd);
    add(head, box(hd, {0, 0.018f, 0.058f + 0.004f * a.c(SL_CHIN_JUT)}, {0.04f * (1 + 0.2f * jawC), 0.018f, 0.036f}, 0.014f, 0.016f)).rigid(hd);
    for (int s = 0; s < 2; ++s)
        add(head, ell(hd, {SX(s) * face.eye.x, face.eye.y, face.eye.z + 0.012f}, {face.eyeR * 1.25f, face.eyeR * 1.25f, 0.02f}, 0.004f)).sub();
    add(head, box(hd, {0, 0.036f, 0.098f}, {0.03f * mw, 0.012f, 0.03f}, 0.004f, 0.003f)).sub();
    const int lens = layer(EYES, 0.0028f);
    const int rim = layer(TRIM, 0.0025f);
    for (int s = 0; s < 2; ++s) {
        const Vec3 c{SX(s) * face.eye.x, face.eye.y, face.eye.z};
        add(lens, ell(hd, c, {face.eyeR, face.eyeR, face.eyeR * 0.8f})).rigid(hd);
        add(rim, ell(hd, c, V(face.eyeR + 0.004f))).shell(0.0022f).rigid(hd);
    }
    add(rim, cut(hd, {0, 0, face.eye.z + 0.001f}, {0, 0, -1}, 0.001f));
    add(rim, cut(hd, {0, 0, face.eye.z + 0.009f}, {0, 0, 1}, 0.001f));
    const int grille = layer(METAL, 0.0025f);
    for (int k = 0; k < 3; ++k) {
        const float y = 0.029f + 0.007f * float(k);
        add(grille, cone(hd, {-0.03f * mw, y, 0.089f}, hd, {0.03f * mw, y, 0.089f}, 0.0026f, 0.0026f)).rigid(hd);
    }
    add(grille, box(hd, {0, 0.036f, 0.083f}, {0.032f * mw, 0.014f, 0.004f}, 0.002f)).rigid(hd);  // back plate
    const int bolts = layer(TRIM, 0.004f);
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        add(bolts, cone(hd, {sx * 0.066f * fw, 0.088f, -0.004f}, hd, {sx * 0.084f * fw, 0.088f, -0.004f}, 0.02f, 0.016f, 0.003f)).rigid(hd);
    }
    add(bolts, box(hd, {0, 0.2f, -0.012f}, {0.008f, 0.014f, 0.075f}, 0.006f)).rigid(hd);  // crest
    // heavier plating: shoulder caps
    if (p > 0.55f)
        for (int s = 0; s < 2; ++s) {
            const int ua = r.upperArm[I(s)];
            const int l = layer(SKIN, 0.006f);
            add(l, ell(ua, {SX(s) * 0.02f, 0.0f, 0}, Vec3{0.075f, 0.065f, 0.078f} * (0.9f + 0.3f * p) * ph.shoulders, 0, {0, 0, -SX(s) * 0.3f}))
                .shell(0.005f)
                .rigid(ua, r.chest, 0.3f);
            add(l, cut(ua, {0, -0.03f, 0}, {0, -1, 0}, 0.003f));
        }
    for (int s = 0; s < 2; ++s) {
        mechArmPart(s, a.prosthetic(ProstheticSlot(P_ARM_L + s)), true);
        mechLegPart(s, a.prosthetic(ProstheticSlot(P_LEG_L + s)), true);
    }
}

// ------------------------------------------------------------------ mechanical limbs

void Sculptor::mechHand(int side, int slot, float size) {
    const int h = r.hand[I(side)];
    const float sx = SX(side);
    const Vec3 G{0, -0.06f, 0.006f};  // the grip stays where weapons are held
    auto S = [&](Vec3 p) { return G + (p - G) * size; };
    const int l = layer(slot, 0.004f * std::max(size, 1.0f));
    add(l, box(h, S({0, -0.045f, 0.004f}), Vec3{0.023f, 0.03f, 0.042f} * size, 0.01f * size)).rigid(h);
    for (int k = 0; k < 4; ++k)  // curled fingers, each a separate block
        add(l, box(h, S({0, -0.088f, -0.027f + 0.018f * float(k)}), Vec3{0.026f, 0.017f, 0.0078f} * size, 0.006f * size)).rigid(h);
    add(l, cone(h, S({-sx * 0.019f, -0.035f, 0.03f}), h, S({-sx * 0.012f, -0.062f, 0.052f}), 0.011f * size, 0.009f * size)).rigid(h);
    const int j = layer(TRIM, 0.004f);
    add(j, ell(h, {0, 0.004f, 0}, Vec3{0.026f, 0.02f, 0.03f} * size)).rigid(h);  // wrist
    add(j, cone(h, S({0, -0.074f, -0.04f}), h, S({0, -0.074f, 0.044f}), 0.006f * size, 0.006f * size)).rigid(h);  // knuckle axle
}

void Sculptor::mechArmPart(int side, int model, bool fullArm) {
    const size_t i = I(side);
    const float sx = SX(side);
    const int ua = r.upperArm[i], fa = r.foreArm[i];
    const float am = (1 + 0.15f * ph.bulk) * ph.arms;
    const int housing = automaton() ? SKIN : METAL;
    const int joint = layer(TRIM, 0.005f);
    if (fullArm) {
        const int u = layer(SKIN, 0.007f);
        add(u, cone(ua, {0, -0.03f, 0}, ua, {0, -0.25f, 0}, 0.046f * am, 0.037f * am, 0)).rigid(ua);
        add(u, ell(ua, {sx * 0.01f, -0.07f, 0}, Vec3{0.052f, 0.075f, 0.054f} * am, 0.02f)).rigid(ua);
        add(joint, ell(ua, {0, 0, 0}, V(0.046f * am))).rigid(ua);  // shoulder ball
    } else {
        // brass socket cuff where the stump ends, steel bone down to the elbow
        add(joint, cone(ua, {0, -0.108f, 0}, ua, {0, -0.158f, 0}, 0.052f * am, 0.047f * am, 0.004f)).rigid(ua);
        const int u = layer(METAL, 0.005f);
        add(u, cone(ua, {0, -0.15f, 0}, ua, {0, -0.27f, 0}, 0.026f, 0.022f)).rigid(ua);
        add(u, cone(ua, {sx * 0.02f, -0.15f, -0.02f}, ua, {sx * 0.016f, -0.27f, -0.01f}, 0.008f, 0.008f)).rigid(ua);
    }
    add(joint, ell(fa, {0, 0, 0}, V(0.034f * am))).rigid(fa);  // elbow
    float handSize = 1;
    int handSlot = housing;
    switch (model) {
        case 1: {  // clockwork arm: twin steel bones, an elbow gear and a mainspring barrel
            const int l = layer(METAL, 0.004f);
            add(l, cone(fa, {0.014f, -0.02f, 0.012f}, fa, {0.012f, -0.24f, 0.008f}, 0.0085f, 0.0075f)).rigid(fa);
            add(l, cone(fa, {-0.014f, -0.02f, -0.012f}, fa, {-0.012f, -0.24f, -0.008f}, 0.0085f, 0.0075f)).rigid(fa);
            const int gear = layer(TRIM, 0.0028f);
            add(gear, ell(fa, {sx * 0.03f, 0, 0}, {0.005f, 0.03f, 0.03f})).rigid(fa);
            for (int k = 0; k < 10; ++k) {
                const float ang = float(k) * 2 * PI / 10;
                const Vec3 c = Vec3{sx * 0.03f, 0, 0} + Quat::euler(ang, 0, 0).rotate({0, 0.032f, 0});
                add(gear, box(fa, c, {0.0045f, 0.0055f, 0.0042f}, 0.0012f, 0, {ang, 0, 0})).rigid(fa);
            }
            add(gear, cone(fa, {0, -0.09f, 0}, fa, {0, -0.15f, 0}, 0.021f, 0.021f, 0.002f)).rigid(fa);
            add(gear, cone(fa, {0, -0.085f, 0}, fa, {0, -0.155f, 0}, 0.0235f, 0.0235f)).shell(0.0012f).rigid(fa);
            handSlot = METAL;
            handSize = 0.95f;
            break;
        }
        case 2: {  // piston arm: housing, external ram, a pressure gauge, hose back to the shoulder
            const int l = layer(METAL, 0.005f);
            add(l, box(fa, {0, -0.12f, 0.004f}, Vec3{0.04f, 0.1f, 0.042f} * am, 0.022f)).rigid(fa);
            add(l, cone(fa, {0, -0.02f, -0.056f}, fa, {0, -0.12f, -0.056f}, 0.013f, 0.013f)).rigid(fa);
            const int t = layer(TRIM, 0.003f);
            add(t, cone(fa, {0, -0.12f, -0.056f}, fa, {0, -0.235f, -0.05f}, 0.0065f, 0.0065f)).rigid(fa);
            add(t, cone(fa, {sx * 0.04f, -0.08f, 0}, fa, {sx * 0.056f, -0.08f, 0}, 0.016f, 0.016f, 0.002f)).rigid(fa);
            const int gl = layer(GLOW, 0.0025f);
            add(gl, ell(fa, {sx * 0.057f, -0.08f, 0}, {0.0025f, 0.012f, 0.012f})).rigid(fa);
            const int hose = layer(FLESH, 0.004f);
            add(hose, cone(fa, {sx * 0.025f, -0.05f, 0.035f}, ua, {sx * 0.035f, -0.2f, 0.035f}, 0.007f, 0.007f));
            handSlot = METAL;
            handSize = 1.05f;
            break;
        }
        case 3: {  // steam hammer fist: a ribbed cylinder, glowing vents, exhaust pipe, huge fist
            const int l = layer(METAL, 0.005f);
            add(l, cone(fa, {0, -0.03f, 0}, fa, {0, -0.2f, 0}, 0.056f * am, 0.06f * am)).rigid(fa);
            for (int k = 0; k < 3; ++k) add(l, box(fa, {sx * 0.055f * am, -0.07f - 0.035f * float(k), 0}, {0.012f, 0.007f, 0.03f}, 0.003f)).sub();
            const int t = layer(TRIM, 0.004f);
            for (int k = 0; k < 2; ++k) {
                const float y = -0.04f - 0.15f * float(k);
                add(t, cone(fa, {0, y, 0}, fa, {0, y - 0.014f, 0}, 0.064f * am, 0.064f * am)).rigid(fa);
            }
            add(t, cone(fa, {-sx * 0.02f, -0.06f, -0.06f * am}, fa, {-sx * 0.02f, 0.05f, -0.07f * am}, 0.01f, 0.012f)).rigid(fa);
            const int gl = layer(GLOW, 0.003f);
            for (int k = 0; k < 3; ++k) add(gl, box(fa, {sx * 0.046f * am, -0.07f - 0.035f * float(k), 0}, {0.006f, 0.0055f, 0.026f}, 0.002f)).rigid(fa);
            handSlot = METAL;
            handSize = 1.35f;
            break;
        }
        default: {  // automaton standard: plated forearm
            const int l = layer(housing, 0.006f);
            add(l, cone(fa, {0, -0.02f, 0}, fa, {0, -0.235f, 0}, 0.04f * am, 0.03f * am)).rigid(fa);
            add(l, ell(fa, {0, -0.08f, -0.008f}, Vec3{0.043f, 0.075f, 0.041f} * am, 0.02f)).rigid(fa);
            break;
        }
    }
    mechHand(side, handSlot, handSize);
}

void Sculptor::mechLegPart(int side, int model, bool fullLeg) {
    const size_t i = I(side);
    const float sx = SX(side);
    const int th = r.thigh[i], sh = r.shin[i], ft = r.foot[i];
    const float lm = (1 + 0.15f * ph.bulk) * ph.legs;
    const int joint = layer(TRIM, 0.006f);
    if (fullLeg) {
        const int u = layer(SKIN, 0.008f);
        add(u, cone(th, {0, 0.0f, 0}, th, {0, -0.4f, 0}, 0.074f * lm, 0.05f * lm, 0)).rigid(th);
        add(u, ell(th, {0, -0.16f, 0.018f}, Vec3{0.066f, 0.15f, 0.06f} * lm, 0.03f)).rigid(th);
        add(joint, ell(sh, {0, 0, 0}, V(0.046f * lm))).rigid(sh);
        add(joint, ell(sh, {0, 0.004f, 0.036f}, Vec3{0.04f, 0.045f, 0.02f} * lm)).rigid(sh);  // knee cap
    } else {
        add(joint, cone(sh, {0, -0.04f, 0}, sh, {0, -0.095f, 0}, 0.06f * lm, 0.052f * lm, 0.004f)).rigid(sh);  // socket cuff
    }
    add(joint, ell(ft, {0, 0, 0}, V(0.03f))).rigid(ft);  // ankle
    switch (model) {
        case 1: {  // spring leg: strut through a coil spring, blade foot
            const int l = layer(METAL, 0.005f);
            add(l, cone(sh, {0, -0.08f, 0}, sh, {0, -0.135f, 0}, 0.04f, 0.03f)).rigid(sh);
            add(l, cone(sh, {0, -0.12f, 0}, sh, {0, -0.41f, 0}, 0.013f, 0.013f)).rigid(sh);
            add(l, box(ft, {0, -0.052f, 0.05f}, {0.04f, 0.012f, 0.11f}, 0.01f, 0, {-0.12f, 0, 0})).rigid(ft);
            add(l, ell(ft, {0, -0.04f, -0.03f}, {0.03f, 0.03f, 0.035f}, 0.01f)).rigid(ft);
            const int spring = layer(TRIM, 0.003f);
            for (int k = 0; k < 7; ++k) add(spring, ell(sh, {0, -0.15f - 0.034f * float(k), 0}, {0.027f, 0.0055f, 0.027f}, 0, {0.12f, 0, 0})).rigid(sh);
            add(spring, cone(sh, {0, -0.12f, 0}, sh, {0, -0.4f, 0}, 0.018f, 0.018f)).sub();
            break;
        }
        case 2: {  // hydraulic leg: housing, ram, hoses over the knee, heavy foot
            const int l = layer(METAL, 0.006f);
            add(l, cone(sh, {0, -0.07f, 0}, sh, {0, -0.24f, 0}, 0.052f * lm, 0.044f * lm)).rigid(sh);
            add(l, box(ft, {0, -0.042f, 0.05f}, {0.05f, 0.036f, 0.118f}, 0.018f)).rigid(ft);
            const int t = layer(TRIM, 0.004f);
            add(t, cone(sh, {0, -0.24f, 0}, sh, {0, -0.41f, 0}, 0.02f, 0.02f)).rigid(sh);
            const int hose = layer(FLESH, 0.004f);
            add(hose, cone(sh, {sx * 0.04f, -0.1f, -0.03f}, th, {sx * 0.05f, -0.3f, -0.04f}, 0.0075f, 0.0075f));
            break;
        }
        default: {  // automaton standard: plated shin and sabaton
            const int housing = automaton() ? SKIN : METAL;
            const int l = layer(housing, 0.007f);
            add(l, cone(sh, {0, -0.02f, 0}, sh, {0, -0.4f, 0}, 0.05f * lm, 0.034f * lm)).rigid(sh);
            add(l, ell(sh, {0, -0.12f, 0.016f}, Vec3{0.045f, 0.12f, 0.035f} * lm, 0.02f)).rigid(sh);
            add(l, box(ft, {0, -0.045f, 0.05f}, {0.046f, 0.032f, 0.115f}, 0.02f)).rigid(ft);
            break;
        }
    }
}

// ------------------------------------------------------------------ prosthetics

void Sculptor::prosthetics() {
    const Appearance& a = look;
    const int hd = r.head;
    if (!automaton())
        for (int s = 0; s < 2; ++s) {
            if (const int m = a.prosthetic(ProstheticSlot(P_ARM_L + s))) mechArmPart(s, m, false);
            if (const int m = a.prosthetic(ProstheticSlot(P_LEG_L + s))) mechLegPart(s, m, false);
        }

    // ---- Gesicht: goggle eyes (monocle, oculars) or a mouth piece (respirator, iron jaw)
    const int fm = a.prosthetic(P_FACE);
    if (fm == FACE_MONOCLE) {  // brass monocle over the right eye, chained to the ear
        const Vec3 c{-face.eye.x, face.eye.y, face.eye.z};
        const float R = face.eyeR + 0.0115f;
        const int t = layer(TRIM, 0.0022f);
        add(t, ell(hd, c, V(R))).shell(0.0022f).rigid(hd);
        add(t, cut(hd, {0, 0, c.z + 0.013f}, {0, 0, -1}, 0.001f));
        add(t, cut(hd, {0, 0, c.z + 0.019f}, {0, 0, 1}, 0.001f));
        add(t, cone(hd, c + Vec3{-0.019f, -0.006f, 0.012f}, hd, {-0.077f, 0.075f, 0.0f}, 0.0013f, 0.0013f)).rigid(hd);
        const int gl = layer(GLOW, 0.002f);
        add(gl, ell(hd, c + Vec3{0, 0, 0.017f}, {0.014f, 0.014f, 0.0015f})).rigid(hd);
    } else if (fm == FACE_OCULARS) {  // twin telescopic oculars on a head strap
        const int t = layer(TRIM, 0.0025f);
        const int gl = layer(GLOW, 0.002f);
        for (int s = 0; s < 2; ++s) {
            const Vec3 c{SX(s) * face.eye.x, face.eye.y, face.eye.z};
            add(t, cyl(hd, c + Vec3{0, 0, 0.004f}, c + Vec3{0, 0, 0.027f}, face.eyeR + 0.004f, 0.0015f));
            add(t, cyl(hd, c + Vec3{0, 0, 0.022f}, c + Vec3{0, 0, 0.03f}, face.eyeR - 0.001f, 0.001f)).sub();
            add(t, cyl(hd, c + Vec3{0, 0, 0.012f}, c + Vec3{0, 0, 0.017f}, face.eyeR + 0.0062f, 0.001f));
            add(gl, cyl(hd, c + Vec3{0, 0, 0.021f}, c + Vec3{0, 0, 0.0235f}, face.eyeR, 0.0008f));
        }
        add(t, cone(hd, {-face.eye.x, face.eye.y, face.eye.z + 0.012f}, hd, {face.eye.x, face.eye.y, face.eye.z + 0.012f}, 0.003f, 0.003f)).rigid(hd);
        const int strap = layer(LEATHER, 0.003f);
        add(strap, ell(hd, {0, 0.118f, -0.016f}, {0.08f, 0.095f, 0.104f})).shell(0.0022f).rigid(hd);
        add(strap, cut(hd, {0, face.eye.y + 0.007f, 0}, {0, 1, 0}, 0.001f));
        add(strap, cut(hd, {0, face.eye.y - 0.005f, 0}, {0, -1, 0}, 0.001f));
        add(strap, cut(hd, {0, 0, 0.055f}, {0, 0, 1}, 0.002f));
    }

    const float ml = rat() ? 0.045f + 0.04f * a.s(SL_MUZZLE) : 0;
    const Vec3 mouth = rat() ? Vec3{0, 0.056f, 0.06f + ml} : automaton() ? Vec3{0, 0.036f, 0.098f} : Vec3{0, 0.036f, 0.094f};
    if (fm == FACE_RESPIRATOR) {  // respirator: mouth cup, twin filter canisters, hoses to the nape
        const int l = layer(METAL, 0.003f);
        add(l, ell(hd, mouth + Vec3{0, 0, 0.002f}, {0.03f, 0.026f, 0.02f})).rigid(hd);
        const int t = layer(TRIM, 0.003f);
        add(t, cyl(hd, mouth + Vec3{0, 0, 0.014f}, mouth + Vec3{0, -0.002f, 0.03f}, 0.011f, 0.0015f));
        const int hose = layer(FLESH, 0.0035f);
        for (int s = 0; s < 2; ++s) {
            const float sx = SX(s);
            add(t, cyl(hd, mouth + Vec3{sx * 0.018f, -0.005f, 0.004f}, mouth + Vec3{sx * 0.046f, -0.022f, 0.016f}, 0.0125f, 0.002f, 0.002f));
            add(hose, cone(hd, mouth + Vec3{sx * 0.046f, -0.024f, 0.006f}, r.neck, {sx * 0.05f, 0.03f, -0.055f}, 0.005f, 0.005f));
        }
    } else if (fm == FACE_IRON_JAW) {  // iron jaw replacing the mandible, bolted at the hinge
        const int l = layer(METAL, 0.0035f);
        if (automaton()) {
            add(l, box(hd, {0, 0.016f, 0.062f}, {0.046f, 0.02f, 0.04f}, 0.015f)).rigid(hd);
        } else {
            wrap(l, bit(R_HEAD), 0.0035f);
            for (Shape& s : layers[I(l)].shapes) s.rigid(hd);
            add(l, cut(hd, {0, rat() ? 0.052f : 0.026f, 0}, {0, 1, rat() ? 0.0f : -0.15f}, 0.002f));
            add(l, cut(hd, {0, 0, -0.02f}, {0, 0, -1}, 0.003f));
        }
        const int t = layer(TRIM, 0.003f);
        for (int s = 0; s < 2; ++s)
            add(t, cyl(hd, {SX(s) * 0.05f, 0.04f, -0.01f}, {SX(s) * 0.066f, 0.04f, -0.01f}, 0.009f, 0.0015f));
    }

    if (const int m = a.prosthetic(P_EXTRA)) extraLimb(m);

    // ---- automaton smokestacks
    if (automaton()) {
        const int n = std::min(3, int(a.s(SL_STACKS) * 4));
        const float xs[3][3] = {{0, 0, 0}, {-0.06f, 0.06f, 0}, {-0.075f, 0, 0.075f}};
        const float chestY = B[I(r.chest)].transformPoint({0, 0, 0}).y;
        const int st = layer(METAL, 0.005f);
        const int cap = layer(TRIM, 0.004f);
        for (int k = 0; k < n; ++k) {
            const float x = xs[n - 1][k], tall = x == 0 ? 0.42f : 0.36f;
            const float zb = outerZ({x, chestY + 0.12f, 0}, -1);
            add(st, cyl(r.chest, {x, 0.0f, zb + 0.01f}, {x, tall, zb - 0.012f}, 0.023f, 0.002f));
            add(cap, cyl(r.chest, {x, tall - 0.02f, zb - 0.012f}, {x, tall + 0.01f, zb - 0.013f}, 0.03f, 0.003f));
            add(cap, cyl(r.chest, {x, tall - 0.04f, zb - 0.012f}, {x, tall + 0.04f, zb - 0.013f}, 0.019f, 0.001f)).sub();
            add(st, cyl(r.chest, {x, tall - 0.04f, zb - 0.012f}, {x, tall + 0.04f, zb - 0.013f}, 0.017f, 0.001f)).sub();
        }
    }
}

// ------------------------------------------------------------------ underwear base layer

namespace {
constexpr float BOXER_LEG_LENGTH = 0.17f;
constexpr float WAISTBAND_BELOW_SPINE = 0.07f;
constexpr float UNDERWEAR_EDGE_K = 0.003f;
constexpr float TANGA_CROTCH_DROP = 0.075f;
constexpr float TANGA_CROTCH_HALF_WIDTH = 0.02f;
constexpr float TANGA_SIDE_RISE = 0.05f;
constexpr float TANGA_SIDE_X = 0.19f;
constexpr float TANGA_SEAT_LIFT = 0.0f;
constexpr float BUST_SEARCH_X0 = 0.03f, BUST_SEARCH_X1 = 0.15f;
constexpr float BUST_SEARCH_Y0 = -0.06f, BUST_SEARCH_Y1 = 0.1f;
constexpr float BUST_SEARCH_STEP = 0.01f;
constexpr float CUP_BELOW_APEX = 0.06f;
constexpr float CUP_ABOVE_APEX = 0.115f;
constexpr float CUP_TIP_INWARD = 0.012f;
constexpr float CUP_INNER_X = 0.012f;
constexpr float CUP_OUTER_REACH = 0.13f;
constexpr float CUP_DEPTH = 0.16f;
constexpr float UNDERBAND_HEIGHT = 0.014f;
constexpr float UNDERBAND_OVERLAP = 0.004f;
constexpr float BIKINI_OFFSET = UNDERWEAR_OFFSET + 0.0015f;
constexpr float HALTER_RADIUS = 0.0035f;
constexpr float HALTER_NECK_X = 0.04f;
constexpr float HALTER_NECK_RISE = 0.035f;
constexpr int HALTER_KNOTS = 6;
constexpr float HALTER_BAND_HALF_HEIGHT = 0.0045f;
}  // namespace

Shape Sculptor::worldCut(int bone, Vec3 point, Vec3 normal, float k) const {
    const Mat4 toBone = B[I(bone)].inverse();
    return cut(bone, toBone.transformPoint(point), toBone.transformDir(normal), k);
}

void Sculptor::underwear() {
    if (automaton()) return;
    const size_t from = layers.size();
    const bool feminine = ph.fem >= 0.5f;
    feminine ? tanga() : boxerBriefs();
    if (feminine) bikiniTop();
    for (size_t i = from; i < layers.size(); ++i) layers[i].equip = LAYER_UNDERWEAR;
}

int Sculptor::briefsBase(float offset) {
    const int brief = layer(CLOTH2, 0.005f);
    wrapCentre(brief, bit(R_HIPS), offset);
    for (int s = 0; s < 2; ++s) wrapJoined(brief, bit(R_HIPS), bit(R_THIGH), s, offset);
    add(brief, cut(r.spine, {0, -WAISTBAND_BELOW_SPINE, 0}, {0, 1, 0}, UNDERWEAR_EDGE_K));
    return brief;
}

void Sculptor::boxerBriefs() {
    const int brief = briefsBase(UNDERWEAR_OFFSET);
    for (int s = 0; s < 2; ++s) add(brief, cut(r.thigh[I(s)], {0, -BOXER_LEG_LENGTH, 0}, {0, -1, 0}, UNDERWEAR_EDGE_K));
}

void Sculptor::tanga() {
    const int brief = briefsBase(BIKINI_OFFSET);
    const Vec3 pelvis = P(r.pelvis, {0, 0, 0});
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        const Vec3 hip = P(r.thigh[I(s)], {0, 0, 0});
        const Vec3 crotch{sx * TANGA_CROTCH_HALF_WIDTH, hip.y - TANGA_CROTCH_DROP, pelvis.z};
        const Vec3 side{sx * TANGA_SIDE_X, hip.y + TANGA_SIDE_RISE, pelvis.z};
        const Vec3 along = side - crotch;
        const Vec3 outwardDown = normalize(Vec3{along.y * sx, -std::abs(along.x), -TANGA_SEAT_LIFT});
        add(brief, worldCut(r.pelvis, crotch, outwardDown, UNDERWEAR_EDGE_K));
    }
}

Vec3 Sculptor::bustApex(int side) {
    const Vec3 chest = P(r.chest, {0, 0, 0});
    Vec3 apex = chest;
    float front = -1e9f;
    for (float x = BUST_SEARCH_X0; x <= BUST_SEARCH_X1; x += BUST_SEARCH_STEP)
        for (float y = BUST_SEARCH_Y0; y <= BUST_SEARCH_Y1; y += BUST_SEARCH_STEP) {
            const Vec3 probe{chest.x + SX(side) * x, chest.y + y, 0};
            const float z = outerZ(probe, 1);
            if (z > front) front = z, apex = {probe.x, probe.y, z};
        }
    return apex;
}

Shape Sculptor::edgeCut(int bone, Vec3 a, Vec3 b, Vec3 inside) const {
    const Vec3 along = b - a;
    Vec3 out{along.y, -along.x, 0};
    if (dot(out, inside - a) > 0) out = out * -1.0f;
    return worldCut(bone, a, normalize(out), UNDERWEAR_EDGE_K);
}

void Sculptor::bikiniTop() {
    const int ch = r.chest;
    std::array<Vec3, 2> tips;
    float cupBottom = 1e9f;
    for (int s = 0; s < 2; ++s) {
        const float sx = SX(s);
        const Vec3 apex = bustApex(s);
        const float bottom = apex.y - CUP_BELOW_APEX;
        cupBottom = std::min(cupBottom, bottom);
        const Vec3 tip{apex.x - sx * CUP_TIP_INWARD, apex.y + CUP_ABOVE_APEX, apex.z};
        const Vec3 inner{sx * CUP_INNER_X, bottom, apex.z}, outer{apex.x + sx * CUP_OUTER_REACH, bottom, apex.z};
        const Vec3 centre = (tip + inner + outer) * (1.0f / 3.0f);
        const int cup = layer(CLOTH2, 0.004f);
        wrapCentre(cup, bit(R_TORSO), BIKINI_OFFSET);
        wrapJoined(cup, bit(R_TORSO), bit(R_UPPERARM), s, BIKINI_OFFSET);
        add(cup, worldCut(ch, {0, bottom, 0}, {0, -1, 0}, UNDERWEAR_EDGE_K));
        add(cup, edgeCut(ch, inner, tip, centre));
        add(cup, edgeCut(ch, outer, tip, centre));
        add(cup, worldCut(ch, {0, 0, apex.z - CUP_DEPTH}, {0, 0, -1}, UNDERWEAR_EDGE_K));
        tips[I(s)] = tip;
    }
    const int band = layer(CLOTH2, 0.004f);
    wrapCentre(band, bit(R_TORSO), BIKINI_OFFSET);
    LoftStyle spanUnderBust;
    spanUnderBust.drop = 1.2f;
    spanUnderBust.smooth = 2;
    spanUnderBust.hullArc = 1.1f;
    spanUnderBust.offset = 0.003f;
    drapeTorso(band, spanUnderBust);
    add(band, worldCut(ch, {0, cupBottom + UNDERBAND_OVERLAP, 0}, {0, 1, 0}, UNDERWEAR_EDGE_K));
    add(band, worldCut(ch, {0, cupBottom - UNDERBAND_HEIGHT, 0}, {0, -1, 0}, UNDERWEAR_EDGE_K));
    halterStraps(tips);
}

void Sculptor::halterStraps(const std::array<Vec3, 2>& cupTips) {
    const int straps = layer(CLOTH2, 0.003f);
    const Vec3 neck = P(r.neck, {0, 0, 0});
    for (int s = 0; s < 2; ++s) {
        const Vec3 neckSide{neck.x + SX(s) * HALTER_NECK_X, neck.y + HALTER_NECK_RISE, 0};
        std::vector<Vec3> path;
        for (int k = 0; k <= HALTER_KNOTS; ++k) {
            const float t = float(k) / float(HALTER_KNOTS);
            const Vec3 p = cupTips[I(s)] + (neckSide - cupTips[I(s)]) * t;
            path.push_back({p.x, p.y, outerZ(p, 1) + HALTER_RADIUS});
        }
        const Mat4 toChest = B[I(r.chest)].inverse();
        for (size_t i = 1; i < path.size(); ++i) {
            add(straps, cone(r.chest, toChest.transformPoint(path[i - 1]), r.chest, toChest.transformPoint(path[i]), HALTER_RADIUS, HALTER_RADIUS, 0.002f))
                .rigid(r.chest)
                .nearOnly();
        }
    }
    halterNeckBand(neck.y + HALTER_NECK_RISE, outerZ({neck.x + HALTER_NECK_X, neck.y + HALTER_NECK_RISE, 0}, 1));
}

void Sculptor::halterNeckBand(float height, float frontZ) {
    const int band = layer(CLOTH2, 0.003f);
    wrap(band, bit(R_NECK), BIKINI_OFFSET);
    add(band, worldCut(r.neck, {0, height + HALTER_BAND_HALF_HEIGHT, 0}, {0, 1, 0}));
    add(band, worldCut(r.neck, {0, height - HALTER_BAND_HALF_HEIGHT, 0}, {0, -1, 0}));
    add(band, worldCut(r.neck, {0, 0, frontZ}, {0, 0, 1}));
}

// ------------------------------------------------------------------ extra limb (Zusatzglied)

void Sculptor::extraLimb(int model) {
    // No bone of its own: each part is bound rigidly to the torso bone it hangs from, blended towards a bone that
    // moves differently (spine/pelvis lag behind the chest in breathing, walking sway and attack twists), more so
    // towards the tip. That gives the idle sway and the follow-through in combat without changing the rig.
    const float chestY = B[I(r.chest)].transformPoint({0, 0, 0}).y, pelvisY = B[I(r.pelvis)].transformPoint({0, 0, 0}).y;
    auto seg = [&](int l, int bone, Vec3 a, Vec3 b, float r1, float r2, int bone2, float w) {
        add(l, cone(bone, a, bone, b, r1, r2, 0.002f)).rigid(bone, bone2, w);
    };
    auto joint = [&](int l, int bone, Vec3 c, float rad, int bone2, float w) { add(l, ell(bone, c, V(rad))).rigid(bone, bone2, w); };

    // spine mount: brass vertebrae down the back (the former pressure spine)
    const int vert = layer(METAL, 0.004f);
    for (int k = 0; k < 7; ++k) {
        const float y = chestY - 0.25f + 0.05f * float(k);
        const int bone = y < chestY - 0.08f ? r.spine : r.chest;
        const float by = B[I(bone)].transformPoint({0, 0, 0}).y;
        const float zb = outerZ({0, y, 0}, -1);
        add(vert, box(bone, {0, y - by, zb + 0.002f}, {0.022f - 0.001f * float(k), 0.013f, 0.012f}, 0.005f)).rigid(bone);
    }
    const int metal = layer(METAL, 0.0045f), trim = layer(TRIM, 0.004f), hose = layer(FLESH, 0.004f);
    switch (model) {
        case EXTRA_CLAW: {  // third arm from the shoulder blades, over the right shoulder, three-fingered claw
            const int c = r.chest;
            const float zb = outerZ({-0.05f, chestY + 0.02f, 0}, -1);
            const Vec3 b0{-0.05f, 0.02f, zb - 0.015f}, j1{-0.12f, 0.2f, zb - 0.085f}, j2{-0.2f, 0.36f, zb - 0.04f}, j3{-0.25f, 0.33f, zb + 0.12f};
            add(trim, box(c, b0, {0.045f, 0.05f, 0.016f}, 0.008f)).rigid(c);  // mount plate
            seg(metal, c, b0, j1, 0.021f, 0.019f, r.spine, 0.1f);
            seg(metal, c, j1, j2, 0.018f, 0.016f, r.spine, 0.22f);
            seg(metal, c, j2, j3, 0.016f, 0.013f, r.spine, 0.35f);
            joint(trim, c, j1, 0.028f, r.spine, 0.15f);
            joint(trim, c, j2, 0.024f, r.spine, 0.3f);
            joint(trim, c, j3, 0.02f, r.spine, 0.38f);
            seg(trim, c, j1 + Vec3{0.02f, 0.01f, -0.025f}, j1 + (j2 - j1) * 0.75f + Vec3{0.015f, 0, -0.02f}, 0.007f, 0.007f, r.spine, 0.22f);  // piston
            seg(hose, c, b0 + Vec3{0.02f, -0.02f, -0.015f}, j2 + Vec3{0.02f, -0.02f, -0.01f}, 0.006f, 0.006f, r.spine, 0.2f);
            for (int k = 0; k < 3; ++k) {  // fingers: knuckle, bent tip
                const float a = (float(k) - 1.0f) * 0.9f;
                const Vec3 side{std::sin(a) * 0.03f, 0, std::cos(a) * 0.012f};
                const Vec3 k1 = j3 + side + Vec3{0, -0.035f, 0.035f}, k2 = k1 + side * 0.5f + Vec3{0, -0.045f, 0.01f};
                seg(metal, c, j3, k1, 0.009f, 0.007f, r.spine, 0.4f);
                seg(metal, c, k1, k2, 0.007f, 0.0025f, r.spine, 0.42f);
            }
            break;
        }
        case EXTRA_TAIL: {  // steam tail from the sacrum: plated segments on a hose, a stabiliser fin and nozzle at the tip
            const int p = r.pelvis;
            const float zp = outerZ({0, pelvisY - 0.02f, 0}, -1);
            add(trim, box(p, {0, -0.02f, zp - 0.01f}, {0.05f, 0.045f, 0.016f}, 0.008f)).rigid(p);
            constexpr int N = 8;
            Vec3 prev{};
            for (int k = 0; k < N; ++k) {
                const float t = float(k) / float(N - 1);
                const Vec3 q{0, -0.03f - 0.5f * t + 0.18f * t * t, zp - 0.04f - 0.38f * t};
                const float rad = 0.034f - 0.018f * t, w = 0.55f * t;
                add(metal, ell(p, q, {rad * 1.15f, rad, rad * 1.15f})).rigid(p, r.spine, w);
                if (k > 0) {
                    seg(hose, p, prev, q, 0.011f, 0.011f, r.spine, w);
                    joint(trim, p, (prev + q) * 0.5f, rad * 0.75f, r.spine, w);
                }
                prev = q;
            }
            add(metal, box(p, prev + Vec3{0, -0.01f, -0.03f}, {0.075f, 0.008f, 0.05f}, 0.006f, 0, {0.3f, 0, 0})).rigid(p, r.spine, 0.55f);  // fin
            add(trim, cyl(p, prev + Vec3{0, 0.005f, -0.02f}, prev + Vec3{0, 0.02f, -0.07f}, 0.012f, 0.002f)).rigid(p, r.spine, 0.55f);
            const int glow = layer(GLOW, 0.003f);
            add(glow, ell(p, prev + Vec3{0, 0.021f, -0.072f}, {0.009f, 0.009f, 0.003f}, 0, {0.3f, 0, 0})).rigid(p, r.spine, 0.55f);
            break;
        }
        case EXTRA_MANIPULATOR: {  // two folding tool arms from the lower back: pincer (left), welding nozzle (right)
            const int c = r.chest;
            const float zm = outerZ({0, chestY - 0.12f, 0}, -1);
            add(trim, box(c, {0, -0.12f, zm - 0.012f}, {0.075f, 0.04f, 0.014f}, 0.006f)).rigid(c);
            const int glow = layer(GLOW, 0.003f);
            for (int s = 0; s < 2; ++s) {
                const float sx = SX(s);
                const Vec3 b0{sx * 0.05f, -0.12f, zm - 0.02f}, j1{sx * 0.13f, -0.1f, zm - 0.075f}, j2{sx * 0.17f, -0.24f, zm - 0.1f},
                    tip{sx * 0.17f, -0.34f, zm - 0.06f};
                seg(metal, c, b0, j1, 0.013f, 0.012f, r.pelvis, 0.15f);
                seg(metal, c, j1, j2, 0.012f, 0.01f, r.pelvis, 0.3f);
                seg(metal, c, j2, tip, 0.01f, 0.009f, r.pelvis, 0.42f);
                joint(trim, c, j1, 0.019f, r.pelvis, 0.2f);
                joint(trim, c, j2, 0.016f, r.pelvis, 0.35f);
                if (s == 0) {  // pincer jaws
                    for (float dz : {-0.012f, 0.012f}) seg(metal, c, tip, tip + Vec3{0, -0.045f, dz * 1.6f}, 0.006f, 0.002f, r.pelvis, 0.45f);
                } else {  // welding nozzle with a glowing tip
                    add(trim, cyl(c, tip, tip + Vec3{0, -0.05f, 0.01f}, 0.011f, 0.002f)).rigid(c, r.pelvis, 0.45f);
                    add(glow, ell(c, tip + Vec3{0, -0.053f, 0.0105f}, V(0.006f))).rigid(c, r.pelvis, 0.45f);
                }
            }
            break;
        }
        default: break;
    }
}

}  // namespace game::sculpt
