#pragma once
#include <cstdint>
#include <string>

namespace game {

enum class WorldPhase : uint8_t { Normal, Awakening, Encounter, Aftermath, Reconstruction, Restored, Count };
constexpr int WORLD_PHASES = int(WorldPhase::Count);

const char* worldPhaseId(WorldPhase phase);
bool parseWorldPhase(const std::string& id, WorldPhase& out);

}
