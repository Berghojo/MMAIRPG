// mm_charview: GPU-free character inspection. Builds a character exactly like the client (buildCharacter),
// prints its cost (triangles and vertices per LOD and slot, build time) and rasterises it on the CPU into a PNG:
// four orthographic views (front, three-quarter, side, back) with flat material colours, a key light, baked
// occlusion and optional wireframe; beards as in the client (strand cut-out on the cards, stubble on the skin).
// Used to judge silhouettes, armour stand-off and anatomy without a GPU (agents share one GPU; this runs
// anywhere, also in CI).
//
//   mm_charview [--archetype <0..9> | --look <hex|mensch-w|mensch-m|ratte|automat> | --npc <role>,<variant>]
//               [--facial 0..4] [--naked] [--slider <k>,<0..255>] [--lod 0..2] [--size <px>] [--zoom <y0>,<y1>] [--wire] [--slots] [--obj <file>] --out <file.png>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/image.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/humanbeard.hpp"
#include "game/sim/npc.hpp"

using namespace mm;

namespace {

Vec3 unpackNormal(uint32_t n) {
    return normalize(Vec3{float(int32_t(n << 22) >> 22), float(int32_t(n << 12) >> 22), float(int32_t(n << 2) >> 22)});
}

struct Tri {
    Vec3 p[3], n[3];
    float ao[3], u[3], v[3], beard[3];
    Vec3 col, beardCol;
    bool beardCard = false;
};

/** CPU twin of DYNAMIC_FS beardStrands() (shaders_mesh.hpp): x strand luminance, y coverage for beard card uv. */
Vec2 beardStrands(float u, float v) {
    const float cardSeed = std::floor((u - game::BEARD_CARD_U) * 0.5f);
    const float cu = u - game::BEARD_CARD_U - cardSeed * 2.0f;
    auto fract = [](float x) { return x - std::floor(x); };
    auto sstep = [](float a, float b, float x) {
        const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3 - 2 * t);
    };
    const float side = sstep(0.0f, 0.45f, 1.0f - std::abs(cu * 2.0f - 1.0f));
    float cover = 0, tone = 0.5f;
    for (int layer = 0; layer < 2; ++layer) {
        const float x = cu * 9.0f + float(layer) * 0.37f;
        const float id = std::floor(x) + cardSeed * 11.0f + float(layer) * 31.0f;
        const float h = fract(std::sin(id * 12.9898f) * 43758.5453f), h2 = fract(h * 91.7f);
        const float c = fract(x) - 0.5f - (h - 0.5f) * 0.5f - v * v * (h2 - 0.5f) * 1.1f;
        const float w = 0.2f * (1.0f - 0.7f * v);
        const float len = (0.4f + 0.6f * fract(h * 7.31f)) * (0.45f + 0.55f * side);
        const float on = (std::abs(c) <= w && v <= len && h2 <= 0.35f + 0.65f * side) ? 1.0f : 0.0f;
        if (on > cover) tone = h;
        cover = std::max(cover, on);
    }
    return {0.3f + 0.4f * tone, cover};
}

struct Canvas {
    int w, h;
    std::vector<float> z;
    std::vector<Vec3> c;
    Canvas(int W, int H) : w(W), h(H), z(size_t(W) * size_t(H), -1e9f), c(size_t(W) * size_t(H), Vec3{0.16f, 0.17f, 0.19f}) {}
};

/** Orthographic view: yaw around +Y, then `scale` px per metre, `cy` metres at the centre. */
void raster(Canvas& cv, int x0, int pw, const std::vector<Tri>& tris, float yaw, float scale, float cy, bool wire) {
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    const Vec3 light = normalize(Vec3{-0.4f, 0.7f, 0.6f});
    auto view = [&](Vec3 p) { return Vec3{p.x * cs + p.z * sn, p.y, -p.x * sn + p.z * cs}; };
    for (const Tri& t : tris) {
        Vec3 s[3], n[3];
        for (int k = 0; k < 3; ++k) {
            const Vec3 v = view(t.p[k]);
            s[k] = {float(x0) + float(pw) * 0.5f + v.x * scale, float(cv.h) * 0.5f - (v.y - cy) * scale, v.z};
            n[k] = view(t.n[k]);
        }
        const float area = (s[1].x - s[0].x) * (s[2].y - s[0].y) - (s[2].x - s[0].x) * (s[1].y - s[0].y);
        if (std::abs(area) < 1e-9f) continue;
        const int bx0 = std::max(x0, int(std::floor(std::min({s[0].x, s[1].x, s[2].x})))),
                  bx1 = std::min(x0 + pw - 1, int(std::ceil(std::max({s[0].x, s[1].x, s[2].x}))));
        const int by0 = std::max(0, int(std::floor(std::min({s[0].y, s[1].y, s[2].y})))),
                  by1 = std::min(cv.h - 1, int(std::ceil(std::max({s[0].y, s[1].y, s[2].y}))));
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                float b0 = ((s[1].x - px) * (s[2].y - py) - (s[2].x - px) * (s[1].y - py)) / area;
                float b1 = ((s[2].x - px) * (s[0].y - py) - (s[0].x - px) * (s[2].y - py)) / area;
                float b2 = 1 - b0 - b1;
                if (b0 < 0 || b1 < 0 || b2 < 0) continue;
                Vec3 base = t.col;
                if (t.beardCard) {  // procedural strands, alpha-tested like the client
                    const Vec2 bs = beardStrands(t.u[0] * b0 + t.u[1] * b1 + t.u[2] * b2, t.v[0] * b0 + t.v[1] * b1 + t.v[2] * b2);
                    if (bs.y < 0.5f) continue;
                    base = base * (0.5f + bs.x);
                } else {  // stubble under a beard (vertex byte r), as DYNAMIC_FS shades skin
                    const float st = std::clamp((t.beard[0] * b0 + t.beard[1] * b1 + t.beard[2] * b2) * 1.3f, 0.0f, 1.0f) * 0.85f;
                    base = base + (t.beardCol - base) * st;
                }
                const float zz = s[0].z * b0 + s[1].z * b1 + s[2].z * b2;
                const size_t i = size_t(y) * size_t(cv.w) + size_t(x);
                if (zz <= cv.z[i]) continue;
                cv.z[i] = zz;
                Vec3 nn = normalize(n[0] * b0 + n[1] * b1 + n[2] * b2);
                if (nn.z < 0) nn = nn * -1.0f;  // back faces (cards, open shells)
                const float ao = t.ao[0] * b0 + t.ao[1] * b1 + t.ao[2] * b2;
                const float diff = std::max(dot(nn, light), 0.0f);
                const float rim = std::pow(1 - std::max(nn.z, 0.0f), 3.0f) * 0.25f;
                Vec3 col = base * ((0.28f + 0.85f * diff) * ao) + Vec3{rim, rim, rim};
                if (wire && std::min({b0, b1, b2}) < 0.02f * 400.0f / scale) col = col * 0.45f;
                cv.c[i] = col;
            }
    }
}

int roleOf(const std::string& s) {
    static const char* names[] = {"worker", "vendor", "lamplighter", "guard", "beggar", "loiterer", "urchin", "porter"};
    for (int i = 0; i < 8; ++i)
        if (s == names[i]) return i;
    return std::atoi(s.c_str());
}

}  // namespace

int main(int argc, char** argv) {
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    std::string out, obj;
    int lod = 0, size = 900, facial = -1;
    float zy0 = 0, zy1 = 0;
    bool wire = false, slots = false;
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) std::fprintf(stderr, "%s braucht einen Wert\n", k.c_str()), std::exit(2);
            return argv[++i];
        };
        if (k == "--archetype") look = game::archetypeAppearance(game::Archetype(std::clamp(std::atoi(val().c_str()), 0, int(game::Archetype::Count) - 1)));
        else if (k == "--look") {
            if (!game::parseLook(val(), look)) return std::fprintf(stderr, "unbekanntes Aussehen\n"), 2;
        } else if (k == "--npc") {
            const std::string v = val();
            const size_t c = v.find(',');
            look = game::npcVariantLook(game::NpcRole(roleOf(v.substr(0, c))), c == std::string::npos ? 0 : std::atoi(v.c_str() + c + 1));
        } else if (k == "--facial") {  // override the facial hair (0 none, 1 mutton chops, 2 full beard, 3 goatee, 4 moustache)
            facial = std::atoi(val().c_str());
        } else if (k == "--piece") {  // piece colour: armour slot, channel, value (0 the wearer's, k palette entry k - 1)
            int e = 0, c = 0, v = 0;
            std::sscanf(val().c_str(), "%d,%d,%d", &e, &c, &v);
            look.pieceColours[size_t(std::clamp(e, 0, game::EQ_ARMOUR_SLOTS - 1))][size_t(std::clamp(c, 0, game::PIECE_COLOURS - 1))] = uint8_t(std::clamp(v, 0, 255));
            look.sanitize();
        } else if (k == "--lod") lod = std::clamp(std::atoi(val().c_str()), 0, 2);
        else if (k == "--size") size = std::max(200, std::atoi(val().c_str()));
        else if (k == "--zoom") std::sscanf(val().c_str(), "%f,%f", &zy0, &zy1);
        else if (k == "--naked") look.equipment = {};  // body only: judge the shape without clothes
        else if (k == "--slider") {                       // override a shape slider: index,value 0..255
            int sk = 0, sv = 128;
            std::sscanf(val().c_str(), "%d,%d", &sk, &sv);
            look.sliders[size_t(std::clamp(sk, 0, int(game::SL_COUNT) - 1))] = uint8_t(std::clamp(sv, 0, 255));
        } else if (k == "--wire") wire = true;
        else if (k == "--slots") slots = true;
        else if (k == "--obj") obj = val();
        else if (k == "--out") out = val();
        else return std::fprintf(stderr, "unbekannte Option %s\n", k.c_str()), 2;
    }

    JobSystem jobs;
    const auto t0 = std::chrono::steady_clock::now();
    if (facial >= 0) look.styles[size_t(game::StyleCategory::FacialHair)] = uint8_t(facial);
    std::printf("Look: %s\n", look.toHex().c_str());  // for mmairpg --showcase 9 --look <hex>
    const game::CharacterModel m = game::buildCharacter(look, {game::CharacterModel::LODS, &jobs});
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("Bauzeit %.0f ms\n", ms);
    static const char* SLOT[] = {"SKIN", "CLOTH", "CLOTH2", "LEATHER", "METAL", "TRIM", "EYES", "GLOW", "HAIR", "FLESH", "LIPS", "LASH"};
    for (int l = 0; l < m.lodCount; ++l) {
        size_t v = 0;
        for (const MeshData& s : m.lods[size_t(l)].slots) v += s.vertices.size();
        size_t rt = 0;
        for (const game::RigidPart& p : m.rigid) rt += p.lods[size_t(l)].indices.size() / 3;
        std::printf("LOD %d: %zu Dreiecke (+%zu starr), %zu Vertices\n", l, m.lods[size_t(l)].triangles(), rt, v);
        if (slots)
            for (int s = 0; s < game::SLOT_COUNT; ++s)
                if (!m.lods[size_t(l)].slots[size_t(s)].indices.empty())
                    std::printf("    %-8s %7zu\n", SLOT[s], m.lods[size_t(l)].slots[size_t(s)].indices.size() / 3);
    }

    // triangles in the bind pose with flat material colours
    const auto mats = game::slotMaterials(look);
    std::vector<Tri> tris;
    auto gamma = [](Vec3 a) { return Vec3{std::pow(a.x, 1 / 2.2f), std::pow(a.y, 1 / 2.2f), std::pow(a.z, 1 / 2.2f)}; };
    auto addMesh = [&](const MeshData& md, const Mat4* xf, int slotOverride) {
        for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
            Tri tr;
            int slot = slotOverride;
            for (int k = 0; k < 3; ++k) {
                const MeshVertex& v = md.vertices[md.indices[t + size_t(k)]];
                Vec3 p{v.px, v.py, v.pz}, n = unpackNormal(v.normal);
                if (xf) p = xf->transformPoint(p), n = normalize(xf->transformDir(n));
                tr.p[k] = p, tr.n[k] = n, tr.ao[k] = float(v.ao) / 255.0f;
                tr.u[k] = v.u, tr.v[k] = v.v;
                tr.beard[k] = slotOverride == game::SKIN ? float(v.r) / 255.0f : 0.0f;
                if (slot < 0) slot = v.layer;
            }
            tr.beardCard = slot == game::HAIR && tr.u[0] >= game::BEARD_CARD_U;
            const game::SlotMaterial& sm = mats[size_t(std::clamp(slot, 0, game::SLOT_COUNT - 1))];
            const int piece = md.vertices[md.indices[t]].g;  // piece colour as in the dynamic vertex shader
            Vec3 a = piece >= 1 && piece <= game::EQ_ARMOUR_SLOTS && (sm.pieceMask >> (piece - 1) & 1) ? sm.piece[size_t(piece - 1)] : sm.albedo;
            a = gamma(a);
            if (slot == game::GLOW) a = {1.0f, 0.7f, 0.3f};
            tr.col = a;
            const Vec3 bc = mats[game::SKIN].browColour;  // squared in the shader
            tr.beardCol = gamma(Vec3{bc.x * bc.x, bc.y * bc.y, bc.z * bc.z} * 0.6f);
            tris.push_back(tr);
        }
    };
    const game::CharacterLod& L = m.lods[size_t(std::min(lod, m.lodCount - 1))];
    for (int s = 0; s < game::SLOT_COUNT; ++s) addMesh(L.slots[size_t(s)], nullptr, s);
    for (const game::RigidPart& p : m.rigid) {
        const Mat4 xf = m.inverseBind[size_t(p.bone)].inverse() * p.local;
        addMesh(p.lods[0], &xf, p.slot);
    }
    if (!obj.empty()) {
        std::ofstream f(obj);
        for (const Tri& t : tris)
            for (int k = 0; k < 3; ++k) f << "v " << t.p[k].x << ' ' << t.p[k].y << ' ' << t.p[k].z << '\n';
        for (size_t i = 0; i < tris.size(); ++i) f << "f " << i * 3 + 1 << ' ' << i * 3 + 2 << ' ' << i * 3 + 3 << '\n';
    }
    if (out.empty()) return 0;

    float ylo = 1e9f, yhi = -1e9f;
    for (const Tri& t : tris)
        for (const Vec3& p : t.p) ylo = std::min(ylo, p.y), yhi = std::max(yhi, p.y);
    if (zy1 > zy0) ylo = zy0, yhi = zy1;
    const int H = size, PW = size / 2 + (zy1 > zy0 ? size / 6 : 0);
    const float scale = float(H) * 0.94f / (yhi - ylo), cy = (ylo + yhi) * 0.5f;
    Canvas cv(PW * 4, H);
    const float yaws[4] = {0, 0.7f, 1.5708f, 3.14159f};
    for (int v = 0; v < 4; ++v) raster(cv, v * PW, PW, tris, yaws[v], scale, cy, wire);
    std::vector<uint8_t> px(size_t(cv.w) * size_t(cv.h) * 4);
    for (size_t i = 0; i < cv.c.size(); ++i) {
        px[i * 4 + 0] = uint8_t(std::clamp(cv.c[i].x, 0.0f, 1.0f) * 255);
        px[i * 4 + 1] = uint8_t(std::clamp(cv.c[i].y, 0.0f, 1.0f) * 255);
        px[i * 4 + 2] = uint8_t(std::clamp(cv.c[i].z, 0.0f, 1.0f) * 255);
        px[i * 4 + 3] = 255;
    }
    return writePng(out, cv.w, cv.h, px) ? 0 : 1;
}
