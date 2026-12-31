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
    bool chilled = false, dazed = false, shielded = false, untouchable = false, marked = false, frozen = false;
    bool pact = false, graced = false, hallowed = false, dazzled = false, overclocked = false, bound = false, nanites = false;
    bool molten = false, cowed = false, bonded = false, undying = false;
    mm::Element meltLook = mm::Element::Fire, weakLook = mm::Element::Holy;
    float heat = 0;
    int venom = 0, notches = 0, pressure = 0;
    int gusts = 0, cuts = 0, petals = 0;
    bool kindled = false, ripe = false;
    bool hunted = false, shaken = false;
    int huntedSteps = 0, toxin = 0;
    int thorns = 0;
    bool polarised = false, eddied = false;
    float ebb = 0;
    bool spored = false;
    int breeze = 0;
    EffectPalette shell;
    bool any() const { return hunted || shaken || toxin > 0 || wound != AbilityId::None || chilled || dazed || shielded || untouchable || marked || frozen || molten || cowed || bonded || undying || pact || graced || hallowed || dazzled || overclocked || bound || nanites || heat > 0 || venom > 0 || notches > 0 || pressure > 0 || gusts > 0 || cuts > 0 || petals > 0 || kindled || ripe || thorns > 0 || polarised || eddied || ebb > 0 || spored || breeze > 0; }
};
BodyCondition bodyCondition(const Actor& a);
/** One petal of energy in flight. */
void appendPetal(mm::Vec3 pos, float yaw, float flown, std::vector<mm::EffectShape>& out);
void appendCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);

/** Life drawn from a victim, dust under a thrown body, a finishing blow, a fallen ally rising. `by` is who caused it. */
/** Colour of a hero's motes, strokes and afterimages: the class colour, for the healer the path of the ability at work. */
mm::Vec3 inkOf(const Actor& hero);
constexpr float FLOURISH_CHEST = 1.15f;
float flourishLife(BodyFlourish kind);
void appendFlourish(BodyFlourish kind, const EffectAnchor& anchor, mm::Vec3 by, float age, std::vector<mm::EffectShape>& out);

void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
/** A bomb too big for sparks alone: fire dome, blast wave and a rising head of smoke, `reach` metres wide. */
constexpr float GREAT_BLAST_SECONDS = 1.5f;
void appendGreatBlast(std::vector<mm::EffectShape>& out, mm::Vec3 at, float reach, float age);
/** Whoever shows a whole legendary set breathes in the colours of its boss; `chest` is the bone the ornament on the back hangs on. */
void appendFullLook(int collection, float time, const EffectAnchor& anchor, const EffectAnchor& chest, std::vector<mm::EffectShape>& out);
/** How bright the glowing seams of the armour of the black sun burn: a slow double heartbeat. */
float eclipseSeamLight(float time);
void appendProjectileEffect(AbilityId id, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out, float thick = 1);
/** The energy gathering around a body that charges an ability: a preview of the blade growing with `charge` (0..1). */
void appendChargeEffect(const SkillDef& def, float charge, float seconds, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);
/** The direction an ability was evolved furthest in, -1 for none. */
int strongestDirection(const SkillDef& def);
/** The element an ability shows: that of its class, with the paths of Ronin and Feldscher in elements of their own. `direction` = the evolution direction that made the picture, -1 = the ability itself. */
mm::Element abilityElement(const SkillDef& def, int direction = -1);
mm::Element zoneElement(const AbilityZone& zone);
float zoneReach(const AbilityZone& zone);

/** A blade wave in flight: a crescent leading, two fainter echoes behind it, thinning out over the last metres. */
void appendBladeWave(const SkillDef& def, mm::Vec3 pos, float yaw, float width, float tilt, float metresLeft, std::vector<mm::EffectShape>& out, float climb = 0);
/** What points up on a picture that flies along `forward`. */
mm::Vec3 aboveTheWay(mm::Vec3 forward);
void appendProjectileEffect(const SkillDef& def, int generation, mm::Vec3 pos, float yaw, std::vector<mm::EffectShape>& out, float thick = 1, float climb = 0);

/** Debug view: planned path of every movement stage, reach and cones, evasive window, markers and evolved radii of a running ability. */
void appendAbilityDebug(const Actor& a, std::vector<mm::EffectShape>& out);
/** Debug view: reach of a zone and hit body of a projectile. */
void appendZoneDebug(const AbilityZone& zone, std::vector<mm::EffectShape>& out);
void appendProjectileDebug(const Projectile& shot, std::vector<mm::EffectShape>& out);

}  // namespace game
