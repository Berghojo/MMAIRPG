#pragma once
#include <array>
#include <optional>
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "game/content/battle_drama.hpp"
#include "game/content/enemy_defs.hpp"

namespace game {

/** Whether an ability announces itself with a danger area on the floor; the others show their picture the moment they are let go. */
bool warnsOnFloor(EnemyAbilityKind kind);
bool swingsWeapon(EnemyAbilityKind kind);
bool rushes(EnemyAbilityKind kind);

/** Where the hands of an attacking enemy have been, so that its weapon draws a real trail. */
class HandTrail {
public:
    void note(float at, mm::Vec3 chest, const std::array<mm::Vec3, 2>& hands);
    std::optional<mm::EffectShape> stroke(mm::Vec3 ink, mm::Vec3 light) const;
    mm::Vec3 leadingHand() const;
    bool empty() const { return known_ == 0; }

private:
    struct Moment {
        float at = 0;
        mm::Vec3 chest;
        std::array<mm::Vec3, 2> hands;
    };
    static constexpr size_t KEPT = 24;
    const Moment& before(float seconds) const;
    const Moment& newest() const { return moments_[(next_ + KEPT - 1) % KEPT]; }
    std::array<Moment, KEPT> moments_;
    size_t next_ = 0, known_ = 0;
};

struct FlyingMissile {
    int owner = 0, kind = -1;
    mm::Vec3 at, velocity;
    float flown = 0;
};

/** Notices missiles that struck something: whatever flew a moment ago and has no successor now. */
class MissileWatch {
public:
    std::vector<FlyingMissile> struck(const std::vector<FlyingMissile>& now, float dt);
    void forget() { before_.clear(); }

private:
    std::vector<FlyingMissile> before_;
};

/** The way of a thrown bomb, `share` 0 in the hand .. 1 on the ground. */
mm::Vec3 lobPoint(mm::Vec3 from, mm::Vec3 to, float share);

struct MissileLook {
    mm::Element element = mm::Element::Fire;
    mm::Vec3 tone{1, 1, 1}, light{1, 1, 1};
    bool glows = false;
};
/** The tail a missile draws behind itself: streaming energy if it glows, torn air if it is a lump of iron. */
void appendMissileTail(const FlyingMissile& missile, const MissileLook& look, std::vector<mm::EffectShape>& out);

/** A shape that lives on by itself for a moment: smoke behind a charge, the burst of a missile, a weapon's trail. */
struct PassingShape {
    mm::EffectShape shape;
    mm::Vec3 drift;
    float seconds = 0.5f, age = 0, grows = 0;
};
void appendMissileBurst(const FlyingMissile& missile, const MissileLook& look, std::vector<PassingShape>& out);
void appendRushDust(mm::Vec3 feet, mm::Vec3 velocity, float scale, float seed, std::vector<PassingShape>& out);
void advancePassing(std::vector<PassingShape>& shapes, float dt);
mm::EffectShape shownNow(const PassingShape& passing);

/** What a lingering pool on the floor is made of, instead of a coloured disc. */
void appendPoolSurface(mm::Vec3 at, float radius, float strength, float time, const MissileLook& look, std::vector<mm::EffectShape>& out);

}  // namespace game
