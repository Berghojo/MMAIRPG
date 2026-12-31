#include "game/sim/attack_moves.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/vecmath.hpp"
#include "game/sim/anim_layers.hpp"

namespace game {

namespace {
using E = Ease;
constexpr float TURN = 2.0f * mm::PI;

/** Value of one joint at the full wind-up, at the blow and at the end of the swing. */
struct Key {
    float wind = 0, hit = 0, follow = 0;
};

struct Figure {
    const char* name = "";
    Key chest, pitch, roll, head;
    Key rightFwd, rightOut, rightElbow, rightTwist;
    Key leftFwd, leftOut, leftElbow;
    Key rightWrist, leftWrist;   // radians the hand lays the weapon out along the arm (negative) or cocks it back
    Key drop, lunge, side, lean;
    Key footLeft, footRight;
    float stance = 0.05f;
    float spins = 0;
    float hop = 0;
    bool left = true;   // the off arm takes part
    bool right = true;
    bool oneHanded = false;   // the off hand lets go of a long hilt
    float power = 1;    // how far the frames of the strike are drawn out
};

Figure cutAcross() {
    return {.name = "hieb",
            .chest = {-1.25f, 0.95f, 1.35f}, .pitch = {-0.12f, 0.30f, 0.22f}, .roll = {0.12f, -0.14f, -0.08f}, .head = {0.05f, -0.10f, -0.05f},
            .rightFwd = {1.35f, 1.50f, 0.95f}, .rightOut = {-1.60f, 0.40f, 0.95f}, .rightElbow = {1.75f, 0.10f, 0.45f}, .rightTwist = {0.0f, 0.1f, 0.2f},
            .leftFwd = {0.95f, -0.35f, -0.55f}, .leftOut = {-0.15f, 0.75f, 0.60f}, .leftElbow = {1.20f, 0.60f, 0.85f},
            .drop = {0.08f, 0.17f, 0.12f}, .lunge = {-0.12f, 0.20f, 0.15f}, .side = {-0.05f, 0.05f, 0.04f}, .lean = {-0.04f, 0.10f, 0.05f},
            .footLeft = {0.05f, 0.34f, 0.32f}, .footRight = {-0.18f, -0.24f, -0.20f}};
}

Figure cutBack() {
    return {.name = "rueckhand",
            .chest = {1.25f, -0.85f, -1.20f}, .pitch = {-0.08f, 0.26f, 0.18f}, .roll = {-0.14f, 0.14f, 0.10f}, .head = {0.0f, -0.08f, -0.05f},
            .rightFwd = {1.50f, 1.45f, 1.05f}, .rightOut = {0.95f, -1.25f, -1.35f}, .rightElbow = {1.85f, 0.12f, 0.45f}, .rightTwist = {1.25f, 1.10f, 0.80f},
            .leftFwd = {-0.30f, 0.80f, 0.90f}, .leftOut = {0.55f, 0.05f, -0.05f}, .leftElbow = {0.70f, 1.25f, 1.30f},
            .drop = {0.09f, 0.14f, 0.10f}, .lunge = {-0.08f, 0.18f, 0.13f}, .side = {0.06f, -0.05f, -0.04f}, .lean = {-0.02f, 0.08f, 0.04f},
            .footLeft = {0.16f, -0.05f, -0.04f}, .footRight = {-0.16f, 0.30f, 0.27f}};
}

Figure cutRising() {
    return {.name = "aufwaertshieb",
            .chest = {-1.05f, 0.75f, 1.10f}, .pitch = {0.52f, -0.16f, -0.26f}, .roll = {0.26f, -0.18f, -0.12f}, .head = {-0.28f, -0.05f, 0.05f},
            .rightFwd = {-0.70f, 1.95f, 2.70f}, .rightOut = {-0.75f, 0.10f, 0.45f}, .rightElbow = {0.55f, 0.12f, 0.40f}, .rightTwist = {-0.35f, 0.30f, 0.45f},
            .leftFwd = {0.60f, 0.05f, -0.45f}, .leftOut = {-0.20f, 0.65f, 0.80f}, .leftElbow = {1.10f, 0.70f, 0.55f},
            .drop = {0.30f, 0.04f, -0.02f}, .lunge = {-0.12f, 0.20f, 0.16f}, .side = {-0.06f, 0.03f, 0.03f}, .lean = {0.08f, -0.06f, -0.06f},
            .footLeft = {0.20f, 0.36f, 0.32f}, .footRight = {-0.26f, -0.22f, -0.16f}};
}

Figure cutFalling() {
    return {.name = "schraeghieb",
            .chest = {-0.95f, 0.80f, 1.05f}, .pitch = {-0.30f, 0.52f, 0.42f}, .roll = {0.18f, -0.22f, -0.14f}, .head = {0.12f, -0.22f, -0.14f},
            .rightFwd = {2.85f, 1.05f, 0.35f}, .rightOut = {-0.75f, 0.20f, 0.60f}, .rightElbow = {1.70f, 0.10f, 0.35f}, .rightTwist = {0.0f, 0.1f, 0.2f},
            .leftFwd = {1.30f, -0.35f, -0.60f}, .leftOut = {0.10f, 0.55f, 0.50f}, .leftElbow = {0.90f, 0.75f, 0.80f},
            .drop = {-0.03f, 0.22f, 0.17f}, .lunge = {-0.13f, 0.24f, 0.18f}, .side = {-0.03f, 0.05f, 0.04f}, .lean = {-0.10f, 0.16f, 0.10f},
            .footLeft = {-0.06f, 0.40f, 0.38f}, .footRight = {-0.12f, -0.28f, -0.24f}, .power = 1.1f};
}

Figure cleave() {
    return {.name = "spalter",
            .chest = {-0.35f, 0.22f, 0.25f}, .pitch = {-0.46f, 0.86f, 0.74f}, .roll = {0.06f, -0.05f, 0.0f}, .head = {0.24f, -0.40f, -0.30f},
            .rightFwd = {3.10f, 0.80f, 0.25f}, .rightOut = {-0.25f, -0.02f, 0.05f}, .rightElbow = {1.65f, 0.08f, 0.22f}, .rightTwist = {0.0f, 0.0f, 0.0f},
            .leftFwd = {2.80f, 0.72f, 0.28f}, .leftOut = {0.10f, -0.15f, -0.10f}, .leftElbow = {1.50f, 0.25f, 0.35f},
            .drop = {-0.06f, 0.34f, 0.30f}, .lunge = {-0.17f, 0.30f, 0.24f}, .side = {}, .lean = {-0.16f, 0.24f, 0.18f},
            .footLeft = {-0.05f, 0.50f, 0.48f}, .footRight = {-0.16f, -0.34f, -0.30f}, .stance = 0.09f, .power = 1.25f};
}

Figure spinCut() {
    Figure f = cutAcross();
    f.name = "drehhieb";
    f.chest = {-0.85f, 0.70f, 0.95f}, f.pitch = {0.16f, 0.14f, 0.10f}, f.roll = {0.10f, -0.16f, -0.10f};
    f.rightFwd = {1.05f, 1.45f, 1.20f}, f.rightOut = {-1.35f, -0.75f, 0.25f}, f.rightElbow = {1.30f, 0.06f, 0.35f};
    f.leftFwd = {0.70f, 0.75f, -0.30f}, f.leftOut = {0.0f, 1.10f, 0.75f};
    f.drop = {0.22f, 0.14f, 0.10f}, f.spins = 1, f.hop = 0.10f, f.power = 1.15f;
    return f;
}

Figure leapCleave() {
    Figure f = cleave();
    f.name = "sprunghieb";
    f.chest = {-0.55f, 0.20f, 0.20f}, f.pitch = {-0.55f, 0.95f, 0.80f};
    f.drop = {0.02f, 0.42f, 0.36f}, f.lunge = {0.02f, 0.38f, 0.30f}, f.hop = 0.62f, f.power = 1.35f;
    return f;
}

Figure thrust() {
    return {.name = "stich",
            .chest = {-1.05f, 0.80f, 0.70f}, .pitch = {0.04f, 0.46f, 0.38f}, .roll = {0.05f, -0.06f, -0.04f}, .head = {-0.05f, -0.30f, -0.22f},
            .rightFwd = {0.15f, 1.62f, 1.50f}, .rightOut = {-0.55f, 0.02f, -0.02f}, .rightElbow = {2.10f, 0.02f, 0.12f}, .rightTwist = {0.30f, 0.55f, 0.50f},
            .leftFwd = {1.10f, -0.75f, -0.60f}, .leftOut = {0.05f, 0.50f, 0.45f}, .leftElbow = {0.55f, 0.35f, 0.45f},
            .drop = {0.12f, 0.27f, 0.22f}, .lunge = {-0.20f, 0.42f, 0.34f}, .side = {}, .lean = {-0.06f, 0.18f, 0.13f},
            .footLeft = {0.02f, 0.56f, 0.54f}, .footRight = {-0.22f, -0.42f, -0.36f}, .power = 1.4f};
}

Figure lowSweep() {
    return {.name = "tiefer_hieb",
            .chest = {1.10f, -0.90f, -1.25f}, .pitch = {0.40f, 0.58f, 0.46f}, .roll = {-0.22f, 0.24f, 0.16f}, .head = {-0.24f, -0.34f, -0.24f},
            .rightFwd = {0.70f, 0.78f, 0.60f}, .rightOut = {0.85f, -1.10f, -1.40f}, .rightElbow = {1.55f, 0.06f, 0.30f}, .rightTwist = {1.10f, 0.95f, 0.60f},
            .leftFwd = {0.10f, 0.95f, 0.85f}, .leftOut = {0.45f, 0.35f, 0.25f}, .leftElbow = {0.80f, 0.70f, 0.90f},
            .drop = {0.34f, 0.44f, 0.36f}, .lunge = {-0.06f, 0.18f, 0.14f}, .side = {0.07f, -0.08f, -0.06f}, .lean = {0.05f, 0.12f, 0.08f},
            .footLeft = {0.22f, 0.10f, 0.08f}, .footRight = {-0.20f, 0.38f, 0.34f}, .stance = 0.13f, .power = 1.1f};
}

Figure drawCut() {
    return {.name = "ziehhieb",
            .chest = {1.35f, -1.00f, -1.30f}, .pitch = {0.46f, 0.20f, 0.10f}, .roll = {-0.16f, 0.20f, 0.14f}, .head = {-0.30f, -0.10f, -0.02f},
            .rightFwd = {0.45f, 1.48f, 1.35f}, .rightOut = {0.75f, -1.30f, -1.65f}, .rightElbow = {1.70f, 0.02f, 0.18f}, .rightTwist = {1.30f, 1.00f, 0.70f},
            .leftFwd = {0.30f, -0.50f, -0.60f}, .leftOut = {0.20f, 0.60f, 0.70f}, .leftElbow = {1.50f, 0.65f, 0.55f},
            .drop = {0.32f, 0.24f, 0.16f}, .lunge = {-0.16f, 0.44f, 0.36f}, .side = {0.04f, -0.05f, -0.04f}, .lean = {0.10f, 0.10f, 0.05f},
            .footLeft = {0.12f, -0.30f, -0.28f}, .footRight = {-0.24f, 0.50f, 0.48f}, .stance = 0.08f, .power = 1.45f};
}

Key turned(Key k) { return {-k.wind, -k.hit, -k.follow}; }

Figure mirrored(Figure f, const char* name) {
    std::swap(f.rightFwd, f.leftFwd), std::swap(f.rightElbow, f.leftElbow), std::swap(f.footLeft, f.footRight);
    const Key out = f.rightOut;
    f.rightOut = turned(f.leftOut), f.leftOut = turned(out);
    f.chest = turned(f.chest), f.roll = turned(f.roll), f.side = turned(f.side);
    f.rightTwist = {};
    f.spins = -f.spins;
    f.name = name;
    return f;
}

Figure twinFall() {
    return {.name = "kreuzhieb",
            .chest = {-0.15f, 0.12f, 0.0f}, .pitch = {-0.38f, 0.62f, 0.46f}, .roll = {}, .head = {0.20f, -0.30f, -0.20f},
            .rightFwd = {2.75f, 0.85f, 0.40f}, .rightOut = {-0.85f, -1.10f, -1.50f}, .rightElbow = {1.40f, 0.06f, 0.25f}, .rightTwist = {},
            .leftFwd = {2.75f, 0.85f, 0.40f}, .leftOut = {0.85f, 1.10f, 1.50f}, .leftElbow = {1.40f, 0.06f, 0.25f},
            .drop = {-0.08f, 0.30f, 0.22f}, .lunge = {-0.12f, 0.32f, 0.24f}, .side = {}, .lean = {-0.12f, 0.20f, 0.12f},
            .footLeft = {-0.05f, 0.40f, 0.38f}, .footRight = {-0.15f, -0.32f, -0.26f}, .stance = 0.08f, .hop = 0.14f, .power = 1.2f};
}

Figure twinOpen() {
    return {.name = "schere",
            .chest = {-0.25f, 0.18f, 0.05f}, .pitch = {0.36f, 0.18f, 0.02f}, .roll = {}, .head = {-0.20f, -0.12f, 0.0f},
            .rightFwd = {1.30f, 1.40f, 1.05f}, .rightOut = {0.60f, -0.95f, -1.70f}, .rightElbow = {1.55f, 0.05f, 0.25f}, .rightTwist = {0.9f, 0.7f, 0.4f},
            .leftFwd = {1.40f, 1.40f, 1.05f}, .leftOut = {-0.60f, 0.95f, 1.70f}, .leftElbow = {1.55f, 0.05f, 0.25f},
            .drop = {0.26f, 0.18f, 0.08f}, .lunge = {-0.14f, 0.34f, 0.26f}, .side = {}, .lean = {0.06f, 0.10f, 0.0f},
            .footLeft = {-0.10f, -0.26f, -0.22f}, .footRight = {0.0f, 0.44f, 0.40f}, .stance = 0.07f, .power = 1.2f};
}

Figure twinSpin() {
    Figure f = twinOpen();
    f.name = "klingenkreisel";
    f.rightFwd = {1.15f, 1.40f, 1.20f}, f.leftFwd = {0.9f, 1.25f, 1.10f};
    f.rightOut = {-0.55f, -1.45f, -1.35f}, f.leftOut = {0.35f, 1.45f, 1.35f};
    f.drop = {0.28f, 0.16f, 0.10f}, f.spins = 1, f.hop = 0.18f;
    return f;
}

Figure twinStab() {
    Figure f = thrust();
    f.name = "doppelstich";
    f.chest = {-0.30f, 0.15f, 0.10f};
    f.leftFwd = {0.10f, 1.55f, 1.42f}, f.leftOut = {0.55f, 0.02f, 0.05f}, f.leftElbow = {2.05f, 0.03f, 0.14f};
    f.rightOut = {-0.55f, -0.02f, -0.05f};
    return f;
}

Figure shieldBash() {
    return {.name = "schildstoss",
            .chest = {0.85f, -0.90f, -0.70f}, .pitch = {0.22f, 0.50f, 0.36f}, .roll = {0.12f, -0.20f, -0.10f}, .head = {-0.16f, -0.26f, -0.16f},
            .rightFwd = {-0.10f, -0.50f, -0.35f}, .rightOut = {-0.60f, -0.75f, -0.65f}, .rightElbow = {0.90f, 0.80f, 0.80f}, .rightTwist = {},
            .leftFwd = {0.05f, 1.62f, 1.40f}, .leftOut = {0.30f, -0.30f, -0.22f}, .leftElbow = {1.45f, 0.30f, 0.55f},
            .drop = {0.20f, 0.26f, 0.18f}, .lunge = {-0.18f, 0.46f, 0.36f}, .side = {}, .lean = {0.02f, 0.18f, 0.10f},
            .footLeft = {0.0f, 0.52f, 0.50f}, .footRight = {-0.22f, -0.32f, -0.26f}, .stance = 0.08f, .power = 0.9f};
}

Figure shieldUpper() {
    Figure f = shieldBash();
    f.name = "schildhaken";
    f.chest = {0.65f, -0.60f, -0.75f}, f.pitch = {0.55f, -0.14f, -0.24f}, f.head = {-0.30f, 0.02f, 0.06f};
    f.leftFwd = {-0.20f, 2.05f, 2.45f}, f.leftOut = {0.20f, -0.15f, 0.05f}, f.leftElbow = {0.90f, 0.85f, 0.60f};
    f.drop = {0.36f, 0.02f, -0.03f}, f.hop = 0.16f;
    return f;
}

Figure shieldSlam() {
    Figure f = shieldBash();
    f.name = "schildschlag";
    f.chest = {-0.25f, 0.15f, 0.10f}, f.pitch = {-0.34f, 0.78f, 0.66f}, f.head = {0.18f, -0.34f, -0.26f};
    f.leftFwd = {2.65f, 0.75f, 0.45f}, f.leftOut = {0.15f, -0.10f, -0.05f}, f.leftElbow = {1.20f, 0.45f, 0.65f};
    f.rightFwd = {0.50f, -0.60f, -0.50f};
    f.drop = {-0.05f, 0.42f, 0.36f}, f.lean = {-0.14f, 0.22f, 0.16f}, f.hop = 0.24f, f.stance = 0.12f, f.power = 1.1f;
    return f;
}

Figure staffSweep() {
    Figure f = cutAcross();
    f.name = "stabschwung";
    f.chest = {-1.40f, 0.85f, 1.40f};
    f.rightFwd = {1.05f, 1.35f, 0.95f}, f.rightOut = {-1.65f, 0.15f, 0.85f}, f.rightElbow = {0.95f, 0.10f, 0.35f}, f.rightTwist = {0.30f, 0.55f, 0.35f};
    return f;
}

Figure staffThrust() {
    Figure f = thrust();
    f.name = "stabstoss";
    f.rightTwist = {0.60f, 0.60f, 0.55f}, f.rightFwd = {0.70f, 1.68f, 1.52f}, f.rightElbow = {2.05f, 0.04f, 0.16f};
    return f;
}

Figure staffSlam() {
    Figure f = cleave();
    f.name = "stabschlag";
    f.leftFwd = {1.80f, -0.25f, -0.40f}, f.leftOut = {0.70f, 0.95f, 0.85f}, f.leftElbow = {0.40f, 0.30f, 0.40f};
    f.rightFwd = {2.80f, 1.05f, 0.75f}, f.rightElbow = {0.90f, 0.55f, 0.75f};
    f.pitch = {-0.36f, 0.46f, 0.36f}, f.drop = {-0.06f, 0.26f, 0.20f}, f.hop = 0.16f, f.power = 0.9f;
    return f;
}

Figure staffTwirl() {
    Figure f = staffSweep();
    f.name = "stabkreisel";
    f.rightOut = {-1.20f, -0.95f, -0.20f}, f.leftFwd = {0.80f, 0.90f, 0.20f}, f.leftOut = {0.10f, 1.15f, 0.90f};
    f.drop = {0.20f, 0.10f, 0.06f}, f.spins = 1, f.hop = 0.12f;
    return f;
}

Figure staffLift() {
    return {.name = "stabheben",
            .chest = {-0.45f, 0.25f, 0.20f}, .pitch = {0.34f, -0.22f, -0.16f}, .roll = {0.10f, -0.06f, -0.04f}, .head = {-0.20f, 0.12f, 0.08f},
            .rightFwd = {0.40f, 2.55f, 2.40f}, .rightOut = {-0.50f, -0.20f, -0.25f}, .rightElbow = {1.50f, 0.20f, 0.35f}, .rightTwist = {0.40f, 0.30f, 0.30f},
            .leftFwd = {0.50f, 0.95f, 0.80f}, .leftOut = {0.0f, 1.05f, 0.95f}, .leftElbow = {1.10f, 0.25f, 0.40f},
            .drop = {0.26f, -0.02f, 0.02f}, .lunge = {-0.08f, 0.12f, 0.08f}, .side = {}, .lean = {0.06f, -0.06f, -0.04f},
            .footLeft = {0.04f, 0.26f, 0.24f}, .footRight = {-0.18f, -0.14f, -0.12f}, .hop = 0.08f, .power = 0.7f};
}

Figure shot() {
    return {.name = "schuss", .pitch = {0.10f, 0.08f, 0.0f}, .drop = {0.03f, 0.04f, 0.05f}, .lunge = {0.02f, 0.02f, -0.07f}, .lean = {0.02f, 0.0f, -0.05f},
            .footLeft = {0.10f, 0.12f, 0.12f}, .footRight = {-0.14f, -0.16f, -0.18f}, .left = false, .right = false, .power = 0};
}

Figure shotKneeling() {
    Figure f = shot();
    f.name = "schuss_kniend";
    f.drop = {0.30f, 0.32f, 0.26f}, f.pitch = {0.16f, 0.14f, 0.04f}, f.lunge = {0.0f, 0.0f, -0.12f};
    f.footLeft = {0.28f, 0.30f, 0.28f}, f.footRight = {-0.30f, -0.32f, -0.32f};
    return f;
}

Figure shotSlide() {
    Figure f = shot();
    f.name = "schuss_gleitend";
    f.drop = {0.10f, 0.12f, 0.20f}, f.lunge = {0.06f, 0.04f, -0.24f}, f.lean = {0.04f, 0.0f, -0.14f}, f.pitch = {0.16f, 0.12f, -0.04f};
    f.footLeft = {0.22f, 0.24f, 0.10f}, f.footRight = {-0.16f, -0.18f, -0.36f};
    return f;
}

Figure shotTurn() {
    Figure f = shot();
    f.name = "schuss_drehung";
    f.spins = 1, f.hop = 0.14f, f.drop = {0.16f, 0.08f, 0.10f};
    return f;
}

Figure shotBraced() {
    Figure f = shot();
    f.name = "schuss_breit";
    f.stance = 0.16f, f.drop = {0.16f, 0.18f, 0.22f}, f.lunge = {0.06f, 0.05f, -0.16f}, f.pitch = {0.20f, 0.16f, -0.06f}, f.lean = {0.05f, 0.03f, -0.10f};
    return f;
}

/** The hand cocks the weapon in the wind-up and lays it out along the arm at the blow, so that the edge leads and not the fist. */
void layWeaponOut(Figure& f, AttackMove move) {
    constexpr Key CUT{0.30f, -0.80f, -0.95f}, THRUST{-0.55f, -1.15f, -1.10f}, FALLING{0.30f, -1.25f, -0.90f}, RISING{0.30f, -0.80f, -0.30f};
    const bool thrust = move == AttackMove::Thrust || move == AttackMove::TwinStab || move == AttackMove::StaffThrust;
    const bool falls = move == AttackMove::CutFalling || move == AttackMove::Cleave || move == AttackMove::LeapCleave || move == AttackMove::StaffSlam;
    const Key& wrist = thrust ? THRUST : falls ? FALLING : move == AttackMove::CutRising ? RISING : CUT;
    if (shootsWith(move) || leadsWithShield(move) || move == AttackMove::None || move == AttackMove::Vent || move == AttackMove::StaffLift) return;
    if (!strikesWithLeft(move)) f.rightWrist = wrist;
    if (strikesWithLeft(move) || strikesWithBoth(move)) f.leftWrist = wrist;
}

std::array<Figure, size_t(AttackMove::Count)> makeFigures() {
    std::array<Figure, size_t(AttackMove::Count)> all{};
    const auto set = [&](AttackMove move, const Figure& f) { all[size_t(move)] = f; };
    set(AttackMove::CutAcross, cutAcross()), set(AttackMove::CutBack, cutBack()), set(AttackMove::CutRising, cutRising()), set(AttackMove::CutFalling, cutFalling());
    set(AttackMove::Cleave, cleave()), set(AttackMove::SpinCut, spinCut()), set(AttackMove::LeapCleave, leapCleave()), set(AttackMove::Thrust, thrust());
    set(AttackMove::LowSweep, lowSweep()), set(AttackMove::DrawCut, drawCut());
    for (const AttackMove move : {AttackMove::DrawCut, AttackMove::LowSweep}) all[size_t(move)].oneHanded = true;
    set(AttackMove::LeftCut, mirrored(cutAcross(), "linker_hieb")), set(AttackMove::LeftRising, mirrored(cutRising(), "linker_aufwaertshieb"));
    set(AttackMove::TwinFall, twinFall()), set(AttackMove::TwinOpen, twinOpen()), set(AttackMove::TwinSpin, twinSpin()), set(AttackMove::TwinStab, twinStab());
    set(AttackMove::ShieldBash, shieldBash()), set(AttackMove::ShieldUpper, shieldUpper()), set(AttackMove::ShieldSlam, shieldSlam());
    set(AttackMove::StaffSweep, staffSweep()), set(AttackMove::StaffThrust, staffThrust()), set(AttackMove::StaffSlam, staffSlam());
    set(AttackMove::StaffTwirl, staffTwirl()), set(AttackMove::StaffLift, staffLift());
    set(AttackMove::Shot, shot()), set(AttackMove::ShotKneeling, shotKneeling()), set(AttackMove::ShotSlide, shotSlide()), set(AttackMove::ShotTurn, shotTurn());
    set(AttackMove::ShotBraced, shotBraced());
    for (size_t move = 0; move < all.size(); ++move) layWeaponOut(all[move], AttackMove(move));
    all[size_t(AttackMove::None)].name = "keiner";
    all[size_t(AttackMove::Vent)].name = "dampf_ablassen";
    return all;
}

const Figure& figureOf(AttackMove move) {
    static const auto figures = makeFigures();
    return figures[std::min(size_t(move), figures.size() - 1)];
}

/** The wind-up is reached early and creeps on, the strike shoots past its mark and swings back a little before the body settles. */
float played(const Key& k, float t, const SwingBeats& b, float start = 0) {
    constexpr float ARRIVES = 0.72f, CREEP = 0.10f, OVERSHOOT = 0.12f, RINGS = 0.45f;
    const float creeping = k.wind + (k.wind - start) * CREEP, past = k.follow + (k.follow - k.hit) * OVERSHOOT;
    const float rings = b.follow + (b.end - b.follow) * RINGS;
    return track(t, {{0, start}, {b.wind * ARRIVES, k.wind, E::Out}, {b.wind, creeping, E::Linear}, {b.hit, k.hit, E::Smooth}, {b.follow, past, E::Out}, {rings, k.follow + (start - k.follow) * 0.35f, E::Smooth}, {b.end, start, E::Smooth}});
}

float held(const Key& k, float t, const SwingBeats& b) { return played(k, t, b, k.wind); }

float smoothStep(float from, float to, float t) {
    const float u = std::clamp((t - from) / std::max(to - from, 1e-4f), 0.0f, 1.0f);
    return u * u * (3 - 2 * u);
}

float archBetween(float from, float to, float t) { return t <= from || t >= to ? 0.0f : std::sin((t - from) / (to - from) * mm::PI); }

/** A foot follows the hips once the step grows wider than a leg can bear. */
float withinStride(float foot, float hips) {
    constexpr float WIDEST = 0.5f;
    return hips + WIDEST * std::tanh((foot - hips) / WIDEST);
}

void stepFeet(SkillPose& p, const Figure& f, float t, const SwingBeats& b) {
    constexpr float LIFT = 0.07f, SETTLES = 0.55f;
    p.footFwd[0] = withinStride(played(f.footLeft, t, b), p.lunge), p.footFwd[1] = withinStride(played(f.footRight, t, b), p.lunge);
    const float wide = f.stance * smoothStep(0, b.wind, t) * (1 - smoothStep(b.follow, b.end, t));
    p.footSide[0] = wide, p.footSide[1] = -wide;
    const float settle = b.follow + (b.end - b.follow) * SETTLES;
    const auto lifted = [&](float from, float to, float way) { return archBetween(from, to, t) * LIFT * std::min(1.0f, std::abs(way) / 0.18f); };
    const std::array<const Key*, 2> feet{&f.footLeft, &f.footRight};
    for (size_t side = 0; side < 2; ++side) {
        const Key& foot = *feet[side];
        p.footLift[side] = lifted(b.wind * 0.8f, b.hit, foot.hit - foot.wind) + lifted(side == 0 ? settle : b.follow, side == 0 ? b.end : settle, foot.follow);
        p.footPitch[side] = -0.25f * archBetween(b.wind * 0.8f, b.hit, t) * std::clamp((foot.hit - foot.wind) / 0.3f, 0.0f, 1.0f);
    }
    const size_t trailing = f.footLeft.hit < f.footRight.hit ? 0 : 1;
    p.footPitch[trailing] += 0.45f * smoothStep(b.wind, b.hit, t) * (1 - smoothStep(b.follow, b.end, t));
}

float spinAt(const Figure& f, float t, const SwingBeats& b) {
    if (f.spins == 0) return 0;
    constexpr float BEFORE_THE_BLOW = 0.62f, SETTLED = 0.2f;
    const float gather = b.wind * 0.45f;
    const float before = smoothStep(gather, b.hit, t) * BEFORE_THE_BLOW, after = smoothStep(b.hit - 0.04f, b.follow + SETTLED * (b.end - b.follow), t) * (1 - BEFORE_THE_BLOW);
    return f.spins * TURN * (before + after);
}
}  // namespace

const char* attackMoveName(AttackMove move) { return figureOf(move).name; }

bool parseAttackMove(const std::string& name, AttackMove& out) {
    for (int m = 1; m < int(AttackMove::Count); ++m)
        if (name == attackMoveName(AttackMove(m))) return out = AttackMove(m), true;
    return false;
}

bool strikesWithLeft(AttackMove m) { return m == AttackMove::LeftCut || m == AttackMove::LeftRising; }
bool strikesWithBoth(AttackMove m) { return m == AttackMove::TwinFall || m == AttackMove::TwinOpen || m == AttackMove::TwinSpin || m == AttackMove::TwinStab; }
bool shootsWith(AttackMove m) { return m >= AttackMove::Shot && m <= AttackMove::ShotBraced; }
bool leadsWithShield(AttackMove m) { return m == AttackMove::ShieldBash || m == AttackMove::ShieldUpper || m == AttackMove::ShieldSlam; }

SkillPose attackPose(AttackMove move, float sec, const SwingBeats& b) {
    SkillPose p;
    if (move == AttackMove::None || move == AttackMove::Vent || sec < 0 || sec > b.end) return p;
    constexpr float ARMS_IN = 0.07f, ARMS_OUT = 0.16f;
    const Figure& f = figureOf(move);
    p.weight = 1;
    const float arms = smoothStep(0, std::min(ARMS_IN, 0.6f * b.wind), sec) * (1 - smoothStep(b.end - std::min(ARMS_OUT, 0.8f * (b.end - b.follow)), b.end, sec));
    p.rightWeight = f.right ? arms : 0, p.leftWeight = f.left ? arms : 0;
    p.chestYaw = played(f.chest, sec, b), p.spinePitch = played(f.pitch, sec, b), p.spineRoll = played(f.roll, sec, b), p.headPitch = played(f.head, sec, b);
    p.rFwd = held(f.rightFwd, sec, b), p.rOut = held(f.rightOut, sec, b), p.rElbow = std::max(0.0f, held(f.rightElbow, sec, b)), p.rTwist = held(f.rightTwist, sec, b);
    p.lFwd = held(f.leftFwd, sec, b), p.lOut = held(f.leftOut, sec, b), p.lElbow = std::max(0.0f, held(f.leftElbow, sec, b));
    p.rWrist = played(f.rightWrist, sec, b), p.lWrist = played(f.leftWrist, sec, b);
    p.drop = played(f.drop, sec, b), p.lunge = played(f.lunge, sec, b), p.side = played(f.side, sec, b), p.pelvisPitch = played(f.lean, sec, b);
    p.spin = spinAt(f, sec, b);
    p.hop = f.hop * archBetween(b.wind * 0.45f, b.hit + 0.02f, sec);
    stepFeet(p, f, sec, b);
    if (f.oneHanded) p.offhandFree = arms;
    if (shootsWith(move)) p.rifleAim = p.rifleGrip = true, p.scope = 1;
    return p;
}

SwingStretch swingStretch(AttackMove move, float sec, const SwingBeats& b) {
    const Figure& f = figureOf(move);
    if (f.power <= 0 || move == AttackMove::None || sec <= 0) return {};
    constexpr float DRAWN_OUT = 0.075f, SPRINGS_BACK = 0.05f, LANDS = 0.11f;
    SwingStretch s;
    const float from = std::max(0.0f, b.hit - DRAWN_OUT);
    s.limb = f.power * (sec < b.hit ? smoothStep(from, b.hit - 0.012f, sec) : 1 - smoothStep(b.hit, b.hit + SPRINGS_BACK, sec));
    const float gathers = archBetween(b.wind * 0.35f, b.hit - 0.4f * DRAWN_OUT, sec), flies = archBetween(from, b.hit + 0.015f, sec), lands = archBetween(b.hit, b.hit + LANDS, sec);
    s.body = std::clamp(f.power * (flies - 0.55f * gathers - 0.75f * lands), -1.0f, 1.0f);
    return s;
}

}  // namespace game
