#pragma once
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "game/content/ability_effects.hpp"

namespace game {

constexpr mm::Vec3 CURRENT_TONE{0.10f, 0.36f, 1.0f}, CURRENT_LIGHT{0.62f, 0.86f, 1.0f};

/** Lightning from one point to another. */
mm::EffectShape& appendBolt(std::vector<mm::EffectShape>& out, mm::Vec3 from, mm::Vec3 to, float width, float age, float alpha, float seed);

constexpr float SKY_BOLT_SECONDS = 0.5f;
/** Lightning out of the clouds, `age` in seconds; size 1 fells one body, 3 is the giant at the end of a storm. */
/** A held beam from `from` to `to`: white core, glowing coat, lightning around it and a burning end. */
void appendBeam(std::vector<mm::EffectShape>& out, mm::Vec3 from, mm::Vec3 to, float strength, float seconds);
void appendSkyBolt(std::vector<mm::EffectShape>& out, mm::Vec3 at, float size, float age);
/** Current crawling over a body: red for plus, blue for minus. */
void appendCrackle(std::vector<mm::EffectShape>& out, mm::Vec3 feet, float scale, float seconds, float alpha);
/** The current in a rope between two bodies. */
void appendRopeCurrent(std::vector<mm::EffectShape>& out, mm::Vec3 from, mm::Vec3 to, float seconds);
/** Dark clouds above the field, lit from inside. */
void appendStormClouds(std::vector<mm::EffectShape>& out, mm::Vec3 middle, float reach, float seconds, float shown);
/** A charged field: flowing current on the ground and along its edge, with `fenced` a wall of lightning; `closing` 0..1 while it is drawn together. */
void appendChargedField(std::vector<mm::EffectShape>& out, mm::Vec3 middle, float reach, float seconds, float shown, bool fenced, float closing);
constexpr int CAGE_DRONES = 8;
constexpr float CAGE_HEIGHT = 3.6f;
/** Where drone `index` of a cage hovers. */
mm::Vec3 cageCorner(mm::Vec3 middle, float reach, float seconds, int index);
/** Bars of light from the ground up to the drones of a cage, tied together by rings; `live` lets lightning run between them. */
void appendCage(std::vector<mm::EffectShape>& out, mm::Vec3 middle, float reach, float seconds, float shown, bool live);
/** Bodies thrown into each other. */
void appendClash(std::vector<mm::EffectShape>& out, mm::Vec3 at, float age);

}  // namespace game
