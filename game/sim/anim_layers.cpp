#include "game/sim/anim_layers.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/characters.hpp"  // StowReach

namespace game {
using namespace mm;

// ---------------------------------------------------------------------------- curves

float smoothRange(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float bump(float a, float b, float c, float d, float x) { return smoothRange(a, b, x) * (1.0f - smoothRange(c, d, x)); }

float ease(Ease e, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    switch (e) {
        case Ease::Out: {  // cubic ease-out: fast start, soft arrival (strikes)
            const float k = 1 - t;
            return 1 - k * k * k;
        }
        case Ease::In: return t * t * t;  // slow start (heavy wind-ups, heaves)
        case Ease::Linear: return t;
        default: return t * t * (3 - 2 * t);
    }
}

float track(float t, std::initializer_list<Key> keys) {
    auto it = keys.begin();
    Key prev = *it;
    if (t <= prev.t) return prev.v;
    for (++it; it != keys.end(); ++it) {
        if (t <= it->t) return prev.v + (it->v - prev.v) * ease(it->ease, (t - prev.t) / std::max(it->t - prev.t, 1e-6f));
        prev = *it;
    }
    return prev.v;
}

// ---------------------------------------------------------------------------- species

const SpeciesStyle& speciesStyle(Species s) {
    //                                   hunch  sway  arms  bounce look  snap  jitter twitch
    static const SpeciesStyle HUMAN     {0.0f,  1.0f, 1.0f, 1.0f,  3.4f, 0.30f, 0.0f,  0.0f};
    static const SpeciesStyle AUTOMATON {-0.02f, 0.4f, 0.75f, 0.6f, 4.2f, 0.08f, 0.006f, 1.0f};
    static const SpeciesStyle RATFOLK   {0.26f, 1.15f, 1.1f, 1.25f, 1.4f, 0.16f, 0.0f,  1.0f};
    switch (s) {
        case Species::Automaton: return AUTOMATON;
        case Species::Ratfolk: return RATFOLK;
        default: return HUMAN;
    }
}

// ---------------------------------------------------------------------------- weapons

namespace {
constexpr uint8_t HIP = uint8_t(StowReach::Hip), BACK = uint8_t(StowReach::Back), LOWBACK = uint8_t(StowReach::LowBack);
// One row per game::Weapon, in enum order. New weapon types (rifle, ...) add a row here.
//  name            heavy two   holster  reach drawT rest                      guard fwd/out/elbow
std::array<WeaponAnimProfile, size_t(Weapon::Count)> PROFILES = {{  // mutable only for overrideGrabPose
    // grab poses fitted to the sculpted holster sockets (test "Waffe ziehen: Hand am Holster beim Griffwechsel")
    {"unbewaffnet", 0.0f, false, 0, 0.0f, 0.3f, WeaponRest::Guard, 0.3f, -0.15f, 1.3f, {}, {}},
    {"Saebel", 0.0f, false, HIP, 1.2f, 0.4f, WeaponRest::Guard, 0.35f, -0.15f, 1.15f,
     {0.88f, 0.66f, 0.01f, 1.7f, 0.7f}, {0.5f, -0.3f, -0.2f, -0.3f, 0.0f}},      // cross-draw from the left hip, sweep out
    {"Hackmesser", 0.5f, false, LOWBACK, 0.85f, 0.45f, WeaponRest::LowHang, 0.15f, -0.42f, 0.45f,
     {-1.21f, 0.22f, 1.55f, -0.32f, 0.14f}, {0.2f, -0.6f, 0.3f, 0.15f, 0.0f}},     // behind the back, round the hip to the side
    {"Dampfhammer", 1.0f, true, BACK, 1.55f, 0.75f, WeaponRest::TwoHandLow, 0.5f, 0.12f, 0.85f,
     {-0.91f, 0.07f, 0.79f, 0.0f, 0.0f}, {1.2f, -0.4f, 0.3f, -0.3f, 0.1f}},   // haft low behind the back, heaved up and over
    {"Laternenstab", 0.65f, false, BACK, 1.65f, 0.6f, WeaponRest::Upright, 0.3f, -0.3f, 1.05f,
     {-0.25f, 0.16f, 0.02f, -0.2f, -0.05f}, {0.6f, -0.5f, 0.4f, 0.0f, 0.0f}},    // upright in the right hand, free hand casts
    {"Dampfgewehr", 0.45f, true, BACK, 1.3f, 0.6f, WeaponRest::Shouldered, 0.95f, 0.35f, 1.7f,
     {-0.25f, 0.54f, 0.01f, 0.0f, 0.0f}, {0.9f, -0.3f, 0.3f, -0.2f, 0.05f}, 0.32f},  // slung diagonally, muzzle over the right shoulder
}};
static_assert(PROFILES.size() == size_t(Weapon::Count), "one WeaponAnimProfile row per game::Weapon");
}  // namespace

const WeaponAnimProfile& weaponAnimProfile(uint8_t weapon) { return weapon < PROFILES.size() ? PROFILES[weapon] : PROFILES[0]; }
int weaponAnimProfileCount() { return int(PROFILES.size()); }
void overrideGrabPose(uint8_t weapon, const ArmReach& grab) {
    if (weapon < PROFILES.size()) PROFILES[weapon].grab = grab;
}
const WeaponAnimProfile& RIFLE_PROFILE = PROFILES[size_t(Weapon::Rifle)];

namespace {
// One row per game::Offhand, in enum order (left-arm guard: fwd, out (+ = away from the body), elbow).
//  name           bulk   guard fwd/out/elbow   hold  dual   mainLow  grab (left arm)
std::array<OffhandAnimProfile, size_t(Offhand::Count)> OFFHANDS = {{  // mutable only for overrideOffhandGrab
    {"keine", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, false, {}},
    {"Schutzschild", 0.45f, 1.05f, -0.15f, 1.5f, 1.0f, false, true, {-0.56f, -0.79f, 0.0f, 0.0f, 0.0f}},  // held forward, stays up
    {"Hackmesser", 0.0f, 0.15f, 0.42f, 0.45f, 0.0f, true, false, {-1.36f, -0.43f, 1.53f, 0.0f, -0.19f}},  // low and outward, alternating
    {"Turmschild", 0.65f, 1.0f, -0.12f, 1.55f, 1.0f, false, true, {-0.5f, -0.89f, 0.0f, 0.0f, 0.0f}},  // braced forward, stays up (Bollwerk)
}};
static_assert(OFFHANDS.size() == size_t(Offhand::Count), "one OffhandAnimProfile row per game::Offhand");
}  // namespace

const OffhandAnimProfile& offhandAnimProfile(uint8_t offhand) { return offhand < OFFHANDS.size() ? OFFHANDS[offhand] : OFFHANDS[0]; }
int offhandAnimProfileCount() { return int(OFFHANDS.size()); }
void overrideOffhandGrab(uint8_t offhand, const ArmReach& grab) {
    if (offhand < OFFHANDS.size()) OFFHANDS[offhand].grab = grab;
}
float loadoutHeaviness(uint8_t weapon, uint8_t offhand) {
    return std::min(1.0f, weaponAnimProfile(weapon).heaviness + offhandAnimProfile(offhand).bulk);
}

const WeaponAnimProfile& holsterProfile(uint8_t holster) {
    for (const WeaponAnimProfile& p : PROFILES)
        if (p.holster == holster) return p;
    return PROFILES[0];
}

// ---------------------------------------------------------------------------- gait

float actorStepLength(float speed, float heavy) {
    // 0.75 m walking (1.9 m/s) .. 1.3 m sprinting (6.6 m/s), still growing a little beyond for faster sprints
    const float k = std::clamp((speed - 1.9f) / 4.7f, 0.0f, 1.45f);
    return (0.75f + 0.55f * k) * (1.0f + 0.15f * std::clamp(heavy, 0.0f, 1.0f));
}

float actorStanceFraction(float speed, float heavy) {
    return 0.6f - 0.25f * smoothRange(2.4f, 4.4f, speed) + 0.05f * std::clamp(heavy, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------- idle

const char* idleVariantName(IdleVariant v) {
    switch (v) {
        case IdleVariant::Stretch: return "Strecken";
        case IdleVariant::CheckWeapon: return "Waffe pruefen";
        case IdleVariant::CrackNeck: return "Nacken knacken";
        case IdleVariant::AdjustGear: return "Ausruestung richten";
        case IdleVariant::ShiftFeet: return "Fuesse versetzen";
        default: return "keine";
    }
}

float idleVariantDuration(IdleVariant v) {
    switch (v) {
        case IdleVariant::Stretch: return 2.8f;
        case IdleVariant::CheckWeapon: return 2.0f;
        case IdleVariant::CrackNeck: return 1.6f;
        case IdleVariant::AdjustGear: return 2.0f;
        case IdleVariant::ShiftFeet: return 1.3f;
        default: return 0;
    }
}

namespace {
float h01(uint32_t seed, int a, int b = 0) { return float(hashToFloat(hash2(seed, a, b))); }
constexpr int VARIANTS = int(IdleVariant::Count) - 1;
}  // namespace

float idleFirstDelay(uint32_t seed) { return 3.0f + 3.0f * h01(seed, 11); }

IdleSlot idleVariantAt(uint32_t seed, float stillClock) {
    const float c = stillClock - idleFirstDelay(seed);
    if (c < 0) return {};
    const float period = 7.0f + 5.0f * h01(seed, 12);
    const int k = int(c / period);
    // walk the variants with a per-seed stride coprime to their count: never the same twice in a row
    const int base = int(hash2(seed, 13, 0) % uint32_t(VARIANTS));
    const int step = 1 + int(hash2(seed, 14, 0) % uint32_t(VARIANTS - 1));
    const IdleVariant v = IdleVariant(1 + (base + k * step) % VARIANTS);
    const float dur = idleVariantDuration(v);
    const float start = (period - dur) * h01(seed, 15, k);
    const float local = c - float(k) * period - start;
    if (local < 0 || local >= dur) return {};
    return {v, local / dur, k};
}

IdlePose idleLayer(const IdleInput& in) {
    IdlePose o;
    const float w = std::clamp(in.weight, 0.0f, 1.0f);
    if (w <= 0.001f) return o;
    const SpeciesStyle& st = speciesStyle(in.species);
    const float c = std::clamp(in.combat, 0.0f, 1.0f), relaxed = 1.0f - c;
    const float heavy = std::clamp(in.heavy, 0.0f, 1.0f);
    const float t = in.time;
    const float ph = h01(in.seed, 1) * 6.2832f;  // per-actor phase: a crowd never breathes in sync

    // breathing: slow and deep relaxed, quicker and shallower when combat-ready; automatons pump in a
    // sharper pressure cycle
    const float rate = (0.27f + 0.18f * c) * (0.9f + 0.2f * h01(in.seed, 2)) * 6.2832f;
    float br = std::sin(t * rate + ph);
    if (in.species == Species::Automaton) br = std::clamp(br * 1.8f, -1.0f, 1.0f);
    const float breathe = br * (0.022f - 0.006f * c) * (0.6f + 0.4f * st.sway);
    o.spinePitch -= breathe * 0.6f;
    o.headPitch += breathe * 0.4f;
    o.shoulderDrop -= breathe * 0.5f;
    o.lOut += breathe * 0.3f, o.rOut -= breathe * 0.3f;

    // weight shift: slow sway relaxed, light bounce on the balls of the feet in a fight
    const float sw = std::sin(t * (0.29f + 0.07f * h01(in.seed, 3)) + ph * 1.7f) + 0.35f * std::sin(t * 0.83f + ph);
    o.hipShift += sw * (0.026f * relaxed + 0.012f * c) * st.sway;
    o.hipRoll += sw * (0.03f * relaxed + 0.012f * c) * st.sway;
    o.crouch += c * (0.055f + 0.06f * heavy) + c * 0.009f * (0.5f + 0.5f * std::sin(t * 9.4f + ph)) * st.sway;

    // combat-ready stance: bladed torso, staggered and wider feet, a forward lean; heavy weapons sit lower
    o.spinePitch += c * (0.1f + 0.08f * heavy);
    o.chestYaw += c * -0.18f;
    o.footFwd[0] += c * 0.13f, o.footFwd[1] -= c * 0.1f;
    o.footSide[0] += c * (0.04f + 0.05f * heavy), o.footSide[1] -= c * (0.04f + 0.05f * heavy);

    // glances: hold, then turn to a new target (snappy for automatons and ratfolk); some return to the front
    if (in.look) {
        const float win = st.lookPeriod * (0.8f + 0.4f * h01(in.seed, 4));
        const float g = t / win + h01(in.seed, 5) * 7.0f;
        const int k = int(std::floor(g));
        auto target = [&](int i, float& yaw, float& pitch) {
            const bool front = h01(in.seed, 20, i) < 0.35f;
            yaw = front ? 0.0f : (h01(in.seed, 21, i) - 0.5f) * 1.2f;
            pitch = front ? 0.0f : (h01(in.seed, 22, i) - 0.45f) * 0.25f;
        };
        float y0, p0, y1, p1;
        target(k - 1, y0, p0);
        target(k, y1, p1);
        const float m = ease(Ease::Smooth, (g - float(k)) / st.lookSnap);
        const float lw = relaxed;
        o.headYaw += (y0 + (y1 - y0) * m) * lw;
        o.headPitch += (p0 + (p1 - p0) * m) * lw;
        o.chestYaw += (y0 + (y1 - y0) * m) * 0.12f * lw;  // the shoulders follow a little
    }

    // species flavour
    if (st.jitter > 0) {  // servo jitter
        const float j = std::sin(t * 37.1f + ph) * 0.6f + std::sin(t * 53.7f + 1.3f) * 0.4f;
        o.headYaw += j * st.jitter, o.headPitch += std::sin(t * 41.3f + ph) * st.jitter * 0.7f;
        o.rFwd += j * st.jitter * 0.5f, o.lFwd -= j * st.jitter * 0.5f;
    }
    if (st.twitch > 0) {
        if (in.species == Species::Automaton) {  // steam twitch: a valve vents, the chassis shudders
            const float per = 4.5f + 3.0f * h01(in.seed, 6);
            const float tau = std::fmod(t + per * h01(in.seed, 7), per);
            const float x = tau < 0.7f ? std::exp(-7.0f * tau) * std::sin(tau * 48.0f) : 0.0f;
            o.spineRoll += x * 0.045f * st.twitch;
            o.shoulderDrop -= std::abs(x) * 0.06f * st.twitch;
            o.headPitch += x * 0.04f * st.twitch;
        } else {  // ratfolk: sniffing bursts and quick ear-flick head tilts
            const float per = 2.2f + 1.6f * h01(in.seed, 6);
            const float tau = std::fmod(t + per * h01(in.seed, 7), per);
            const float burst = bump(0.0f, 0.08f, 0.5f, 0.7f, tau);
            o.headPitch += std::sin(t * 23.0f) * 0.035f * burst * st.twitch;
            const float flick = bump(1.0f, 1.07f, 1.2f, 1.4f, tau) * (h01(in.seed, 8, int(t / per)) < 0.5f ? 1.0f : -1.0f);
            o.headRoll += flick * 0.16f * st.twitch;
            o.headYaw += flick * 0.1f * st.twitch;
        }
    }

    // idle variants (relaxed only)
    const float vw = in.variants ? relaxed : 0.0f;
    const IdleSlot slot = vw > 0 ? idleVariantAt(in.seed, in.stillClock) : IdleSlot{};
    const float u = slot.u;
    switch (slot.variant) {
        case IdleVariant::Stretch: {  // arms overhead, lean back, rise, a shiver at the top
            const float e = bump(0.0f, 0.32f, 0.7f, 1.0f, u) * vw;
            const float shake = std::sin(t * 21.0f) * 0.025f * bump(0.3f, 0.4f, 0.6f, 0.7f, u);
            o.lFwd += (2.5f + shake) * e, o.rFwd += (2.5f - shake) * e;
            o.lOut += 0.3f * e, o.rOut -= 0.3f * e;
            o.lElbow += 0.25f * e, o.rElbow += 0.25f * e;
            o.spinePitch -= 0.24f * e;
            o.headPitch -= 0.28f * e;
            o.crouch -= 0.025f * e;
            o.shoulderDrop -= 0.12f * e;
            break;
        }
        case IdleVariant::CheckWeapon: {  // a look down at the holster, the hand pats it
            const float e = bump(0.0f, 0.25f, 0.75f, 1.0f, u) * vw;
            o.headPitch += 0.38f * e, o.headYaw += 0.35f * e;
            o.chestYaw += 0.16f * e;
            o.rFwd += 0.3f * e, o.rOut += 0.55f * e;
            o.rElbow += (0.95f + 0.15f * std::sin(u * 50.0f)) * e;
            break;
        }
        case IdleVariant::CrackNeck: {  // hand to the neck, the head snaps left then right
            const float e = bump(0.0f, 0.18f, 0.82f, 1.0f, u) * vw;
            const float roll = track(u, {{0.15f, 0}, {0.3f, 1, Ease::Out}, {0.4f, 1}, {0.55f, -1, Ease::Out}, {0.66f, -1}, {0.85f, 0}});
            o.headRoll += 0.4f * roll * vw;
            o.spineRoll -= 0.05f * roll * vw;
            o.lFwd += 1.0f * e, o.lElbow += 2.0f * e, o.lOut += 0.15f * e;
            o.shoulderDrop -= 0.1f * e;
            break;
        }
        case IdleVariant::AdjustGear: {  // both hands to the chest strap, a tug
            const float e = bump(0.0f, 0.2f, 0.8f, 1.0f, u) * vw;
            const float tug = bump(0.4f, 0.47f, 0.52f, 0.65f, u) * vw;
            o.lFwd += 0.55f * e, o.rFwd += 0.55f * e;
            o.lElbow += 1.75f * e - 0.3f * tug, o.rElbow += 1.75f * e - 0.3f * tug;
            o.lOut -= 0.3f * e, o.rOut += 0.3f * e;
            o.spinePitch += 0.07f * tug;
            o.headPitch += 0.22f * e;
            o.shoulderDrop += 0.06f * tug;
            break;
        }
        case IdleVariant::ShiftFeet: {  // weight onto one foot, the other steps out and back
            const int free = h01(in.seed, 30, slot.index) < 0.5f ? 0 : 1;
            const float sd = free == 0 ? 1.0f : -1.0f;  // outwards (left = +X)
            const float e = bump(0.0f, 0.25f, 0.8f, 1.0f, u) * vw;
            o.hipShift -= sd * 0.035f * e;
            o.hipRoll -= sd * 0.03f * e;
            o.footSide[free] += sd * 0.08f * bump(0.2f, 0.42f, 0.62f, 0.84f, u) * vw;
            o.footLift[free] += 0.05f * (bump(0.2f, 0.3f, 0.32f, 0.42f, u) + bump(0.62f, 0.72f, 0.74f, 0.84f, u)) * vw;
            break;
        }
        default: break;
    }

    // hunch / posture is applied by the animators (it is not idle-only)
    float* f[] = {&o.spinePitch, &o.spineRoll, &o.chestYaw, &o.headYaw, &o.headPitch, &o.headRoll, &o.lFwd, &o.lOut, &o.lElbow,
                  &o.rFwd, &o.rOut, &o.rElbow, &o.shoulderDrop, &o.crouch, &o.hipShift, &o.hipRoll,
                  &o.footFwd[0], &o.footFwd[1], &o.footSide[0], &o.footSide[1], &o.footLift[0], &o.footLift[1]};
    for (float* p : f) *p *= w;
    return o;
}

}  // namespace game
