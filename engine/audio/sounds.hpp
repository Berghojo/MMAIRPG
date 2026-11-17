#pragma once
// Procedural sound set: deterministic synthesis from a seed into PCM at load time (no sound files).
#include <cstdint>

#include "engine/audio/mixer.hpp"

namespace mm {

enum class Sfx : int {
    Swing1, Swing2, Swing3,  // sword whoosh per combo step
    HitFlesh, HitMetal, HitAutomaton, Kill,
    Dodge, Land,
    StepCobble, StepGrass, StepGrate, StepAutomaton,
    Count
};
const char* sfxName(Sfx s);

/** Synthesises one variation of a sound (pure function of id, variation and seed). */
SoundBuffer synthesize(Sfx s, int variation, uint32_t seed);
/** All sounds, VARIATIONS each. */
SoundBank buildSoundBank(uint32_t seed);
constexpr int SFX_VARIATIONS = 3;

/** Feet that touched down while the stride phase went from `prev` to `cur` ([0,1), wraps): the left foot
 * lands at phase 0, the right at 0.5 (game/sim/character.cpp stance start). Bit 0 left, bit 1 right. */
inline int footfalls(float prev, float cur) {
    if (cur == prev) return 0;
    const bool wrapped = cur < prev;
    int r = 0;
    if (wrapped) r |= 1;                                      // crossed 1.0 == 0
    if ((!wrapped && prev < 0.5f && cur >= 0.5f) || (wrapped && (prev < 0.5f || cur >= 0.5f))) r |= 2;
    return r;
}

}  // namespace mm
