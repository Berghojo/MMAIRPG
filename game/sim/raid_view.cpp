#include "game/sim/raid_view.hpp"

#include "game/sim/world_sim.hpp"

namespace game {

namespace {
const char* engagedObjective(const InstanceRun& run, RaidBoss boss) {
    switch (boss) {
        case RaidBoss::Kernwaechter: return run.overload > 0 ? "Alle vier Kuehlventile halten" : "Boss binden, Strahlung abbauen";
        case RaidBoss::Dampfladung: return run.ringTime > 0 ? "Steuerring zu dritt besetzen" : "Salven meiden, Ring besetzen";
        case RaidBoss::Geistermaschine: return run.collapsing ? "Boden bricht ein: festen Boden suchen" : "Echos besiegen, nicht fallen";
    }
    return "";
}
}  // namespace

const char* raidObjective(const InstanceRun& run, RaidBoss boss) {
    if (!run.bossEngaged) return "Meuten raeumen, dann den Boss stellen";
    return engagedObjective(run, boss);
}

}  // namespace game
