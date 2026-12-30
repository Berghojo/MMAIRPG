#include "game/content/class_sets.hpp"

#include "game/content/garment_asset.hpp"
#include "game/content/items.hpp"
#include "game/content/relic_looks.hpp"

namespace game {

namespace {

constexpr int SET_CLASSES = 4;
constexpr int SET_PIECES = 4;
constexpr int ITEMS_PER_SET = SET_CLASSES * SET_PIECES;

enum SetClass { MARKSMAN, BULWARK, MEDIC, SHADE, RONIN };
constexpr int SET_WEARERS = RONIN + 1;

struct SetPiece {
    ClassSet set = ClassSet::Messing;
    int wearer = MARKSMAN, piece = 0;
};

struct SetColours {
    uint8_t cloth, cloth2, leather, metal, trim, glow;
};

constexpr uint8_t CREAM = 14, NIGHT_BLACK = 20, SAND = 21, MUSTARD = 22, PURPLE = 23, NAVY = 24, TEAL = 25;
constexpr uint8_t SOOT_LEATHER = 1, WORK_LEATHER = 2, NIGHT_LEATHER = 9;
constexpr uint8_t AGED_COPPER = 7, IVORY_PLATE = 8, NIGHT_STEEL = 9, PATINA = 10;
constexpr uint8_t WARM_BRASS = 0, AGED_BRASS = 4, SILVER = 7;
constexpr uint8_t BLUE_GLOW = 3, TEAL_GLOW = 6;
constexpr uint8_t RUST_RED = 17, INDIGO_LACQUER = 12, PLUM_LEATHER = 10;
constexpr uint8_t COGNAC = 16, WOLF_FUR = 18, SCARLET = 12;
constexpr uint8_t DARK_STEEL = 1, BRIGHT_SILVER = 3, POLISHED_GOLD = 1;
constexpr uint8_t AMBER_GLOW = 0, GREEN_GLOW = 2, EMBER_GLOW = 4, PINK_GLOW = 7;
constexpr uint8_t CRIMSON = 11, BLACK_LACQUER = 11, ROSE_GOLD = 2, RUBY_GLOW = 8, VIOLET_GLOW = 9;

constexpr SetColours COLOURS[int(ClassSet::Count)][SET_WEARERS] = {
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
     {NAVY, TEAL, NIGHT_LEATHER, NIGHT_STEEL, SILVER, TEAL_GLOW}},
    {{CRIMSON, NIGHT_BLACK, NIGHT_LEATHER, BLACK_LACQUER, ROSE_GOLD, RUBY_GLOW},
     {CRIMSON, NIGHT_BLACK, NIGHT_LEATHER, NIGHT_STEEL, ROSE_GOLD, RUBY_GLOW},
     {CREAM, CRIMSON, NIGHT_LEATHER, IVORY_PLATE, ROSE_GOLD, RUBY_GLOW},
     {NIGHT_BLACK, PURPLE, NIGHT_LEATHER, BLACK_LACQUER, ROSE_GOLD, VIOLET_GLOW},
     {CRIMSON, NIGHT_BLACK, NIGHT_LEATHER, BLACK_LACQUER, ROSE_GOLD, RUBY_GLOW}},
    {{NIGHT_BLACK, COGNAC, NIGHT_LEATHER, DARK_STEEL, BRIGHT_SILVER, AMBER_GLOW},
     {WOLF_FUR, NIGHT_BLACK, SOOT_LEATHER, DARK_STEEL, WARM_BRASS, EMBER_GLOW},
     {CREAM, TEAL, NIGHT_LEATHER, NIGHT_STEEL, BRIGHT_SILVER, GREEN_GLOW},
     {PURPLE, NIGHT_BLACK, NIGHT_LEATHER, BLACK_LACQUER, BRIGHT_SILVER, PINK_GLOW},
     {SCARLET, CREAM, NIGHT_LEATHER, BLACK_LACQUER, POLISHED_GOLD, EMBER_GLOW}}};

constexpr SetColours SICKLE_COLOURS{RUST_RED, CREAM, PLUM_LEATHER, INDIGO_LACQUER, WARM_BRASS, TEAL_GLOW};

constexpr uint8_t HEADGEAR[int(ClassSet::Count)][SET_WEARERS] = {{IT_GUNNER_HAT, ITEM_NONE, IT_GOGGLES, ITEM_NONE},
                                                                  {IT_FLAT_CAP, IT_GOGGLES, IT_GOGGLES, IT_HOOD},
                                                                  {IT_GUNNER_HAT, IT_VALKYRIE_CIRCLET, IT_GOGGLES, IT_ASSASSIN_HOOD},
                                                                  {IT_TOP_HAT, IT_DOME_HELM, IT_HOOD, IT_ASSASSIN_HOOD},
                                                                  {IT_HALF_MASK, IT_VALKYRIE_CIRCLET, IT_VALKYRIE_CIRCLET, IT_ASSASSIN_HOOD, IT_HALF_MASK},
                                                                  {IT_GUNNER_HAT, ITEM_NONE, IT_GOGGLES, ITEM_NONE, ITEM_NONE}};

constexpr const char* ASSET_PREFIXES[int(ClassSet::Count)] = {"messing", "kupfer", "koenig", "nacht", "rubin", "herz"};
constexpr const char* NAMES[int(ClassSet::Count)] = {"messing", "kupfer", "koenigsgold", "nachtstahl", "rubinglut", "herzbrecher"};

bool isSickleItem(int item) { return item >= IT_SICKLE_COAT && item <= IT_SICKLE_HELM; }

SetPiece rowPiece(ClassSet set, int position) { return {set, position / SET_PIECES, position % SET_PIECES}; }

std::optional<SetPiece> setPieceOf(int item) {
    if (!isModelledSetItem(item)) return std::nullopt;
    if (item >= IT_HEART_MARKSMAN_COAT) return rowPiece(ClassSet::Herzbrecher, item - IT_HEART_MARKSMAN_COAT);
    if (item >= IT_RUBY_MARKSMAN_COAT) return rowPiece(ClassSet::Rubinglut, item - IT_RUBY_MARKSMAN_COAT);
    if (isSickleItem(item)) return SetPiece{ClassSet::Messing, RONIN, item - IT_SICKLE_COAT};
    const int position = item - IT_MARKSMAN_COAT;
    return rowPiece(ClassSet(position / ITEMS_PER_SET), position % ITEMS_PER_SET);
}

bool dressesTheRonin(ClassSet set) { return set == ClassSet::Rubinglut || set == ClassSet::Herzbrecher; }

int standardWearer(int wearer) { return wearer == RONIN ? int(MARKSMAN) : wearer; }

int itemOf(const SetPiece& p) {
    if (p.set == ClassSet::Herzbrecher) return IT_HEART_MARKSMAN_COAT + p.wearer * SET_PIECES + p.piece;
    if (p.set == ClassSet::Rubinglut) return IT_RUBY_MARKSMAN_COAT + p.wearer * SET_PIECES + p.piece;
    if (p.set == ClassSet::Messing && p.wearer == RONIN) return IT_SICKLE_COAT + p.piece;
    return IT_MARKSMAN_COAT + int(p.set) * ITEMS_PER_SET + standardWearer(p.wearer) * SET_PIECES + p.piece;
}

const SetColours* coloursOf(int item) {
    if (isSickleItem(item)) return &SICKLE_COLOURS;
    const std::optional<SetPiece> p = setPieceOf(item);
    return p && p->set != ClassSet::Messing ? &COLOURS[int(p->set)][p->wearer] : nullptr;
}

}  // namespace

const char* classSetName(ClassSet set) { return NAMES[int(set)]; }

const char* classSetAssetPrefix(ClassSet set) { return ASSET_PREFIXES[int(set)]; }

bool parseClassSet(std::string_view text, ClassSet& out) {
    for (int k = 0; k < int(ClassSet::Count); ++k)
        if (text == NAMES[k]) return out = ClassSet(k), true;
    return false;
}

int standardPieceOf(int item) {
    const std::optional<SetPiece> p = setPieceOf(item);
    return p ? itemOf({ClassSet::Messing, standardWearer(p->wearer), p->piece}) : item;
}

std::optional<ClassSet> classSetOf(int item) {
    const std::optional<SetPiece> p = setPieceOf(item);
    return p ? std::optional(p->set) : std::nullopt;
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

bool wearsOpenHelm(const Appearance& a) {
    if (relicIn(a, EQ_HEAD)) return wearsOpenWarHelm(a);
    return a.item(EQ_HEAD) && Headwear(itemInfo(a.item(EQ_HEAD)).piece) == Headwear::DomeHelm && feminineSkin(a);
}

SetHeadgear classSetHeadgear(const Appearance& a) {
    if (a.item(EQ_HEAD) == IT_SICKLE_HELM) return {"helm_crescent", nullptr, METAL};
    const std::optional<ClassSet> set = classSetOf(a.item(EQ_TOP));
    if (!set || !a.item(EQ_HEAD)) return {};
    const Headwear worn = Headwear(itemInfo(a.item(EQ_HEAD)).piece);
    if (*set == ClassSet::Messing && worn == Headwear::Hood) return {"hood", nullptr, CLOTH2};
    if (*set == ClassSet::Kupfer && worn == Headwear::FlatCap) return {"cap_worker", nullptr, LEATHER};
    if (*set == ClassSet::Koenigsgold && worn == Headwear::GunnerHat) return {"hat_gunner", "hat_plume", CLOTH2};
    if (*set == ClassSet::Nachtstahl && worn == Headwear::DomeHelm) return {wearsOpenHelm(a) ? "helm_knight_open" : "helm_knight", nullptr, METAL};
    return {};
}

void wearClassSet(Appearance& a, ClassSet set) {
    const std::optional<SetPiece> top = setPieceOf(a.item(EQ_TOP));
    if (!top || (set == ClassSet::Messing && top->set == ClassSet::Messing)) return;
    const auto wearerIn = [&](const SetPiece& worn) { return a.weapon() == Weapon::GreatKatana ? int(RONIN) : worn.wearer; };
    for (uint8_t& worn : a.equipment)
        if (const std::optional<SetPiece> p = setPieceOf(worn)) worn = uint8_t(itemOf({set, wearerIn(*p), p->piece}));
    if (set == ClassSet::Messing) return;
    const int wearer = dressesTheRonin(set) ? wearerIn(*top) : standardWearer(top->wearer);
    a.equipment[EQ_HEAD] = HEADGEAR[int(set)][wearer];
    const SetColours& c = COLOURS[int(set)][wearer];
    a.colours[C_CLOTH] = c.cloth;
    a.colours[C_CLOTH2] = c.cloth2;
    a.colours[C_LEATHER] = c.leather;
    a.colours[C_METAL] = c.metal;
    a.colours[C_TRIM] = c.trim;
    a.colours[C_GLOW] = c.glow;
}

}  // namespace game
