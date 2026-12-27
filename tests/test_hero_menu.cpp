#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "engine/core/jobs.hpp"
#include "game/content/characters.hpp"
#include "game/content/hero_model.hpp"
#include "game/content/model_cache.hpp"
#include "game/content/civil_defs.hpp"
#include "game/sim/appearance_persistence.hpp"
#include "game/ui/appearance_menu.hpp"
#include "game/ui/controls.hpp"
#include "game/ui/hero_menu.hpp"
#include "tests/test.hpp"

using namespace game;

namespace {

constexpr int TEST_LOOK = 0, OTHER_LOOK = 1;

Appearance armouredLook() {
    Appearance look = archetypeAppearance(Archetype(TEST_LOOK));
    for (int slot = 0; slot < EQ_ARMOUR_SLOTS; ++slot) {
        const std::vector<int> items = itemsForSlot(EquipSlot(slot), look.species);
        if (look.equipment[size_t(slot)] == ITEM_NONE && items.size() > 1) equip(look, items[1]);
    }
    return look;
}

int otherItem(const Appearance& look, EquipSlot slot) {
    for (int item : itemsForSlot(slot, look.species))
        if (item != ITEM_NONE && item != look.equipment[size_t(slot)]) return item;
    return ITEM_NONE;
}

int itemOfOtherSlot(const Appearance& look, EquipSlot slot) {
    const EquipSlot other = slot == EQ_HEAD ? EQ_SHOES : EQ_HEAD;
    for (int item : itemsForSlot(other, look.species))
        if (item != ITEM_NONE) return item;
    return ITEM_NONE;
}

HeroLoadouts loadoutsWith(const Appearance& look) {
    HeroLoadouts loadouts;
    for (int i = 0; i < CLASS_LOOKS; ++i) loadouts.setBase(i, look);
    return loadouts;
}

CharacterModel tinyModel() {
    CharacterModel model;
    mm::MeshData triangle;
    triangle.vertices.resize(3);
    triangle.skin.resize(3);
    triangle.indices = {0, 1, 2};
    model.lods[0].slots[0] = triangle;
    return model;
}

struct BuildGate {
    std::mutex mutex;
    std::condition_variable changed;
    int released = 0;
    int started = 0;

    void release() {
        std::lock_guard<std::mutex> lock(mutex);
        ++released;
        changed.notify_all();
    }
    void enterAndWait() {
        std::unique_lock<std::mutex> lock(mutex);
        const int turn = started++;
        changed.notify_all();
        changed.wait(lock, [&] { return released > turn; });
    }
    void waitUntilStarted(int count) {
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait(lock, [&] { return started >= count; });
    }
};

std::unique_ptr<HeroBuild> pollUntilIdle(HeroModelBuilder& builder) {
    std::unique_ptr<HeroBuild> latest;
    while (builder.busy()) {
        if (std::unique_ptr<HeroBuild> result = builder.poll()) latest = std::move(result);
        std::this_thread::yield();
    }
    return latest;
}

}  // namespace

TEST("Heldenmenue: Navigation wechselt Plaetze und Spalten mit Umlauf") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu;
    menu.setVisibleRows(4);
    menu.open(worn, look.species);
    CHECK_EQ(menu.slot(), int(EQ_HEAD));
    menu.press(HeroKey::Up, worn);
    CHECK_EQ(menu.slot(), int(EQ_BACKPACK));
    menu.press(HeroKey::Down, worn);
    CHECK_EQ(menu.slot(), int(EQ_HEAD));
    menu.press(HeroKey::Right, worn);
    CHECK(menu.column() == HeroColumn::Items);
    const int count = int(menu.items().size());
    for (int i = 0; i < count; ++i) menu.press(HeroKey::Down, worn);
    CHECK_EQ(menu.slot(), int(EQ_HEAD));
    CHECK(menu.itemCursor() >= menu.scroll());
    CHECK(menu.itemCursor() < menu.scroll() + 4);
    menu.press(HeroKey::Left, worn);
    CHECK(menu.column() == HeroColumn::Slots);
}

TEST("Heldenmenue: Mausrad scrollt die Liste nur im gueltigen Bereich") {
    const Appearance look = armouredLook();
    HeroMenu menu;
    menu.setVisibleRows(1);
    menu.open(armourOf(look), look.species);
    const int maximum = int(menu.items().size()) - 1;
    menu.wheel(-1000);
    CHECK_EQ(menu.scroll(), maximum);
    menu.wheel(1000);
    CHECK_EQ(menu.scroll(), 0);
}

TEST("Heldenmenue: Anlegen liefert das gewaehlte Item") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu;
    menu.setVisibleRows(32);
    menu.open(worn, look.species);
    const int target = otherItem(look, EQ_HEAD);
    CHECK(target != ITEM_NONE);
    const auto row = std::find(menu.items().begin(), menu.items().end(), target) - menu.items().begin();
    const HeroEquip change = menu.clickItem(int(row), worn);
    CHECK(change.apply);
    CHECK_EQ(int(change.slot), int(EQ_HEAD));
    CHECK_EQ(change.item, target);
}

TEST("Heldenmenue: Leer, angelegtes Item und Entfernen legen ab") {
    Appearance look = armouredLook();
    if (look.equipment[EQ_HEAD] == ITEM_NONE) equip(look, otherItem(look, EQ_HEAD));
    const ArmourSet worn = armourOf(look);
    HeroMenu menu;
    menu.setVisibleRows(32);
    menu.open(worn, look.species);
    const HeroEquip byEmptyRow = menu.clickItem(0, worn);
    CHECK(byEmptyRow.apply);
    CHECK_EQ(byEmptyRow.item, int(ITEM_NONE));
    const auto wornRow = std::find(menu.items().begin(), menu.items().end(), int(worn[EQ_HEAD])) - menu.items().begin();
    const HeroEquip byWornRow = menu.clickItem(int(wornRow), worn);
    CHECK(byWornRow.apply);
    CHECK_EQ(byWornRow.item, int(ITEM_NONE));
    const HeroEquip byKey = menu.press(HeroKey::Clear, worn);
    CHECK(byKey.apply);
    CHECK_EQ(byKey.item, int(ITEM_NONE));
    ArmourSet empty = worn;
    empty[EQ_HEAD] = ITEM_NONE;
    CHECK(!menu.press(HeroKey::Clear, empty).apply);
    CHECK(!menu.clickItem(0, empty).apply);
}

TEST("Heldenmenue: ungueltige Items werden abgelehnt") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    const ArmourSet before = loadouts.armour(TEST_LOOK);
    CHECK(!loadouts.put(TEST_LOOK, EQ_HEAD, itemOfOtherSlot(look, EQ_HEAD)));
    CHECK(!loadouts.put(TEST_LOOK, EQ_WEAPON, ITEM_NONE));
    CHECK(!loadouts.put(TEST_LOOK, -1, ITEM_NONE));
    CHECK(!loadouts.put(-1, EQ_HEAD, ITEM_NONE));
    CHECK(!loadouts.put(CLASS_LOOKS, EQ_HEAD, ITEM_NONE));
    CHECK(!loadouts.put(TEST_LOOK, EQ_HEAD, itemCount()));
    CHECK(loadouts.armour(TEST_LOOK) == before);
}

TEST("Heldenmenue: Waffen bleiben beim Umziehen unveraendert") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    for (int slot = 0; slot < EQ_ARMOUR_SLOTS; ++slot) CHECK(loadouts.put(TEST_LOOK, slot, ITEM_NONE));
    const Appearance bare = loadouts.appearance(TEST_LOOK);
    CHECK_EQ(int(bare.equipment[EQ_WEAPON]), int(look.equipment[EQ_WEAPON]));
    CHECK_EQ(int(bare.equipment[EQ_OFFHAND]), int(look.equipment[EQ_OFFHAND]));
    for (int slot = 0; slot < EQ_ARMOUR_SLOTS; ++slot) CHECK_EQ(int(bare.equipment[size_t(slot)]), int(ITEM_NONE));
}

TEST("Heldenmenue: jede Klassenfigur behaelt ihre Ausruestung") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    const int target = otherItem(look, EQ_HEAD);
    CHECK(loadouts.wearsBaseArmour(TEST_LOOK));
    CHECK(loadouts.put(TEST_LOOK, EQ_HEAD, target));
    CHECK(!loadouts.wearsBaseArmour(TEST_LOOK));
    CHECK(loadouts.wearsBaseArmour(OTHER_LOOK));
    CHECK_EQ(int(loadouts.armour(OTHER_LOOK)[EQ_HEAD]), int(look.equipment[EQ_HEAD]));
    CHECK_EQ(int(loadouts.appearance(TEST_LOOK).equipment[EQ_HEAD]), target);
    CHECK(loadouts.put(TEST_LOOK, EQ_HEAD, look.equipment[EQ_HEAD]));
    CHECK(loadouts.wearsBaseArmour(TEST_LOOK));
    CHECK_EQ(loadouts.appearance(TEST_LOOK).hash(), look.hash());
}

TEST("Heldenmenue: Eingabe --anlegen wird geprueft") {
    ArmourChoice choice;
    CHECK(parseArmourChoice("2:0", choice));
    CHECK_EQ(int(choice.slot), int(EQ_TOP));
    CHECK_EQ(choice.item, int(ITEM_NONE));
    CHECK(parseArmourChoice("kopf:1", choice));
    CHECK_EQ(int(choice.slot), int(EQ_HEAD));
    CHECK(!parseArmourChoice("6:1", choice));
    CHECK(!parseArmourChoice("waffe:1", choice));
    CHECK(!parseArmourChoice("1", choice));
    CHECK(!parseArmourChoice("1:x", choice));
    CHECK(!parseArmourChoice("1:-1", choice));
    CHECK(!parseArmourChoice("1:9999", choice));
}

TEST("Heldenmenue: Layout passt bei 1080p und 720p auf den Schirm") {
    for (const auto& [width, height, unit] : {std::tuple{1920, 1080, 1.0f}, std::tuple{1280, 720, 0.85f}}) {
        const HeroLayout L = heroMenuLayout(width, height, unit);
        CHECK(L.panel.x >= float(width) * 0.3f);
        CHECK(L.panel.x + L.panel.w <= float(width));
        CHECK(L.panel.y >= 0);
        CHECK(L.panel.y + L.panel.h <= float(height));
        CHECK(L.slots[EQ_BACKPACK].y + L.slots[EQ_BACKPACK].h <= L.stats.y);
        CHECK(L.stats.y + L.stats.h <= L.footer.y + 0.01f);
        CHECK(L.footer.y + L.footer.h <= L.panel.y + L.panel.h);
        CHECK(L.list.y + float(L.visibleRows) * L.itemRowH <= L.footer.y + 0.01f);
        CHECK(L.visibleRows >= 8);
    }
}

TEST("Heldenmenue: C oeffnet und erscheint in der Hinweiszeile") {
    CHECK_EQ(controlBinding(Control::HeroMenu).keys[0], key::C);
    CHECK_EQ(std::string(controlBinding(Control::HeroMenu).hint), std::string("C HELD"));
}

TEST("Heldenmodell: die letzte Auswahl gewinnt, alte Ergebnisse fallen weg") {
    mm::JobSystem jobs(1);
    auto gate = std::make_shared<BuildGate>();
    HeroModelBuilder builder(jobs, [gate](const Appearance&) {
        gate->enterAndWait();
        return tinyModel();
    });
    Appearance first, stale, latest;
    first.equipment[EQ_HEAD] = 10, stale.equipment[EQ_HEAD] = 20, latest.equipment[EQ_HEAD] = 30;
    builder.request(TEST_LOOK, first);
    gate->waitUntilStarted(1);
    builder.request(TEST_LOOK, stale);
    builder.request(OTHER_LOOK, latest);
    CHECK(builder.poll() == nullptr);
    CHECK(builder.buildsLatest());
    gate->release();
    gate->release();
    const std::unique_ptr<HeroBuild> result = pollUntilIdle(builder);
    CHECK(result != nullptr);
    CHECK(result->ok);
    CHECK_EQ(result->look, OTHER_LOOK);
    CHECK_EQ(int(result->appearance.equipment[EQ_HEAD]), 30);
    CHECK_EQ(gate->started, 2);
}

TEST("Heldenmodell: Abbruch verwirft den laufenden Bau") {
    mm::JobSystem jobs(1);
    auto gate = std::make_shared<BuildGate>();
    HeroModelBuilder builder(jobs, [gate](const Appearance&) {
        gate->enterAndWait();
        return tinyModel();
    });
    builder.request(TEST_LOOK, Appearance{});
    gate->waitUntilStarted(1);
    builder.cancel();
    CHECK(!builder.buildsLatest());
    gate->release();
    CHECK(pollUntilIdle(builder) == nullptr);
}

TEST("Heldenmodell: fehlgeschlagener Bau meldet ok = false") {
    mm::JobSystem jobs(1);
    HeroModelBuilder builder(jobs, [](const Appearance&) -> CharacterModel { throw std::runtime_error("Testfehler"); });
    builder.request(TEST_LOOK, Appearance{});
    const std::unique_ptr<HeroBuild> result = builder.finish();
    CHECK(result != nullptr);
    CHECK(!result->ok);
}

TEST("Heldenmodell: Packen haelt Handles und Skin zusammen") {
    CharacterModel model = tinyModel();
    RigidPart part;
    part.bone = 0, part.slot = 0;
    part.lods[0].vertices.resize(4);
    part.lods[0].indices = {0, 1, 2, 2, 3, 0};
    model.rigid.push_back(part);
    const PackedHeroModel packed = packHeroModel(std::move(model));
    CHECK_EQ(packed.vertices.size(), size_t(7));
    CHECK_EQ(packed.skin.size(), size_t(7));
    CHECK_EQ(packed.indices.size(), size_t(9));
    CHECK_EQ(packed.parts[0][0].firstIndex, uint32_t(3));
    CHECK_EQ(packed.parts[0][0].baseVertex, 3);
    const mm::MeshRegion region{100, 50, 200, 50};
    const mm::MeshHandle placed = placedInRegion(packed.parts[0][0], region);
    CHECK_EQ(placed.firstIndex, uint32_t(203));
    CHECK_EQ(placed.baseVertex, 103);
    CHECK_EQ(placedInRegion(mm::MeshHandle{}, region).indexCount, uint32_t(0));
}

TEST("Heldenmodell: Speicherbereich fasst die gemessenen Spitzenmodelle") {
    constexpr uint32_t MEASURED_MAX_VERTICES = 230312, MEASURED_MAX_INDICES = 889623;
    const HeroBankSize size = heroBankSize(CharacterLodPolicy{});
    CHECK(size.vertices >= MEASURED_MAX_VERTICES * 13 / 10);
    CHECK(size.indices >= MEASURED_MAX_INDICES * 13 / 10);
}

TEST("JobSystem: wait fuehrt Hintergrundjobs nicht auf dem wartenden Thread aus") {
    mm::JobSystem jobs(1);
    const std::thread::id caller = std::this_thread::get_id();
    std::atomic<bool> ranOnCaller{false};
    std::atomic<bool> release{false}, blocking{false};
    mm::JobSystem::Counter blocker, background, foreground;
    jobs.run(blocker, [&] {
        blocking = true;
        while (!release.load()) std::this_thread::yield();
    });
    while (!blocking.load()) std::this_thread::yield();
    jobs.runBackground(background, [&] { ranOnCaller = std::this_thread::get_id() == caller; });
    jobs.run(foreground, [] {});
    jobs.wait(foreground);
    CHECK(!background.done());
    release = true;
    jobs.wait(blocker);
    jobs.wait(background);
    CHECK(!ranOnCaller.load());
}

TEST("Modell-Cache: Holster und Reichweite ueberleben Speichern und Laden") {
    CharacterModel model = tinyModel();
    model.lodCount = 1;
    model.skel.add("root", -1, {0, 1, 0});
    model.skel.add("spine", 0, {0, 0.3f, 0});
    model.skel.add("hand_r", 1, {0.4f, 0.1f, 0});
    model.inverseBind.assign(model.skel.size(), mm::Mat4{});
    RigidPart part;
    part.bone = 1;
    part.slot = 0;
    part.stowBone = 2;
    part.stowLocal = mm::Mat4::translate({0.1f, 0.2f, 0.3f});
    part.reach = StowReach::LowBack;
    part.lods[0].vertices.resize(3);
    part.lods[0].indices = {0, 1, 2};
    model.rigid.push_back(part);
    const std::string path = (std::filesystem::temp_directory_path() / "mm_test_hero_stow.mmc").string();
    CHECK(saveModel(path, 7, 11, model));
    CharacterModel loaded;
    CHECK(loadModel(path, 7, 11, loaded));
    std::filesystem::remove(path);
    CHECK_EQ(loaded.rigid.size(), size_t(1));
    CHECK_EQ(loaded.rigid[0].stowBone, 2);
    CHECK(loaded.rigid[0].reach == StowReach::LowBack);
    CHECK_NEAR(loaded.rigid[0].stowLocal.m[12], 0.1f, 1e-6f);
}

namespace {

HeroMenu menuOnColours(const Appearance& look, const PieceColourSet& colours = NO_PIECE_COLOURS) {
    HeroMenu menu;
    menu.setVisibleRows(4);
    menu.open(armourOf(look), look.species);
    menu.press(HeroKey::Right, armourOf(look), colours);
    menu.press(HeroKey::Right, armourOf(look), colours);
    return menu;
}

}  // namespace

TEST("Farbspalte: Rechts aus den Items betritt sie, Links vom ersten Muster kehrt zurueck") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu = menuOnColours(look);
    CHECK(menu.column() == HeroColumn::Colours);
    CHECK_EQ(menu.channel(), 0);
    CHECK_EQ(menu.swatch(), 0);
    menu.press(HeroKey::Right, worn);
    CHECK_EQ(menu.swatch(), 1);
    menu.press(HeroKey::Left, worn);
    CHECK(menu.column() == HeroColumn::Colours);
    menu.press(HeroKey::Left, worn);
    CHECK(menu.column() == HeroColumn::Items);
}

TEST("Farbspalte: leerer Platz zeigt die Spalte, liefert aber keine Aenderung") {
    Appearance look = armouredLook();
    look.equipment[EQ_HEAD] = ITEM_NONE;
    const ArmourSet worn = armourOf(look);
    HeroMenu menu = menuOnColours(look);
    CHECK(menu.column() == HeroColumn::Colours);
    CHECK(!menu.press(HeroKey::Confirm, worn).setColour);
    CHECK(!menu.press(HeroKey::Clear, worn).setColour);
    menu.press(HeroKey::Right, worn);
    CHECK_EQ(menu.swatch(), 0);
    menu.press(HeroKey::Left, worn);
    CHECK(menu.column() == HeroColumn::Items);
}

TEST("Farbspalte: Kanaele und Muster laufen im Kreis") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu = menuOnColours(look);
    menu.press(HeroKey::Up, worn);
    CHECK_EQ(menu.channel(), PIECE_COLOURS - 1);
    menu.press(HeroKey::Down, worn);
    CHECK_EQ(menu.channel(), 0);
    const int count = pieceSwatchCount(worn[EQ_HEAD], 0, look.species);
    for (int i = 0; i < count; ++i) menu.press(HeroKey::Right, worn);
    CHECK_EQ(menu.swatch(), 0);
    CHECK(menu.column() == HeroColumn::Colours);
}

TEST("Farbspalte: Bestaetigen waehlt ein Muster innerhalb der Palette, Leeren setzt auf Standard") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu = menuOnColours(look);
    menu.press(HeroKey::Right, worn);
    menu.press(HeroKey::Right, worn);
    const HeroEquip chosen = menu.press(HeroKey::Confirm, worn);
    CHECK(chosen.setColour);
    CHECK(!chosen.apply);
    CHECK_EQ(chosen.value, 2);
    CHECK_EQ(int(chosen.slot), int(EQ_HEAD));
    CHECK(chosen.value < pieceSwatchCount(worn[EQ_HEAD], chosen.channel, look.species));
    const HeroEquip cleared = menu.press(HeroKey::Clear, worn);
    CHECK(cleared.setColour);
    CHECK_EQ(cleared.value, 0);
    CHECK_EQ(menu.swatch(), 0);
    CHECK(menu.column() == HeroColumn::Colours);
}

TEST("Farbspalte: der Cursor startet auf dem aktuellen Wert des Kanals") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    PieceColourSet colours{};
    colours[EQ_HEAD][1] = 3;
    HeroMenu menu = menuOnColours(look, colours);
    menu.press(HeroKey::Down, worn, colours);
    CHECK_EQ(menu.channel(), 1);
    CHECK_EQ(menu.swatch(), 3);
}

TEST("Farbspalte: Mausklick auf ein Muster waehlt es, Treffer liegen im Layout") {
    const Appearance look = armouredLook();
    const ArmourSet worn = armourOf(look);
    HeroMenu menu = menuOnColours(look);
    const HeroEquip chosen = menu.clickSwatch(2, 1, worn);
    CHECK(chosen.setColour);
    CHECK_EQ(chosen.channel, 2);
    CHECK_EQ(chosen.value, 1);
    CHECK(!menu.clickSwatch(0, 999, worn).setColour);
    for (const auto& [width, height, unit] : {std::tuple{1920, 1080, 1.0f}, std::tuple{1280, 720, 0.85f}}) {
        const HeroLayout L = heroMenuLayout(width, height, unit);
        const HeroColourLayout C = heroColourLayout(L, unit, worn[EQ_HEAD], look.species);
        const int last = pieceSwatchCount(worn[EQ_HEAD], PIECE_COLOURS - 1, look.species) - 1;
        const HeroBox box = C.swatch(PIECE_COLOURS - 1, last);
        CHECK(box.x + box.w <= L.list.x + L.list.w + 0.01f);
        CHECK(box.y + box.h <= L.list.y + L.list.h);
        int channel = -1, index = -1;
        CHECK(findSwatch(C, worn[EQ_HEAD], look.species, box.x + box.w / 2, box.y + box.h / 2, channel, index));
        CHECK_EQ(channel, PIECE_COLOURS - 1);
        CHECK_EQ(index, last);
    }
}

TEST("Farbspeicher: Farben gelten je Look und Platz und gehen in die Erscheinung ein") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    CHECK(!loadouts.recoloured(TEST_LOOK));
    CHECK(loadouts.putColour(TEST_LOOK, EQ_HEAD, 0, 2));
    CHECK(loadouts.recoloured(TEST_LOOK));
    CHECK(!loadouts.recoloured(OTHER_LOOK));
    CHECK_EQ(int(loadouts.pieceColours(TEST_LOOK)[EQ_HEAD][0]), 2);
    CHECK_EQ(int(loadouts.pieceColours(OTHER_LOOK)[EQ_HEAD][0]), 0);
    CHECK_EQ(int(loadouts.appearance(TEST_LOOK).pieceColours[EQ_HEAD][0]), 2);
    CHECK(loadouts.wearsBaseArmour(TEST_LOOK));
}

TEST("Farbspeicher: ungueltige Werte werden abgelehnt") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    const int count = pieceSwatchCount(loadouts.armour(TEST_LOOK)[EQ_HEAD], 0, look.species);
    CHECK(loadouts.putColour(TEST_LOOK, EQ_HEAD, 0, count - 1));
    CHECK(!loadouts.putColour(TEST_LOOK, EQ_HEAD, 0, count));
    CHECK(!loadouts.putColour(TEST_LOOK, EQ_HEAD, 0, -1));
    CHECK(!loadouts.putColour(TEST_LOOK, EQ_HEAD, PIECE_COLOURS, 1));
    CHECK(!loadouts.putColour(TEST_LOOK, EQ_COUNT, 0, 1));
    CHECK(loadouts.put(TEST_LOOK, EQ_HEAD, ITEM_NONE));
    CHECK(!loadouts.putColour(TEST_LOOK, EQ_HEAD, 0, 1));
}

TEST("Farbspeicher: ein anderes Item setzt die Farben des Platzes zurueck") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    CHECK(loadouts.putColour(TEST_LOOK, EQ_HEAD, 1, 1));
    CHECK(loadouts.putColour(TEST_LOOK, EQ_TOP, 1, 1));
    CHECK(loadouts.put(TEST_LOOK, EQ_HEAD, otherItem(look, EQ_HEAD)));
    CHECK_EQ(int(loadouts.pieceColours(TEST_LOOK)[EQ_HEAD][1]), 0);
    CHECK_EQ(int(loadouts.pieceColours(TEST_LOOK)[EQ_TOP][1]), 1);
    CHECK(loadouts.putColour(TEST_LOOK, EQ_HEAD, 1, 2));
    CHECK(loadouts.put(TEST_LOOK, EQ_HEAD, look.equipment[EQ_HEAD]));
    CHECK_EQ(int(loadouts.pieceColours(TEST_LOOK)[EQ_HEAD][1]), 0);
}

TEST("Farbspeicher: wearArmour uebernimmt die Farben nur fuer getragene Teile") {
    const Appearance look = armouredLook();
    PieceColourSet colours{};
    colours[EQ_HEAD][0] = 2;
    colours[EQ_TOP][2] = 1;
    ArmourSet armour = armourOf(look);
    const Appearance worn = wearArmour(look, armour, colours);
    CHECK_EQ(int(worn.pieceColours[EQ_HEAD][0]), 2);
    CHECK_EQ(int(worn.pieceColours[EQ_TOP][2]), 1);
    armour[EQ_HEAD] = ITEM_NONE;
    const Appearance bare = wearArmour(look, armour, colours);
    CHECK_EQ(int(bare.pieceColours[EQ_HEAD][0]), 0);
    CHECK_EQ(int(bare.pieceColours[EQ_TOP][2]), 1);
}

TEST("Anlegen: Farbkanal und Farbwert werden aus dem Argument gelesen") {
    ArmourChoice choice;
    CHECK(parseArmourChoice("0:5", choice));
    CHECK_EQ(choice.channel, -1);
    CHECK(parseArmourChoice("kopf:5:2:3", choice));
    CHECK_EQ(choice.item, 5);
    CHECK_EQ(choice.channel, 2);
    CHECK_EQ(choice.value, 3);
    CHECK(!parseArmourChoice("0:5:2", choice));
    CHECK(!parseArmourChoice("0:5:4:1", choice));
    CHECK(!parseArmourChoice("0:5:1:-1", choice));
    CHECK(!parseArmourChoice("0:5:x:1", choice));
}

namespace {

LookSubject subjectOf(Species species, Sex sex) {
    LookSubject subject;
    subject.standard = nakedAppearance(species, sex == Sex::Female);
    subject.look = subject.standard;
    subject.sex = sex;
    return subject;
}

bool offers(const std::vector<LookField>& fields, LookField field) { return std::find(fields.begin(), fields.end(), field) != fields.end(); }

}

TEST("Aussehen-Editor: je Rasse und Geschlecht nur passende Zeilen") {
    for (int s = 0; s < int(Species::Count); ++s)
        for (const Sex sex : {Sex::Female, Sex::Male}) {
            const Species species = Species(s);
            const std::vector<LookField> fields = lookFields(species, sex);
            const bool machine = species == Species::Automaton;
            CHECK_EQ(offers(fields, LookField::Head), machine);
            CHECK_EQ(offers(fields, LookField::Glow), machine);
            CHECK_EQ(offers(fields, LookField::Face), !machine);
            CHECK_EQ(offers(fields, LookField::Hair), !machine);
            CHECK_EQ(offers(fields, LookField::Beard), hasHumanBody(species) && sex == Sex::Male);
            CHECK(fields.size() <= size_t(LOOK_FIELDS));
        }
}

TEST("Aussehen-Editor: jede Wahl wird uebernommen und wieder als gewaehlt gemeldet") {
    const CivilCatalog& catalog = civilCatalog();
    for (int s = 0; s < int(Species::Count); ++s)
        for (const Sex sex : {Sex::Female, Sex::Male}) {
            const LookSubject base = subjectOf(Species(s), sex);
            for (const LookField field : lookFields(Species(s), sex)) {
                if (field == LookField::Species || field == LookField::Sex || field == LookField::Headwear || field == LookField::Reset) continue;
                const int options = lookOptionCount(field, base, catalog);
                CHECK(options > 1);
                for (int option = 0; option < options; ++option) {
                    LookSubject chosen = base;
                    chooseLook(field, option, chosen, catalog);
                    CHECK_EQ(lookSelection(field, chosen, catalog), option);
                    CHECK(!lookOptionName(field, option, chosen, catalog).empty());
                    Appearance kept = chosen.look;
                    kept.sanitize();
                    CHECK(kept == chosen.look);
                }
            }
        }
}

TEST("Aussehen-Editor: Tasten wechseln zwischen Zeilen und Werten") {
    AppearanceMenu menu;
    menu.open();
    const std::vector<LookField> fields = lookFields(Species::Human, Sex::Female);
    CHECK(!menu.press(HeroKey::Down, fields, 0, 2, 1));
    CHECK_EQ(menu.field(), 1);
    CHECK(!menu.press(HeroKey::Right, fields, 0, 2, 1));
    CHECK(menu.inOptions());
    const auto next = menu.press(HeroKey::Down, fields, 0, 2, 1);
    CHECK(next && next->field == LookField::Sex && next->option == 1);
    CHECK(!menu.press(HeroKey::Left, fields, 1, 2, 1));
    CHECK(!menu.inOptions());
    CHECK(!menu.press(HeroKey::Up, fields, 0, 2, 1));
    CHECK(!menu.press(HeroKey::Up, fields, 0, 2, 1));
    CHECK(menu.current(fields) == LookField::Reset);
    const auto reset = menu.press(HeroKey::Confirm, fields, 0, 0, 1);
    CHECK(reset && reset->field == LookField::Reset);
}

TEST("Aussehen-Editor: die Vorschau bleibt in ihren Grenzen und zoomt zum Kopf") {
    PreviewView view;
    view.zoomBy(5);
    CHECK_NEAR(view.zoom, 1.0f, 1e-6f);
    const mm::Vec3 head{0, 1.5f, 0.2f};
    CHECK_NEAR(view.focus({0, 0, 0}, head, 1.0f).z, head.z, 1e-6f);
    const float near = view.distance();
    view.zoomBy(-5);
    CHECK(view.distance() > near);
    view.tilt(10);
    CHECK(view.pitch < 1.0f);
}

TEST("Aussehen-Editor: andere Rasse behaelt die Kleidung, Frauen tragen keinen Bart") {
    const Appearance classBase = armouredLook();
    const Appearance rat = speciesBase(classBase, Species::Ratfolk);
    CHECK(rat.species == Species::Ratfolk);
    CHECK(rat.equipment == classBase.equipment);
    Appearance woman = nakedAppearance(Species::Dwarf, true);
    woman.styles[size_t(StyleCategory::FacialHair)] = uint8_t(FacialHair::BraidedBeard);
    CHECK(beardlessWomen(woman).facialHair() == FacialHair::None);
    CHECK(heroBase(classBase, nullptr, civilCatalog()) == classBase);
}

TEST("Ausruestung: ein neues Grundaussehen behaelt getauschte Teile") {
    const Appearance look = armouredLook();
    HeroLoadouts loadouts = loadoutsWith(look);
    const int swapped = otherItem(look, EQ_SHOES);
    CHECK(loadouts.put(TEST_LOOK, EQ_SHOES, swapped));
    loadouts.rebase(TEST_LOOK, speciesBase(look, Species::Elf));
    CHECK(loadouts.species(TEST_LOOK) == Species::Elf);
    CHECK_EQ(int(loadouts.armour(TEST_LOOK)[EQ_SHOES]), swapped);
    CHECK_EQ(int(loadouts.armour(TEST_LOOK)[EQ_TOP]), int(look.equipment[EQ_TOP]));
}
