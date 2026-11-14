#include "game/characters.hpp"

#include <cmath>

#include "engine/gfx/color.hpp"

namespace game {
using namespace mm;

namespace {

struct Rig {
    std::vector<BoxInstance>& out;
    const Pose& pose;
    Mat4 root;
    bool flash;

    /** Box of `size` whose centre is at `offset` from a joint at `pivot`, rotated by `rot` around the joint. */
    void part(Vec3 pivot, Mat4 rot, Vec3 offset, Vec3 size, uint32_t color, float emissive = 0) {
        BoxInstance b;
        b.local = root * Mat4::translate(pivot) * rot * Mat4::translate(offset) * Mat4::scale(size);
        b.x = pose.x;
        b.y = pose.y;
        b.z = pose.z;
        b.color = flash ? mixHex(color, 0xff3030, 0.7) : color;
        b.emissive = flash ? 0.15f : emissive;
        out.push_back(b);
    }
    void part(Vec3 center, Vec3 size, uint32_t color, float emissive = 0) { part(center, Mat4{}, {0, 0, 0}, size, color, emissive); }
};

}  // namespace

void addHumanoid(std::vector<BoxInstance>& out, const Palette& pal, const Pose& pose) {
    Rig r{out, pose, Mat4::rotateY(pose.facing) * Mat4::translate({0, 0, std::sin(pose.lunge * 3.14159f) * 0.35f}), pose.flash};
    const float swing = std::sin(pose.walkPhase) * 0.7f * pose.move;
    const float bob = std::abs(std::cos(pose.walkPhase)) * 0.05f * pose.move;
    const float breathe = std::sin(pose.time * 2.0f) * 0.008f;

    // legs + boots (pivot at the hip)
    for (int side : {-1, 1}) {
        const Mat4 rot = Mat4::rotateX(swing * float(side));
        r.part({0.11f * side, 0.56f, 0}, rot, {0, -0.22f, 0}, {0.17f, 0.42f, 0.2f}, pal.pants);
        r.part({0.11f * side, 0.56f, 0}, rot, {0, -0.49f, 0.02f}, {0.19f, 0.14f, 0.25f}, pal.boots);
    }
    // torso
    r.part({0, 0.84f + bob, 0}, {0.46f, 0.52f + breathe, 0.27f}, pal.tunic);
    r.part({0, 0.62f + bob, 0}, {0.48f, 0.08f, 0.29f}, pal.belt);
    r.part({0, 0.62f + bob, 0.15f}, {0.08f, 0.07f, 0.02f}, 0xd8b04a);
    // arms swing opposite to the legs (pivot at the shoulder)
    for (int side : {-1, 1}) {
        const float a = -swing * float(side) - (side == 1 ? pose.lunge * 1.4f : 0.f);
        const Mat4 rot = Mat4::rotateX(a);
        r.part({0.31f * side, 1.06f + bob, 0}, rot, {0, -0.22f, 0}, {0.13f, 0.44f, 0.15f}, pal.tunicDark);
        r.part({0.31f * side, 1.06f + bob, 0}, rot, {0, -0.47f, 0}, {0.12f, 0.1f, 0.13f}, pal.skin);
        if (side == 1) {
            // weapon in the right hand
            switch (pal.weapon) {
                case Weapon::Sword:
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, -0.5f, 0.3f}, {0.05f, 0.05f, 0.62f}, 0xd0d4e0);
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, -0.5f, 0.02f}, {0.2f, 0.05f, 0.05f}, 0x8a6a2a);
                    break;
                case Weapon::Staff:
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, -0.32f, 0.05f}, {0.05f, 1.15f, 0.05f}, 0x7a5228);
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, 0.28f, 0.05f}, {0.12f, 0.12f, 0.12f}, 0x8ae0ff, 1.5f);
                    break;
                case Weapon::Axe:
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, -0.5f, 0.28f}, {0.05f, 0.05f, 0.6f}, 0x7a5228);
                    r.part({0.31f, 1.06f + bob, 0}, rot, {0, -0.42f, 0.5f}, {0.04f, 0.2f, 0.16f}, 0xb8bcc8);
                    break;
                case Weapon::None: break;
            }
        } else if (pose.torch) {
            r.part({-0.31f, 1.06f + bob, 0}, rot, {0, -0.45f, 0.18f}, {0.05f, 0.05f, 0.4f}, 0x6a4526);
            r.part({-0.31f, 1.06f + bob, 0}, rot, {0, -0.45f, 0.42f}, {0.11f, 0.11f, 0.11f}, 0xffb040, 4.f);
        }
    }
    // head, hair, eyes
    const float hy = 1.31f + bob;
    r.part({0, hy, 0}, {0.36f, 0.34f, 0.34f}, pal.skin);
    r.part({0, hy + 0.2f, -0.02f}, {0.4f, 0.1f, 0.4f}, pal.hair);
    r.part({0, hy + 0.06f, -0.18f}, {0.4f, 0.3f, 0.08f}, pal.hair);
    for (int side : {-1, 1}) r.part({0.08f * side, hy + 0.02f, 0.175f}, {0.06f, 0.07f, 0.02f}, pal.eyes, pal.eyes == 0xff3a2a ? 3.f : 0.f);
}

void addSlime(std::vector<BoxInstance>& out, uint32_t color, const Pose& pose) {
    const float squash = std::sin(pose.time * 4.0f) * 0.08f;
    Rig r{out, pose, Mat4::rotateY(pose.facing), pose.flash};
    const float h = 0.42f - squash, w = 0.66f + squash;
    r.part({0, h / 2, 0}, {w, h, w}, color, 0.25f);
    r.part({0, h + 0.03f, 0}, {w * 0.7f, 0.08f, w * 0.7f}, shade(color, 1.25), 0.25f);
    for (int side : {-1, 1}) r.part({0.13f * side, h * 0.62f, w / 2}, {0.08f, 0.1f, 0.02f}, 0x141414);
}

void addBat(std::vector<BoxInstance>& out, const Pose& pose) {
    Rig r{out, pose, Mat4::rotateY(pose.facing) * Mat4::translate({0, 1.0f + std::sin(pose.time * 5) * 0.12f, 0}), pose.flash};
    const float flap = std::sin(pose.time * 18) * 0.9f;
    r.part({0, 0, 0}, {0.22f, 0.22f, 0.2f}, 0x4a3a5a);
    for (int side : {-1, 1}) {
        r.part({0.1f * side, 0.04f, 0}, Mat4::rotateZ(flap * float(side)), {0.22f * side, 0, 0}, {0.4f, 0.03f, 0.22f}, 0x5e4a72);
        r.part({0.06f * side, 0.15f, 0.02f}, {0.05f, 0.09f, 0.04f}, 0x4a3a5a);
        r.part({0.05f * side, 0.03f, 0.105f}, {0.04f, 0.04f, 0.02f}, 0xff4a4a, 3.f);
    }
}

void addTileCursor(std::vector<BoxInstance>& out, int tx, int tz, double y, float pulse) {
    const float t = 0.04f, e = 0.6f + pulse;
    auto bar = [&](float cx, float cz, float sx, float sz) {
        BoxInstance b;
        b.local = Mat4::translate({cx, 0.02f, cz}) * Mat4::scale({sx, 0.03f, sz});
        b.x = tx;
        b.y = y;
        b.z = tz;
        b.color = 0xfff0c0;
        b.emissive = e;
        out.push_back(b);
    };
    bar(0.5f, t / 2, 1, t);
    bar(0.5f, 1 - t / 2, 1, t);
    bar(t / 2, 0.5f, t, 1);
    bar(1 - t / 2, 0.5f, t, 1);
}

}  // namespace game
