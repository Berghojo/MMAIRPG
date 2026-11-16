#include "game/content/humanhair.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "game/content/humanbody.hpp"
#include "game/sim/character.hpp"

namespace game {
using namespace mm;

namespace {

struct Style {
    std::string name;
    uint32_t layer = 0;
    uint32_t scaleVert[3][2] = {};
    float refDist[3] = {1, 1, 1};
    struct Vert {
        uint32_t ref[3];
        float w[3];
        Vec3 off;
        float u, v, ao;
    };
    std::vector<Vert> verts;
    std::vector<uint32_t> idx;
};

struct Asset {
    uint32_t bodyVerts = 0, texSize = 0, layers = 0;
    std::vector<Style> styles;
    bool ok = false;
};

class Reader {
public:
    explicit Reader(std::vector<uint8_t> d) : d_(std::move(d)) {}
    bool good() const { return good_; }
    size_t left() const { return d_.size() - p_; }
    template <class T>
    T get() {
        T v{};
        if (p_ + sizeof(T) > d_.size()) {
            good_ = false;
            return v;
        }
        std::memcpy(&v, d_.data() + p_, sizeof(T));
        p_ += sizeof(T);
        return v;
    }
    std::string str() {
        const size_t n = get<uint8_t>();
        if (p_ + n > d_.size()) {
            good_ = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(d_.data() + p_), n);
        p_ += n;
        return s;
    }

private:
    std::vector<uint8_t> d_;
    size_t p_ = 0;
    bool good_ = true;
};

std::vector<uint8_t> readFile(const std::string& path) {
    std::vector<uint8_t> out;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return out;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n > 0) {
        out.resize(size_t(n));
        if (std::fread(out.data(), 1, out.size(), f) != out.size()) out.clear();
    }
    std::fclose(f);
    return out;
}

constexpr size_t VERT_BYTES = 3 * 4 + 3 * 4 + 3 * 4 + 3 * 4;

/** Layer count of the strand texture (DX10 DDS array), 0 when it is missing: cards would render nothing then. */
uint32_t textureLayers() {
    uint8_t h[148];
    FILE* f = std::fopen((humanAssetDir() + "/hair.dds").c_str(), "rb");
    if (!f) return 0;
    const bool ok = std::fread(h, 1, sizeof h, f) == sizeof h;
    std::fclose(f);
    if (!ok || std::memcmp(h, "DDS ", 4) != 0 || std::memcmp(h + 84, "DX10", 4) != 0) return 0;
    uint32_t n;
    std::memcpy(&n, h + 140, 4);  // magic, DDS_HEADER (124 bytes), DX10 header: format, dimension, flags, arraySize
    return n;
}

Asset load() {
    Asset a;
    if (!humanBodyAvailable()) return a;
    Reader r(readFile(humanAssetDir() + "/hair.mhh"));
    char magic[4];
    for (char& c : magic) c = char(r.get<uint8_t>());
    if (!r.good() || std::memcmp(magic, "MMHH", 4) != 0 || r.get<uint32_t>() != 1) return a;
    a.bodyVerts = r.get<uint32_t>();
    if (a.bodyVerts != humanBodyVertexCount()) return a;  // made for another body mesh: re-run the importer
    a.texSize = r.get<uint32_t>();
    a.layers = r.get<uint32_t>();
    const uint32_t ns = r.get<uint32_t>();
    if (!r.good() || ns == 0 || ns > 64 || a.layers == 0 || a.layers > 64) return a;
    a.styles.resize(ns);
    for (Style& s : a.styles) {
        s.name = r.str();
        s.layer = r.get<uint32_t>();
        for (auto& sv : s.scaleVert)
            for (uint32_t& v : sv) v = r.get<uint32_t>();
        for (float& d : s.refDist) d = r.get<float>();
        const uint32_t nv = r.get<uint32_t>();
        if (!r.good() || size_t(nv) * VERT_BYTES > r.left()) return a;
        s.verts.resize(nv);
        for (Style::Vert& v : s.verts) {
            for (uint32_t& i : v.ref) i = r.get<uint32_t>();
            for (float& w : v.w) w = r.get<float>();
            v.off = {r.get<float>(), r.get<float>(), r.get<float>()};
            v.u = r.get<float>(), v.v = r.get<float>(), v.ao = r.get<float>();
        }
        const uint32_t nt = r.get<uint32_t>();
        if (!r.good() || size_t(nt) * 12 > r.left()) return a;
        s.idx.resize(size_t(nt) * 3);
        for (uint32_t& i : s.idx) i = r.get<uint32_t>();
    }
    if (!r.good() || r.left() != 0) return a;
    // validation: everything indexes the body render vertices / the style's own vertices / the array
    for (const Style& s : a.styles) {
        if (s.layer >= a.layers || s.verts.empty() || s.idx.empty()) return a;
        for (const auto& sv : s.scaleVert)
            for (uint32_t v : sv)
                if (v >= a.bodyVerts) return a;
        for (float d : s.refDist)
            if (!(d > 1e-4f)) return a;
        for (const Style::Vert& v : s.verts) {
            for (uint32_t i : v.ref)
                if (i >= a.bodyVerts) return a;
            if (!std::isfinite(v.off.x + v.off.y + v.off.z + v.w[0] + v.w[1] + v.w[2] + v.u + v.v + v.ao)) return a;
        }
        for (uint32_t i : s.idx)
            if (i >= s.verts.size()) return a;
    }
    a.ok = textureLayers() >= a.layers;  // without the strand texture the sculpted hair stays
    return a;
}

const Asset& asset() {
    static const Asset a = load();
    return a;
}

int findStyle(const char* name) {
    if (!name) return -1;
    const Asset& A = asset();
    for (size_t i = 0; i < A.styles.size(); ++i)
        if (A.styles[i].name == name) return int(i);
    return -1;
}

}  // namespace

bool hairProxiesAvailable() { return asset().ok; }

std::vector<HairStyleInfo> hairStyles() {
    std::vector<HairStyleInfo> out;
    if (!asset().ok) return out;
    for (const Style& s : asset().styles) out.push_back({s.name, int(s.layer), s.verts.size(), s.idx.size() / 3});
    return out;
}

const char* hairProxyName(Hair h, bool female) {
    switch (h) {
        case Hair::Cropped: return female ? "short04" : "short02";
        case Hair::SweptBack: return female ? "short03" : "short01";
        case Hair::Long: return "long01";
        case Hair::Braid: return "braid01";
        case Hair::Topknot: return "ponytail01";  // gathered up and back: the closest proxy
        case Hair::Bun: return "bob01";            // pinned-up length: a chin-length bob reads closest
        default: return nullptr;                   // bald, mohawk (sculpted)
    }
}

int hairProxyStyle(const Appearance& a) {
    if (a.species != Species::Human || !hairProxiesAvailable()) return -1;
    return findStyle(hairProxyName(a.hair(), a.s(SL_BUILD) >= 0.5f));
}

int hairProxyLayer(const Appearance& a) {
    const int s = hairProxyStyle(a);
    return s < 0 ? -1 : int(asset().styles[size_t(s)].layer);
}

MeshData fitHairStyle(const HumanBody& hb, int style) {
    MeshData md;
    const Asset& A = asset();
    if (!A.ok || style < 0 || size_t(style) >= A.styles.size() || hb.body.vertices.size() != A.bodyVerts) return md;
    const Style& S = A.styles[size_t(style)];
    const std::vector<MeshVertex>& bv = hb.body.vertices;
    auto P = [&](uint32_t i) { return Vec3{bv[i].px, bv[i].py, bv[i].pz}; };
    // offsets scale with the body: per axis, the distance of two reference vertices against the authoring one
    float sc[3];
    for (int k = 0; k < 3; ++k) {
        const Vec3 d = P(S.scaleVert[k][0]) - P(S.scaleVert[k][1]);
        const float c[3] = {d.x, d.y, d.z};
        sc[k] = std::abs(c[k]) / S.refDist[k];
    }
    const size_t nv = S.verts.size();
    std::vector<Vec3> pos(nv);
    std::vector<float> lift(nv);
    for (size_t i = 0; i < nv; ++i) {
        const Style::Vert& v = S.verts[i];
        const Vec3 o{v.off.x * sc[0], v.off.y * sc[1], v.off.z * sc[2]};
        pos[i] = P(v.ref[0]) * v.w[0] + P(v.ref[1]) * v.w[1] + P(v.ref[2]) * v.w[2] + o;
        lift[i] = length(o);
        // long hair re-bound to the back or chest can end up under the skin of a broader body: push it out
        constexpr float CLEAR = 0.004f, H = 0.003f;
        const float d = hb.field.sample(pos[i], 0xffffffffu, 1.0f);
        if (d < CLEAR) {
            const Vec3 g{hb.field.sample(pos[i] + Vec3{H, 0, 0}, 0xffffffffu, 1.0f) - hb.field.sample(pos[i] - Vec3{H, 0, 0}, 0xffffffffu, 1.0f),
                         hb.field.sample(pos[i] + Vec3{0, H, 0}, 0xffffffffu, 1.0f) - hb.field.sample(pos[i] - Vec3{0, H, 0}, 0xffffffffu, 1.0f),
                         hb.field.sample(pos[i] + Vec3{0, 0, H}, 0xffffffffu, 1.0f) - hb.field.sample(pos[i] - Vec3{0, 0, H}, 0xffffffffu, 1.0f)};
            if (length(g) > 1e-6f) pos[i] += normalize(g) * (CLEAR - d);
        }
    }
    // volume normals: outwards from the skull's centre and, below it, from the fall line of the hair, blended
    // with the smoothed card normal (cards facing inwards count outwards)
    const HumanoidRig& rig = humanoidRig();
    const Vec3 hj = hb.bind[size_t(rig.head)].transformPoint({0, 0, 0});
    const Vec3 centre = hj + Vec3{0, hb.eyeMid.y + 0.01f, hb.eyeMid.z - 0.085f};
    std::vector<Vec3> fn(nv);
    for (size_t t = 0; t + 2 < S.idx.size(); t += 3) {
        const uint32_t a = S.idx[t], b = S.idx[t + 1], c = S.idx[t + 2];
        const Vec3 n = cross(pos[b] - pos[a], pos[c] - pos[a]);
        fn[a] += n, fn[b] += n, fn[c] += n;
    }
    // skin weights: the bound body vertices' weights, blended by the binding weights
    const size_t nb = hb.skel.size();
    std::vector<float> bw(nb);
    for (size_t i = 0; i < nv; ++i) {
        const Style::Vert& v = S.verts[i];
        Vec3 axis = centre;
        axis.y = std::clamp(pos[i].y, centre.y - 0.5f, centre.y);
        Vec3 out = pos[i] - axis;
        out = length(out) > 1e-5f ? normalize(out) : Vec3{0, 1, 0};
        Vec3 n = length(fn[i]) > 1e-12f ? normalize(fn[i]) : out;
        if (dot(n, out) < 0) n = n * -1.0f;
        const Vec3 normal = normalize(out * 0.65f + n * 0.35f);
        // roots sit in the shadow of the scalp and the other cards
        const float ao = v.ao * (0.45f + 0.55f * std::clamp(lift[i] / 0.025f, 0.0f, 1.0f));
        md.vertex(pos[i], normal, v.u + HAIR_CARD_U, v.v, uint8_t(HAIR), 0, 0, ao);
        std::fill(bw.begin(), bw.end(), 0.0f);
        for (int k = 0; k < 3; ++k) {
            const float w = std::max(v.w[k], 0.0f);
            const SkinInfluence& s = hb.body.skin[v.ref[k]];
            for (int j = 0; j < 4; ++j)
                if (s.bone[j] < nb) bw[s.bone[j]] += w * float(s.weight[j]);
        }
        SkinInfluence si;
        float top[4] = {0, 0, 0, 0};
        for (size_t b = 0; b < nb; ++b) {
            int j = 4;
            while (j > 0 && bw[b] > top[j - 1]) --j;
            if (j == 4) continue;
            for (int m = 3; m > j; --m) top[m] = top[m - 1], si.bone[m] = si.bone[m - 1];
            top[j] = bw[b], si.bone[j] = uint8_t(b);
        }
        const float sum = top[0] + top[1] + top[2] + top[3];
        int total = 0;
        for (int j = 0; j < 4; ++j) total += si.weight[j] = uint8_t(std::lround(sum > 0 ? top[j] / sum * 255.0f : 0.0f));
        if (sum <= 0) si.bone[0] = uint8_t(rig.head), total = si.weight[0] = 255;
        si.weight[0] = uint8_t(int(si.weight[0]) + 255 - total);
        md.skin.push_back(si);
    }
    md.indices = S.idx;
    return md;
}

void addHairBackFaces(MeshData& md) {
    const size_t n = md.indices.size();
    for (size_t t = 0; t + 2 < n; t += 3) md.indices.insert(md.indices.end(), {md.indices[t], md.indices[t + 2], md.indices[t + 1]});
}

}  // namespace game
