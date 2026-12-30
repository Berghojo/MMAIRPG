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
using game::ClassId;
using game::EquipmentAnswer;
using game::EquipmentRequest;
using game::GearSlot;

namespace {
constexpr float TICK = 1.0f / 60;
constexpr int RICH = 100000;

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
    void own(const std::vector<int>& items) {
        game::EquipmentState state = sim->equipment().state();
        for (const int item : items) state.looks.set(size_t(item));
        state.materials.fill(RICH);
        sim->restoreEquipment(state);
    }
    EquipmentAnswer show(int item) {
        const game::ItemDefinition& def = catalog().items[size_t(item)];
        return sim->requestEquipment({EquipmentRequest::Kind::Show, def.cls, def.slot, item});
    }
    void showSet(const game::EquipmentSetDefinition& set) {
        own({set.items.begin(), set.items.end()});
        for (const int item : set.items) CHECK(show(item) == EquipmentAnswer::Granted);
    }
    void run(float seconds, const game::PlayerInput& in = {}) {
        for (int i = 0; i < int(std::lround(seconds / TICK)); ++i) sim->update(TICK, in);
    }
};
}  // namespace

TEST("Legendaer: acht Sammlungen mit 32 Saetzen, 160 Ruestungsteilen und 32 Waffen sind vollstaendig beschrieben") {
    std::vector<std::string> problems;
    const game::LegendaryCatalog fresh = game::loadLegendaryCatalog(game::resolveAssetDir("legendary"), problems);
    for (const std::string& p : problems) std::cout << "        " << p << "\n";
    CHECK(problems.empty());
    CHECK_EQ(int(fresh.collections.size()), 8);
    CHECK_EQ(int(fresh.sets.size()), 32);
    CHECK_EQ(int(fresh.items.size()), 192);
    int armour = 0, weapons = 0;
    std::set<std::string> names, models, materials;
    std::set<int> maps;
    for (const game::ItemDefinition& item : fresh.items) {
        (item.slot == GearSlot::Weapon ? weapons : armour)++;
        CHECK(!item.name.empty() && !item.description.empty() && !item.lore.empty() && !item.source.empty());
        CHECK(names.insert(item.name).second);
        CHECK(models.insert(fresh.appearances[size_t(item.appearance)].model).second);
        CHECK((item.cls == ClassId::Bollwerk) == (item.slot == GearSlot::Weapon ? !item.offhand.empty() : item.cls == ClassId::Bollwerk));
    }
    CHECK_EQ(armour, 160);
    CHECK_EQ(weapons, 32);
    for (const game::EquipmentSetDefinition& set : fresh.sets) CHECK(!set.visual.empty());
    for (const game::BossCollection& c : fresh.collections) {
        CHECK(materials.insert(c.material).second);
        if (c.everywhere) continue;
        CHECK(maps.insert(int(c.map)).second);
        const game::DistrictDef* district = nullptr;
        for (const game::DistrictDef& d : game::districtCatalog().districts)
            if (d.map == c.map) district = &d;
        CHECK(district != nullptr);
        CHECK_EQ(c.boss, district->colossus.name);
    }
    CHECK_EQ(maps.size(), fresh.collections.size() - 1);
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
    CHECK(!problemsAfter("admiral.json", "\"lore\"", "\"focus\": [\"speed\"], \"lore\"").empty());
    CHECK(!problemsAfter("admiral.json", "\"visual\"", "\"bonus\": {}, \"visual\"").empty());
    CHECK(!problemsAfter("balance.json", "\"exchange\"", "\"tausch\"").empty());
    CHECK(!problemsAfter("hueter.json", "aussenbezirk", "nirgendwo").empty());
}

TEST("Legendaer: jedes der 192 Stuecke laesst sich einzeln erbeuten und zeigen") {
    for (const ClassId cls : {ClassId::Bollwerk, ClassId::Feldscher, ClassId::Klinge, ClassId::Schuetze}) {
        Proving p(cls, false);
        for (const game::ItemDefinition& item : catalog().items) {
            if (item.cls != cls) {
                CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, cls, item.slot, item.index}) == EquipmentAnswer::WrongClass);
                continue;
            }
            CHECK(p.show(item.index) == EquipmentAnswer::NotOwned);
            p.sim->gainLegendary({item.collection, 0, item.index});
            CHECK(p.show(item.index) == EquipmentAnswer::Granted);
            CHECK(p.show(item.index) == EquipmentAnswer::AlreadyDone);
            CHECK_EQ(p.sim->equipment().shown(cls, item.slot), item.index);
        }
    }
}

TEST("Legendaer: fremde Klasse, falsche Stelle und Unbekanntes werden abgelehnt, Ausziehen zeigt die eigene Kleidung") {
    Proving p(ClassId::Klinge, false);
    const game::EquipmentSetDefinition& blade = catalog().set(0, ClassId::Klinge);
    const game::EquipmentSetDefinition& rifle = catalog().set(0, ClassId::Schuetze);
    p.own({blade.items[0], rifle.items[0]});
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, ClassId::Klinge, GearSlot::Head, rifle.items[0]}) == EquipmentAnswer::WrongClass);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, ClassId::Klinge, GearSlot::Feet, blade.items[0]}) == EquipmentAnswer::WrongSlot);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, ClassId::Klinge, GearSlot::Head, 9999}) == EquipmentAnswer::UnknownItem);
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, ClassId(200), GearSlot::Head, blade.items[0]}) == EquipmentAnswer::WrongSlot);
    const EquipmentRequest off{EquipmentRequest::Kind::TakeOff, ClassId::Klinge, GearSlot::Head, game::NO_ITEM};
    CHECK(p.sim->requestEquipment(off) == EquipmentAnswer::AlreadyDone);
    CHECK(p.show(blade.items[0]) == EquipmentAnswer::Granted);
    CHECK(p.sim->requestEquipment(off) == EquipmentAnswer::Granted);
    CHECK_EQ(p.sim->equipment().shown(ClassId::Klinge, GearSlot::Head), game::NO_ITEM);
    CHECK(p.sim->equipment().owns(blade.items[0]));
}

TEST("Legendaer: ein ganzer Satz veraendert keinen Wert und keinen Kampf") {
    struct Outcome {
        float health, energy, foe, friendHp;
        Vec3 place;
        size_t events;
        bool operator==(const Outcome& o) const {
            return health == o.health && energy == o.energy && foe == o.foe && friendHp == o.friendHp && place.x == o.place.x && place.y == o.place.y && place.z == o.place.z && events == o.events;
        }
    };
    const auto fight = [](const game::EquipmentSetDefinition* set, ClassId cls) {
        Proving p(cls);
        if (set) p.showSet(*set);
        CHECK_EQ(p.hero().fullLook, set ? set->collection : -1);
        size_t events = 0;
        for (int step = 0; step < 12 * 60; ++step) {
            game::PlayerInput in;
            in.aim = {0, 1};
            in.attack = true;
            in.move = (step / 120) % 2 ? Vec2{0.6f, 0} : Vec2{-0.6f, 0};
            if (step % 45 == 0) in.skill = (step / 45) % game::SKILL_SLOTS;
            if (step % 30 == 0) p.sim->externalAttack(p.foeId);
            p.sim->update(TICK, in);
            events += p.sim->events().size();
        }
        return Outcome{p.hero().hp / p.hero().maxHp * 1000 + p.hero().maxHp, p.hero().maxEnergy, p.foe().hp, p.ally().hp, p.hero().anim.pos, events};
    };
    for (int cls = 0; cls < game::CLASS_COUNT; ++cls) {
        const Outcome plain = fight(nullptr, ClassId(cls));
        CHECK(plain.foe < 100000.0f);
        for (int c = 0; c < game::BOSS_COLLECTIONS; ++c) CHECK(fight(&catalog().set(c, ClassId(cls)), ClassId(cls)) == plain);
    }
}

TEST("Legendaer: das Lichterspiel gibt es nur fuer fuenf gezeigte Teile derselben Sammlung") {
    for (const game::EquipmentSetDefinition& set : catalog().sets) {
        Proving p(set.cls, false);
        p.own({set.items.begin(), set.items.end()});
        for (int pieces = 0; pieces <= game::SET_PIECES; ++pieces) {
            if (pieces > 0) CHECK(p.show(set.items[size_t(pieces - 1)]) == EquipmentAnswer::Granted);
            CHECK_EQ(p.hero().fullLook, pieces == game::SET_PIECES ? set.collection : -1);
        }
        const int other = catalog().set((set.collection + 1) % game::BOSS_COLLECTIONS, set.cls).items[1];
        p.sim->gainLegendary({catalog().items[size_t(other)].collection, 0, other});
        CHECK(p.show(other) == EquipmentAnswer::Granted);
        CHECK_EQ(p.hero().fullLook, -1);
    }
}

TEST("Legendaer: Bossmaterial tauscht fehlende Stuecke ein, nur das des eigenen Bosses zaehlt") {
    game::EquipmentManager m;
    const game::ItemDefinition& item = catalog().items[size_t(catalog().set(4, ClassId::Feldscher).items[5])];
    const int price = catalog().exchangePrice(item);
    m.addMaterials((item.collection + 1) % game::BOSS_COLLECTIONS, price);
    const EquipmentRequest exchange{EquipmentRequest::Kind::Exchange, item.cls, item.slot, item.index};
    CHECK(m.apply(exchange) == EquipmentAnswer::NoMaterials);
    m.addMaterials(item.collection, price);
    CHECK(m.apply(exchange) == EquipmentAnswer::Granted);
    CHECK(m.owns(item.index));
    CHECK_EQ(m.materials(item.collection), 0);
    CHECK(m.apply(exchange) == EquipmentAnswer::AlreadyDone);
    CHECK(!m.acquire(item.index));
    CHECK_EQ(m.materials(item.collection), catalog().balance.duplicateMaterials);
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

TEST("Legendaer: die Finsternis faellt selten bei jedem Titanen und nur, wer half, findet sie") {
    Rng rng(9);
    const auto rare = [&](game::ContributionRank rank, bool fell) {
        game::RewardSummary help;
        help.rank = rank;
        help.outcome = fell ? game::EncounterOutcome::Won : game::EncounterOutcome::Lost;
        return game::ContributionRewardManager::rareFind(help, {}, ClassId::Klinge, rng);
    };
    const game::LegendaryBalance& balance = catalog().balance;
    CHECK(balance.rareMaterials > 0 && balance.rareSilver > 0 && balance.rareGold > balance.rareSilver && balance.rareGold < 0.5f);
    CHECK_EQ(rare(game::ContributionRank::None, true).collection, -1);
    CHECK_EQ(rare(game::ContributionRank::Gold, false).collection, -1);
    constexpr int FIGHTS = 2000;
    int bronze = 0, silver = 0, gold = 0;
    for (int k = 0; k < FIGHTS; ++k) {
        bronze += rare(game::ContributionRank::Bronze, true).item != game::NO_ITEM;
        silver += rare(game::ContributionRank::Silver, true).item != game::NO_ITEM;
        const game::LegendaryLoot found = rare(game::ContributionRank::Gold, true);
        CHECK(catalog().collections[size_t(found.collection)].everywhere);
        CHECK_EQ(found.materials, balance.rareMaterials);
        gold += found.item != game::NO_ITEM;
    }
    CHECK_EQ(bronze, 0);
    CHECK_NEAR(float(silver) / FIGHTS, balance.rareSilver, 0.03f);
    CHECK_NEAR(float(gold) / FIGHTS, balance.rareGold, 0.03f);
}

TEST("Legendaer: Besitz, Material und Gezeigtes ueberstehen Speichern und Laden") {
    Proving p(ClassId::Bollwerk, false);
    p.showSet(catalog().set(3, ClassId::Bollwerk));
    p.own({catalog().set(5, ClassId::Bollwerk).items[2]});
    game::SaveGame save;
    save.looks.insert("aus_einer_spaeteren_fassung.look");
    p.sim->saveProgress(save);
    std::vector<std::string> problems;
    game::SaveGame read;
    CHECK(game::readSave(game::writeSave(save), read, problems));
    CHECK(problems.empty());
    CHECK_EQ(read.looks.count("aus_einer_spaeteren_fassung.look"), size_t(1));
    Proving again(ClassId::Bollwerk, false);
    again.sim->restoreProgress(read);
    CHECK(again.sim->equipment().state() == p.sim->equipment().state());
    CHECK_EQ(again.hero().fullLook, 3);
}

TEST("Legendaer: alte Spielstaende mit Werten und Stufen behalten jedes Aussehen") {
    const auto &worn = catalog().set(2, ClassId::Klinge), &dressed = catalog().set(5, ClassId::Klinge);
    const auto id = [](int item) { return catalog().items[size_t(item)].id; };
    std::string text = game::writeSave({});
    const std::string old = "\"legendary\": [{\"id\": \"" + id(worn.items[0]) + "\", \"level\": 5}, {\"id\": \"" + id(worn.items[1]) + "\", \"level\": 0}, {\"id\": \"" + id(worn.items[2]) +
                            "\", \"level\": 1}],\n  \"looks\": [{\"id\": \"" + id(dressed.items[1]) + ".look\"}],\n  \"worn\": [{\"class\": \"klinge\", \"slot\": \"kopf\", \"item\": \"" + id(worn.items[0]) +
                            "\", \"look\": \"\"}, {\"class\": \"klinge\", \"slot\": \"schultern\", \"item\": \"" + id(worn.items[1]) + "\", \"look\": \"" + id(dressed.items[1]) +
                            ".look\"}, {\"class\": \"klinge\", \"slot\": \"oberteil\", \"item\": \"" + id(worn.items[2]) + "\", \"look\": \"garderobe\"}]";
    const size_t brace = text.find('{');
    CHECK(text.find("\"legendary\"") == std::string::npos);
    for (const char* key : {"\"looks\"", "\"worn\""}) {
        const size_t at = text.find(key);
        if (at != std::string::npos) text.replace(at + 1, 1, "_");
    }
    text.insert(brace + 1, old + ",");
    game::SaveGame read;
    std::vector<std::string> problems;
    CHECK(game::readSave(text, read, problems));
    for (const std::string& p : problems) std::cout << "        " << p << "\n";
    CHECK(problems.empty());
    Proving p(ClassId::Klinge, false);
    p.sim->restoreProgress(read);
    const game::EquipmentManager& gear = p.sim->equipment();
    for (const int item : {worn.items[0], worn.items[1], worn.items[2], dressed.items[1]}) CHECK(gear.owns(item));
    CHECK_EQ(int(gear.state().looks.count()), 4);
    CHECK_EQ(gear.shown(ClassId::Klinge, GearSlot::Head), worn.items[0]);
    CHECK_EQ(gear.shown(ClassId::Klinge, GearSlot::Shoulders), dressed.items[1]);
    CHECK_EQ(gear.shown(ClassId::Klinge, GearSlot::Top), game::NO_ITEM);
}

TEST("Legendaer: der Server entscheidet ueber das Aussehen, der Client folgt ihm") {
    Proving server(ClassId::Klinge, false), client(ClassId::Klinge, false);
    const game::EquipmentSetDefinition& set = catalog().set(6, ClassId::Klinge);
    server.own({set.items[0], set.items[1]});
    game::CombatServer authority(*server.sim);
    game::CombatClient player(*client.sim);
    player.request(EquipmentRequest{EquipmentRequest::Kind::Show, ClassId::Klinge, GearSlot::Head, set.items[0]});
    player.request(EquipmentRequest{EquipmentRequest::Kind::Show, ClassId::Klinge, GearSlot::Top, set.items[2]});
    authority.receive(player.step({}));
    CHECK(client.sim->equipment().shown(ClassId::Klinge, GearSlot::Head) == game::NO_ITEM);
    authority.tick();
    player.receive(authority.snapshot());
    CHECK(player.sameAbilities());
    CHECK_EQ(player.equipmentAnswers().size(), size_t(2));
    CHECK(player.equipmentAnswers()[0] == EquipmentAnswer::Granted && player.equipmentAnswers()[1] == EquipmentAnswer::NotOwned);
    CHECK_EQ(client.sim->equipment().shown(ClassId::Klinge, GearSlot::Head), set.items[0]);
}

TEST("Legendaer: der Ronin zeigt die Ruestung des Schuetzen und behaelt seine Grosskatana") {
    Proving p(ClassId::Ronin, false);
    const game::EquipmentSetDefinition& set = catalog().set(0, ClassId::Schuetze);
    p.showSet(set);
    CHECK_EQ(p.hero().fullLook, set.collection);
    const int rifle = set.items[size_t(GearSlot::Weapon)];
    CHECK(p.sim->requestEquipment({EquipmentRequest::Kind::Show, ClassId::Ronin, GearSlot::Weapon, rifle}) != EquipmentAnswer::Granted);
}
