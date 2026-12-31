// mm_charview: GPU-free character inspection. Builds a character exactly like the client (buildCharacter),
// prints its cost (triangles and vertices per LOD and slot, build time) and rasterises it on the CPU into a PNG:
// four orthographic views (front, three-quarter, side, back) with flat material colours, a key light, baked
// occlusion and optional wireframe; beards as in the client (solid beard layers, stubble on the skin).
// Used to judge silhouettes, armour stand-off and anatomy without a GPU (agents share one GPU; this runs
// anywhere, also in CI).
//
//   mm_charview [--set <class set>] [--legendaer <collection>[,<0..2>]] [--archetype <0..9> | --look <hex|{mensch,elf,zwerg}-{w,m}|ratte[-w]|automat[-w]> | --npc <role>,<variant>]
//               [--facial 0..4] [--naked] [--slider <k>,<0..255>] [--lod 0..2] [--size <px>] [--zoom <y0>,<y1>] [--wire] [--slots] [--obj <file>]
//               [--angriff <yaw>] [--bewegungen <yaw>] (sheets of attacks, or of dodges and flights, into the folder --out)
//               [--turnaround <arm deg>,<leg deg>[,<arm forward deg>,<elbow deg>[,<lean deg>[,<shrug deg>]]]] [--yaws <deg>,<deg>,<deg>,<deg>] [--mask] [--symbol <slot> (one piece alone, transparent)] [--motion <m/s>,<drawn 0|1>,<yaw deg>,<from s>,<step s>[,<speed before>]] [--angriff <yaw deg> (one sheet per form of the basic attack, a row per blow: wind-up, blow, follow-through, recovery; --out names the folder)] [--body-obj <file> (posed with --turnaround; .skin: linear skinning per vertex, .parts: body part shares, .weights: bone influences, .bones: rig joints in bind space, .frames: bone bind matrices as 3x4 rows)] --out <file.png>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "tools/charview/ally_bodies.hpp"
#include "engine/core/jobs.hpp"
#include "engine/gfx/image.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/class_sets.hpp"
#include "game/content/face_rig.hpp"
#include "game/content/humanbody.hpp"
#include "game/content/maps.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/sim/move_forms.hpp"
#include "game/content/relic_looks.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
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
    int slot = 0;
};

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
                const float stubble = std::clamp(t.beard[0] * b0 + t.beard[1] * b1 + t.beard[2] * b2, 0.0f, 1.0f) * 0.6f;
                base = base + (t.beardCol - base) * stubble;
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

bool writeBodyParts(const MeshData& body, const std::string& path) {
    std::ofstream f(path);
    for (const SkinInfluence& s : body.skin) {
        const auto share = game::bodyPartShares(s);
        for (size_t p = 0; p < share.size(); ++p) f << (p ? " " : "") << share[p];
        f << '\n';
    }
    return bool(f);
}

bool writeBodyWeights(const MeshData& body, const std::string& path) {
    std::ofstream f(path);
    for (const SkinInfluence& s : body.skin) {
        for (size_t k = 0; k < 4; ++k) f << (k ? " " : "") << int(s.bone[k]) << ' ' << float(s.weight[k]) / 255.0f;
        f << '\n';
    }
    return bool(f);
}

using JointWriter = void (*)(std::ofstream&, const char*, int, const Mat4&);

bool writeJoints(const game::HumanBody& hb, const std::string& path, JointWriter write) {
    const game::HumanoidRig& r = game::humanoidRig();
    std::ofstream f(path);
    auto joint = [&](const char* name, int bone) { write(f, name, bone, hb.bind[size_t(bone)]); };
    joint("pelvis", r.pelvis), joint("spine", r.spine), joint("chest", r.chest), joint("neck", r.neck), joint("head", r.head);
    static const char* SIDE[] = {"_l", "_r"};
    for (size_t s = 0; s < 2; ++s) {
        const std::string side = SIDE[s];
        joint(("shoulder" + side).c_str(), r.shoulder[s]), joint(("upperarm" + side).c_str(), r.upperArm[s]);
        joint(("forearm" + side).c_str(), r.foreArm[s]), joint(("hand" + side).c_str(), r.hand[s]);
        joint(("thigh" + side).c_str(), r.thigh[s]), joint(("shin" + side).c_str(), r.shin[s]), joint(("foot" + side).c_str(), r.foot[s]);
    }
    return bool(f);
}

void writeJointPosition(std::ofstream& f, const char* name, int bone, const Mat4& bind) {
    const Vec3 p = bind.transformPoint({0, 0, 0});
    f << name << ' ' << bone << ' ' << p.x << ' ' << p.y << ' ' << p.z << '\n';
}

void writeJointFrame(std::ofstream& f, const char* name, int bone, const Mat4& bind) {
    f << name << ' ' << bone;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column) f << ' ' << bind(row, column);
    f << '\n';
}

bool writeBodyRig(const game::HumanBody& hb, const std::string& path) { return writeJoints(hb, path, writeJointPosition); }
bool writeHeadLayout(const game::HumanBody& hb, const std::string& path) {
    std::ofstream f(path);
    f << hb.eyeMid.y << ' ' << hb.eyeMid.z << ' ' << hb.sx << ' ' << hb.syUp << ' ' << hb.syLow << ' ' << hb.szFront << ' ' << hb.szBack << '\n';
    return bool(f);
}

bool writeBodyFrames(const game::HumanBody& hb, const std::string& path) { return writeJoints(hb, path, writeJointFrame); }

std::vector<Mat4> bodySkinning(const game::HumanBody& hb, const Pose* pose) {
    std::vector<Mat4> skinning(hb.bind.size());
    if (!pose) return skinning;
    std::vector<Mat4> world;
    computeWorld(hb.skel, *pose, Mat4{}, world);
    for (size_t b = 0; b < skinning.size(); ++b) skinning[b] = world[b] * hb.bind[b].inverse();
    return skinning;
}

bool writeBodyObj(const game::Appearance& look, const std::string& path, const Pose* pose) {
    if (!game::humanBodyAvailable()) return std::fprintf(stderr, "MakeHuman-Koerper fehlt\n"), false;
    const game::HumanBody hb = game::buildHumanBody(look);
    const MeshData& body = hb.body;
    const std::vector<Mat4> skinning = bodySkinning(hb, pose);
    std::ofstream f(path), linear(path + ".skin");
    for (size_t i = 0; i < body.vertices.size(); ++i) {
        const MeshVertex& v = body.vertices[i];
        Vec3 p{v.px, v.py, v.pz}, posed{}, axis[3]{};
        for (size_t k = 0; k < 4; ++k) {
            const float w = float(body.skin[i].weight[k]) / 255.0f;
            const Mat4& m = skinning[body.skin[i].bone[k]];
            posed += m.transformPoint(p) * w;
            axis[0] += m.transformDir({1, 0, 0}) * w, axis[1] += m.transformDir({0, 1, 0}) * w, axis[2] += m.transformDir({0, 0, 1}) * w;
        }
        f << "v " << posed.x << ' ' << posed.y << ' ' << posed.z << "\nvt " << v.u << ' ' << v.v << '\n';
        for (const Vec3& a : axis) linear << a.x << ' ' << a.y << ' ' << a.z << ' ';
        linear << '\n';
    }
    f << "g SKIN\n";
    for (size_t t = 0; t + 2 < body.indices.size(); t += 3) {
        f << 'f';
        for (size_t k = 0; k < 3; ++k) f << ' ' << body.indices[t + k] + 1 << '/' << body.indices[t + k] + 1;
        f << '\n';
    }
    return bool(f) && bool(linear) && writeBodyParts(body, path + ".parts") && writeBodyWeights(body, path + ".weights") &&
           writeBodyRig(hb, path + ".bones") && writeBodyFrames(hb, path + ".frames") && writeHeadLayout(hb, path + ".head");
}

/** Lays a weapon out for its icon: the grip runs up to the right, a shield stands upright behind it. */
Mat4 iconPlace(int hand, bool shield) {
    const float s = std::sqrt(0.5f), side = hand == 2 ? -1.0f : 1.0f;
    Mat4 m;
    const Vec3 x{0, 0, side}, z = shield ? Vec3{-1, 0, 0} : Vec3{s * side, s, 0}, y = shield ? Vec3{0, 1, 0} : cross(z, x);
    const Vec3 at = shield ? Vec3{-0.15f, 0.40f, -0.6f} : hand == 2 ? Vec3{0.38f, 0, -0.1f} : Vec3{};
    const Vec3 columns[4] = {shield ? Vec3{0, 0, 1} : x, y, z, at};
    for (int c = 0; c < 4; ++c) m(0, c) = columns[c].x, m(1, c) = columns[c].y, m(2, c) = columns[c].z;
    return m;
}

/** One piece alone on a transparent square, filling it. */
bool writeIcon(const std::string& path, const std::vector<Tri>& tris, int size, float yaw) {
    const float cs = std::cos(yaw), sn = std::sin(yaw);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (const Tri& t : tris)
        for (const Vec3& p : t.p) {
            const float x = p.x * cs + p.z * sn;
            x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
        }
    if (tris.empty()) return false;
    std::vector<Tri> centred = tris;
    const Vec3 shift{(x0 + x1) * 0.5f * cs, 0, (x0 + x1) * 0.5f * sn};
    for (Tri& t : centred)
        for (Vec3& p : t.p) p = p - shift;
    Canvas cv(size, size);
    raster(cv, 0, size, centred, yaw, float(size) * 0.92f / std::max({x1 - x0, y1 - y0, 0.01f}), (y0 + y1) * 0.5f, false);
    std::vector<uint8_t> px(size_t(size) * size_t(size) * 4);
    for (size_t i = 0; i < cv.c.size(); ++i) {
        const Vec3 c = cv.c[i] * 1.25f;
        px[i * 4 + 0] = uint8_t(std::clamp(c.x, 0.0f, 1.0f) * 255), px[i * 4 + 1] = uint8_t(std::clamp(c.y, 0.0f, 1.0f) * 255), px[i * 4 + 2] = uint8_t(std::clamp(c.z, 0.0f, 1.0f) * 255);
        px[i * 4 + 3] = cv.z[i] > -1e9f ? 255 : 0;
    }
    return writePng(path, size, size, px);
}

int roleOf(const std::string& s) {
    static const char* names[] = {"worker", "vendor", "lamplighter", "guard", "beggar", "loiterer", "urchin", "porter"};
    for (int i = 0; i < 8; ++i)
        if (s == names[i]) return i;
    return std::atoi(s.c_str());
}

constexpr int MOTION_VIEWS = 4;
constexpr float MOTION_STEP = 1.0f / 120.0f;
constexpr float MOTION_ACCEL_RATE = 17.5f;

struct MotionView {
    float speed = 0, drawn = 0, yawDegrees = 90, from = 0, step = 0, speedBefore = -1;
    bool parse(const std::string& text) {
        return std::sscanf(text.c_str(), "%f,%f,%f,%f,%f,%f", &speed, &drawn, &yawDegrees, &from, &step, &speedBefore) >= 5;
    }
};

game::CharacterState motionStart(const game::Appearance& look, const MotionView& view) {
    game::CharacterState s;
    s.weapon = uint8_t(look.weapon());
    s.offhand = uint8_t(look.offhand());
    s.species = look.species;
    s.feminine = game::feminineSkin(look);
    s.weaponDrawn = view.drawn;
    s.seed = 11;
    s.velocity = {0, view.speedBefore >= 0 ? view.speedBefore : view.speed};
    return s;
}

void stepMotion(game::CharacterState& s, float targetSpeed) {
    s.velocity.y += (targetSpeed - s.velocity.y) * (1.0f - std::exp(-MOTION_STEP * MOTION_ACCEL_RATE));
    const float stride = 2.0f * game::actorStepLength(s.velocity.y, game::heavyInHand(s));
    s.walkPhase = std::fmod(s.walkPhase + s.velocity.y * MOTION_STEP / stride, 1.0f);
    s.time += MOTION_STEP;
    game::stepAnimation(s, MOTION_STEP);
}

std::vector<std::vector<Mat4>> motionFrames(const game::Appearance& look, const Skeleton& skel, const MotionView& view) {
    constexpr float WARM_UP = 1.0f;
    game::CharacterState s = motionStart(look, view);
    const float before = s.velocity.y;
    for (float t = 0; t < WARM_UP; t += MOTION_STEP) stepMotion(s, before);
    std::vector<std::vector<Mat4>> frames;
    float elapsed = 0;
    for (int v = 0; v < MOTION_VIEWS; ++v) {
        for (; elapsed < view.from + view.step * float(v) - 1e-4f; elapsed += MOTION_STEP) stepMotion(s, view.speed);
        Pose pose;
        Mat4 root;
        game::HumanoidAnimator().evaluate(s, game::Ground{}, pose, root);
        pose.rotation.resize(skel.size());
        game::keepBothHandsOnHilt(skel, s, pose);
        frames.emplace_back();
        computeWorld(skel, pose, Mat4{}, frames.back());
    }
    return frames;
}

game::AttackStyle styleOf(game::Weapon weapon) {
    switch (weapon) {
        case game::Weapon::Rifle: return game::AttackStyle::Rifle;
        case game::Weapon::LanternStaff: return game::AttackStyle::LanternStaff;
        case game::Weapon::Cleaver: return game::AttackStyle::DualCleaver;
        case game::Weapon::GreatKatana: return game::AttackStyle::GreatKatana;
        default: return game::AttackStyle::SabreShield;
    }
}

/** Four moments of one blow, played after the blows before it as in a fight. */
std::vector<std::vector<Mat4>> attackFrames(const game::Appearance& look, const Skeleton& skel, int form, int step) {
    game::CharacterState s = motionStart(look, {0, 1, 0, 0, 0});
    for (float t = 0; t < 1.0f; t += MOTION_STEP) stepMotion(s, 0);
    s.attackStyle = styleOf(look.weapon()), s.attackForm = uint8_t(form);
    std::vector<std::vector<Mat4>> frames;
    for (int k = 0; k <= step; ++k) {
        const game::AttackStep& blow = game::basicAttack(s.attackStyle, form).at(k);
        const game::SwingBeats beats = game::swingBeats(blow);
        s.action = k == 0 ? game::Action::Attack1 : k == 1 ? game::Action::Attack2 : game::Action::Attack3;
        s.attackStep = uint8_t(k), s.actionTime = 0;
        const float chained = beats.end - 0.5f * blow.recovery;
        const std::array<float, MOTION_VIEWS> moments{beats.wind, beats.hit, beats.follow, chained};
        for (const float moment : moments) {
            while (s.actionTime < moment - 1e-4f) s.actionTime += MOTION_STEP, stepMotion(s, 0);
            if (k < step) continue;
            Pose pose;
            Mat4 root;
            game::HumanoidAnimator().evaluate(s, game::Ground{}, pose, root);
            pose.rotation.resize(skel.size());
            game::keepBothHandsOnHilt(skel, s, pose);
            frames.emplace_back();
            computeWorld(skel, pose, root, frames.back());
        }
    }
    return frames;
}

std::vector<Mat4> shownBones(const Skeleton& skel, const game::CharacterState& s) {
    Pose pose;
    Mat4 root;
    std::vector<Mat4> bones;
    game::HumanoidAnimator().evaluate(s, game::Ground{}, pose, root);
    pose.rotation.resize(skel.size());
    game::keepBothHandsOnHilt(skel, s, pose);
    computeWorld(skel, pose, root, bones);
    return bones;
}

/** Four moments of one dodge towards `way` (x right, y ahead). */
std::vector<std::vector<Mat4>> dodgeFrames(const game::Appearance& look, const Skeleton& skel, int move, Vec2 way) {
    game::CharacterState s = motionStart(look, {0, 1, 0, 0, 0});
    for (float t = 0; t < 1.0f; t += MOTION_STEP) stepMotion(s, 0);
    s.action = game::Action::Dodge, s.actionTime = 0, s.dodgeMove = uint8_t(move), s.dodgeDir = way;
    std::vector<std::vector<Mat4>> frames;
    for (const float share : {0.2f, 0.42f, 0.62f, 0.9f}) {
        while (s.actionTime < share * game::dodgeLength(s)) s.actionTime += MOTION_STEP, stepMotion(s, 0);
        frames.push_back(shownBones(skel, s));
    }
    return frames;
}

/** A flight: standing in the air, setting out, at full speed, a moment later. */
std::vector<std::vector<Mat4>> flightFrames(const game::Appearance& look, const Skeleton& skel, int move) {
    constexpr float FULL_SPEED = 12.0f;
    game::CharacterState s = motionStart(look, {0, 0, 0, 0, 0});
    s.airborne = s.boosting = true, s.flightMove = uint8_t(move);
    std::vector<std::vector<Mat4>> frames;
    float time = 0;
    for (const float moment : {1.0f, 1.5f, 2.9f, 3.05f}) {
        for (; time < moment; time += MOTION_STEP) stepMotion(s, FULL_SPEED * std::clamp((time - 1.0f) / 0.8f, 0.0f, 1.0f));
        s.pos = {};
        frames.push_back(shownBones(skel, s));
    }
    return frames;
}

}  // namespace

int main(int argc, char** argv) {
    game::Appearance look = game::archetypeAppearance(game::Archetype::Hero);
    std::string out, obj, bodyObj;
    int lod = 0, size = 900, facial = -1;
    float zy0 = 0, zy1 = 0;
    bool wire = false, slots = false, posed = false, maskOnly = false, authored = false;
    float armDegrees = 0, legDegrees = 0, armForwardDegrees = 0, elbowDegrees = 0, leanDegrees = 0, shrugDegrees = 0;
    MotionView motion;
    float attackYaw = -1000, movesYaw = -1000;
    bool moving = false;
    int iconSlot = -1;
    float yaws[4] = {0, 0.7f, 1.5708f, 3.14159f};
    for (int i = 1; i < argc; ++i) {
        const std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) std::fprintf(stderr, "%s braucht einen Wert\n", k.c_str()), std::exit(2);
            return argv[++i];
        };
        if (k == "--archetype") look = game::archetypeAppearance(game::Archetype(std::clamp(std::atoi(val().c_str()), 0, int(game::Archetype::Count) - 1)));
        else if (k == "--legendaer") {
            int collection = 0, ornaments = 0;
            if (!game::parseRelicSet(val(), collection, ornaments)) return std::fprintf(stderr, "Unbekannte Sammlung\n"), 2;
            game::wearRelicSet(look, collection, ornaments);
        } else if (k == "--set") {
            game::ClassSet set{};
            if (!game::parseClassSet(val(), set)) return std::fprintf(stderr, "Unbekanntes Set\n"), 2;
            game::wearClassSet(look, set);
        } else if (k == "--look") {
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
        } else if (k == "--turnaround") {
            posed = std::sscanf(val().c_str(), "%f,%f,%f,%f,%f,%f", &armDegrees, &legDegrees, &armForwardDegrees, &elbowDegrees, &leanDegrees, &shrugDegrees) >= 2;
        } else if (k == "--yaws") {
            float d[4] = {};
            if (std::sscanf(val().c_str(), "%f,%f,%f,%f", &d[0], &d[1], &d[2], &d[3]) == 4)
                for (int v = 0; v < 4; ++v) yaws[v] = d[v] * PI / 180.0f;
        } else if (k == "--motion") {
            moving = motion.parse(val());
            if (!moving) return std::fprintf(stderr, "--motion braucht mindestens 5 Werte\n"), 2;
        } else if (k == "--bewegungen") movesYaw = float(std::atof(val().c_str()));
        else if (k == "--angriff") attackYaw = float(std::atof(val().c_str()));
        else if (k == "--mask") maskOnly = true;
        else if (k == "--wire") wire = true;
        else if (k == "--glb") authored = true;
        else if (k == "--slots") slots = true;
        else if (k == "--symbol") iconSlot = std::clamp(std::atoi(val().c_str()), 0, int(game::EQ_WEAPON));
        else if (k == "--obj") obj = val();
        else if (k == "--body-obj") bodyObj = val();
        else if (k == "--verbuendete") return writeAllyBodies(val()) ? 0 : 1;
        else if (k == "--out") out = val();
        else return std::fprintf(stderr, "unbekannte Option %s\n", k.c_str()), 2;
    }

    if (!bodyObj.empty()) {
        const game::TurnaroundDetail detail{armForwardDegrees * PI / 180.0f, elbowDegrees * PI / 180.0f, leanDegrees * PI / 180.0f,
                                                shrugDegrees * PI / 180.0f};
        const Pose pose = game::characterTurnaroundPose(armDegrees * PI / 180.0f, legDegrees * PI / 180.0f, detail);
        return writeBodyObj(look, bodyObj, posed ? &pose : nullptr) ? 0 : 1;
    }
    JobSystem jobs;
    const auto t0 = std::chrono::steady_clock::now();
    if (facial >= 0) look.styles[size_t(game::StyleCategory::FacialHair)] = uint8_t(facial);
    std::printf("Look: %s\n", look.toHex().c_str());
    game::BuildOptions options{game::CharacterModel::LODS, &jobs};
    options.authoredOutfits = authored;
    const game::CharacterModel m = game::buildCharacter(look, options);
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
    std::vector<Mat4> skinning(m.inverseBind.size());
    std::vector<Mat4> world;
    auto restFace = [&] {
        skinning.resize(m.inverseBind.size());
        game::appendFaceBones(m.face, game::FacePose{}, skinning[size_t(game::humanoidRig().head)], skinning);
    };
    if (posed) {
        const game::TurnaroundDetail detail{armForwardDegrees * PI / 180.0f, elbowDegrees * PI / 180.0f, leanDegrees * PI / 180.0f,
                                                shrugDegrees * PI / 180.0f};
        computeWorld(m.skel, game::characterTurnaroundPose(armDegrees * PI / 180.0f, legDegrees * PI / 180.0f, detail), Mat4{}, world);
        for (size_t b = 0; b < skinning.size(); ++b) skinning[b] = world[b] * m.inverseBind[b];
        restFace();
    }
    std::vector<std::vector<Mat4>> frames;
    if (moving) frames = motionFrames(look, m.skel, motion);
    auto setPose = [&](const std::vector<Mat4>& bones) {
        world = bones;
        for (size_t b = 0; b < m.inverseBind.size(); ++b) skinning[b] = world[b] * m.inverseBind[b];
        restFace();
        posed = true;
        tris.clear();
    };
    auto skinned = [&](const MeshData& md, uint32_t i, Vec3& p, Vec3& n) {
        if (!posed || md.skin.empty()) return;
        Vec3 sp{}, sn{};
        for (int k = 0; k < 4; ++k) {
            const float w = float(md.skin[i].weight[k]) / 255.0f;
            if (w <= 0) continue;
            const Mat4& b = skinning[md.skin[i].bone[k]];
            sp += b.transformPoint(p) * w, sn += b.transformDir(n) * w;
        }
        p = sp, n = normalize(sn);
    };
    const Vec3* tint = nullptr;
    auto addMesh = [&](const MeshData& md, const Mat4* xf, int slotOverride) {
        for (size_t t = 0; t + 2 < md.indices.size(); t += 3) {
            Tri tr;
            int slot = slotOverride;
            for (int k = 0; k < 3; ++k) {
                const uint32_t vi = md.indices[t + size_t(k)];
                const MeshVertex& v = md.vertices[vi];
                Vec3 p{v.px, v.py, v.pz}, n = unpackNormal(v.normal);
                skinned(md, vi, p, n);
                if (xf) p = xf->transformPoint(p), n = normalize(xf->transformDir(n));
                tr.p[k] = p, tr.n[k] = n, tr.ao[k] = float(v.ao) / 255.0f;
                tr.u[k] = v.u, tr.v[k] = v.v;
                tr.beard[k] = slotOverride == game::SKIN ? float(v.r) / 255.0f : 0.0f;
                if (slot < 0) slot = v.layer;
            }
            const game::SlotMaterial& sm = mats[size_t(std::clamp(slot, 0, game::SLOT_COUNT - 1))];
            const int piece = md.vertices[md.indices[t]].g;  // piece colour as in the dynamic vertex shader
            if (iconSlot >= 0 && iconSlot < game::EQ_ARMOUR_SLOTS && piece != iconSlot + 1) continue;
            Vec3 a = piece >= 1 && piece <= game::EQ_ARMOUR_SLOTS && (sm.pieceMask >> (piece - 1) & 1) ? sm.piece[size_t(piece - 1)] : sm.albedo;
            if (tint) a = *tint;
            a = gamma(a);
            if (slot == game::GLOW) a = {1.0f, 0.7f, 0.3f};
            tr.col = a;
            tr.slot = slot;
            const Vec3 bc = mats[game::SKIN].browColour;  // squared in the shader
            tr.beardCol = gamma(Vec3{bc.x * bc.x, bc.y * bc.y, bc.z * bc.z} * 0.85f);
            tris.push_back(tr);
        }
    };
    const game::CharacterLod& L = m.lods[size_t(std::min(lod, m.lodCount - 1))];
    auto addCharacter = [&] {
        if (iconSlot != game::EQ_WEAPON)
            for (int s = 0; s < game::SLOT_COUNT; ++s) addMesh(L.slots[size_t(s)], nullptr, s);
        for (const game::RigidPart& p : m.rigid) {
            if (iconSlot >= 0 && (iconSlot != game::EQ_WEAPON || !game::heldInHand(p.hand))) continue;
            const bool weapon = p.stowBone >= 0 || game::heldInHand(p.hand);
            Vec3 own;
            tint = game::partAlbedo(look, p.hand, game::CharSlot(p.slot), own) ? &own : nullptr;
            if (weapon && posed && !moving) continue;
            const bool stowed = moving && p.stowBone >= 0 && motion.drawn < 0.5f;
            const int bone = stowed ? p.stowBone : p.bone;
            Mat4 xf = (posed ? world[size_t(bone)] : m.inverseBind[size_t(bone)].inverse()) * (stowed ? p.stowLocal : p.local);
            if (iconSlot == game::EQ_WEAPON) xf = iconPlace(p.hand, p.hand == 2 && look.offhand() == game::Offhand::TowerShield);
            addMesh(p.lods[0], &xf, p.slot);
            tint = nullptr;
        }
    };
    const auto writeSheet = [&](const std::string& file, const std::vector<std::vector<std::vector<Mat4>>>& rows, float yawDegrees) {
        const int H = size, W = size * 6 / 5;
        const float scale = float(H) / 2.9f;
        Canvas sheet(W * MOTION_VIEWS, H * int(rows.size()));
        for (size_t row = 0; row < rows.size(); ++row) {
            Canvas strip(W * MOTION_VIEWS, H);
            for (int v = 0; v < MOTION_VIEWS; ++v) setPose(rows[row][size_t(v)]), addCharacter(), raster(strip, v * W, W, tris, yawDegrees * PI / 180.0f, scale, 1.15f, false);
            std::copy(strip.c.begin(), strip.c.end(), sheet.c.begin() + std::ptrdiff_t(row * size_t(W * MOTION_VIEWS * H)));
        }
        std::vector<uint8_t> px(sheet.c.size() * 4, 255);
        for (size_t i = 0; i < sheet.c.size(); ++i)
            px[i * 4] = uint8_t(std::clamp(sheet.c[i].x, 0.0f, 1.0f) * 255), px[i * 4 + 1] = uint8_t(std::clamp(sheet.c[i].y, 0.0f, 1.0f) * 255), px[i * 4 + 2] = uint8_t(std::clamp(sheet.c[i].z, 0.0f, 1.0f) * 255);
        return writePng(out + "/" + file + ".png", sheet.w, sheet.h, px);
    };
    if (movesYaw > -999) {
        moving = true, motion.drawn = 1;
        std::vector<std::vector<std::vector<Mat4>>> ahead, aside, flights;
        for (int move = 0; move < int(game::DodgeMove::Count); ++move) ahead.push_back(dodgeFrames(look, m.skel, move, {0, 1})), aside.push_back(dodgeFrames(look, m.skel, move, {1, 0}));
        for (int move = 0; move < int(game::FlightMove::Count); ++move) flights.push_back(flightFrames(look, m.skel, move));
        const bool written = writeSheet("dodge_ahead", ahead, movesYaw) && writeSheet("dodge_aside", aside, movesYaw) && writeSheet("flight", flights, movesYaw);
        return written ? 0 : 1;
    }
    if (attackYaw > -999) {
        moving = true, motion.drawn = 1;
        bool written = true;
        for (int form = 0; form < game::ATTACK_FORMS; ++form) {
            const game::BasicAttack& attack = game::basicAttack(styleOf(look.weapon()), form);
            const int steps = attack.lastBeforeCooling() ? game::RIFLE_LAST_SHOT + 1 : int(attack.steps);
            std::vector<std::vector<std::vector<Mat4>>> rows;
            for (int step = 0; step < steps; ++step) rows.push_back(attackFrames(look, m.skel, form, step));
            written = writeSheet("form_" + std::to_string(form), rows, attackYaw) && written;
        }
        return written ? 0 : 1;
    }
    if (moving) setPose(frames[0]);
    addCharacter();
    if (!obj.empty()) {
        std::ofstream f(obj);
        for (const Tri& t : tris)
            for (int k = 0; k < 3; ++k) f << "v " << t.p[k].x << ' ' << t.p[k].y << ' ' << t.p[k].z << "\nvt " << t.u[k] << ' ' << t.v[k] << '\n';
        int group = -1;
        for (size_t i = 0; i < tris.size(); ++i) {
            if (tris[i].slot != group) group = tris[i].slot, f << "g " << SLOT[std::clamp(group, 0, game::SLOT_COUNT - 1)] << '\n';
            f << "f " << i * 3 + 1 << '/' << i * 3 + 1 << ' ' << i * 3 + 2 << '/' << i * 3 + 2 << ' ' << i * 3 + 3 << '/' << i * 3 + 3 << '\n';
        }
    }
    if (out.empty()) return 0;
    if (iconSlot >= 0) return writeIcon(out, tris, size, iconSlot == game::EQ_WEAPON ? 0.0f : iconSlot == game::EQ_HEAD ? 0.6f : 0.35f) ? 0 : 1;

    float ylo = 1e9f, yhi = -1e9f;
    for (const Tri& t : tris)
        for (const Vec3& p : t.p) ylo = std::min(ylo, p.y), yhi = std::max(yhi, p.y);
    if (zy1 > zy0) ylo = zy0, yhi = zy1;
    const int H = size, PW = maskOnly ? size : moving ? size * 3 / 4 : size / 2 + (zy1 > zy0 ? size / 6 : 0);
    const float scale = float(H) * 0.94f / (yhi - ylo), cy = (ylo + yhi) * 0.5f;
    Canvas cv(PW * 4, H);
    for (int v = 0; v < 4; ++v) {
        if (moving) setPose(frames[size_t(v)]), addCharacter();
        raster(cv, v * PW, PW, tris, moving ? motion.yawDegrees * PI / 180.0f : yaws[v], scale, cy, wire);
    }
    if (maskOnly)
        for (size_t i = 0; i < cv.c.size(); ++i) cv.c[i] = cv.z[i] > -1e9f ? Vec3{1, 1, 1} : Vec3{};
    std::vector<uint8_t> px(size_t(cv.w) * size_t(cv.h) * 4);
    for (size_t i = 0; i < cv.c.size(); ++i) {
        px[i * 4 + 0] = uint8_t(std::clamp(cv.c[i].x, 0.0f, 1.0f) * 255);
        px[i * 4 + 1] = uint8_t(std::clamp(cv.c[i].y, 0.0f, 1.0f) * 255);
        px[i * 4 + 2] = uint8_t(std::clamp(cv.c[i].z, 0.0f, 1.0f) * 255);
        px[i * 4 + 3] = 255;
    }
    return writePng(out, cv.w, cv.h, px) ? 0 : 1;
}
