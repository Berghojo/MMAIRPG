#include <algorithm>
#include <cmath>
#include <fstream>
#include <array>
#include <tuple>
#include <vector>
#include <string>

#include "game/content/asset_paths.hpp"
#include "game/ui/legendary_menu.hpp"
#include "tests/test.hpp"

using game::ClassId;
using game::EquipmentAnswer;
using game::EquipmentManager;
using game::EquipmentRequest;
using game::GearSlot;
using game::LegendaryKey;
using game::LegendaryMenu;
using game::LegendaryWallet;
using Kind = game::EquipmentRequest::Kind;

namespace {
constexpr LegendaryWallet RICH{60, 100000}, BEGINNER{1, 0};
constexpr int ADMIRAL = 2, CLOCK = 4;

const game::EquipmentSetDefinition& admiralSet() { return game::legendaryCatalog().set(ADMIRAL, ClassId::Klinge); }

/** Owns the whole admiral set of the Klinge and plenty of every material. */
EquipmentManager collector() {
    EquipmentManager gear;
    for (const int item : admiralSet().items) gear.acquire(item);
    for (int c = 0; c < game::BOSS_COLLECTIONS; ++c) gear.addMaterials(c, 1000);
    return gear;
}

const game::LegendaryAction* find(const std::vector<game::LegendaryAction>& actions, Kind kind, int item) {
    const auto at = std::find_if(actions.begin(), actions.end(), [&](const auto& a) { return a.request.kind == kind && a.request.item == item; });
    return at == actions.end() ? nullptr : &*at;
}

LegendaryMenu lookingAt(const EquipmentManager& gear, int collection, GearSlot slot) {
    LegendaryMenu menu;
    menu.open(ClassId::Klinge, gear);
    menu.selectCollection(collection);
    menu.selectSlot(slot);
    return menu;
}
}  // namespace

TEST("Legendenfenster: oeffnet bei der Sammlung, die der Held traegt oder besitzt") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu;
    menu.open(ClassId::Klinge, gear);
    CHECK(menu.isOpen());
    CHECK_EQ(menu.collection(), ADMIRAL);
    menu.open(ClassId::Bollwerk, gear);
    CHECK_EQ(menu.collection(), 0);
}

TEST("Legendenfenster: Besessenes laesst sich anlegen und ablegen, Fehlendes nur eintauschen") {
    EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, ADMIRAL, GearSlot::Top);
    const int coat = menu.item().index;
    CHECK(find(menu.actions(gear, RICH), Kind::Equip, coat) && !find(menu.actions(gear, RICH), Kind::Exchange, coat));
    const auto wish = menu.choose(0, gear, RICH);
    int coins = RICH.coins;
    CHECK(wish && gear.apply(*wish, RICH.level, coins) == EquipmentAnswer::Granted);
    CHECK(find(menu.actions(gear, RICH), Kind::Unequip, coat) && !find(menu.actions(gear, RICH), Kind::Equip, coat));
    menu.selectCollection(CLOCK);
    const auto missing = menu.actions(gear, RICH);
    CHECK(find(missing, Kind::Exchange, menu.item().index) && !find(missing, Kind::Equip, menu.item().index));
}

TEST("Legendenfenster: was Material kostet, nennt den Preis und will zweimal bestaetigt werden") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, ADMIRAL, GearSlot::Weapon);
    const auto actions = menu.actions(gear, RICH);
    const auto* upgrade = find(actions, Kind::Upgrade, menu.item().index);
    CHECK(upgrade && upgrade->costs && upgrade->usable());
    if (!upgrade) return;
    const auto price = game::EquipmentUpgradeSystem::preview(gear.state(), menu.item().index).cost;
    CHECK(upgrade->detail.find(std::to_string(price.materials)) != std::string::npos && upgrade->detail.find(std::to_string(price.coins)) != std::string::npos);
    const int index = int(upgrade - actions.data());
    CHECK(!menu.choose(index, gear, RICH) && menu.confirming());
    const auto wish = menu.choose(index, gear, RICH);
    CHECK(wish && wish->kind == Kind::Upgrade && !menu.confirming());
    CHECK(!menu.choose(index, gear, RICH));
    menu.press(LegendaryKey::Up, gear, RICH);
    CHECK(!menu.confirming());
}

TEST("Legendenfenster: was nicht geht, sagt warum und stellt keine Anfrage") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, ADMIRAL, GearSlot::Head);
    const auto actions = menu.actions(gear, BEGINNER);
    const auto* equip = find(actions, Kind::Equip, menu.item().index);
    CHECK(equip && !equip->usable() && !equip->detail.empty());
    CHECK(!menu.choose(0, gear, BEGINNER) && !menu.notice().empty());
}

TEST("Legendenfenster: Tasten laufen durch Sammlungen, Teile und Knoepfe, die Klasse wechselt") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, 0, GearSlot::Weapon);
    menu.press(LegendaryKey::Down, gear, RICH);
    CHECK(menu.slot() == GearSlot::Head);
    menu.press(LegendaryKey::Left, gear, RICH);
    menu.press(LegendaryKey::Up, gear, RICH);
    CHECK_EQ(menu.collection(), game::BOSS_COLLECTIONS - 1);
    menu.press(LegendaryKey::NextClass, gear, RICH);
    CHECK(menu.cls() == ClassId::Schuetze);
    menu.press(LegendaryKey::Confirm, gear, RICH);
    menu.press(LegendaryKey::Confirm, gear, RICH);
    CHECK(menu.column() == game::LegendaryColumn::Actions);
}

TEST("Legendenfenster: Setzeilen leuchten genau dann, wenn die Teile angelegt sind, der Vergleich stimmt") {
    EquipmentManager gear = collector();
    int coins = RICH.coins, worn = 0;
    const int thresholds[] = {2, 4, 5};
    for (const int item : admiralSet().items) {
        const game::ItemDefinition& def = game::legendaryCatalog().items[size_t(item)];
        const game::GearStats before = game::EquipmentStatAggregator::of(gear.worn(def.cls)), gain = game::gainOfWearing(gear, def);
        CHECK(gear.apply({Kind::Equip, def.cls, def.slot, item}, RICH.level, coins) == EquipmentAnswer::Granted);
        const game::GearStats after = game::EquipmentStatAggregator::of(gear.worn(def.cls));
        for (size_t s = 0; s < after.size(); ++s) CHECK_NEAR(before[s] + gain[s], after[s], 1e-4f);
        if (def.slot != GearSlot::Weapon) ++worn;
        const auto lines = game::setBonusLines(gear, ADMIRAL, ClassId::Klinge);
        CHECK_EQ(int(lines.size()), 3);
        for (size_t k = 0; k < lines.size(); ++k) {
            CHECK_EQ(lines[k].pieces, thresholds[k]);
            CHECK_EQ(lines[k].active, worn >= thresholds[k]);
            CHECK(!lines[k].name.empty() && !lines[k].text.empty());
        }
    }
    CHECK_EQ(game::wornOf(gear, ADMIRAL, ClassId::Klinge), 5);
}

TEST("Legendenfenster: Felder liegen im Fenster und ueberschneiden sich nicht, auch klein") {
    for (const auto& [w, h, u] : {std::tuple{1920, 1080, 1.0f}, std::tuple{1280, 720, 0.667f}, std::tuple{3440, 1440, 1.333f}}) {
        const game::LegendaryLayout L = game::legendaryLayout(w, h, u);
        std::vector<game::HeroBox> boxes(L.collections.begin(), L.collections.end());
        boxes.insert(boxes.end(), L.pieces.begin(), L.pieces.end());
        boxes.insert(boxes.end(), L.classes.begin(), L.classes.end());
        boxes.push_back(L.sets);
        boxes.push_back(L.details);
        CHECK(L.panel.x >= 0 && L.panel.y >= 0 && L.panel.x + L.panel.w <= float(w) && L.panel.y + L.panel.h <= float(h));
        for (size_t i = 0; i < boxes.size(); ++i) {
            const game::HeroBox& a = boxes[i];
            CHECK(a.w > 0 && a.h > 0 && a.x >= L.panel.x && a.y >= L.panel.y && a.x + a.w <= L.panel.x + L.panel.w + 0.5f && a.y + a.h <= L.panel.y + L.panel.h + 0.5f);
            for (size_t j = i + 1; j < boxes.size(); ++j) {
                const game::HeroBox& b = boxes[j];
                CHECK(a.x + a.w <= b.x + 0.5f || b.x + b.w <= a.x + 0.5f || a.y + a.h <= b.y + 0.5f || b.y + b.h <= a.y + 0.5f);
            }
        }
        CHECK(L.actions.front().y > L.icon.y + L.icon.h && L.actions.back().y + L.actions.back().h <= L.details.y + L.details.h);
    }
}

TEST("Legendenfenster: jedes der 168 Stuecke hat sein Bild im Atlas") {
    constexpr int COLUMNS = game::CLASS_COUNT * game::GEAR_SLOTS, ROWS = game::BOSS_COLLECTIONS;
    std::ifstream file(game::resolveAssetDir("legendary") + "/icons.png", std::ios::binary);
    std::array<unsigned char, 24> head{};
    file.read(reinterpret_cast<char*>(head.data()), std::streamsize(head.size()));
    CHECK(file.good());
    const auto big = [&](size_t at) { return int(head[at]) << 24 | int(head[at + 1]) << 16 | int(head[at + 2]) << 8 | int(head[at + 3]); };
    CHECK_EQ(big(16) / COLUMNS, big(20) / ROWS);
    CHECK_EQ(big(16) % COLUMNS, 0);
}
