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
/** What lies on a body as long as it lasts: burning or bleeding, chilled, dazed, shielded, untouchable. */
struct BodyCondition {
    AbilityId wound = AbilityId::None;
    bool chilled = false, dazed = false, shielded = false, untouchable = false;
    EffectPalette shell;
    bool any() const { return wound != AbilityId::None || chilled || dazed || shielded || untouchable; }
};
BodyCondition bodyCondition(const Actor& a);
void appendCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);

/** Life drawn from a victim, dust under a thrown body, a finishing blow, a fallen ally rising. `by` is who caused it. */
float flourishLife(BodyFlourish kind);
void appendFlourish(BodyFlourish kind, const EffectAnchor& anchor, mm::Vec3 by, float age, std::vector<mm::EffectShape>& out);

/** True for the deeds of a fellow hero: the viewer only sees of them what matters to the viewer. */
bool isFellowHero(const WorldSim& sim, int actor, int viewer);
/** Ground that heals, shields or protects allies: the one picture of a fellow hero's ability that everybody sees. */
bool sheltersAllies(const AbilityZone& zone);
/** The calm version of such ground: its true reach and nothing else. */
void appendShelter(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
/** Dims every shape from `first` on. */
void soften(std::vector<mm::EffectShape>& shapes, size_t first, float strength);

void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
/** Whoever shows a whole legendary set breathes in the colours of its boss. */
void appendFullLook(int collection, float time, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
void appendProjectileEffect(AbilityId id, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out);
void appendProjectileEffect(const SkillDef& def, int generation, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out);

/** Debug view: planned path of every movement stage, reach and cones, evasive window, markers and evolved radii of a running ability. */
void appendAbilityDebug(const Actor& a, std::vector<mm::EffectShape>& out);
/** Debug view: reach of a zone and hit body of a projectile. */
void appendZoneDebug(const AbilityZone& zone, std::vector<mm::EffectShape>& out);
void appendProjectileDebug(const Projectile& shot, std::vector<mm::EffectShape>& out);

}  // namespace game
