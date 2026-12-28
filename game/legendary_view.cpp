#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

#include "engine/gfx/image.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/items.hpp"
#include "game/game.hpp"
#include "game/ui/brass_kit.hpp"
#include "game/ui/control_input.hpp"

namespace game {
using namespace mm;
using namespace hud::brass;

namespace {
constexpr int ICON_COLUMNS = CLASS_COUNT * GEAR_SLOTS, ICON_ROWS = BOSS_COLLECTIONS;
constexpr uint32_t LEGENDARY = packColor(255, 158, 64), CELL = packColor(26, 23, 22, 235), CELL_HOVER = packColor(44, 37, 31, 240), CELL_CHOSEN = packColor(70, 51, 29, 245);
constexpr uint32_t UNOWNED_ICON = packColor(96, 96, 104, 150);

constexpr std::array<std::pair<Control, LegendaryKey>, 6> LEGENDARY_KEYS{{{Control::MenuUp, LegendaryKey::Up},
                                                                          {Control::MenuDown, LegendaryKey::Down},
                                                                          {Control::MenuLeft, LegendaryKey::Left},
                                                                          {Control::MenuRight, LegendaryKey::Right},
                                                                          {Control::MenuConfirm, LegendaryKey::Confirm},
                                                                          {Control::EvolutionNext, LegendaryKey::NextClass}}};

std::array<float, 4> iconUv(int item) {
    const float column = float(item % ICON_COLUMNS), row = float(item / ICON_COLUMNS);
    return {column / float(ICON_COLUMNS), row / float(ICON_ROWS), (column + 1) / float(ICON_COLUMNS), (row + 1) / float(ICON_ROWS)};
}

void drawCell(const hud::Kit& K, const HeroBox& box, uint32_t accent, bool chosen, bool focused, bool hovered) {
    const float u = K.u;
    if (focused) K.glow(box.x, box.y, box.w, box.h, hud::withAlpha(hud::GOLD, 0.45f), 9 * u);
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{chosen ? CELL_CHOSEN : hovered ? CELL_HOVER : CELL, focused ? hud::GOLD : chosen ? BRASS_LIGHT : hud::withAlpha(BRASS, 0.55f), 6 * u, std::max(1.0f, 1.3f * u), 1, 0.75f});
    K.b.shape(box.x + 4 * u, box.y + 7 * u, 3 * u, box.h - 14 * u, ShapeStyle{hud::withAlpha(accent, chosen ? 1.0f : 0.6f), 0, 1.5f * u});
}

void drawMeter(const hud::Kit& K, float x, float y, int filled, int count, uint32_t colour) {
    const float u = K.u, pip = 7 * u;
    for (int k = 0; k < count; ++k) K.b.shape(x + float(k) * 10 * u, y - pip / 2, pip, pip, ShapeStyle{k < filled ? colour : packColor(52, 48, 46), hud::INK, 2 * u, std::max(1.0f, 0.8f * u)});
}

}  // namespace

void Game::ensureLegendaryIcons() {
    if (legendaryIcons_) return;
    DecodedImage image;
    const std::string path = resolveAssetDir("legendary") + "/icons.png";
    if (!loadPngFile(path, image)) {
        std::fprintf(stderr, "Bilder der legendaeren Ausruestung fehlen: %s\n", path.c_str());
        image.width = image.height = 1, image.rgba = {128, 110, 80, 255};
    }
    legendaryIcons_ = std::make_unique<Texture>(image.width, image.height, TexFormat::RGBA8, TexFilter::Linear, image.rgba.data());
}

/** `--beute`: the hero starts dressed in a collection, every class's set of it, and with materials to try the exchange out. */
void Game::grantLoot() {
    constexpr int TRIAL_MATERIALS = 200;
    if (opts_.lootCollection < 0) return;
    EquipmentManager gear;
    gear.adopt(sim_->equipment().state());
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) gear.addMaterials(c, TRIAL_MATERIALS);
    for (int c = 0; c < CLASS_COUNT; ++c)
        for (const int item : legendaryCatalog().set(opts_.lootCollection, ClassId(c)).items) {
            if (!gear.owns(item)) gear.acquire(item);
            gear.apply({EquipmentRequest::Kind::Show, ClassId(c), legendaryCatalog().items[size_t(item)].slot, item});
        }
    sim_->restoreEquipment(gear.state());
}

void Game::openLegendary() {
    partyPanel_ = false;
    legendaryMenu_.open(sim_->player().cls, sim_->equipment());
}

void Game::askForEquipment(const std::optional<EquipmentRequest>& request) {
    if (!request) return;
    const EquipmentAnswer answer = sim_->requestEquipment(*request);
    legendaryMenu_.say(equipmentAnswerText(answer));
    if (answer == EquipmentAnswer::Granted) storeSave();
}

bool Game::updateLegendary(Input& in) {
    if (menu_.open() || heroMenu_.isOpen() || evolutionMenu_.isOpen()) return false;
    const bool toggled = pressed(in, Control::Legendary);
    if (!legendaryMenu_.isOpen()) {
        if (toggled && sim_->player().alive()) openLegendary();
        return legendaryMenu_.isOpen();
    }
    if (toggled || !sim_->player().alive() || pressed(in, Control::Menu)) {
        legendaryMenu_.close();
        return true;
    }
    for (const auto& [control, key] : LEGENDARY_KEYS)
        if (pressed(in, control)) askForEquipment(legendaryMenu_.press(key, sim_->equipment()));
    readLegendaryMouse(in);
    return true;
}

void Game::readLegendaryMouse(Input& in) {
    if (window_.mouseCaptured()) return;
    const float ratio = float(window_.pixelRatio());
    evolutionMouseX_ = float(in.mouseX) * ratio, evolutionMouseY_ = float(in.mouseY) * ratio;
    if (!in.mousePressed(key::MOUSE_LEFT)) return;
    const LegendaryLayout L = legendaryLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    const auto hit = [&](const HeroBox& box) { return box.contains(evolutionMouseX_, evolutionMouseY_); };
    for (int c = 0; c < BOSS_COLLECTIONS; ++c)
        if (hit(L.collections[size_t(c)])) legendaryMenu_.selectCollection(c);
    for (int s = 0; s < GEAR_SLOTS; ++s)
        if (hit(L.pieces[size_t(s)])) legendaryMenu_.selectSlot(GearSlot(s));
    for (int c = 0; c < CLASS_COUNT; ++c)
        if (hit(L.classes[size_t(c)])) legendaryMenu_.selectClass(ClassId(c));
    for (int a = 0; a < int(L.actions.size()); ++a)
        if (hit(L.actions[size_t(a)])) askForEquipment(legendaryMenu_.choose(a, sim_->equipment()));
}

/** With the window open the right button turns the view around the hero, the wheel brings it closer. */
void Game::lookAroundHero(const Input& in, float mouseDx, float wheel) {
    constexpr float YAW_PER_PIXEL = 0.006f, METRES_PER_NOTCH = 0.5f, NEAREST = 2.2f;
    if (!window_.mouseCaptured() && in.mouseDown(key::MOUSE_RIGHT)) camYaw_ -= mouseDx * YAW_PER_PIXEL;
    camDist_ = std::clamp(camDist_ - wheel * METRES_PER_NOTCH, NEAREST, FARTHEST_PREVIEW_ZOOM);
}

/** Moves the view so that the hero stands in the space the window leaves free. */
void Game::makeRoomForLegendary() {
    if (!legendaryMenu_.isOpen()) return;
    const float w = float(window_.framebufferWidth()), h = float(window_.framebufferHeight());
    const HeroBox panel = legendaryLayout(int(w), int(h), hudScale() / 2).panel;
    const float freeMiddle = (panel.x + panel.w + w) / 2;
    const Vec3 ahead = camera_.target - camera_.eye;
    const float metresPerPixel = 2 * length(ahead) * std::tan(camera_.fovY / 2) / h;
    const Vec3 shift = normalize(cross(ahead, {0, 1, 0})) * (-(freeMiddle - w / 2) * metresPerPixel);
    camera_.eye = camera_.eye + shift, camera_.target = camera_.target + shift;
}

void Game::drawLegendaryIcon(const hud::Kit& K, const HeroBox& box, int item, bool owned) const {
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WELL, owned ? LEGENDARY : packColor(92, 84, 74), 5 * K.u, std::max(1.0f, 1.4f * K.u)});
    K.b.draw(*legendaryIcons_, double(box.x + box.w / 2), double(box.y + box.h / 2), box.w * 0.94f, box.h * 0.94f, iconUv(item), owned ? 0xffffffffu : UNOWNED_ICON);
}

void Game::drawLegendaryCollections(const hud::Kit& K, const LegendaryLayout& L) {
    const float u = K.u;
    const LegendaryCatalog& catalog = legendaryCatalog();
    const EquipmentManager& gear = sim_->equipment();
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) {
        const HeroBox& box = L.collections[size_t(c)];
        const BossCollection& collection = catalog.collections[size_t(c)];
        const bool chosen = c == legendaryMenu_.collection();
        const uint32_t colour = packed(collection.colour);
        drawCell(K, box, colour, chosen, chosen && legendaryMenu_.column() == LegendaryColumn::Collections, box.contains(evolutionMouseX_, evolutionMouseY_));
        const float x = box.x + 18 * u, w = box.w - 30 * u, middle = box.y + box.h / 2;
        K.text(collection.name, x, middle - 34 * u, K.font.fit(collection.name, K.title(18, chosen ? hud::GOLD : hud::TEXT), w, 11 * u).at(Align::Left, VAlign::Middle));
        K.text(collection.boss, x, middle - 13 * u, K.font.fit(collection.boss, K.body(13, hud::DIM), w, 9 * u).at(Align::Left, VAlign::Middle));
        const int owned = gear.ownedOf(catalog.set(c, legendaryMenu_.cls()).index);
        drawMeter(K, x, middle + 10 * u, owned, GEAR_SLOTS, colour);
        K.text(std::to_string(owned) + " / " + std::to_string(GEAR_SLOTS), box.x + box.w - 12 * u, middle + 10 * u, K.label(11, owned == GEAR_SLOTS ? hud::GOOD : hud::DIM).at(Align::Right, VAlign::Middle));
        const std::string stock = std::to_string(gear.materials(c)) + "  " + collection.materialName;
        K.diamond(x + 4 * u, middle + 32 * u, 8 * u, colour);
        K.text(stock, x + 15 * u, middle + 32 * u, K.font.fit(stock, K.body(13, gear.materials(c) > 0 ? hud::TEXT : hud::FAINT), w - 15 * u, 9 * u).at(Align::Left, VAlign::Middle));
    }
}

void Game::drawLegendaryPieces(const hud::Kit& K, const LegendaryLayout& L) {
    const float u = K.u;
    const LegendaryCatalog& catalog = legendaryCatalog();
    const EquipmentManager& gear = sim_->equipment();
    const ClassId cls = legendaryMenu_.cls();
    const EquipmentSetDefinition& set = legendaryMenu_.set();
    for (int s = 0; s < GEAR_SLOTS; ++s) {
        const HeroBox& box = L.pieces[size_t(s)];
        const ItemDefinition& item = catalog.items[size_t(set.items[size_t(s)])];
        const bool owned = gear.owns(item.index), worn = gear.shown(cls, GearSlot(s)) == item.index, chosen = GearSlot(s) == legendaryMenu_.slot();
        drawCell(K, box, owned ? LEGENDARY : hud::FAINT, chosen, chosen && legendaryMenu_.column() == LegendaryColumn::Pieces, box.contains(evolutionMouseX_, evolutionMouseY_));
        const float icon = box.h - 12 * u;
        drawLegendaryIcon(K, {box.x + 13 * u, box.y + 6 * u, icon, icon}, item.index, owned);
        const float x = box.x + icon + 24 * u, w = box.x + box.w - 12 * u - x;
        const std::string state = worn ? "ANGELEGT" : owned ? "IM BESITZ" : "FEHLT";
        const TextStyle small = K.label(10, worn ? hud::GOOD : owned ? hud::GOLD : hud::FAINT);
        K.text(gearSlotName(GearSlot(s)), x, box.y + box.h * 0.29f, K.label(10, hud::DIM).at(Align::Left, VAlign::Middle));
        K.text(state, x + w, box.y + box.h * 0.29f, TextStyle(small).at(Align::Right, VAlign::Middle));
        K.text(item.name, x, box.y + box.h * 0.67f, K.font.fit(item.name, K.body(15, owned ? LEGENDARY : hud::DIM), w, 9 * u).at(Align::Left, VAlign::Middle));
    }

    const HeroBox& box = L.sets;
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{CELL, hud::withAlpha(BRASS, 0.55f), 6 * u, std::max(1.0f, u), 1, 0.8f});
    TextColumn text{K, box.x + 14 * u, box.y + 13 * u, box.w - 28 * u, box.y + box.h - 8 * u};
    const int worn = gear.shownOf(legendaryMenu_.collection(), cls);
    K.text(set.name, text.x, text.y, K.font.fit(set.name, K.title(18, hud::GOLD), text.w, 11 * u));
    text.gap(25);
    text.line(set.lore, hud::DIM, 13);
    text.gap(6);
    text.heading(std::to_string(worn) + " VON " + std::to_string(SET_PIECES) + " TEILEN ANGELEGT", worn > 0 ? hud::GOOD : hud::DIM);
    drawMeter(K, text.x, text.y + 4 * u, worn, SET_PIECES, hud::GOOD);
    text.gap(24);
    text.heading(worn == SET_PIECES ? "VOLLE MONTUR  AKTIV" : "VOLLE MONTUR", worn == SET_PIECES ? hud::GOOD : hud::DIM);
    text.line(set.visual, worn == SET_PIECES ? hud::TEXT : hud::FAINT, 14);
}

void Game::drawLegendaryDetails(const hud::Kit& K, const LegendaryLayout& L) {
    const float u = K.u;
    const EquipmentManager& gear = sim_->equipment();
    const ItemDefinition& item = legendaryMenu_.item();
    const HeroBox& box = L.details;
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{CELL, hud::withAlpha(BRASS, 0.7f), 6 * u, std::max(1.0f, u), 1, 0.8f});
    drawLegendaryIcon(K, L.icon, item.index, true);

    TextColumn head{K, L.icon.x + L.icon.w + 14 * u, L.icon.y, box.x + box.w - 14 * u - L.icon.x - L.icon.w - 14 * u, L.icon.y + L.icon.h};
    const std::string name = item.offhand.empty() ? item.name : item.name + " und " + item.offhand;
    head.y += K.font.drawWrapped(K.b, name, head.x, head.y, head.w, K.title(name.size() > 24 ? 18 : 22, LEGENDARY)) + 7 * u;
    head.line("Legendaeres Aussehen", hud::TEXT, 13);
    head.y -= 5 * u;
    head.line(std::string(gearSlotName(item.slot)) + ", " + classDef(item.cls).name, hud::DIM, 13);

    const std::vector<LegendaryAction> actions = legendaryMenu_.actions(gear);
    TextColumn text{K, box.x + 16 * u, L.icon.y + L.icon.h + 14 * u, box.w - 32 * u, L.actions.front().y - 30 * u};
    text.heading("HERKUNFT");
    text.line(item.source, hud::DIM, 14);
    text.line(item.description, hud::DIM, 14);
    text.line(item.lore, hud::FAINT, 14);

    const std::string& notice = legendaryMenu_.notice();
    if (!notice.empty()) K.text(notice, text.x, L.actions.front().y - 16 * u, K.font.fit(notice, K.body(14, legendaryMenu_.confirming() ? hud::GOLD : hud::TEXT), text.w, 9 * u).at(Align::Left, VAlign::Middle));
    for (size_t a = 0; a < std::min(actions.size(), L.actions.size()); ++a) {
        const HeroBox& b = L.actions[a];
        const LegendaryAction& action = actions[a];
        const bool focused = legendaryMenu_.column() == LegendaryColumn::Actions && int(a) == std::min(legendaryMenu_.actionCursor(), int(actions.size()) - 1);
        const bool asking = focused && legendaryMenu_.confirming(), hovered = b.contains(evolutionMouseX_, evolutionMouseY_);
        if (focused) K.glow(b.x, b.y, b.w, b.h, hud::withAlpha(hud::GOLD, 0.4f), 8 * u);
        const uint32_t fill = !action.usable() ? packColor(34, 31, 29, 230) : asking ? packColor(138, 92, 30, 250) : hovered || focused ? packColor(112, 80, 38, 245) : packColor(80, 57, 30, 240);
        K.b.shape(b.x, b.y, b.w, b.h, ShapeStyle{fill, focused ? hud::GOLD : action.usable() ? BRASS_LIGHT : packColor(84, 76, 66), 6 * u, 1.4f * u, 1, 0.65f});
        const std::string label = asking ? "Wirklich? " + action.label : action.label;
        const TextStyle labelStyle = K.label(13, action.usable() ? hud::TEXT : hud::FAINT), detailStyle = K.body(13, action.usable() ? hud::GOLD : hud::FAINT);
        const float labelW = K.measure(label, labelStyle), room = b.w - labelW - 40 * u;
        K.text(label, b.x + 13 * u, b.y + b.h / 2, TextStyle(labelStyle).at(Align::Left, VAlign::Middle));
        if (room > 40 * u) K.text(action.detail, b.x + b.w - 13 * u, b.y + b.h / 2, K.font.fit(action.detail, detailStyle, room, 8 * u).at(Align::Right, VAlign::Middle));
    }
}

void Game::drawLegendary(int w, int h) {
    ensureLegendaryIcons();
    const hud::Kit K = hudKit();
    const float u = K.u;
    const LegendaryLayout L = legendaryLayout(w, h, u);
    drawWindow(K, L.panel);
    const float left = L.collections[0].x;
    K.text("LEGENDAERES AUSSEHEN", left, L.panel.y + 24 * u, K.label(12, hud::GOLD_DEEP));
    K.text("Beute der Weltbosse", left, L.panel.y + 41 * u, K.title(26));
    for (int c = 0; c < CLASS_COUNT; ++c) {
        const HeroBox& b = L.classes[size_t(c)];
        const bool chosen = ClassId(c) == legendaryMenu_.cls(), own = ClassId(c) == wardrobeOf(sim_->player().cls);
        K.b.shape(b.x, b.y, b.w, b.h, ShapeStyle{chosen ? CELL_CHOSEN : b.contains(evolutionMouseX_, evolutionMouseY_) ? CELL_HOVER : CELL, chosen ? hud::GOLD : hud::withAlpha(BRASS, 0.6f), 5 * u, 1.3f * u, 1, 0.75f});
        K.text(classDef(ClassId(c)).name, b.x + b.w / 2, b.y + b.h / 2, K.label(12, chosen ? hud::GOLD : own ? hud::TEXT : hud::DIM).at(Align::Center, VAlign::Middle));
    }
    drawLegendaryCollections(K, L);
    drawLegendaryPieces(K, L);
    drawLegendaryDetails(K, L);
}

}  // namespace game
