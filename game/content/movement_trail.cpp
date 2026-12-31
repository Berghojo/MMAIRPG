#include "game/content/movement_trail.hpp"

#include "game/content/ability_effects.hpp"

using namespace mm;

namespace game {

Element movementElement(ClassId cls, int form) {
    return form <= PLAIN_FORM ? Element::Steam : abilityElement(abilityDef(classDef(cls).skills[0].id), form - 1);
}

TrailLook trailLook(Element element) {
    constexpr float RISES = -0.3f, FALLS = 0.5f, DRIFTS = -0.2f;
    const ElementColours c = elementColours(element);
    const Vec3 matt = c.tone * 0.55f + c.light * 0.45f, bright = c.tone * 0.35f + c.light * 0.65f;
    switch (element) {
        case Element::Steam: return {{0.86f, 0.90f, 0.92f}, false, 0.26f, 0.45f, -0.4f};
        case Element::Shadow:
        case Element::Nature: return {matt, false, 0.20f, 0.42f, RISES};
        case Element::Quake:
        case Element::Water:
        case Element::Blood: return {matt, false, 0.20f, 0.42f, FALLS};
        default: return {bright, true, 0.085f, 0.45f, DRIFTS};
    }
}

TrailLook trailHaze(Element element) {
    const TrailLook sparks = trailLook(element);
    if (!sparks.glows) return sparks;
    const ElementColours c = elementColours(element);
    return {c.tone * 0.35f + c.light * 0.65f, false, 0.20f, 0.45f, sparks.gravity};
}

}  // namespace game
