#include <algorithm>
#include <array>

#include "game/game.hpp"
#include "game/sim/legendary_defs.hpp"

namespace game {
using namespace mm;

namespace {

constexpr std::array<int, 5> TRIAL_LEVELS{1, 15, 30, 45, MAX_HERO_LEVEL};
constexpr int TRIAL_COINS = 100000;
constexpr int TRIAL_MATERIALS = 200;

const char* weatherLabel(const std::optional<WeatherKind>& weather) {
    if (!weather) return "WECHSELHAFT";
    switch (*weather) {
        case WeatherKind::Clear: return "KLAR";
        case WeatherKind::Rain: return "REGEN";
        case WeatherKind::Fog: return "NEBEL";
    }
    return "";
}

const char* dramaLabel(DramaLevel level) {
    switch (level) {
        case DramaLevel::Full: return "VOLL";
        case DramaLevel::Calm: return "RUHIG";
        case DramaLevel::Off:
        case DramaLevel::Count: break;
    }
    return "AUS";
}

}  // namespace

void Game::sayDeveloper(const std::string& text) { rewardToasts_.push_back({"Entwickler: " + text, hud::STEAM, 0}); }

std::string Game::menuEntryText(int entry) const {
    switch (menu_.page()) {
        case MenuPage::Main: return PauseMenu::entryLabel(MenuEntry(entry)) + (MenuEntry(entry) == MenuEntry::Drama ? std::string(": ") + dramaLabel(drama_.level()) : std::string());
        case MenuPage::Travel: return mapInfo(MapId(entry)).name + std::string(MapId(entry) == map_.id ? "  (HIER)" : "");
        case MenuPage::Titan: return PauseMenu::phaseLabel(DistrictPhase(entry));
        case MenuPage::Arena: return arenaEntryText(ArenaEntry(entry));
        case MenuPage::Developer: break;
        default: return "";
    }
    switch (DeveloperEntry(entry)) {
        case DeveloperEntry::Look: return "AUSSEHEN UND VOLK";
        case DeveloperEntry::Level: return "STUFE: " + std::to_string(sim_->progress().level);
        case DeveloperEntry::Skins: return "ALLE LEGENDAEREN SKINS";
        case DeveloperEntry::Unharmed: return sim_->heroUnharmed() ? "UNVERWUNDBAR: AN" : "UNVERWUNDBAR: AUS";
        case DeveloperEntry::Weather: return std::string("WETTER: ") + weatherLabel(opts_.weather);
        case DeveloperEntry::Allies: return "VERBUENDETE RUFEN";
        case DeveloperEntry::Arena: return "TESTARENA";
        case DeveloperEntry::Travel: return "BEZIRK WECHSELN";
        case DeveloperEntry::Titan: return "TITAN";
        case DeveloperEntry::Count: break;
    }
    return "";
}

void Game::obeyMenu(const MenuCommand& cmd) {
    using Kind = MenuCommand::Kind;
    switch (cmd.kind) {
        case Kind::None: return;
        case Kind::Quit: return window_.close();
        case Kind::NextDrama: return chooseDrama(nextDrama(drama_.level()));
        case Kind::SwapClass: return swapPlayerClass(cmd.cls, cmd.sex);
        case Kind::Look: openHeroMenu(); return setHeroPage(true);
        case Kind::NextLevel: return chooseNextLevel();
        case Kind::AllSkins: return grantAllSkins();
        case Kind::ToggleUnharmed: return sim_->keepHeroUnharmed(!sim_->heroUnharmed());
        case Kind::NextWeather: return chooseNextWeather();
        case Kind::CallAllies: return callDefenders();
        case Kind::Travel:
            if (!travelTo(cmd.map)) sayDeveloper("Reise jetzt nicht moeglich");
            return;
        case Kind::TitanPhase: return steerTitan(cmd.phase);
        case Kind::CallHorde:
        case Kind::NextHordeSize:
        case Kind::NextHordeFaction:
        case Kind::ToggleHordeWaves:
        case Kind::LeaveArena: return obeyArena(cmd.kind);
    }
}

std::string Game::arenaEntryText(ArenaEntry entry) const {
    const TrialRules& rules = sim_->trial().rules;
    switch (entry) {
        case ArenaEntry::Horde: return "HORDE RUFEN  (STRG+H)";
        case ArenaEntry::Size: return "GROESSE: " + std::to_string(HORDE_SIZES[size_t(rules.size)]) + " GEGNER";
        case ArenaEntry::Faction: return "GEGNER: " + (rules.faction < 0 ? std::string("ALLE GEMISCHT") : enemyCatalog().factions[size_t(rules.faction)].name);
        case ArenaEntry::Waves: return rules.waves ? "WEITERE WELLEN: VON SELBST" : "WEITERE WELLEN: AUF ZURUF";
        case ArenaEntry::Leave: return sim_->trial().active ? "ARENA VERLASSEN" : "ARENA IST LEER";
        case ArenaEntry::Count: break;
    }
    return "";
}

void Game::obeyArena(MenuCommand::Kind kind) {
    TrialRules rules = sim_->trial().rules;
    switch (kind) {
        case MenuCommand::Kind::CallHorde: return summonHorde();
        case MenuCommand::Kind::NextHordeSize: rules.size = (rules.size + 1) % int(HORDE_SIZES.size()); break;
        case MenuCommand::Kind::NextHordeFaction: rules.faction = rules.faction + 1 < int(enemyCatalog().factions.size()) ? rules.faction + 1 : -1; break;
        case MenuCommand::Kind::ToggleHordeWaves: rules.waves = !rules.waves; break;
        default: return sim_->leaveTrial();
    }
    sim_->setTrialRules(rules);
}

void Game::adoptGivenPath() {
    if (opts_.evolution == AbilityBuild{}) return;
    EvolutionProgress ranks;
    for (const SkillDef& skill : classDef(sim_->player().cls).skills) ranks.builds[abilityLibrary().find(skill.id)->id] = opts_.evolution;
    sim_->adoptEvolution(ranks);
}

void Game::summonHorde() {
    if (!sim_->trial().active && !sim_->enterTrial()) return sayDeveloper("die Arena oeffnet nicht im Dungeon und nicht beim Titanen");
    sayDeveloper(std::to_string(sim_->callHorde()) + " Gegner kommen");
}

void Game::chooseNextLevel() {
    const HeroProgress& now = sim_->progress();
    const auto next = std::upper_bound(TRIAL_LEVELS.begin(), TRIAL_LEVELS.end(), now.level);
    const int level = next == TRIAL_LEVELS.end() ? TRIAL_LEVELS.front() : *next;
    sim_->followServer(EvolutionProgress(now.evolution), level, std::max(now.coins, TRIAL_COINS));
}

void Game::chooseNextWeather() {
    if (!opts_.weather) opts_.weather = WeatherKind::Clear;
    else if (*opts_.weather == WeatherKind::Clear) opts_.weather = WeatherKind::Rain;
    else if (*opts_.weather == WeatherKind::Rain) opts_.weather = WeatherKind::Fog;
    else opts_.weather.reset();
}

void Game::grantAllSkins() {
    EquipmentManager gear;
    gear.adopt(sim_->equipment().state());
    for (int item = 0; item < int(legendaryCatalog().items.size()); ++item)
        if (!gear.owns(item)) gear.acquire(item);
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) gear.addMaterials(c, std::max(0, TRIAL_MATERIALS - gear.materials(c)));
    sim_->restoreEquipment(gear.state());
    sayDeveloper("alle legendaeren Skins freigeschaltet");
}

bool Game::callAllies(int readiness) {
    if (sim_->run().active) return false;
    const Vec3 at = sim_->player().anim.pos;
    return sim_->callAlliesTo({at.x, at.z}, allyRoster(readiness, AllyCall::Titan, true, 0)) != 0;
}

void Game::callDefenders() {
    const AllyForce* force = allyCatalog().of(map_.id);
    sayDeveloper(force && callAllies(HIGHEST_READINESS) ? force->name + ": " + force->motto : "hier ist kein Platz fuer Verbuendete");
}

bool Game::travelTo(MapId target) {
    if (target == map_.id || sim_->run().active) return false;
    return travel_.start(map_.id, -1, target, -1, TransitMode::Train);
}

void Game::steerTitan(DistrictPhase phase) {
    const DistrictDef* def = districts_ ? districts_->def(map_.id) : nullptr;
    if (!def || sim_->run().active || travel_.active()) return sayDeveloper("hier gibt es gerade keinen Titanen");
    if (phase == DistrictPhase::Encounter) return steerDistrictByHand(false);
    showDistrictPhase(phaseKey(phase));
    sayDeveloper(def->phases[size_t(phase)].title);
}

}  // namespace game
