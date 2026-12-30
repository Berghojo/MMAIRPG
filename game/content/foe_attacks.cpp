#include "game/content/foe_attacks.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {

constexpr float TURN = 6.2831853f;
constexpr Vec3 TORN_AIR{0.62f, 0.66f, 0.7f};

float hashed(float value) {
    const float wild = std::sin(value * 91.7f) * 43758.5453f;
    return wild - std::floor(wild);
}

float seedOf(Vec3 at) { return hashed(at.x * 1.3f + at.z * 2.7f + at.y); }

Vec3 wayOf(const FlyingMissile& missile) {
    const float speed = length(missile.velocity);
    return speed > 0.01f ? missile.velocity / speed : Vec3{0, -1, 0};
}

}  // namespace

bool warnsOnFloor(EnemyAbilityKind kind) {
    switch (kind) {
        case EnemyAbilityKind::Area:
        case EnemyAbilityKind::Charge:
        case EnemyAbilityKind::Leap:
        case EnemyAbilityKind::Lob:
        case EnemyAbilityKind::Barrage:
        case EnemyAbilityKind::Airdrop: return true;
        default: return false;
    }
}

bool swingsWeapon(EnemyAbilityKind kind) { return kind == EnemyAbilityKind::Strike || kind == EnemyAbilityKind::Area; }

bool rushes(EnemyAbilityKind kind) { return kind == EnemyAbilityKind::Charge || kind == EnemyAbilityKind::Leap || kind == EnemyAbilityKind::Vault; }

void HandTrail::note(float at, Vec3 chest, const std::array<Vec3, 2>& hands) {
    constexpr float FORGETS_AFTER = 0.5f;
    if (known_ > 0 && (at < newest().at || at - newest().at > FORGETS_AFTER)) known_ = 0;
    moments_[next_] = {at, chest, hands};
    next_ = (next_ + 1) % KEPT;
    known_ = std::min(known_ + 1, KEPT);
}

const HandTrail::Moment& HandTrail::before(float seconds) const {
    const float wanted = newest().at - seconds;
    size_t back = 1;
    while (back < known_ && moments_[(next_ + KEPT - back) % KEPT].at > wanted) ++back;
    return moments_[(next_ + KEPT - back) % KEPT];
}

Vec3 HandTrail::leadingHand() const {
    constexpr float RECENTLY = 0.12f;
    if (known_ == 0) return {};
    const Moment &now = newest(), &past = before(RECENTLY);
    return length(now.hands[0] - past.hands[0]) > length(now.hands[1] - past.hands[1]) ? now.hands[0] : now.hands[1];
}

std::optional<EffectShape> HandTrail::stroke(Vec3 ink, Vec3 light) const {
    constexpr float WINDOW = 0.2f, WEAPON_REACH = 1.7f, LEAST_TRAVEL = 0.35f;
    if (known_ < 3) return {};
    const Moment &now = newest(), &middle = before(0.5f * WINDOW), &past = before(WINDOW);
    const auto travelled = [&](size_t hand) { return length(now.hands[hand] - middle.hands[hand]) + length(middle.hands[hand] - past.hands[hand]); };
    const size_t hand = travelled(0) > travelled(1) ? 0 : 1;
    if (travelled(hand) < LEAST_TRAVEL) return {};
    SwingPath path;
    path.pivot = now.chest;
    const std::array<const Moment*, 3> moments{&past, &middle, &now};
    for (size_t k = 0; k < moments.size(); ++k) path.tip[k] = now.chest + (moments[k]->hands[hand] - moments[k]->chest) * WEAPON_REACH;
    std::optional<EffectShape> stroke = brushStroke(path, ink);
    if (stroke) stroke->accent = light;
    return stroke;
}

Vec3 lobPoint(Vec3 from, Vec3 to, float share) {
    constexpr float PEAK_PER_METRE = 0.2f, HIGHEST_PEAK = 3.5f;
    const float peak = std::min(HIGHEST_PEAK, length(Vec2{to.x - from.x, to.z - from.z}) * PEAK_PER_METRE);
    return from + (to - from) * share + Vec3{0, 4.0f * peak * share * (1.0f - share), 0};
}

std::vector<FlyingMissile> MissileWatch::struck(const std::vector<FlyingMissile>& now, float dt) {
    constexpr float LEEWAY = 0.7f;
    std::vector<FlyingMissile> gone;
    std::vector<bool> known(now.size(), false);
    for (const FlyingMissile& old : before_) {
        const Vec3 expected = old.at + old.velocity * dt;
        const float reach = LEEWAY + length(old.velocity) * dt;
        size_t nearest = now.size();
        float best = reach;
        for (size_t k = 0; k < now.size(); ++k) {
            const float off = length(now[k].at - expected);
            if (known[k] || now[k].owner != old.owner || now[k].kind != old.kind || off > best) continue;
            best = off, nearest = k;
        }
        if (nearest < now.size()) known[nearest] = true;
        else gone.push_back(old);
    }
    before_ = now;
    return gone;
}

void appendMissileTail(const FlyingMissile& missile, const MissileLook& look, std::vector<EffectShape>& out) {
    constexpr float LONGEST = 2.6f, TAIL_SECONDS = 0.13f, STEADY = 0.35f, SHORTEST = 0.25f;
    const float longest = std::min({LONGEST, length(missile.velocity) * TAIL_SECONDS, missile.flown});
    if (longest < SHORTEST) return;
    const Vec3 way = wayOf(missile);
    EffectShape tail;
    tail.kind = EffectKind::Stream, tail.pos = missile.at - way * longest, tail.up = way, tail.height = longest;
    tail.size = look.glows ? 0.26f : 0.12f, tail.span = float(look.glows ? look.element : Element::Wind), tail.age = STEADY;
    tail.color = look.glows ? look.tone : TORN_AIR, tail.accent = look.glows ? look.light : TORN_AIR;
    tail.alpha = look.glows ? 1.0f : 0.5f, tail.seed = hashed(float(missile.owner));
    out.push_back(tail);
    if (!look.glows) return;
    EffectShape head;
    head.kind = EffectKind::Orb, head.pos = missile.at, head.size = 0.42f, head.age = STEADY, head.alpha = 0.85f;
    head.color = look.tone, head.accent = look.light, head.seed = tail.seed;
    out.push_back(head);
}

void appendMissileBurst(const FlyingMissile& missile, const MissileLook& look, std::vector<PassingShape>& out) {
    const Vec3 back = wayOf(missile) * -1.0f;
    PassingShape burst;
    burst.shape.kind = EffectKind::Element, burst.shape.pos = missile.at, burst.shape.seed = seedOf(missile.at);
    burst.shape.span = float(look.glows ? look.element : Element::Quake), burst.shape.size = look.glows ? 1.0f : 0.65f;
    burst.shape.color = look.tone, burst.shape.accent = look.light;
    burst.seconds = 0.55f, burst.drift = back * 0.4f;
    out.push_back(burst);
    PassingShape smoke;
    smoke.shape.kind = EffectKind::Smoke, smoke.shape.pos = missile.at + back * 0.2f, smoke.shape.size = 0.3f, smoke.shape.seed = hashed(burst.shape.seed + 1.0f);
    smoke.shape.color = smoke.shape.accent = {0.3f, 0.28f, 0.26f};
    smoke.shape.alpha = 0.6f, smoke.shape.span = 0, smoke.seconds = 1.0f, smoke.grows = 0.6f, smoke.drift = back * 0.5f + Vec3{0, 0.7f, 0};
    out.push_back(smoke);
}

void appendRushDust(Vec3 feet, Vec3 velocity, float scale, float seed, std::vector<PassingShape>& out) {
    const float aside = (hashed(seed) - 0.5f) * 0.9f * scale;
    const float speed = std::max(length(velocity), 0.01f);
    const Vec3 way = velocity / speed, side{way.z, 0, -way.x};
    PassingShape puff;
    puff.shape.kind = EffectKind::Smoke, puff.shape.pos = feet + side * aside + Vec3{0, 0.25f * scale, 0};
    puff.shape.size = (0.3f + 0.15f * hashed(seed + 2.0f)) * scale, puff.shape.seed = hashed(seed + 5.0f);
    puff.shape.color = puff.shape.accent = {0.46f, 0.41f, 0.35f};
    puff.shape.alpha = 0.7f, puff.shape.span = 0;
    puff.seconds = 0.9f, puff.grows = 0.7f * scale, puff.drift = way * (speed * 0.12f) + side * aside + Vec3{0, 0.5f, 0};
    out.push_back(puff);
}

void advancePassing(std::vector<PassingShape>& shapes, float dt) {
    for (PassingShape& passing : shapes) passing.age += dt;
    std::erase_if(shapes, [](const PassingShape& passing) { return passing.age >= passing.seconds; });
}

EffectShape shownNow(const PassingShape& passing) {
    EffectShape shape = passing.shape;
    const float share = std::clamp(passing.age / passing.seconds, 0.0f, 0.999f), grown = 1.0f - (1.0f - share) * (1.0f - share);
    shape.age = share;
    shape.pos += passing.drift * (grown * passing.seconds);
    shape.size += passing.grows * grown;
    return shape;
}

void appendPoolSurface(Vec3 at, float radius, float strength, float time, const MissileLook& look, std::vector<EffectShape>& out) {
    constexpr int WISPS = 4;
    constexpr float SECONDS = 2.6f, STEADY = 0.4f;
    if (look.element == Element::Fire) {
        EffectShape bed;
        bed.kind = EffectKind::Magma, bed.pos = at, bed.size = radius, bed.age = STEADY, bed.span = 0, bed.alpha = strength;
        bed.color = look.tone, bed.accent = look.light, bed.seed = seedOf(at);
        out.push_back(bed);
    }
    for (int k = 0; k < WISPS; ++k) {
        const float life = time / SECONDS + float(k) / WISPS + seedOf(at), age = life - std::floor(life), own = std::floor(life) * 5.0f + float(k) + seedOf(at) * 40.0f;
        const float around = hashed(own) * TURN, away = radius * 0.7f * std::sqrt(hashed(own + 1.0f));
        EffectShape wisp;
        wisp.kind = EffectKind::Smoke, wisp.size = (0.32f + 0.25f * age) * std::min(radius, 3.0f), wisp.age = age, wisp.seed = hashed(own + 2.0f);
        wisp.pos = at + Vec3{std::sin(around) * away, 0.25f * wisp.size + 0.35f * age, std::cos(around) * away};
        const float brightest = std::max({look.tone.x, look.tone.y, look.tone.z, 0.01f});
        wisp.color = wisp.accent = look.element == Element::Fire ? Vec3{0.14f, 0.12f, 0.11f} : look.tone * (0.32f / brightest) + Vec3{0.05f, 0.05f, 0.05f};
        wisp.alpha = 0.55f * strength, wisp.span = 0;
        out.push_back(wisp);
    }
}

}  // namespace game
