#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "game/content/asset_paths.hpp"
#include "game/sim/combat_net.hpp"
#include "game/sim/save_game.hpp"
#include "game/sim/training_arena.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::AbilityBuild;
using game::ClassId;
using game::EquipmentAnswer;
using game::EquipmentRequest;
using game::GearMark;
using game::GearSlot;
using game::GearStat;

namespace {
constexpr float TICK = 1.0f / 60;
constexpr int RICH = 100000, GROWN_UP = 30;

const game::LegendaryCatalog& catalog() { return game::legendaryCatalog(); }

const Heightfield& ground() {
    static const Heightfield level = game::levelTrainingGround();
    return level;
}
game::WorldSim::ColliderQuery openField() {
    return [](float, float, float, std::vector<Collider>&) {};
}

/** A hero on level ground with a sturdy foe in front and a wounded friend beside. */
struct Proving {
    std::unique_ptr<game::WorldSim> sim;
    int foeId = 0, friendId = 0;

    explicit Proving(ClassId cls, bool company = true) : sim(std::make_unique<game::WorldSim>(ground(), 1, openField())) {
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("Held", {0, 0}, cls);
        sim->raiseLevel(GROWN_UP);
        if (!company) return;
        foeId = sim->addExternal("Ziel", {0, 2.0f}, 100000.0f, 0.02f);
        friendId = sim->addExternal("Freund", {1.5f, 0}, 400.0f, 1);
        foe().faction = game::Faction::Hostile;
        ally().slot = 1;
        ally().hp = 200;
        hero().anim.yaw = 0;
    }
    game::Actor& hero() { return sim->player(); }
    game::Actor& foe() { return *sim->find(foeId); }
    game::Actor& ally() { return *sim->find(friendId); }
    void own(const std::vector<int>& items, int level = 0) {
        game::EquipmentState state = sim->equipment().state();
        for (const int item : items) state.levels[size_t(item)] = int8_t(level), state.looks.set(size_t(item));
        state.materials.fill(RICH);
        sim->restoreEquipment(state);
    }
    EquipmentAnswer wear(int item) {
        const game::ItemDefinition& def = catalog().items[size_t(item)];
        return sim->requestEquipment({EquipmentRequest::Kind::Equip, def.cls, def.slot, item});
    }
    void wearPieces(const game::EquipmentSetDefinition& set, int count, int level = 0) {
        own({set.items.begin(), set.items.end()}, level);
        for (int s = 0; s < count; ++s) CHECK(wear(set.items[size_t(s)]) == EquipmentAnswer::Granted);
    }
    void run(float seconds, const game::PlayerInput& in = {}) {
        for (int i = 0; i < int(std::lround(seconds / TICK)); ++i) sim->update(TICK, in);
    }
};

int abilitySlot(ClassId cls, game::AbilityId id) {
    for (int k = 0; k < game::SKILL_SLOTS; ++k)
        if (game::classDef(cls).skills[size_t(k)].id == id) return k;
    return -1;
}

AbilityBuild setBuild(const game::EquipmentSetDefinition& set, AbilityBuild ranks = {}, int level = 0) {
    ranks.set = GearMark::of(set.collection, level);
    return ranks;
}
}  // namespace

TEST("Legendaer: sieben Boss-Sammlungen mit 28 Saetzen, 140 Ruestungsteilen und 28 Waffen sind vollstaendig beschrieben") {
    std::vector<std::string> problems;
    const game::LegendaryCatalog fresh = game::loadLegendaryCatalog(game::resolveAssetDir("legendary"), problems);
    for (const std::string& p : problems) std::cout << "        " << p << "\n";
    CHECK(problems.empty());
    CHECK_EQ(int(fresh.collections.size()), 7);
    CHECK_EQ(int(fresh.sets.size()), 28);
    CHECK_EQ(int(fresh.items.size()), 168);
    int armour = 0, weapons = 0;
    std::set<std::string> names, models, modifiers, materials;
    std::set<int> maps;
    for (const game::ItemDefinition& item : fresh.items) {
        (item.slot == GearSlot::Weapon ? weapons : armour)++;
        CHECK(!item.name.empty() && !item.description.empty() && !item.lore.empty() && !item.source.empty() && !item.modifier.empty());
        CHECK(names.insert(item.name).second);
        CHECK(models.insert(fresh.appearances[size_t(item.appearance)].model).second);
        CHECK(item.requiredLevel > 0 && item.itemLevel > 0);
        CHECK((item.cls == ClassId::Bollwerk) == (item.slot == GearSlot::Weapon ? !item.offhand.empty() : item.cls == ClassId::Bollwerk));
    }
    CHECK_EQ(armour, 140);
    CHECK_EQ(weapons, 28);
    for (const game::EquipmentSetDefinition& set : fresh.sets) {
        CHECK(modifiers.insert(set.bonus.name).second);
        CHECK(modifiers.insert(set.trait.name).second);
        CHECK(!set.visual.empty());
    }
    for (const game::BossCollection& c : fresh.collections) {
        CHECK(maps.insert(int(c.map)).second);
        CHECK(materials.insert(c.material).second);
        const game::DistrictDef* district = nullptr;
        for (const game::DistrictDef& d : game::districtCatalog().districts)
            if (d.map == c.map) district = &d;
        CHECK(district != nullptr);
        CHECK_EQ(c.boss, district->colossus.name);
    }
}

TEST("Legendaer: fehlerhafte Dateien werden mit Pfad abgelehnt") {
    namespace fs = std::filesystem;
    const fs::path original = game::resolveAssetDir("legendary"), broken = fs::temp_directory_path() / "mm_legendaer_kaputt";
    const auto problemsAfter = [&](const std::string& file, const std::string& from, const std::string& to) {
        fs::remove_all(broken);
        fs::copy(original, broken);
        std::ifstream in(original / file);
        std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const size_t at = text.find(from);
        CHECK(at != std::string::npos);
        if (at != std::string::npos) text.replace(at, from.size(), to);
        std::ofstream(broken / file) << text;
        std::vector<std::string> problems;
        game::loadLegendaryCatalog(broken.string(), problems);
        fs::remove_all(broken);
        return problems;
    };
    CHECK(!problemsAfter("admiral.json", "\"trigger\"", "\"multiply\"").empty());
    CHECK(!problemsAfter("admiral.json", "slipstream_step", "whirlwind").empty());
    CHECK(!problemsAfter("balance.json", "\"requiredLevel\"", "\"requiredlevel\"").empty());
    CHECK(!problemsAfter("hueter.json", "aussenbezirk", "nirgendwo").empty());
}

TEST("Legendaer: jedes der 168 Stuecke laesst sich einzeln erbeuten und anlegen") {
    for (const ClassId cls : {ClassId::Bollwerk, ClassId::Feldscher, ClassId::Klinge, ClassId::Schuetze}) {
        Proving p(cls, false);
        for (const game::ItemDefinition& item : catalog().items) {
            if (item.cls != cls) {
                CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Equip, cls, item.slot, item.index}) == EquipmentAnswer::NotOwned);
                continue;
            }
            CHECK(p.wear(item.index) == EquipmentAnswer::NotOwned);
            p.sim->gainLegendary({item.collection, 0, item.index});
            CHECK(p.wear(item.index) == EquipmentAnswer::Granted);
            CHECK_EQ(p.sim->equipment().worn(cls)[size_t(item.slot)].item, item.index);
        }
    }
}

TEST("Legendaer: fremde Klasse, falsche Stelle und zu niedrige Stufe werden abgelehnt") {
    Proving p(ClassId::Klinge, false);
    const game::EquipmentSetDefinition& blade = catalog().set(0, ClassId::Klinge);
    const game::EquipmentSetDefinition& rifle = catalog().set(0, ClassId::Schuetze);
    p.own({blade.items[0], rifle.items[0]});
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Head, rifle.items[0]}) == EquipmentAnswer::WrongClass);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Feet, blade.items[0]}) == EquipmentAnswer::WrongSlot);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Head, 9999}) == EquipmentAnswer::UnknownItem);
    game::EquipmentManager novice;
    int coins = 0;
    novice.acquire(blade.items[0]);
    CHECK(novice.apply({EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Head, blade.items[0]}, 1, coins) == EquipmentAnswer::LevelTooLow);
}

TEST("Legendaer: angelegte Ausruestung veraendert Leben, Schaden, Schutz und Energie wirklich") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        Proving p(set.cls);
        const float health = p.hero().maxHp, energy = p.hero().maxEnergy;
        p.wearPieces(set, game::GEAR_SLOTS);
        const game::GearStats sum = game::EquipmentStatAggregator::of(p.sim->equipment().worn(set.cls));
        CHECK_NEAR(p.hero().maxHp, health + sum[size_t(GearStat::Health)], 0.01f);
        CHECK_NEAR(p.hero().maxEnergy, energy + sum[size_t(GearStat::Energy)], 0.01f);
        for (int s = 0; s < game::GEAR_SLOTS; ++s) CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Unequip, set.cls, GearSlot(s), game::NO_ITEM}) == EquipmentAnswer::Granted);
        CHECK_NEAR(p.hero().maxHp, health, 0.01f);
        CHECK_NEAR(p.hero().maxEnergy, energy, 0.01f);
        for (const float stat : p.hero().gear.stats) CHECK_EQ(stat, 0.0f);
    }
    const auto swordDamage = [](int pieces) {
        Proving p(ClassId::Klinge);
        p.wearPieces(catalog().set(1, ClassId::Klinge), pieces);
        const float before = p.foe().hp;
        game::PlayerInput in;
        in.aim = {0, 1};
        in.attack = true;
        p.run(TICK, in);
        p.run(0.4f);
        return before - p.foe().hp;
    };
    CHECK(swordDamage(1) > swordDamage(0) * 1.005f);
}

TEST("Legendaer: alle Sammlungen verteilen gleich viel Kraft") {
    const game::LegendaryBalance& b = catalog().balance;
    std::vector<float> power;
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        float points = 0;
        for (const int item : set.items) {
            const game::GearStats stats = catalog().stats(catalog().items[size_t(item)], 0);
            for (size_t k = 0; k < stats.size(); ++k) points += stats[k] / b.perPoint[k];
        }
        power.push_back(points);
    }
    CHECK_NEAR(*std::min_element(power.begin(), power.end()), *std::max_element(power.begin(), power.end()), 0.01f);
}

TEST("Legendaer: zwei, vier und fuenf Teile schalten ihre Wirkung, Mischen und Ablegen ebenso") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        Proving p(set.cls, false);
        p.own({set.items.begin(), set.items.end()});
        const int slot = abilitySlot(set.cls, set.bonus.ability);
        CHECK(slot >= 0);
        for (int pieces = 0; pieces <= game::SET_PIECES; ++pieces) {
            if (pieces > 0) CHECK(p.wear(set.items[size_t(pieces - 1)]) == EquipmentAnswer::Granted);
            CHECK_EQ(bool(p.hero().gear.meters[1].mark), pieces >= 2);
            CHECK_EQ(bool(p.hero().evolution[size_t(slot)].set), pieces >= 4);
            CHECK_EQ(bool(p.hero().gear.spectacle), pieces >= 5);
        }
        CHECK(!p.hero().gear.meters[game::WEAPON_METER].mark);
        CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Unequip, set.cls, GearSlot::Head, game::NO_ITEM}) == EquipmentAnswer::Granted);
        CHECK(!p.hero().gear.spectacle && p.hero().evolution[size_t(slot)].set);
        CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Unequip, set.cls, GearSlot::Top, game::NO_ITEM}) == EquipmentAnswer::Granted);
        CHECK(!p.hero().evolution[size_t(slot)].set && p.hero().gear.meters[1].mark);
    }
    Proving mixed(ClassId::Klinge, false);
    const auto &a = catalog().set(2, ClassId::Klinge), &b = catalog().set(5, ClassId::Klinge);
    mixed.own({a.items[0], a.items[1], b.items[2], b.items[3], b.items[5]});
    for (const int item : {a.items[0], a.items[1], b.items[2], b.items[3], b.items[5]}) CHECK(mixed.wear(item) == EquipmentAnswer::Granted);
    CHECK_EQ(mixed.hero().gear.meters[1].mark.collection(), 2);
    CHECK_EQ(mixed.hero().gear.meters[2].mark.collection(), 5);
    CHECK_EQ(mixed.hero().gear.meters[game::WEAPON_METER].mark.collection(), 5);
}

TEST("Legendaer: Erscheinungsbilder veraendern weder Werte noch Satzwirkung") {
    Proving p(ClassId::Schuetze, false);
    const auto &worn = catalog().set(0, ClassId::Schuetze), &pretty = catalog().set(6, ClassId::Schuetze);
    p.wearPieces(worn, 1);
    p.own({pretty.items.begin(), pretty.items.end()});
    const float health = p.hero().maxHp;
    const game::GearStats stats = p.hero().gear.stats;
    for (int s = 0; s < game::GEAR_SLOTS; ++s)
        CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Schuetze, GearSlot(s), pretty.items[size_t(s)]}) == EquipmentAnswer::Granted);
    CHECK_EQ(p.hero().maxHp, health);
    CHECK(p.hero().gear.stats == stats);
    CHECK(!p.hero().gear.spectacle && !p.hero().gear.meters[1].mark && !p.hero().gear.meters[0].mark);
    const game::EquipmentState& state = p.sim->equipment().state();
    CHECK_EQ(game::CosmeticAppearanceManager::shown(state, ClassId::Schuetze, GearSlot::Head), pretty.items[0]);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Schuetze, GearSlot::Head, game::OWN_LOOK}) == EquipmentAnswer::Granted);
    CHECK_EQ(game::CosmeticAppearanceManager::shown(state, ClassId::Schuetze, GearSlot::Head), worn.items[0]);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Schuetze, GearSlot::Head, game::WARDROBE_LOOK}) == EquipmentAnswer::Granted);
    CHECK_EQ(game::CosmeticAppearanceManager::shown(state, ClassId::Schuetze, GearSlot::Head), game::WARDROBE_LOOK);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Schuetze, GearSlot::Head, catalog().set(3, ClassId::Schuetze).items[0]}) == EquipmentAnswer::NotOwned);
}

TEST("Legendaer: Aufwerten kostet genau den gezeigten Preis und behaelt das Original") {
    game::EquipmentManager m;
    const game::ItemDefinition& item = catalog().items[3];
    m.acquire(item.index);
    const EquipmentRequest upgrade{EquipmentRequest::Kind::Upgrade, item.cls, item.slot, item.index};
    int coins = 0;
    CHECK(m.apply(upgrade, GROWN_UP, coins) == EquipmentAnswer::NoMaterials);
    m.addMaterials(item.collection, 1000);
    CHECK(m.apply(upgrade, GROWN_UP, coins) == EquipmentAnswer::NoCoins);
    coins = 10000;
    for (int level = 0; level < game::LEGENDARY_LEVELS - 1; ++level) {
        const game::UpgradePreview shown = game::EquipmentUpgradeSystem::preview(m.state(), item.index);
        CHECK(shown.possible && shown.nextItemLevel > shown.itemLevel && shown.nextStrength > shown.strength);
        const int material = m.materials(item.collection), purse = coins;
        CHECK(m.apply(upgrade, GROWN_UP, coins) == EquipmentAnswer::Granted);
        CHECK_EQ(m.materials(item.collection), material - shown.cost.materials);
        CHECK_EQ(coins, purse - shown.cost.coins);
        CHECK_EQ(m.level(item.index), shown.nextLevel);
        CHECK(catalog().stats(item, m.level(item.index)) == shown.nextStats);
        CHECK(m.owns(item.index));
    }
    CHECK(m.apply(upgrade, GROWN_UP, coins) == EquipmentAnswer::HighestLevel);
    CHECK(catalog().effectStrength(game::LEGENDARY_LEVELS - 1) <= 1.5f);
}

TEST("Legendaer: Bossmaterial tauscht fehlende Stuecke ein, nur das des eigenen Bosses zaehlt") {
    game::EquipmentManager m;
    const game::ItemDefinition& item = catalog().set(4, ClassId::Feldscher).items.empty() ? catalog().items[0] : catalog().items[size_t(catalog().set(4, ClassId::Feldscher).items[5])];
    const int price = catalog().exchangePrice(item);
    int coins = 0;
    m.addMaterials((item.collection + 1) % game::BOSS_COLLECTIONS, price);
    const EquipmentRequest exchange{EquipmentRequest::Kind::Exchange, item.cls, item.slot, item.index};
    CHECK(m.apply(exchange, 1, coins) == EquipmentAnswer::NoMaterials);
    m.addMaterials(item.collection, price);
    CHECK(m.apply(exchange, 1, coins) == EquipmentAnswer::Granted);
    CHECK(m.owns(item.index));
    CHECK_EQ(m.materials(item.collection), 0);
    CHECK(m.apply(exchange, 1, coins) == EquipmentAnswer::AlreadyDone);
}

TEST("Legendaer: Beute richtet sich nach dem Einsatz, ist persoenlich und vervollstaendigt jede Sammlung") {
    Rng rng(5);
    for (int c = 0; c < game::BOSS_COLLECTIONS; ++c) {
        const game::BossLootTable table(c);
        CHECK_EQ(int(table.items().size()), 24);
        const game::EquipmentState nothing;
        CHECK_EQ(table.roll(nothing, ClassId::Klinge, game::ContributionRank::None, 7, true, rng).materials, 0);
        const auto bronze = table.roll(nothing, ClassId::Klinge, game::ContributionRank::Bronze, 1, true, rng);
        const auto gold = table.roll(nothing, ClassId::Klinge, game::ContributionRank::Gold, 1, true, rng);
        const auto varied = table.roll(nothing, ClassId::Klinge, game::ContributionRank::Gold, 5, true, rng);
        const auto lost = table.roll(nothing, ClassId::Klinge, game::ContributionRank::Gold, 5, false, rng);
        CHECK(bronze.item == game::NO_ITEM && bronze.materials > 0 && gold.materials > bronze.materials && varied.materials > gold.materials);
        CHECK(gold.item != game::NO_ITEM);
        CHECK(lost.item == game::NO_ITEM && lost.materials > 0);
        game::EquipmentManager m;
        int fights = 0, own = 0;
        const std::vector<int> all = table.items();
        while (std::any_of(all.begin(), all.end(), [&](int i) { return !m.owns(i); }) && fights < 100) {
            const auto loot = table.roll(m.state(), ClassId::Klinge, game::ContributionRank::Gold, 5, true, rng);
            if (fights < 6) own += catalog().items[size_t(loot.item)].cls == ClassId::Klinge ? 1 : 0;
            CHECK(m.acquire(loot.item));
            ++fights;
        }
        CHECK_EQ(fights, 24);
        CHECK(own >= 2);
    }
    CHECK_EQ(game::ContributionRewardManager::forEvent(game::MapId::Innenstadt, game::phaseBit(game::DistrictPhase::Normal), 1).materials, 0);
    for (const game::DistrictPhase phase : {game::DistrictPhase::Escalation, game::DistrictPhase::Encounter, game::DistrictPhase::Aftermath, game::DistrictPhase::Reconstruction})
        CHECK(game::ContributionRewardManager::forEvent(game::MapId::Innenstadt, game::phaseBit(phase), 1).materials > 0);
}

TEST("Legendaer: Besitz, Stufen, Material, Getragenes und Aussehen ueberstehen Speichern und Laden") {
    Proving p(ClassId::Bollwerk, false);
    const auto &worn = catalog().set(3, ClassId::Bollwerk), &look = catalog().set(5, ClassId::Bollwerk);
    p.wearPieces(worn, game::GEAR_SLOTS, 3);
    p.own({look.items[2]}, 1);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Bollwerk, GearSlot::Top, look.items[2]}) == EquipmentAnswer::Granted);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Appearance, ClassId::Bollwerk, GearSlot::Head, game::WARDROBE_LOOK}) == EquipmentAnswer::Granted);
    game::SaveGame save;
    save.legendary["aus_einer_spaeteren_fassung"] = 2;
    p.sim->saveProgress(save);
    std::vector<std::string> problems;
    game::SaveGame read;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    CHECK(problems.empty());
    CHECK_EQ(read.legendary.count("aus_einer_spaeteren_fassung"), size_t(1));
    Proving again(ClassId::Bollwerk, false);
    again.sim->restoreProgress(read);
    CHECK(again.sim->equipment().state() == p.sim->equipment().state());
    CHECK_NEAR(again.hero().maxHp, p.hero().maxHp, 0.01f);
    CHECK(again.hero().gear.spectacle == p.hero().gear.spectacle && again.hero().gear.spectacle);
}

TEST("Legendaer: alle Texte nennen ihre Zahlen") {
    for (int level : {0, game::LEGENDARY_LEVELS - 1}) {
        for (int c = 0; c < game::BOSS_COLLECTIONS; ++c) CHECK(game::passiveText(c, level).find('?') == std::string::npos);
        for (const game::EquipmentSetDefinition& set : catalog().sets) {
            CHECK(game::traitText(set, level).find('?') == std::string::npos);
            CHECK(game::bonusText(set, level).find('?') == std::string::npos);
        }
    }
}

TEST("Legendaer: jede Verbindung aus Raengen, Waffe und Satz bleibt lauffaehig, ohne Rang oder Bewegung zu verdraengen") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        const auto& definition = *game::abilityLibrary().find(set.bonus.ability);
        const game::AbilityComposer composer(definition, game::abilityLibrary().balance);
        constexpr int RANK_BUILDS = 64;
        for (int code = 0; code <= RANK_BUILDS; ++code) {
            AbilityBuild ranks = game::buildOf(code & 3, (code >> 2) & 3, (code >> 4) & 3);
            if (code == RANK_BUILDS) ranks.nodes.set();
            const game::SkillDef plain = composer.compose(ranks).def;
            AbilityBuild geared = setBuild(set, ranks, code % game::LEGENDARY_LEVELS);
            geared.weapon = GearMark::of(code % game::BOSS_COLLECTIONS, code % game::LEGENDARY_LEVELS);
            const game::ComposedAbility both = composer.compose(geared);
            CHECK_EQ(both.def.length, plain.length);
            CHECK_EQ(both.def.cancel.moveFrom, plain.cancel.moveFrom);
            CHECK_EQ(both.def.cooldown, plain.cooldown);
            CHECK_EQ(both.def.damage, plain.damage);
            CHECK_EQ(both.def.motion.distance, plain.motion.distance);
            CHECK(both.def.triggerCount >= plain.triggerCount + 2);
            for (int k = 0; k < plain.triggerCount; ++k) CHECK(both.def.triggers[size_t(k)].effect == plain.triggers[size_t(k)].effect && both.def.triggers[size_t(k)].source == plain.triggers[size_t(k)].source);
            const size_t gear = both.trace.size();
            CHECK(both.trace[gear - 2].modifier->direction == game::WEAPON_SOURCE && both.trace[gear - 1].modifier->direction == game::SET_SOURCE);
            for (int k = plain.triggerCount; k < both.def.triggerCount; ++k) CHECK_EQ(both.def.triggers[size_t(k)].depth, 0);
        }
    }
}

namespace {
/** Every count and sum an ability leaves behind in the arena. */
struct Traces {
    game::ArenaReport report;
    int gearTriggers = 0;
};
Traces rehearsed(ClassId cls, int slot, AbilityBuild build, int rounds) {
    game::TrainingArena arena(ground(), openField(), cls, game::Sex::Female, {{0, 0}, 0});
    arena.start(slot, build);
    arena.rehearse(rounds, 40);
    Traces t{arena.report(), 0};
    const game::SkillDef& sk = arena.ability();
    for (int k = 0; k < sk.triggerCount; ++k) t.gearTriggers += game::bornOfGear(sk.triggers[size_t(k)]) ? t.report.triggered[size_t(k)] : 0;
    return t;
}
}  // namespace

TEST("Legendaer: jeder der 28 Viererboni wirkt im Kampf, ohne und mit allen Raengen") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        const int slot = abilitySlot(set.cls, set.bonus.ability);
        for (const AbilityBuild ranks : {AbilityBuild{}, game::buildOf(3, 3, 3)}) {
            const Traces with = rehearsed(set.cls, slot, setBuild(set, ranks), 4);
            if (with.gearTriggers == 0) std::cout << "        " << set.id << " ohne Wirkung\n";
            CHECK(with.gearTriggers > 0);
        }
    }
}

TEST("Legendaer: jede der 28 Waffen laedt sich im Kampf und entlaedt sich") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        Proving p(set.cls);
        p.own({set.items[size_t(GearSlot::Weapon)]});
        CHECK(p.wear(set.items[size_t(GearSlot::Weapon)]) == EquipmentAnswer::Granted);
        int released = 0;
        for (int step = 0; step < 60 * 60 && released == 0; ++step) {
            p.hero().hp = std::min(p.hero().hp, p.hero().maxHp * 0.7f);
            p.ally().hp = 200;
            p.foe().anim.pos = p.hero().anim.pos + Vec3{std::sin(p.hero().anim.yaw), 0, std::cos(p.hero().anim.yaw)} * 1.6f;
            p.foe().hp = p.foe().maxHp;
            game::PlayerInput in;
            in.aim = {0, 1};
            in.attack = true;
            in.move = (step / 120) % 2 ? Vec2{0.6f, 0} : Vec2{-0.6f, 0};
            if (step % 45 == 0) in.skill = (step / 45) % game::SKILL_SLOTS;
            p.sim->externalAttack(p.foeId);
            p.sim->update(TICK, in);
            for (const game::CombatEvent& e : p.sim->events())
                released += (e.type == game::CombatEvent::Evolved || e.type == game::CombatEvent::AbilityMark) && e.build.weapon ? 1 : 0;
        }
        if (released == 0) std::cout << "        " << set.id << " bleibt still, Ladung " << p.hero().gear.meters[0].charge << "\n";
        CHECK(released > 0);
    }
}

TEST("Legendaer: was die Ausruestung selbst anrichtet, laedt sie nicht wieder auf") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        Proving p(set.cls);
        p.wearPieces(set, game::GEAR_SLOTS);
        size_t mostZones = 0, mostShots = 0;
        int released = 0;
        for (int step = 0; step < 20 * 60; ++step) {
            p.foe().hp = p.foe().maxHp;
            game::PlayerInput in;
            in.aim = {0, 1};
            in.attack = step < 5 * 60;
            if (step < 5 * 60 && step % 40 == 0) in.skill = (step / 40) % game::SKILL_SLOTS;
            p.sim->update(TICK, in);
            mostZones = std::max(mostZones, p.sim->zones().size());
            mostShots = std::max(mostShots, p.sim->projectiles().size());
            if (step < 15 * 60) continue;
            for (const game::CombatEvent& e : p.sim->events()) released += e.type == game::CombatEvent::Evolved ? 1 : 0;
        }
        CHECK(mostZones <= 16);
        CHECK(mostShots <= 40);
        CHECK_EQ(released, 0);
    }
}

TEST("Legendaer: Trugbild, Koeder und Stroemung tun, was ihr Text verspricht") {
    {
        Proving p(ClassId::Klinge);
        p.wearPieces(catalog().set(0, ClassId::Klinge), 4);
        const int slot = abilitySlot(ClassId::Klinge, game::AbilityId::Shadowstep);
        CHECK(p.sim->useSkill(p.hero(), slot, p.foeId));
        p.run(0.8f);
        const auto illusions = [&] { return std::count_if(p.sim->zones().begin(), p.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Illusion; }); };
        CHECK_EQ(int(illusions()), 1);
        p.foe().anim.pos = p.hero().anim.pos + Vec3{0, 0, 1.4f};
        p.hero().anim.yaw = 0;
        int blows = 0;
        for (int step = 0; step < 90; ++step) {
            game::PlayerInput in;
            in.aim = {0, 1};
            in.attack = step == 0;
            p.sim->update(TICK, in);
            for (const game::CombatEvent& e : p.sim->events()) blows += e.type == game::CombatEvent::Hit && e.target == p.foeId ? 1 : 0;
        }
        CHECK_EQ(blows, 2);
        CHECK_EQ(int(illusions()), 0);
    }
    {
        Proving p(ClassId::Klinge);
        p.wearPieces(catalog().set(3, ClassId::Klinge), 4);
        CHECK(p.sim->useSkill(p.hero(), abilitySlot(ClassId::Klinge, game::AbilityId::PhantomGuard), 0));
        p.run(1.0f);
        const auto decoy = [&]() -> const game::Actor* {
            for (const game::AbilityZone& z : p.sim->zones())
                if (z.kind == game::ZoneKind::Decoy) return p.sim->find(z.body);
            return nullptr;
        };
        CHECK(decoy() != nullptr);
        CHECK_EQ(p.foe().fx.tauntBy, decoy()->id);
        const size_t bodies = p.sim->actors().size();
        p.run(6.0f);
        CHECK(decoy() == nullptr);
        CHECK_EQ(p.sim->actors().size(), bodies - 1);
    }
    {
        Proving p(ClassId::Schuetze);
        p.wearPieces(catalog().set(2, ClassId::Schuetze), 4);
        CHECK(p.sim->useSkill(p.hero(), abilitySlot(ClassId::Schuetze, game::AbilityId::SlipstreamStep), 0));
        p.run(0.7f);
        CHECK(p.hero().fx.hasteTime > 0 && p.hero().fx.haste > 0.2f);
    }
}

TEST("Legendaer: der Server entscheidet ueber Ausruestung, der Client folgt ihm") {
    Proving server(ClassId::Klinge, false), client(ClassId::Klinge, false);
    const game::EquipmentSetDefinition& set = catalog().set(6, ClassId::Klinge);
    server.own({set.items[0], set.items[1]});
    game::CombatServer authority(*server.sim);
    game::CombatClient player(*client.sim);
    player.request(EquipmentRequest{EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Head, set.items[0]});
    player.request(EquipmentRequest{EquipmentRequest::Kind::Equip, ClassId::Klinge, GearSlot::Top, set.items[2]});
    authority.receive(player.step({}));
    CHECK(client.sim->equipment().worn(ClassId::Klinge)[0].item == game::NO_ITEM);
    authority.tick();
    player.receive(authority.snapshot());
    CHECK(player.sameAbilities());
    CHECK_EQ(player.equipmentAnswers().size(), size_t(2));
    CHECK(player.equipmentAnswers()[0] == EquipmentAnswer::Granted && player.equipmentAnswers()[1] == EquipmentAnswer::NotOwned);
    CHECK_EQ(client.sim->equipment().worn(ClassId::Klinge)[0].item, set.items[0]);
    CHECK_NEAR(client.hero().maxHp, server.hero().maxHp, 0.001f);
    CHECK(client.hero().gear.stats == server.hero().gear.stats);
}

TEST("Legendaer: jede Sammlung spielt sich anders") {
    const auto recipe = [](const game::AbilityModifier& m) {
        std::string words;
        for (const game::ModifierOperation& o : m.operations)
            words += std::to_string(int(o.trigger.on)) + "/" + std::to_string(int(o.trigger.effect)) + "/" + std::to_string(int(o.zone.kind)) + "/" + std::to_string(o.trigger.delay) + ";";
        return words;
    };
    for (int cls = 0; cls < game::CLASS_COUNT; ++cls) {
        std::set<std::string> kits;
        for (int c = 0; c < game::BOSS_COLLECTIONS; ++c) {
            const game::EquipmentSetDefinition& set = catalog().set(c, ClassId(cls));
            kits.insert(recipe(catalog().collections[size_t(c)].passive.modifier) + "|" + recipe(set.bonus.modifier) + "|" + recipe(set.trait.modifier));
        }
        CHECK_EQ(kits.size(), size_t(game::BOSS_COLLECTIONS));
    }
}
