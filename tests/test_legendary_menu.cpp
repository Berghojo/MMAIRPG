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
using Kind = game::EquipmentRequest::Kind;

namespace {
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

TEST("Legendenfenster: Besessenes laesst sich zeigen und ablegen, Fehlendes nur eintauschen") {
    EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, ADMIRAL, GearSlot::Top);
    const int coat = menu.item().index;
    CHECK(find(menu.actions(gear), Kind::Show, coat) && !find(menu.actions(gear), Kind::Exchange, coat));
    const auto wish = menu.choose(0, gear);
    CHECK(wish && gear.apply(*wish) == EquipmentAnswer::Granted);
    CHECK(find(menu.actions(gear), Kind::TakeOff, coat) && !find(menu.actions(gear), Kind::Show, coat));
    menu.selectCollection(CLOCK);
    const auto missing = menu.actions(gear);
    CHECK(find(missing, Kind::Exchange, menu.item().index) && !find(missing, Kind::Show, menu.item().index));
}

TEST("Legendenfenster: was Material kostet, nennt den Preis und will zweimal bestaetigt werden") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, CLOCK, GearSlot::Weapon);
    const auto actions = menu.actions(gear);
    const auto* exchange = find(actions, Kind::Exchange, menu.item().index);
    CHECK(exchange && exchange->costs && exchange->usable());
    if (!exchange) return;
    CHECK(exchange->detail.find(std::to_string(game::legendaryCatalog().exchangePrice(menu.item()))) != std::string::npos);
    const int index = int(exchange - actions.data());
    CHECK(!menu.choose(index, gear) && menu.confirming());
    const auto wish = menu.choose(index, gear);
    CHECK(wish && wish->kind == Kind::Exchange && !menu.confirming());
    CHECK(!menu.choose(index, gear));
    menu.press(LegendaryKey::Up, gear);
    CHECK(!menu.confirming());
}

TEST("Legendenfenster: was nicht geht, sagt warum und stellt keine Anfrage") {
    const EquipmentManager empty;
    LegendaryMenu menu = lookingAt(empty, ADMIRAL, GearSlot::Head);
    const auto actions = menu.actions(empty);
    const auto* exchange = find(actions, Kind::Exchange, menu.item().index);
    CHECK(exchange && !exchange->usable() && !exchange->detail.empty());
    CHECK(!menu.choose(0, empty) && !menu.notice().empty());
}

TEST("Legendenfenster: jede Lage hat hoechstens so viele Knoepfe wie Plaetze") {
    const game::LegendaryLayout L = game::legendaryLayout(1920, 1080, 1.0f);
    EquipmentManager gear = collector();
    for (const int item : admiralSet().items) gear.apply({Kind::Show, ClassId::Klinge, game::legendaryCatalog().items[size_t(item)].slot, item});
    for (int c = 0; c < game::BOSS_COLLECTIONS; ++c)
        for (int s = 0; s < game::GEAR_SLOTS; ++s) {
            LegendaryMenu menu = lookingAt(gear, c, GearSlot(s));
            const size_t count = menu.actions(gear).size();
            CHECK(count >= 1 && count <= L.actions.size());
        }
}

TEST("Legendenfenster: Tasten laufen durch Sammlungen, Teile und Knoepfe, die Klasse wechselt") {
    const EquipmentManager gear = collector();
    LegendaryMenu menu = lookingAt(gear, 0, GearSlot::Weapon);
    menu.press(LegendaryKey::Down, gear);
    CHECK(menu.slot() == GearSlot::Head);
    menu.press(LegendaryKey::Left, gear);
    menu.press(LegendaryKey::Up, gear);
    CHECK_EQ(menu.collection(), game::BOSS_COLLECTIONS - 1);
    menu.press(LegendaryKey::NextClass, gear);
    CHECK(menu.cls() == ClassId::Schuetze);
    menu.press(LegendaryKey::Confirm, gear);
    menu.press(LegendaryKey::Confirm, gear);
    CHECK(menu.column() == game::LegendaryColumn::Actions);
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
