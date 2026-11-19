#include "game/content/humanbeard.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/humanbody.hpp"

namespace game {

using mm::MeshData;
using mm::Vec2;
using mm::Vec3;

namespace {

Vec3 unpack(uint32_t n) {
    return normalize(Vec3{float(int32_t(n << 22) >> 22), float(int32_t(n << 12) >> 22), float(int32_t(n << 2) >> 22)});
}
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
    if (l.z < -0.03f) return {};                                          // behind the ears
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
            g.density = std::max(upperLip, belowCheek * neck);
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

MeshData beardCards(const HumanBody& hb, FacialHair kind, uint32_t seed, int headBone) {
    MeshData out;
    if (kind == FacialHair::None) return out;
    const HeadLocal headLocal(hb, headBone);
    mm::Rng rng(seed ^ 0xbea7du);
    const MeshData& body = hb.body;
    constexpr float CARDS_PER_M2 = 1.0f / 4.2e-5f;  // one card per 0.42 cm^2 of fully bearded skin: fewer, wider cards
    constexpr float WIDTH = 0.0049f, WIDTH_SPREAD = 0.0028f;  // about the same coverage with ~60 % of the cards
    mm::SkinInfluence inf;
    inf.bone[0] = uint8_t(headBone);
    inf.weight[0] = 255;
    for (size_t t = 0; t + 2 < body.indices.size(); t += 3) {
        const mm::MeshVertex &va = body.vertices[body.indices[t]], &vb = body.vertices[body.indices[t + 1]], &vc = body.vertices[body.indices[t + 2]];
        const Vec3 a{va.px, va.py, va.pz}, b{vb.px, vb.py, vb.pz}, c{vc.px, vc.py, vc.pz};
        const Vec3 centre = (a + b + c) / 3.0f;
        const Vec3 lc = headLocal(centre);
        if (lc.y < -0.09f || lc.y > 0.14f) continue;  // cheap reject: not on the lower face
        const Growth g = growth(kind, lc);
        if (g.density <= 0.01f) continue;
        Vec3 n = normalize(unpack(va.normal) + unpack(vb.normal) + unpack(vc.normal));
        const float area = 0.5f * length(cross(b - a, c - a));
        float expected = area * CARDS_PER_M2 * g.density;
        int count = int(expected);
        if (float(rng.next()) < expected - float(count)) ++count;
        for (int k = 0; k < count; ++k) {
            // a random point on the triangle, a hair's breadth above the skin
            float u = float(rng.next()), v = float(rng.next());
            if (u + v > 1) u = 1 - u, v = 1 - v;
            const Vec3 root = a + (b - a) * u + (c - a) * v - n * 0.0004f;  // rooted just under the skin: no seam
            const Vec3 lr = headLocal(root);
            // growth: down the face, away from the midline on the upper lip, and a little out from the skin
            Vec3 down = Vec3{0, -1, 0} - n * (-n.y);
            if (length(down) < 1e-4f) down = Vec3{0, 0, 1} - n * n.z;
            down = normalize(down);
            const float lipSide = (lr.y > 0.034f && std::abs(lr.x) < 0.032f) ? (lr.x >= 0 ? 1.0f : -1.0f) * 0.75f : 0.0f;
            const Vec3 side = hb.bind[size_t(headBone)].transformDir({1, 0, 0});
            Vec3 dir = normalize(down + side * lipSide + n * 0.35f + Vec3{float(rng.next()) - 0.5f, 0, float(rng.next()) - 0.5f} * 0.35f);
            const float len = g.length * (0.75f + 0.5f * float(rng.next()));
            const float w = WIDTH + WIDTH_SPREAD * float(rng.next());
            Vec3 across = cross(dir, n);  // front face (across x dir) points out of the skin
            if (length(across) < 1e-4f) across = side;
            across = normalize(across);
            // two segments, the tip curling a little further out
            // the strands leave the skin steeply, then lie down along the face
            const Vec3 mid = root + dir * (len * 0.5f) + n * (len * 0.12f);
            const Vec3 tip = root + dir * len + n * (len * 0.1f) + down * (len * 0.15f);
            const float cardU = BEARD_CARD_U + 2.0f * float(rng.nextU32() % 64u);
            const uint32_t base = uint32_t(out.vertices.size());
            const Vec3 pts[3] = {root, mid, tip};
            const float widths[3] = {w, w * 0.9f, w * 0.7f}, vs[3] = {0.0f, 0.5f, 1.0f}, aos[3] = {0.55f, 0.8f, 1.0f};
            for (int i = 0; i < 3; ++i)
                for (int sgn = 0; sgn < 2; ++sgn) {
                    out.vertex(pts[i] + across * (widths[i] * (sgn ? 0.5f : -0.5f)), n, cardU + float(sgn), vs[i], uint8_t(HAIR), 0, 0, aos[i]);
                    out.skin.push_back(inf);
                }
            out.quad(base, base + 1, base + 3, base + 2);
            out.quad(base + 2, base + 3, base + 5, base + 4);
        }
    }
    return out;
}

MeshData everyNthBeardCard(const MeshData& cards, int n) {
    if (n <= 1) return cards;
    MeshData out;
    const size_t count = cards.vertices.size() / 6;  // 6 vertices and 4 triangles per card
    for (size_t c = 0; c < count; c += size_t(n)) {
        const uint32_t base = uint32_t(out.vertices.size());
        for (size_t i = 0; i < 6; ++i) {
            out.vertices.push_back(cards.vertices[c * 6 + i]);
            out.skin.push_back(cards.skin[c * 6 + i]);
        }
        for (size_t i = 0; i < 12; ++i) out.indices.push_back(base + cards.indices[c * 12 + i] - uint32_t(c * 6));
    }
    return out;
}

}  // namespace game
