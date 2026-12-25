#pragma once
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

struct EffectPalette {
    mm::Vec3 tone, accent, ember;  // body light, bright cores, small particles
};
/** Gold for the Bollwerk, teal for the Feldscher, violet for the Klinge (crimson cores in the Eclipse Dance), blue for the Schuetze. */
EffectPalette effectPalette(AbilityId id);

/** Where an effect stands: the caster at the moment of the marker. */
struct EffectAnchor {
    mm::Vec3 pos;
    mm::Vec3 up{0, 1, 0};
    float yaw = 0;
    float side = 1;
    float scale = 1;
};

/** How invested ranks change the picture: every point pulls the colours towards its direction and adds gears, arcs, embers
 *  or after-images. It reads the composed definition only, so every client that knows ability and ranks sees the same. */
class AbilityVisualController {
public:
    static EffectPalette palette(const SkillDef& def);
    static EffectPalette palette(const SkillDef& def, int direction);
    /** Layers around the body while the evolved ability runs. */
    static void appendLayers(const SkillDef& def, float time, const EffectAnchor& anchor, mm::Vec2 direction, std::vector<mm::EffectShape>& out);
    /** One evolved effect: a blast, a leap of lightning, a wave of light. `from` is where it came from. */
    static void appendTrigger(const SkillDef& def, int trigger, AbilityVfx vfx, const EffectAnchor& anchor, mm::Vec3 from, float age, std::vector<mm::EffectShape>& out);
};

/** Seconds the picture of a marker stays, 0 when it has none. */
float markerEffectLife(AbilityVfx vfx);
/** The picture of marker `marker`, `age` seconds after it fired. A pure function: a frozen moment always looks the same. */
void appendMarkerEffect(const SkillDef& def, int marker, const EffectAnchor& anchor, float age, std::vector<mm::EffectShape>& out);
/** What clings to the body while the ability runs: shield in the making, slipstream ghosts, spinning rings. */
void appendBodyEffect(const SkillDef& def, float time, const EffectAnchor& anchor, mm::Vec2 direction, std::vector<mm::EffectShape>& out);
void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
/** What legendary gear shows by itself: the full set breathes in the colours of its boss, a charged weapon glows. */
void appendGearGlow(const Actor& a, float time, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
void appendProjectileEffect(AbilityId id, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out);
void appendProjectileEffect(const SkillDef& def, int generation, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out);

/** Debug view: planned path of every movement stage, reach and cones, evasive window, markers and evolved radii of a running ability. */
void appendAbilityDebug(const Actor& a, std::vector<mm::EffectShape>& out);
/** Debug view: reach of a zone and hit body of a projectile. */
void appendZoneDebug(const AbilityZone& zone, std::vector<mm::EffectShape>& out);
void appendProjectileDebug(const Projectile& shot, std::vector<mm::EffectShape>& out);

}  // namespace game
