#include <algorithm>
#include <cmath>

#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {
constexpr FightRules TAKING_TURNS{.attackers = 3, .gap = 0.5f, .titanRest = 2.0f};
constexpr int MOST_RIVALS = 5;
constexpr float FLOOR_BEYOND = 60.0f, FLOOR_GRID = 5.0f, RIM_HEIGHT = 1.1f;

int comrades(const WorldSim& sim) {
    return int(std::count_if(sim.actors().begin(), sim.actors().end(), [](const Actor& a) { return a.faction == Faction::Player && a.slot >= 0 && !a.external; }));
}
}  // namespace

MapId Game::arenaTitan() const {
    if (arenaChoice_.titan != MapId::Count) return arenaChoice_.titan;
    return districtCatalog().of(map_.id) ? map_.id : districtCatalog().districts.front().map;
}

FightRules Game::arenaFightRules() const { return arenaChoice_.turns ? TAKING_TURNS : FightRules{}; }

void Game::forgetStage() {
    renderer_->invalidateShadows();
    actorFx_.clear();
    liveEffects_.clear();
    bolts_.clear(), meetings_.clear(), greatBlasts_.clear();
    flourishes_.clear();
    sparks_.clear();
    flashLights_.clear();
    texts_.clear();
    trails_.clear();
    lockTarget_ = 0;
    camFocus_ = sim_->player().anim.pos;
}

bool Game::enterArena(MapId home, int partySize) {
    if (sim_->run().active || travel_.active()) return false;
    if (!proving_) storeSave();
    const Actor& hero = sim_->player();
    auto next = std::make_unique<ProvingGround>(home, ProvingHero{opts_.name, hero.cls, lookSex(hero.look), sim_->progress().level, sim_->progress().evolution}, opts_.seed);
    WorldSim& field = next->sim();
    field.restoreEquipment(sim_->equipment().state());
    field.keepHeroUnharmed(sim_->heroUnharmed());
    field.setFightRules(arenaFightRules());
    field.setTrialRules(arenaChoice_.horde);
    field.fillParty(partySize);
    std::unique_ptr<WorldSim> city = std::move(proving_ ? proving_->ownedSim() : sim_);
    std::unique_ptr<DistrictWorld> cityDistricts = std::move(proving_ ? proving_->ownedDistricts() : districts_);
    sim_ = std::move(next->ownedSim());
    districts_ = std::move(next->ownedDistricts());
    next->ownedSim() = std::move(city);
    next->ownedDistricts() = std::move(cityDistricts);
    proving_ = std::move(next);
    forgetStage();
    return true;
}

void Game::leaveArena() {
    if (!proving_) return;
    sim_ = std::move(proving_->ownedSim());
    districts_ = std::move(proving_->ownedDistricts());
    proving_.reset();
    const Actor& hero = sim_->player();
    if (hero.cls != opts_.playerClass || lookSex(hero.look) != opts_.playerSex) sim_->swapPlayerClass(opts_.playerClass, opts_.playerSex);
    forgetStage();
}

void Game::summonHorde() {
    if (!sim_->trial().active && !(enterArena(arenaTitan(), comrades(*sim_)) && sim_->enterTrial())) return sayDeveloper("die Arena oeffnet nicht im Dungeon");
    sayDeveloper(std::to_string(sim_->callHorde()) + " Gegner kommen");
}

void Game::summonRivals() {
    if (!enterArena(arenaTitan(), 1)) return sayDeveloper("die Arena oeffnet nicht im Dungeon");
    sim_->callRivals(arenaChoice_.rival, arenaChoice_.rivals);
    sayDeveloper("der Kampf beginnt");
}

void Game::summonTitan() {
    const MapId home = arenaTitan();
    if (!enterArena(home, comrades(*sim_))) return sayDeveloper("die Arena oeffnet nicht im Dungeon");
    const DistrictDef& def = *districts_->def(home);
    prepareDistrictModels(def);
    districts_->enterPhase(home, DistrictPhase::Encounter);
    const BossRouteNode& stop = def.colossus.route.nodes.front();
    viewFrom(stop.field, stop.at);
}

std::string Game::titanEntryText() const { return "TITAN: " + districtCatalog().of(arenaTitan())->colossus.title; }

std::string Game::arenaEntryText(ArenaEntry entry) const {
    const TrialRules& horde = arenaChoice_.horde;
    switch (entry) {
        case ArenaEntry::Horde: return "HORDE RUFEN  (STRG+H)";
        case ArenaEntry::Size: return "GROESSE: " + std::to_string(HORDE_SIZES[size_t(horde.size)]) + " GEGNER";
        case ArenaEntry::Faction: return "GEGNER: " + (horde.faction < 0 ? std::string("ALLE GEMISCHT") : enemyCatalog().factions[size_t(horde.faction)].name);
        case ArenaEntry::Waves: return horde.waves ? "WEITERE WELLEN: VON SELBST" : "WEITERE WELLEN: AUF ZURUF";
        case ArenaEntry::Duel: return "GEGEN HELDEN KAEMPFEN";
        case ArenaEntry::Rival: return std::string("KLASSE: ") + classDef(arenaChoice_.rival).name;
        case ArenaEntry::Rivals: return "ANZAHL: " + std::to_string(arenaChoice_.rivals) + (arenaChoice_.rivals == 1 ? " HELD" : " HELDEN");
        case ArenaEntry::Titan: return "GEGEN TITAN KAEMPFEN";
        case ArenaEntry::TitanKind: return titanEntryText();
        case ArenaEntry::Turns: return arenaChoice_.turns ? "GEGNER GREIFEN AN: ABWECHSELND" : "GEGNER GREIFEN AN: ALLE ZUGLEICH";
        case ArenaEntry::Picture: return clearView_ ? "BILD: UEBERSICHTLICH" : "BILD: ALLE EFFEKTE";
        case ArenaEntry::Leave: return proving_ ? "ARENA VERLASSEN" : "ARENA IST LEER";
        case ArenaEntry::Count: break;
    }
    return "";
}

void Game::obeyArena(MenuCommand::Kind kind) {
    using Kind = MenuCommand::Kind;
    TrialRules& horde = arenaChoice_.horde;
    switch (kind) {
        case Kind::CallHorde: return summonHorde();
        case Kind::CallRivals: return summonRivals();
        case Kind::CallTitan: return summonTitan();
        case Kind::NextHordeSize: horde.size = (horde.size + 1) % int(HORDE_SIZES.size()); break;
        case Kind::NextHordeFaction: horde.faction = horde.faction + 1 < int(enemyCatalog().factions.size()) ? horde.faction + 1 : -1; break;
        case Kind::ToggleHordeWaves: horde.waves = !horde.waves; break;
        case Kind::NextRival: arenaChoice_.rival = ClassId((int(arenaChoice_.rival) + 1) % int(ClassId::Count)); break;
        case Kind::NextRivalCount: arenaChoice_.rivals = arenaChoice_.rivals % MOST_RIVALS + 1; break;
        case Kind::NextTitan: {
            const std::vector<DistrictDef>& all = districtCatalog().districts;
            const auto now = std::find_if(all.begin(), all.end(), [&](const DistrictDef& d) { return d.map == arenaTitan(); });
            arenaChoice_.titan = now + 1 == all.end() ? all.front().map : (now + 1)->map;
            break;
        }
        case Kind::ToggleTurns: arenaChoice_.turns = !arenaChoice_.turns; break;
        case Kind::TogglePicture: clearView_ = !clearView_; break;
        default: return leaveArena();
    }
    if (!proving_) return;
    sim_->setTrialRules(horde);
    sim_->setFightRules(arenaFightRules());
}

std::string Game::arenaReport() const {
    const HordeTrial& trial = sim_->trial();
    if (!trial.active) {
        const int standing = sim_->rivalsStanding();
        return standing == 0 ? "Gewonnen! Esc fuehrt zum naechsten Kampf" : standing == 1 ? "Noch 1 Gegner" : "Noch " + std::to_string(standing) + " Gegner";
    }
    const std::string fallen = trial.falls > 0 ? "   " + std::to_string(trial.falls) + "x gefallen" : "";
    if (trial.wave == 0 || trial.left() == 0) return std::to_string(trial.slain) + " besiegt in " + std::to_string(int(trial.time)) + " s" + fallen + "   Strg+H: naechste Horde";
    return std::to_string(trial.left()) + " uebrig   " + std::to_string(trial.slain) + " besiegt   " + std::to_string(int(std::lround(trial.rate))) + " Schaden/s" + fallen;
}

void Game::addArenaFloor() {
    constexpr float SLAB = 0.5f, LINE = 0.07f, LINE_HEIGHT = 0.012f, STRIP = 0.16f;
    constexpr float half = ProvingGround::HALF_SIZE, side = 2 * half;
    const Vec3 middle{ProvingGround::CENTRE.x, ProvingGround::HEIGHT, ProvingGround::CENTRE.y};
    const Vec3 stone = srgb(0.36f, 0.35f, 0.34f), rim = srgb(0.29f, 0.30f, 0.33f), line = srgb(0.27f, 0.26f, 0.25f), brass = srgb(0.62f, 0.46f, 0.24f);
    addProp(boxMesh_, middle - Vec3{0, SLAB, 0}, {side + 2 * FLOOR_BEYOND, SLAB, side + 2 * FLOOR_BEYOND}, 0, stone, PLAIN_MATERIAL, 0, 1, 0.85f, 0);
    for (float at = -half + FLOOR_GRID; at < half; at += FLOOR_GRID) {
        addProp(boxMesh_, middle + Vec3{at, 0, 0}, {LINE, LINE_HEIGHT, side}, 0, line, PLAIN_MATERIAL, 0, 1, 0.9f, 0);
        addProp(boxMesh_, middle + Vec3{0, 0, at}, {side, LINE_HEIGHT, LINE}, 0, line, PLAIN_MATERIAL, 0, 1, 0.9f, 0);
    }
    for (int k = 0; k < 4; ++k) {
        const float yaw = float(k) * PI / 2;
        const Vec3 edge = middle + Vec3{std::sin(yaw), 0, std::cos(yaw)} * (half + SLAB / 2);
        addProp(boxMesh_, edge, {side, RIM_HEIGHT, SLAB}, yaw, rim, PLAIN_MATERIAL, 0, 2, 0.9f, 0);
        addProp(boxMesh_, edge + Vec3{0, RIM_HEIGHT, 0}, {side, STRIP, SLAB}, yaw, brass, PLAIN_MATERIAL, 0, 3, 0.6f, 0);
    }
}

}  // namespace game
