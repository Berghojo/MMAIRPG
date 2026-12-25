#include "game/content/class_sets.hpp"

#include "game/content/garment_asset.hpp"
#include "game/content/items.hpp"

namespace game {

namespace {

constexpr int SET_CLASSES = 4;
constexpr int SET_PIECES = 4;
constexpr int ITEMS_PER_SET = SET_CLASSES * SET_PIECES;
constexpr int FIRST_SET_ITEM = IT_MARKSMAN_COAT;

enum SetClass { MARKSMAN, BULWARK, MEDIC, SHADE };

struct SetColours {
    uint8_t cloth, cloth2, leather, metal, trim, glow;
};

constexpr uint8_t CREAM = 14, NIGHT_BLACK = 20, SAND = 21, MUSTARD = 22, PURPLE = 23, NAVY = 24, TEAL = 25;
constexpr uint8_t SOOT_LEATHER = 1, WORK_LEATHER = 2, NIGHT_LEATHER = 9;
constexpr uint8_t AGED_COPPER = 7, IVORY_PLATE = 8, NIGHT_STEEL = 9, PATINA = 10;
constexpr uint8_t WARM_BRASS = 0, AGED_BRASS = 4, SILVER = 7;
constexpr uint8_t BLUE_GLOW = 3, TEAL_GLOW = 6;
constexpr uint8_t RUST_RED = 17, INDIGO_LACQUER = 12, PLUM_LEATHER = 10;

constexpr SetColours COLOURS[int(ClassSet::Count)][SET_CLASSES] = {
    {},
    {{SAND, MUSTARD, WORK_LEATHER, AGED_COPPER, AGED_BRASS, TEAL_GLOW},
     {SAND, MUSTARD, WORK_LEATHER, AGED_COPPER, AGED_BRASS, TEAL_GLOW},
     {SAND, MUSTARD, WORK_LEATHER, AGED_COPPER, AGED_BRASS, TEAL_GLOW},
     {SAND, MUSTARD, WORK_LEATHER, AGED_COPPER, AGED_BRASS, TEAL_GLOW}},
    {{CREAM, PURPLE, SOOT_LEATHER, IVORY_PLATE, WARM_BRASS, BLUE_GLOW},
     {CREAM, PURPLE, SOOT_LEATHER, IVORY_PLATE, WARM_BRASS, BLUE_GLOW},
     {CREAM, PURPLE, SOOT_LEATHER, IVORY_PLATE, WARM_BRASS, BLUE_GLOW},
     {CREAM, PURPLE, SOOT_LEATHER, IVORY_PLATE, WARM_BRASS, BLUE_GLOW}},
    {{NIGHT_BLACK, TEAL, NIGHT_LEATHER, NIGHT_STEEL, SILVER, TEAL_GLOW},
     {NAVY, TEAL, NIGHT_LEATHER, NIGHT_STEEL, SILVER, TEAL_GLOW},
     {NAVY, TEAL, NIGHT_LEATHER, NIGHT_STEEL, SILVER, TEAL_GLOW},
     {NAVY, TEAL, NIGHT_LEATHER, NIGHT_STEEL, SILVER, TEAL_GLOW}}};

constexpr SetColours SICKLE_COLOURS{RUST_RED, CREAM, PLUM_LEATHER, INDIGO_LACQUER, WARM_BRASS, TEAL_GLOW};

constexpr uint8_t HEADGEAR[int(ClassSet::Count)][SET_CLASSES] = {{IT_GUNNER_HAT, ITEM_NONE, IT_GOGGLES, ITEM_NONE},
                                                                  {IT_FLAT_CAP, IT_GOGGLES, IT_GOGGLES, IT_HOOD},
                                                                  {IT_GUNNER_HAT, IT_VALKYRIE_CIRCLET, IT_GOGGLES, IT_ASSASSIN_HOOD},
                                                                  {IT_TOP_HAT, IT_DOME_HELM, IT_HOOD, IT_ASSASSIN_HOOD}};

constexpr const char* ASSET_PREFIXES[int(ClassSet::Count)] = {"messing", "kupfer", "koenig", "nacht"};
constexpr const char* NAMES[int(ClassSet::Count)] = {"messing", "kupfer", "koenigsgold", "nachtstahl"};

bool isSickleItem(int item) { return item >= IT_SICKLE_COAT && item <= IT_SICKLE_HELM; }

int classOf(int item) { return (item - FIRST_SET_ITEM) % ITEMS_PER_SET / SET_PIECES; }

const SetColours* coloursOf(int item) {
    if (isSickleItem(item)) return &SICKLE_COLOURS;
    const std::optional<ClassSet> set = classSetOf(item);
    return set && *set != ClassSet::Messing ? &COLOURS[int(*set)][classOf(item)] : nullptr;
}

}  // namespace

const char* classSetName(ClassSet set) { return NAMES[int(set)]; }

const char* classSetAssetPrefix(ClassSet set) { return ASSET_PREFIXES[int(set)]; }

bool parseClassSet(std::string_view text, ClassSet& out) {
    for (int k = 0; k < int(ClassSet::Count); ++k)
        if (text == NAMES[k]) return out = ClassSet(k), true;
    return false;
}

int classPieceOf(int item) { return isSickleItem(item) && isModelledSetItem(item) ? item - IT_SICKLE_COAT + IT_MARKSMAN_COAT : item; }

std::optional<ClassSet> classSetOf(int item) {
    if (!isModelledSetItem(item)) return std::nullopt;
    return ClassSet((classPieceOf(item) - FIRST_SET_ITEM) / ITEMS_PER_SET);
}

std::optional<int> classSetColour(int item, CharSlot slot) {
    const SetColours* c = coloursOf(item);
    if (!c) return std::nullopt;
    switch (slot) {
        case CLOTH: return c->cloth;
        case CLOTH2: return c->cloth2;
        case LEATHER: return c->leather;
        case METAL: return classSetOf(item) == ClassSet::Kupfer && itemInfo(item).slot == EQ_SHOES ? PATINA : c->metal;
        case TRIM: return c->trim;
        case GLOW: return c->glow;
        default: return std::nullopt;
    }
}

SetHeadgear classSetHeadgear(const Appearance& a) {
    if (a.item(EQ_HEAD) == IT_SICKLE_HELM) return {"helm_crescent", nullptr, METAL};
    const std::optional<ClassSet> set = classSetOf(a.item(EQ_TOP));
    if (!set || !a.item(EQ_HEAD)) return {};
    const Headwear worn = Headwear(itemInfo(a.item(EQ_HEAD)).piece);
    if (*set == ClassSet::Messing && worn == Headwear::Hood) return {"hood", nullptr, CLOTH2};
    if (*set == ClassSet::Kupfer && worn == Headwear::FlatCap) return {"cap_worker", nullptr, LEATHER};
    if (*set == ClassSet::Koenigsgold && worn == Headwear::GunnerHat) return {"hat_gunner", "hat_plume", CLOTH2};
    if (*set == ClassSet::Nachtstahl && worn == Headwear::DomeHelm) return {"helm_knight", nullptr, METAL};
    return {};
}

void wearClassSet(Appearance& a, ClassSet set) {
    if (!isModelledSetItem(a.item(EQ_TOP)) || (set == ClassSet::Messing && isSickleItem(a.item(EQ_TOP)))) return;
    const int top = classPieceOf(a.item(EQ_TOP));
    for (uint8_t& worn : a.equipment)
        if (isModelledSetItem(worn)) worn = uint8_t(FIRST_SET_ITEM + int(set) * ITEMS_PER_SET + (classPieceOf(worn) - FIRST_SET_ITEM) % ITEMS_PER_SET);
    if (set == ClassSet::Messing) return;
    a.equipment[EQ_HEAD] = HEADGEAR[int(set)][classOf(top)];
    const SetColours& c = COLOURS[int(set)][classOf(top)];
    a.colours[C_CLOTH] = c.cloth;
    a.colours[C_CLOTH2] = c.cloth2;
    a.colours[C_LEATHER] = c.leather;
    a.colours[C_METAL] = c.metal;
    a.colours[C_TRIM] = c.trim;
    a.colours[C_GLOW] = c.glow;
}

}  // namespace game
