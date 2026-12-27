#pragma once
#include <span>

#include "game/content/enemy_defs.hpp"

namespace game {

enum class Companion : uint8_t { StormGolem, Count };

/** Bodies on the heroes' side that are drawn like enemies but stand in no enemy file. */
std::span<const EnemyDef> companionBodies();
/** What `EnemyState::def` holds for such a body: the companions follow the catalog's enemies. */
int companionIndex(Companion companion);
const EnemyDef& bodyDef(int def);

}  // namespace game
