#include "game/content/humanbeard.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/humanbody.hpp"

namespace game {

using mm::MeshData;
using mm::Vec3;

namespace {

constexpr float STUBBLE_DENSITY = 0.7f;

float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

/** Hair density (0..1) and strand length at a point of the sculptor's head-local layout (eyes at (+-0.032, 0.1,
 * 0.078), mouth line y 0.028, lips z 0.0985; +Y up, +Z forward). */
struct Growth {
    float density = 0, length = 0;
};
Growth growth(FacialHair kind, Vec3 l) {
    const float ax = std::abs(l.x);
    if (l.z < -0.03f) return {};
    const bool lips = ax < 0.026f && l.y > 0.019f && l.y < 0.036f && l.z > 0.085f;
    if (lips) return {};
    // upper lip, under the nose
    const float upperLip = (l.y >= 0.035f && l.z > 0.078f) ? smooth(0.034f, 0.027f, ax) * smooth(0.058f, 0.051f, l.y) : 0.0f;
    // the beard's upper edge runs from the sideburn (in front of the ear) down to the mouth corner
    const float edge = 0.112f - (0.112f - 0.045f) * smooth(0.068f, 0.03f, ax);
    const float belowCheek = smooth(edge + 0.006f, edge - 0.014f, l.y);  // a soft, thinning edge
    const float sideburn = smooth(0.04f, 0.055f, ax) * smooth(0.114f, 0.1f, l.y) * smooth(-0.025f, -0.01f, l.z);
    const float chin = smooth(0.034f, 0.024f, ax) * smooth(0.022f, 0.012f, l.y);
    const float neck = smooth(-0.055f, -0.03f, l.y);  // the beard stops just under the jaw
    Growth g;
    switch (kind) {
        case FacialHair::FullBeard:
        case FacialHair::ShortBeard:
        case FacialHair::Stubble:
            g.density = std::max(upperLip, belowCheek * neck) * (kind == FacialHair::Stubble ? STUBBLE_DENSITY : 1.0f);
            g.length = upperLip > 0.5f ? 0.011f : 0.016f + 0.02f * smooth(0.04f, -0.02f, l.y) * smooth(0.05f, 0.0f, ax);
            break;
        case FacialHair::MuttonChops:
            g.density = std::max({upperLip, sideburn * smooth(0.01f, 0.03f, l.y), belowCheek * smooth(0.042f, 0.052f, ax) * smooth(0.012f, 0.03f, l.y)});
            g.length = 0.013f;
            break;
        case FacialHair::Goatee:
            g.density = std::max(upperLip, chin * smooth(-0.05f, -0.03f, l.y));
            g.length = upperLip > 0.5f ? 0.014f : 0.024f;
            break;
        case FacialHair::Moustache:
            g.density = upperLip;
            g.length = 0.013f;
            break;
        default: break;
    }
    return g;
}

/** Inverse of HumanBody::headPoint on top of the head bone: bind position -> sculptor head-local layout. */
struct HeadLocal {
    const HumanBody& hb;
    mm::Mat4 toHead;
    HeadLocal(const HumanBody& b, int headBone) : hb(b), toHead(b.bind[size_t(headBone)].inverse()) {}
    Vec3 operator()(Vec3 p) const {
        const Vec3 q = toHead.transformPoint(p);
        return Vec3{q.x / hb.sx, 0.1f + (q.y - hb.eyeMid.y) / (q.y >= hb.eyeMid.y ? hb.syUp : hb.syLow),
                    0.078f + (q.z - hb.eyeMid.z) / (q.z >= hb.eyeMid.z ? hb.szFront : hb.szBack)};
    }
};

}  // namespace

void beardShadow(const HumanBody& hb, FacialHair kind, int headBone, MeshData& body) {
    const HeadLocal headLocal(hb, headBone);
    for (mm::MeshVertex& v : body.vertices) {
        const Vec3 l = headLocal({v.px, v.py, v.pz});
        const float d = (kind == FacialHair::None || l.y < -0.09f || l.y > 0.14f) ? 0.0f : growth(kind, l).density;
        v.r = uint8_t(std::lround(255.0f * std::clamp(d, 0.0f, 1.0f)));
    }
}

}  // namespace game
