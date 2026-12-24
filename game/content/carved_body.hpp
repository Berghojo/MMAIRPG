#pragma once
#include "game/content/characters.hpp"
#include "game/sim/character.hpp"

namespace game {

namespace sculpt {
class Sculptor;
}

/** Ratfolk and automatons share the human body; their tail, claws and plates are modelled in tools/blender/bodies/races.py. */
bool hasCarvedBody(const Appearance& look);

/** What an automaton shows between its plates: the body's skin drawn in a little, as rubber. */
mm::MeshData underPlates(const mm::MeshData& skin, const HumanoidRig& rig);

/** The species' own parts, moved from the body they were modelled on to the character's. */
std::array<CharacterLod, CHARACTER_LODS> carvedBodyParts(const sculpt::Sculptor& S);

}  // namespace game
