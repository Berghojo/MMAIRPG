#pragma once
#include "game/ui/hud_kit.hpp"

namespace game {

class WorldSim;
struct Actor;

bool raidRunning(const WorldSim& sim);
float drawRaidFrames(const hud::Kit& K, const WorldSim& sim, float x, float y);
void drawRadiationMeter(const hud::Kit& K, const Actor& player, float x, float y, float w);
void drawRaidBanner(const hud::Kit& K, const WorldSim& sim, int w, int h);
void drawRaidPrompts(const hud::Kit& K, const WorldSim& sim, int w, int h);
void drawEncounterLabel(const hud::Kit& K, const WorldSim& sim, float cx, float y);
float drawEncounterObjective(const hud::Kit& K, const WorldSim& sim, float x, float y, float w);

}  // namespace game
