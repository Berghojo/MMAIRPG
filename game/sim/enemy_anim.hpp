#pragma once
#include <cstdint>

namespace game {

enum class SkillAnim : uint8_t {
    None,
    EnemyAlert,
    EnemySpawn,
    ClawSwipe,
    Pounce,
    ScrapToss,
    SignalLob,
    TrapPlant,
    HeavySwing,
    BoilerSlam,
    SteamCharge,
    SteamVent,
    PistonRoar,
    CannonVolley,
    ScrapMagnet,
    Overpressure,
    Total
};

struct SkillAnimTiming {
    float release = 0;
    float dash = 0;
    float length = 0;
    float impact() const { return release + dash; }
};

const SkillAnimTiming& skillAnimTiming(SkillAnim anim);

}  // namespace game
