#pragma once
// Procedural facial hair for MakeHuman bodies: small alpha-tested cards grown on the skin of the beard region
// (sideburns, cheeks, jaw, chin, upper lip), each pointing down the face and a little outwards. The strands are
// drawn by DYNAMIC_FS (HAIR slot, card u >= BEARD_CARD_U): no texture, so they work with every hair style,
// bald and cropped heads included. Deterministic for a look.
#include <cstdint>

#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct HumanBody;

/** Beard card UVs: u = BEARD_CARD_U + 2 * cardSeed + (0..1 across), v = 0 root .. 1 tip. */
constexpr float BEARD_CARD_U = 16.0f;

/** Bind-pose cards for `kind` on body `hb` (head bone `headBone`), one side per card, skinned to the head. */
mm::MeshData beardCards(const HumanBody& hb, FacialHair kind, uint32_t seed, int headBone);
/** Every n-th card of beardCards() (far LODs). */
mm::MeshData everyNthBeardCard(const mm::MeshData& cards, int n);

}  // namespace game
