#pragma once
#include "engine/gfx3d/chunk_mesher.hpp"

namespace game {

/** Registers the procedural 3D models referenced by tiles (trees, torches, ...). */
void registerWorldModels(mm::ChunkMesher& mesher);

}  // namespace game
