#include "game/content/class_sets.hpp"
#include "game/content/relic_looks.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>

#include "game/content/garment_asset.hpp"
#include "game/content/items.hpp"

namespace game {

using mm::Vec3;

namespace {

enum RelicClass { BULWARK, MEDIC, SHADE, MARKSMAN };

constexpr int LOOK_BITS = 6;
constexpr int LOOK_MASK = (1 << LOOK_BITS) - 1;
static_assert(RELIC_LOOKS <= LOOK_MASK);

constexpr std::string_view COLLECTIONS[RELIC_COLLECTIONS] = {"erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss", "finsternis"};
constexpr const char* CLASSES[RELIC_CLASSES] = {"bollwerk", "feldscher", "klinge", "schuetze"};

struct RelicColours {
    Vec3 cloth, cloth2, leather, metal, trim, glow;
};

constexpr RelicColours COLOURS[RELIC_COLLECTIONS] = {
    {{0.72f, 0.68f, 0.58f}, {0.21f, 0.11f, 0.29f}, {0.11f, 0.09f, 0.12f}, {0.62f, 0.46f, 0.22f}, {0.80f, 0.60f, 0.27f}, {0.45f, 0.92f, 0.80f}},
    {{0.14f, 0.12f, 0.11f}, {0.32f, 0.17f, 0.10f}, {0.14f, 0.12f, 0.11f}, {0.25f, 0.23f, 0.22f}, {0.60f, 0.33f, 0.17f}, {1.00f, 0.45f, 0.10f}},
    {{0.12f, 0.17f, 0.36f}, {0.72f, 0.66f, 0.54f}, {0.12f, 0.10f, 0.09f}, {0.17f, 0.22f, 0.40f}, {0.80f, 0.57f, 0.27f}, {0.62f, 0.88f, 1.00f}},
    {{0.14f, 0.12f, 0.11f}, {0.37f, 0.11f, 0.09f}, {0.18f, 0.13f, 0.09f}, {0.36f, 0.28f, 0.22f}, {0.64f, 0.45f, 0.23f}, {1.00f, 0.62f, 0.22f}},
    {{0.74f, 0.70f, 0.64f}, {0.25f, 0.17f, 0.35f}, {0.13f, 0.11f, 0.13f}, {0.76f, 0.72f, 0.66f}, {0.78f, 0.58f, 0.27f}, {0.66f, 0.50f, 1.00f}},
    {{0.18f, 0.24f, 0.10f}, {0.29f, 0.37f, 0.09f}, {0.25f, 0.18f, 0.12f}, {0.46f, 0.32f, 0.21f}, {0.64f, 0.40f, 0.22f}, {1.00f, 0.66f, 0.25f}},
    {{0.15f, 0.13f, 0.13f}, {0.20f, 0.16f, 0.14f}, {0.15f, 0.13f, 0.12f}, {0.26f, 0.25f, 0.26f}, {0.66f, 0.44f, 0.23f}, {0.20f, 0.90f, 0.86f}},
    {{0.24f, 0.05f, 0.09f}, {0.42f, 0.05f, 0.09f}, {0.16f, 0.13f, 0.15f}, {0.34f, 0.31f, 0.36f}, {0.86f, 0.55f, 0.36f}, {0.64f, 0.10f, 0.05f}}};
constexpr Vec3 MEDIC_CREAM{0.72f, 0.66f, 0.55f};
enum Collection { ARCHBISHOP, FORGE_LORD, ADMIRAL, SCRAP_BARON, CLOCK_MONARCH, WARDEN, REACTOR, ECLIPSE };

constexpr uint8_t HEADGEAR[RELIC_COLLECTIONS][RELIC_CLASSES] = {
    {IT_DOME_HELM, IT_HOOD, IT_HOOD, IT_GUNNER_HAT},   {IT_DOME_HELM, IT_GOGGLES, IT_HOOD, IT_GOGGLES},      {IT_DOME_HELM, IT_GUNNER_HAT, IT_HOOD, IT_GUNNER_HAT},
    {IT_DOME_HELM, IT_GOGGLES, IT_HOOD, IT_GOGGLES},   {IT_DOME_HELM, IT_HOOD, IT_HOOD, IT_GOGGLES},         {IT_DOME_HELM, IT_HOOD, IT_HOOD, IT_HOOD},
    {IT_DOME_HELM, IT_GOGGLES, IT_DOME_HELM, IT_GOGGLES},
    {IT_VALKYRIE_CIRCLET, IT_VALKYRIE_CIRCLET, IT_VALKYRIE_CIRCLET, IT_VALKYRIE_CIRCLET}};
constexpr uint8_t MAIN_HANDS[RELIC_CLASSES] = {IT_HAMMER, IT_LANTERN_STAFF, IT_CLEAVER, IT_RIFLE};
constexpr uint8_t OFF_HANDS[RELIC_CLASSES] = {IT_TOWER_SHIELD, ITEM_NONE, IT_OFF_CLEAVER, ITEM_NONE};
constexpr uint8_t FIRST_CLASS_PIECE[RELIC_CLASSES] = {IT_BULWARK_COAT, IT_MEDIC_COAT, IT_SHADE_COAT, IT_MARKSMAN_COAT};
enum PieceOffset { COAT, TROUSERS, BOOTS, PAULDRONS };

const char* garmentPiece(EquipSlot slot) {
    switch (slot) {
        case EQ_TOP: return "coat";
        case EQ_TROUSERS: return "trousers";
        case EQ_SHOES: return "boots";
        case EQ_SHOULDERS: return "pauldrons";
        default: return nullptr;
    }
}

}  // namespace

uint8_t RelicLook::pack(int look, int embellishment) {
    return uint8_t((look + 1) | std::clamp(embellishment, 0, RELIC_EMBELLISHMENTS) << LOOK_BITS);
}

std::optional<RelicLook> RelicLook::unpack(uint8_t byte) {
    const int look = (byte & LOOK_MASK) - 1, embellishment = byte >> LOOK_BITS;
    if (look < 0 || look >= RELIC_LOOKS || embellishment > RELIC_EMBELLISHMENTS) return std::nullopt;
    return RelicLook{look / RELIC_CLASSES, look % RELIC_CLASSES, embellishment};
}

const char* relicCollectionName(int collection) { return COLLECTIONS[collection].data(); }

int relicBaseItem(int collection, int cls, EquipSlot slot) {
    switch (slot) {
        case EQ_HEAD: return HEADGEAR[collection][cls];
        case EQ_SHOULDERS: return FIRST_CLASS_PIECE[cls] + PAULDRONS;
        case EQ_TOP: return FIRST_CLASS_PIECE[cls] + COAT;
        case EQ_TROUSERS: return FIRST_CLASS_PIECE[cls] + TROUSERS;
        case EQ_SHOES: return FIRST_CLASS_PIECE[cls] + BOOTS;
        case EQ_WEAPON: return MAIN_HANDS[cls];
        case EQ_OFFHAND: return OFF_HANDS[cls];
        default: return ITEM_NONE;
    }
}

std::optional<RelicLook> relicIn(const Appearance& a, EquipSlot slot) {
    const std::optional<RelicLook> relic = RelicLook::unpack(a.relics[slot]);
    if (!relic || a.item(slot) == ITEM_NONE || a.item(slot) != relicBaseItem(relic->collection, relic->cls, slot)) return std::nullopt;
    return relic;
}

void wearRelic(Appearance& a, EquipSlot slot, int look, int embellishment) {
    const int base = relicBaseItem(look / RELIC_CLASSES, look % RELIC_CLASSES, slot);
    a.equipment[slot] = uint8_t(base);
    a.relics[slot] = base == ITEM_NONE ? uint8_t(0) : RelicLook::pack(look, embellishment);
    if (slot < EQ_ARMOUR_SLOTS) a.pieceColours[slot].fill(0);
    if (slot == EQ_WEAPON) wearRelic(a, EQ_OFFHAND, look, embellishment);
}

void wearRelicSet(Appearance& a, int collection, int embellishment) {
    if (!isModelledSetItem(a.item(EQ_TOP))) return;
    constexpr int CLASS_OF_PIECES[RELIC_CLASSES] = {MARKSMAN, BULWARK, MEDIC, SHADE};
    constexpr int PIECES_PER_CLASS = 4;
    const int look = collection * RELIC_CLASSES + CLASS_OF_PIECES[(standardPieceOf(a.item(EQ_TOP)) - IT_MARKSMAN_COAT) / PIECES_PER_CLASS % RELIC_CLASSES];
    for (EquipSlot slot : {EQ_HEAD, EQ_SHOULDERS, EQ_TOP, EQ_TROUSERS, EQ_SHOES}) wearRelic(a, slot, look, embellishment);
    if (a.weapon() != Weapon::GreatKatana) wearRelic(a, EQ_WEAPON, look, embellishment);
}

bool parseRelicSet(const std::string& text, int& collection, int& embellishment) {
    const size_t comma = text.find(',');
    const std::string name = text.substr(0, comma);
    const std::string level = comma == std::string::npos ? "0" : text.substr(comma + 1);
    const auto* const found = std::find(std::begin(COLLECTIONS), std::end(COLLECTIONS), name);
    if (found == std::end(COLLECTIONS) || level.size() != 1 || level[0] < '0' || level[0] > '0' + RELIC_EMBELLISHMENTS) return false;
    collection = int(found - std::begin(COLLECTIONS));
    embellishment = level[0] - '0';
    return true;
}

std::string relicAssetName(const RelicLook& relic, const char* piece) {
    return std::string(COLLECTIONS[relic.collection]) + "_" + CLASSES[relic.cls] + "_" + piece;
}

int wholeRelicLook(const Appearance& a) {
    const std::optional<RelicLook> first = relicIn(a, EQ_HEAD);
    if (!first) return -1;
    for (const EquipSlot slot : {EQ_SHOULDERS, EQ_TOP, EQ_TROUSERS, EQ_SHOES})
        if (const std::optional<RelicLook> piece = relicIn(a, slot); !piece || piece->collection != first->collection) return -1;
    return first->collection;
}

bool wearsRelicCrown(const Appearance& a) {
    const std::optional<RelicLook> relic = relicIn(a, EQ_HEAD);
    return relic && relic->collection == ECLIPSE && feminineSkin(a);
}

std::string relicOrnamentName(const RelicLook& relic) {
    return relic.collection == ECLIPSE ? relicAssetName(relic, "ornament") : std::string(COLLECTIONS[relic.collection]) + "_ornament";
}

bool wearsOpenWarHelm(const Appearance& a) {
    const std::optional<RelicLook> relic = relicIn(a, EQ_HEAD);
    return relic && relic->collection != ECLIPSE && relic->cls == BULWARK && feminineSkin(a);
}

std::string relicHeadName(const Appearance& a, const RelicLook& relic) {
    if (wearsRelicCrown(a)) return relicAssetName(relic, "crown");
    return relicAssetName(relic, wearsOpenWarHelm(a) ? "open" : "head");
}

std::string relicGarmentName(const RelicLook& relic, EquipSlot slot, bool feminine) {
    const char* piece = garmentPiece(slot);
    const bool sharedByLightClasses = slot == EQ_TROUSERS || slot == EQ_SHOES;
    const RelicLook maker{relic.collection, sharedByLightClasses && relic.cls != BULWARK ? int(MARKSMAN) : relic.cls, 0};
    return piece ? "outfits/" + relicAssetName(maker, piece) + (feminine ? "_f" : "_m") : std::string();
}

const char* relicWeaponPrefix(const Appearance& a) {
    const std::optional<RelicLook> relic = relicIn(a, EQ_WEAPON);
    return relic ? COLLECTIONS[relic->collection].data() : nullptr;
}

std::optional<Vec3> relicColour(const RelicLook& relic, CharSlot slot) {
    const RelicColours& c = COLOURS[relic.collection];
    const bool creamCoat = relic.cls == MEDIC && (relic.collection == FORGE_LORD || relic.collection == REACTOR || relic.collection == WARDEN);
    switch (slot) {
        case CLOTH: return creamCoat ? MEDIC_CREAM : c.cloth;
        case CLOTH2: return c.cloth2;
        case LEATHER: return c.leather;
        case METAL: return c.metal;
        case TRIM: return c.trim;
        case GLOW: return c.glow;
        default: return std::nullopt;
    }
}

std::optional<Vec3> relicPartColour(const Appearance& a, uint8_t hand, CharSlot slot) {
    constexpr EquipSlot SLOT_OF_HAND[RELIC_MEDAL_HAND + 1] = {EQ_COUNT, EQ_WEAPON, EQ_OFFHAND, EQ_SHOULDERS, EQ_TOP};
    if (hand == 0 || hand > RELIC_MEDAL_HAND) return std::nullopt;
    const std::optional<RelicLook> relic = relicIn(a, SLOT_OF_HAND[hand]);
    return relic ? relicColour(*relic, slot) : std::nullopt;
}

}  // namespace game
