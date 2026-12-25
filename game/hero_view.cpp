#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

#include "game/content/civil_defs.hpp"
#include "game/content/relic_looks.hpp"
#include "game/game.hpp"
#include "game/ui/control_input.hpp"

namespace game {
using namespace mm;

namespace {
constexpr const char* EMPTY_ITEM_LABEL = "Leer";
constexpr float FULL_SLOT_HEIGHT = 62, STAT_NOTE_HEIGHT = 20;
constexpr int STAT_ROWS = 5;

void takeOffHeadwear(Appearance& look) {
    look.equipment[EQ_HEAD] = ITEM_NONE;
    look.pieceColours[EQ_HEAD].fill(0);
    look.relics[EQ_HEAD] = 0;
}

constexpr std::array<std::pair<Control, HeroKey>, 6> HERO_KEYS{{{Control::MenuUp, HeroKey::Up},
                                                                {Control::MenuDown, HeroKey::Down},
                                                                {Control::MenuLeft, HeroKey::Left},
                                                                {Control::MenuRight, HeroKey::Right},
                                                                {Control::MenuConfirm, HeroKey::Confirm},
                                                                {Control::HeroClear, HeroKey::Clear}}};

std::string itemLabel(int item) { return item == ITEM_NONE ? std::string(EMPTY_ITEM_LABEL) : std::string(itemInfo(item).name); }

std::string signedStat(float value) {
    char text[24];
    std::snprintf(text, sizeof text, "%+d", int(std::lround(value)));
    return text;
}

std::string percentStat(float multiplier) {
    char text[24];
    std::snprintf(text, sizeof text, "%+d %%", int(std::lround((multiplier - 1) * 100)));
    return text;
}

void drawRowBackground(const hud::Kit& K, const HeroBox& box, bool selected, bool hovered) {
    const float u = K.u;
    if (selected) K.glow(box.x, box.y, box.w, box.h, hud::withAlpha(hud::GOLD, 0.22f), 12 * u, 6);
    const uint32_t fill = selected ? packColor(84, 62, 32, 240) : hovered ? packColor(48, 44, 38, 225) : packColor(30, 31, 36, 210);
    const uint32_t edge = selected ? hud::GOLD_DEEP : packColor(255, 255, 255, 22);
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{fill, edge, 6 * u, std::max(1.0f, u), 1, selected ? 0.55f : 0.8f});
    if (selected) K.b.shape(box.x + 1 * u, box.y + 5 * u, 3 * u, box.h - 10 * u, ShapeStyle{hud::GOLD, 0, 1.5f * u});
}

void drawSlots(const hud::Kit& K, const HeroLayout& L, const HeroMenu& menu, const ArmourSet& worn) {
    const float u = K.u;
    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s) {
        const HeroBox& box = L.slots[size_t(s)];
        const bool selected = s == menu.slot();
        drawRowBackground(K, box, selected, s == menu.hoveredSlot());
        const float textScale = std::min(1.0f, box.h / (FULL_SLOT_HEIGHT * u));
        const float textX = box.x + 14 * u, textW = box.w - 24 * u;
        K.text(equipSlotName(EquipSlot(s)), textX, box.y + box.h * 0.3f, K.label(11 * textScale, selected ? hud::GOLD : hud::DIM).at(Align::Left, VAlign::Middle));
        const std::string item = itemLabel(worn[size_t(s)]);
        const TextStyle itemStyle = K.body(15 * textScale, worn[size_t(s)] == ITEM_NONE ? hud::FAINT : hud::TEXT);
        K.text(item, textX, box.y + box.h * 0.68f, K.font.fit(item, itemStyle, textW, 9 * u).at(Align::Left, VAlign::Middle));
    }
}

void drawStats(const hud::Kit& K, const HeroBox& box, const ItemStats& stats) {
    const float u = K.u;
    const std::array<std::pair<const char*, std::string>, 9> rows{{{"RUESTUNG", std::to_string(stats.armor)},
                                                                   {"LEBEN", signedStat(stats.maxHp)},
                                                                   {"AUSDAUER", signedStat(stats.maxStamina)},
                                                                   {"DRUCK", signedStat(float(stats.capacity))},
                                                                   {"KRITISCH", signedStat(stats.crit * 100) + " %"},
                                                                   {"SCHADEN", percentStat(stats.damage)},
                                                                   {"ANGRIFF", percentStat(stats.attackSpeed)},
                                                                   {"TEMPO", percentStat(stats.moveSpeed)},
                                                                   {"REGEN", percentStat(stats.staminaRegen)}}};
    const float noteH = STAT_NOTE_HEIGHT * u, rowH = std::max(0.0f, box.h - noteH) / float(STAT_ROWS), columnGap = 14 * u;
    const float columnW = (box.w - columnGap) / 2;
    for (size_t i = 0; i < rows.size(); ++i) {
        const int column = int(i) / STAT_ROWS, row = int(i) % STAT_ROWS;
        const float x = box.x + float(column) * (columnW + columnGap), y = box.y + (float(row) + 0.5f) * rowH;
        K.text(rows[i].first, x, y, K.label(10, hud::DIM).at(Align::Left, VAlign::Middle));
        K.text(rows[i].second, x + columnW, y, K.body(13, hud::TEXT).at(Align::Right, VAlign::Middle));
    }
    K.text("Kleidung: Werte bringt legendaere Ausruestung (I)", box.x, box.y + box.h - noteH / 2, K.body(11, hud::FAINT).at(Align::Left, VAlign::Middle));
}

void drawScrollbar(const hud::Kit& K, const HeroLayout& L, int itemCount, int scroll) {
    if (itemCount <= L.visibleRows) return;
    const float u = K.u, trackX = L.list.x + L.list.w - L.scrollbarW + 3 * u, trackW = L.scrollbarW - 3 * u;
    const float trackH = float(L.visibleRows) * L.itemRowH;
    const float thumbH = trackH * float(L.visibleRows) / float(itemCount);
    const float thumbY = L.list.y + (trackH - thumbH) * float(scroll) / float(itemCount - L.visibleRows);
    K.b.shape(trackX, L.list.y, trackW, trackH, ShapeStyle{packColor(255, 255, 255, 18), 0, trackW / 2});
    K.b.shape(trackX, thumbY, trackW, thumbH, ShapeStyle{hud::GOLD_DEEP, 0, trackW / 2});
}

void drawItems(const hud::Kit& K, const HeroLayout& L, const HeroMenu& menu, const ArmourSet& worn) {
    const float u = K.u;
    const std::vector<int>& items = menu.items();
    const int equipped = worn[size_t(menu.slot())];
    const int lastRow = std::min(L.visibleRows, int(items.size()) - menu.scroll());
    for (int row = 0; row < lastRow; ++row) {
        const int index = menu.scroll() + row;
        const int item = items[size_t(index)];
        HeroBox box = L.itemRow(row);
        box.h -= 3 * u;
        const bool cursor = menu.column() == HeroColumn::Items && index == menu.itemCursor();
        const bool isWorn = item == equipped;
        drawRowBackground(K, box, cursor, false);
        const std::string name = itemLabel(item);
        const float centerY = box.y + box.h / 2, nameX = box.x + 12 * u;
        const float tagW = isWorn ? 26 * u : 0;
        const float nameW = (box.w - 24 * u - tagW) * (item == ITEM_NONE ? 1.0f : 0.56f);
        const TextStyle nameStyle = K.label(13, isWorn || cursor ? hud::GOLD : hud::TEXT);
        K.text(name, nameX, centerY, K.font.fit(name, nameStyle, nameW, 8 * u).at(Align::Left, VAlign::Middle));
        if (isWorn) K.text("AN", box.x + box.w - 10 * u, centerY, K.label(11, hud::GOOD).at(Align::Right, VAlign::Middle));
        if (item == ITEM_NONE) continue;
        const std::string effect = itemEffect(itemInfo(item));
        if (effect.empty()) continue;
        const float effectRight = box.x + box.w - 10 * u - tagW;
        const float effectW = box.w - 24 * u - tagW - nameW - 8 * u;
        K.text(effect, effectRight, centerY, K.font.fit(effect, K.body(11, hud::DIM), effectW, 7 * u).at(Align::Right, VAlign::Middle));
    }
    drawScrollbar(K, L, int(items.size()), menu.scroll());
}

const char* footerHint(HeroColumn column) {
    switch (column) {
        case HeroColumn::Slots: return "";
        case HeroColumn::Items: return "Pfeil rechts: Farben";
        case HeroColumn::Colours: return "Eingabe: waehlen";
    }
    return "";
}

uint32_t paletteColour32(ColourSlot slot, Species species, int index) {
    const mm::Vec3 c = paletteColour(slot, species, index);
    return packColor(uint8_t(std::lround(std::clamp(c.x, 0.0f, 1.0f) * 255)), uint8_t(std::lround(std::clamp(c.y, 0.0f, 1.0f) * 255)),
                     uint8_t(std::lround(std::clamp(c.z, 0.0f, 1.0f) * 255)), 255);
}

std::string swatchName(int value) { return value == 0 ? std::string("Standard") : "Farbe " + std::to_string(value); }

void drawSwatch(const hud::Kit& K, const HeroBox& box, uint32_t colour, bool standard, bool current, bool cursor, bool hovered) {
    const float u = K.u;
    if (cursor) K.glow(box.x, box.y, box.w, box.h, hud::withAlpha(hud::GOLD, 0.35f), 10 * u, 5);
    const uint32_t edge = cursor ? hud::GOLD : hovered ? hud::TEXT : packColor(255, 255, 255, 45);
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{colour, edge, 6 * u, (cursor ? 2.5f : 1.0f) * u, 1, 0.9f});
    if (standard) K.b.shape(box.x + box.w * 0.3f, box.y + box.h * 0.3f, box.w * 0.4f, box.h * 0.4f, ShapeStyle{0, packColor(255, 255, 255, 190), box.w * 0.2f, 1.5f * u});
    if (current) K.b.shape(box.x + box.w * 0.36f, box.y + box.h * 0.36f, box.w * 0.28f, box.h * 0.28f, ShapeStyle{hud::GOOD, packColor(0, 0, 0, 160), box.w * 0.14f, 1 * u});
}

void drawColours(const hud::Kit& K, const HeroLayout& L, const HeroMenu& menu, const Appearance& look) {
    const float u = K.u;
    const int item = look.equipment[size_t(menu.slot())];
    if (item == ITEM_NONE) {
        K.text("Nichts angelegt - keine Farben", L.list.x + 8 * u, L.list.y + 20 * u, K.body(13, hud::FAINT).at(Align::Left, VAlign::Middle));
        return;
    }
    const HeroColourLayout C = heroColourLayout(L, u, item, look.species);
    for (int channel = 0; channel < PIECE_COLOURS; ++channel) {
        const ColourSlot slot = pieceChannelColourSlot(item, channel);
        const int value = look.pieceColours[size_t(menu.slot())][size_t(channel)];
        const bool selected = channel == menu.channel();
        const HeroBox block = C.block(channel);
        const float headerY = block.y + C.headerH / 2;
        K.text(colourSlotName(slot, look.species), block.x + 2 * u, headerY, K.label(12, selected ? hud::GOLD : hud::DIM).at(Align::Left, VAlign::Middle));
        K.text(swatchName(value), block.x + block.w - 2 * u, headerY, K.body(12, selected ? hud::TEXT : hud::FAINT).at(Align::Right, VAlign::Middle));
        for (int index = 0; index < pieceSwatchCount(item, channel, look.species); ++index) {
            const uint32_t colour = paletteColour32(slot, look.species, index == 0 ? look.colours[slot] : index - 1);
            const bool cursor = selected && index == menu.swatch();
            const bool hovered = channel == menu.hoveredChannel() && index == menu.hoveredSwatch();
            drawSwatch(K, C.swatch(channel, index), colour, index == 0, index == value, cursor, hovered);
        }
    }
}

using FooterHints = std::array<std::pair<const char*, const char*>, 3>;
constexpr FooterHints EQUIPMENT_HINTS{{{"RMB", "DREHEN"}, {"X", "LEEREN"}, {"C", "ZU"}}};
constexpr FooterHints APPEARANCE_HINTS{{{"Q/E", "DREHEN"}, {"R/F", "ZOOM"}, {"C", "ZU"}}};

void drawTabs(const hud::Kit& K, const HeroLayout& L, bool appearance) {
    constexpr std::array<const char*, 2> NAMES{"AUSRUESTUNG", "AUSSEHEN"};
    for (size_t tab = 0; tab < NAMES.size(); ++tab) {
        const HeroBox& box = L.tabs[tab];
        const bool active = (tab == 1) == appearance;
        drawRowBackground(K, box, active, false);
        K.text(NAMES[tab], box.x + box.w / 2, box.y + box.h / 2, K.label(12, active ? hud::GOLD : hud::DIM).at(Align::Center, VAlign::Middle));
    }
}

void drawFooter(const hud::Kit& K, const HeroBox& box, bool building, bool failed, const char* note, const FooterHints& hints) {
    const float u = K.u, keyH = 18 * u, centerY = box.y + box.h / 2 + 4 * u;
    if (building) K.text("wird angelegt...", box.x, centerY, K.body(14, hud::GOLD).at(Align::Left, VAlign::Middle));
    else if (failed) K.text("Anlegen fehlgeschlagen", box.x, centerY, K.body(14, hud::HOSTILE).at(Align::Left, VAlign::Middle));
    else K.text(note, box.x, centerY, K.body(12, hud::DIM).at(Align::Left, VAlign::Middle));
    const TextStyle action = K.label(10, hud::DIM);
    float right = box.x + box.w;
    for (auto it = hints.rbegin(); it != hints.rend(); ++it) {
        const float actionW = K.measure(it->second, action), capW = K.keycapWidth(it->first, keyH);
        K.text(it->second, right, centerY, TextStyle(action).at(Align::Right, VAlign::Middle));
        K.keycap(it->first, right - actionW - 5 * u - capW, centerY - keyH / 2, keyH);
        right -= actionW + capW + 19 * u;
    }
}
}  // namespace

void Game::reserveHeroBanks() {
    const HeroBankSize size = heroBankSize(opts_.characterLod);
    for (MeshRegion& bank : heroBanks_) bank = meshes_->reserve(size.vertices, size.indices);
    heroBuilder_ = std::make_unique<HeroModelBuilder>(jobs_, heroModelSource(opts_.characterLod));
}

void Game::openHeroMenu() {
    const int look = playerLook();
    partyPanel_ = false;
    heroMenu_.setVisibleRows(heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2).visibleRows);
    heroMenu_.open(heroLoadouts_.armour(look), heroLoadouts_.species(look), sim_->player().cls);
}

void Game::openHeroColours() {
    const int look = playerLook();
    for (const HeroKey key : {HeroKey::Right, HeroKey::Right}) heroMenu_.press(key, heroLoadouts_.armour(look), heroLoadouts_.pieceColours(look));
}

bool Game::updateHeroMenu(Input& in) {
    if (menu_.open() || evolutionMenu_.isOpen() || legendaryMenu_.isOpen()) return false;
    const bool toggled = pressed(in, Control::HeroMenu);
    if (!heroMenu_.isOpen()) {
        if (toggled) openHeroMenu();
        return toggled;
    }
    if (toggled || pressed(in, Control::Menu)) {
        closeHeroMenu();
        return true;
    }
    if (pressed(in, Control::HeroPage)) setHeroPage(!lookMenu_.isOpen());
    if (clickHeroTab(in)) return true;
    heroMenu_.setVisibleRows(heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2).visibleRows);
    readHeroKeys(in);
    if (lookMenu_.isOpen()) readLookMouse(in);
    else readHeroMouse(in);
    return true;
}

void Game::readHeroKeys(Input& in) {
    for (const auto& [control, heroKey] : HERO_KEYS) {
        if (!pressed(in, control)) continue;
        const int look = playerLook();
        if (lookMenu_.isOpen()) pressLookKey(heroKey);
        else applyHeroEquip(heroMenu_.press(heroKey, heroLoadouts_.armour(look), heroLoadouts_.pieceColours(look)));
    }
}

void Game::readHeroMouse(Input& in) {
    if (window_.mouseCaptured()) return;
    const float ratio = float(window_.pixelRatio());
    const float mx = float(in.mouseX) * ratio, my = float(in.mouseY) * ratio;
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    const bool inColours = heroMenu_.column() == HeroColumn::Colours;
    int overSlot = -1, overItem = -1, overChannel = -1, overSwatch = -1;
    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s)
        if (L.slots[size_t(s)].contains(mx, my)) overSlot = s;
    const int shownItems = inColours ? 0 : std::min(L.visibleRows, int(heroMenu_.items().size()) - heroMenu_.scroll());
    for (int row = 0; row < shownItems; ++row)
        if (L.itemRow(row).contains(mx, my)) overItem = heroMenu_.scroll() + row;
    if (inColours) {
        const int item = heroLoadouts_.armour(playerLook())[size_t(heroMenu_.slot())];
        findSwatch(heroColourLayout(L, hudScale() / 2, item, heroMenu_.species()), item, heroMenu_.species(), mx, my, overChannel, overSwatch);
    }
    if (mx != menuMouseX_ || my != menuMouseY_) {
        heroMenu_.hoverSlot(overSlot);
        heroMenu_.hoverSwatch(overChannel, overSwatch);
        if (overItem >= 0) heroMenu_.hoverItem(overItem);
    }
    menuMouseX_ = mx, menuMouseY_ = my;
    if (!in.mousePressed(key::MOUSE_LEFT)) return;
    const ArmourSet& worn = heroLoadouts_.armour(playerLook());
    if (overSlot >= 0) heroMenu_.clickSlot(overSlot, worn);
    if (overItem >= 0) applyHeroEquip(heroMenu_.clickItem(overItem, worn));
    if (overSwatch >= 0) applyHeroEquip(heroMenu_.clickSwatch(overChannel, overSwatch, worn));
}

void Game::updateHeroCamera(Input& in, double mouseDx, double mouseDy, float dt) {
    if (lookMenu_.isOpen()) return updatePreviewView(in, mouseDx, mouseDy, dt);
    updateMouseLook(in, mouseDx, mouseDy);
    const double wheel = in.consumeWheel();
    if (wheel == 0) return;
    const float ratio = float(window_.pixelRatio());
    const HeroLayout L = heroMenuLayout(window_.framebufferWidth(), window_.framebufferHeight(), hudScale() / 2);
    if (L.panel.contains(float(in.mouseX) * ratio, float(in.mouseY) * ratio)) {
        heroMenu_.wheel(int(std::lround(wheel)));
        return;
    }
    camDist_ = std::clamp(camDist_ - float(wheel) * 0.5f, showcase_ >= 0 ? 0.4f : 2.2f, camDistMax_);
}

void Game::applyHeroEquip(const HeroEquip& change) {
    const int look = playerLook();
    if (change.setColour && heroLoadouts_.putColour(look, change.slot, change.channel, change.value)) refreshHeroColours(look);
    if (change.apply && heroLoadouts_.put(look, change.slot, change.item)) refreshHeroModel(look);
}

Appearance Game::heroLook(int look) const {
    Appearance shown = heroLoadouts_.appearance(look);
    const ClassId cls = sim_->player().cls;
    const EquipmentState& state = sim_->equipment().state();
    for (int s = 0; s < GEAR_SLOTS; ++s) {
        const int appearance = CosmeticAppearanceManager::shown(state, cls, GearSlot(s));
        if (appearance == WARDROBE_LOOK) continue;
        const int relic = legendaryCatalog().appearances[size_t(appearance)].collection * RELIC_CLASSES + int(cls);
        wearRelic(shown, equipSlotOf(GearSlot(s)), relic, CosmeticAppearanceManager::embellishment(state, cls, GearSlot(s)));
    }
    if (lookMenu_.isOpen() && !headwearShown_) takeOffHeadwear(shown);
    return shown;
}

void Game::followRelics() {
    const std::array<uint8_t, EQ_COUNT> relics = heroLook(playerLook()).relics;
    if (relics == heroRelics_) return;
    heroRelics_ = relics;
    refreshHeroModel(playerLook());
}

void Game::refreshHeroColours(int look) {
    const Appearance shown = heroLook(look);
    if (!needsOwnModel(look)) {
        heroRecolourLook_ = shown == classDefault(look) ? -1 : look;
        heroRecoloured_ = slotMaterials(shown);
        return;
    }
    if (!heroModelLive_) return;
    heroMaterials_ = slotMaterials(shown);
}

void Game::refreshHeroModel(int look) {
    heroModelFailed_ = false;
    if (useCustomPbrCharacters_) {
        heroModelLive_ = needsOwnModel(look);
        refreshHeroColours(look);
        renderer_->invalidateShadows();
        return;
    }
    if (!needsOwnModel(look)) {
        if (heroBuilder_) heroBuilder_->cancel();
        heroRequested_.reset();
        heroModelLive_ = false;
        refreshHeroColours(look);
        return;
    }
    heroRecolourLook_ = -1;
    if (!heroBuilder_) return;
    const Appearance shown = heroLook(look);
    const Appearance shape = meshShape(shown);
    const bool alreadyAsked = heroRequested_ && *heroRequested_ == shape && heroRequestedLook_ == look &&
                              (heroBuilder_->buildsLatest() || (heroModelLive_ && heroModelLook_ == look));
    if (alreadyAsked) {
        refreshHeroColours(look);
        return;
    }
    heroRequested_ = shape;
    heroRequestedLook_ = look;
    heroBuilder_->request(look, shown);
}

void Game::installFinishedHeroModel() {
    if (!heroBuilder_) return;
    if (const std::unique_ptr<HeroBuild> build = heroBuilder_->poll()) installHeroBuild(*build);
}

void Game::installHeroBuild(const HeroBuild& build) {
    const size_t target = 1 - heroBank_;
    const MeshRegion& region = heroBanks_[target];
    const PackedHeroModel& packed = build.model;
    if (!build.ok) {
        heroModelFailed_ = true;
        return;
    }
    if (!meshes_->rewrite(region, packed.vertices, packed.skin, packed.indices)) {
        heroModelFailed_ = true;
        std::fprintf(stderr, "Held: Modell passt nicht in den Speicherbereich (%zu Vertices, %zu Indizes)\n", packed.vertices.size(), packed.indices.size());
        return;
    }
    Model model;
    for (size_t lod = 0; lod < packed.slots.size(); ++lod)
        for (size_t slot = 0; slot < packed.slots[lod].size(); ++slot) model.slots[lod][slot] = placedInRegion(packed.slots[lod][slot], region);
    const CharacterModel& source = packed.skeletonAndParts;
    for (size_t part = 0; part < source.rigid.size(); ++part) {
        std::array<MeshHandle, CharacterModel::LODS> lods{};
        for (size_t lod = 0; lod < lods.size(); ++lod) lods[lod] = placedInRegion(packed.parts[part][lod], region);
        addRigidPart(model, build.appearance, source.rigid[part], lods);
    }
    model.vents = source.vents;
    model.skel = source.skel;
    model.inverseBind = source.inverseBind;
    model.face = source.face;
    heroModel_ = std::move(model);
    heroMaterials_ = slotMaterials(heroLook(build.look));
    heroHeight_ = build.appearance.heightScale();
    heroSpecies_ = build.appearance.species;
    heroBank_ = target;
    heroModelLook_ = build.look;
    heroModelLive_ = true;
    renderer_->invalidateShadows();
}

bool Game::wearArmourNow(const std::vector<ArmourChoice>& choices) {
    const int look = playerLook();
    for (const ArmourChoice& choice : choices) {
        if (!heroLoadouts_.put(look, choice.slot, choice.item)) {
            std::fprintf(stderr, "Item %d passt nicht in Platz %s\n", choice.item, equipSlotName(choice.slot));
            return false;
        }
        if (choice.channel < 0 || heroLoadouts_.putColour(look, choice.slot, choice.channel, choice.value)) continue;
        std::fprintf(stderr, "Farbe %d passt nicht in Kanal %d von %s\n", choice.value, choice.channel, equipSlotName(choice.slot));
        return false;
    }
    refreshHeroModel(look);
    if (useCustomPbrCharacters_) return true;
    if (heroBuilder_)
        if (const std::unique_ptr<HeroBuild> build = heroBuilder_->finish()) installHeroBuild(*build);
    return !heroModelFailed_;
}

void Game::drawHeroMenu(int w, int h) {
    const hud::Kit K = hudKit();
    const HeroLayout L = heroMenuLayout(w, h, K.u);
    const int look = playerLook();
    const ArmourSet& worn = heroLoadouts_.armour(look);
    const float centerX = L.panel.x + L.panel.w / 2;
    K.panel(L.panel.x, L.panel.y, L.panel.w, L.panel.h, hud::GOLD);
    K.text("HELD", centerX, L.titleY, K.title(30, hud::GOLD).at(Align::Center, VAlign::Middle));
    K.ornament(centerX, L.ornamentY, L.panel.w - 44 * K.u, hud::withAlpha(hud::GOLD_DEEP, 0.9f));
    drawTabs(K, L, lookMenu_.isOpen());
    const bool building = heroBuilder_ && heroBuilder_->buildsLatest();
    if (lookMenu_.isOpen()) {
        drawLookPage(K, L);
        drawFooter(K, L.footer, building, heroModelFailed_, "Ziehen: drehen - Rad: Zoom", APPEARANCE_HINTS);
        return;
    }
    drawSlots(K, L, heroMenu_, worn);
    drawStats(K, L.stats, equipmentStats(heroLoadouts_.appearance(look)));
    if (heroMenu_.column() == HeroColumn::Colours) drawColours(K, L, heroMenu_, heroLoadouts_.appearance(look));
    else drawItems(K, L, heroMenu_, worn);
    drawFooter(K, L.footer, building, heroModelFailed_, footerHint(heroMenu_.column()), EQUIPMENT_HINTS);
}

void Game::drawLookPage(const hud::Kit& K, const HeroLayout& L) {
    const float u = K.u;
    const CivilCatalog& catalog = civilCatalog();
    const LookSubject subject = lookSubject();
    const Species species = subject.look.species;
    const std::vector<LookField> fields = lookFields(species, subject.sex);
    lookMenu_.keepFieldInRange(fields);
    const LookLayout page = lookLayout(L, u, int(fields.size()));
    for (size_t i = 0; i < fields.size(); ++i) {
        const LookField field = fields[i];
        const HeroBox& box = page.fields[i];
        const bool selected = int(i) == lookMenu_.field();
        drawRowBackground(K, box, selected, false);
        const float textX = box.x + 14 * u, textW = box.w - 24 * u;
        K.text(lookFieldName(field, species), textX, box.y + box.h * 0.3f, K.label(10, selected ? hud::GOLD : hud::DIM).at(Align::Left, VAlign::Middle));
        const std::string value = lookOptionName(field, lookSelection(field, subject, catalog), subject, catalog);
        K.text(value, textX, box.y + box.h * 0.7f, K.font.fit(value, K.body(14, hud::TEXT), textW, 9 * u).at(Align::Left, VAlign::Middle));
        const auto slot = lookColourSlot(field);
        if (!slot) continue;
        const float chip = box.h * 0.5f;
        const uint32_t colour = paletteColour32(*slot, species, lookSwatchColour(field, lookSelection(field, subject, catalog), subject.look));
        drawSwatch(K, {box.x + box.w - chip - 10 * u, box.y + (box.h - chip) / 2, chip, chip}, colour, false, false, false, false);
    }
    const LookField field = lookMenu_.current(fields);
    const int selected = lookSelection(field, subject, catalog);
    const int options = lookOptionCount(field, subject, catalog);
    const bool active = lookMenu_.inOptions();
    if (const auto slot = lookColourSlot(field)) {
        for (int option = 0; option < options; ++option) {
            const uint32_t colour = paletteColour32(*slot, species, lookSwatchColour(field, option, subject.look));
            const bool standard = field == LookField::BeardColour && option == 0;
            drawSwatch(K, page.swatch(option), colour, standard, option == selected, active && option == selected, false);
        }
        return;
    }
    for (int option = 0; option < options; ++option) {
        HeroBox box = page.optionRow(option);
        box.h -= 3 * u;
        const bool worn = option == selected;
        drawRowBackground(K, box, active && worn, false);
        const std::string name = lookOptionName(field, option, subject, catalog);
        K.text(name, box.x + 12 * u, box.y + box.h / 2,
               K.font.fit(name, K.label(13, worn ? hud::GOLD : hud::TEXT), box.w - 60 * u, 8 * u).at(Align::Left, VAlign::Middle));
        if (worn) K.text("AN", box.x + box.w - 10 * u, box.y + box.h / 2, K.label(11, hud::GOOD).at(Align::Right, VAlign::Middle));
    }
}

}  // namespace game
