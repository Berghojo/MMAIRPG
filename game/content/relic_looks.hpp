#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "engine/core/vecmath.hpp"
#include "game/content/appearance.hpp"
#include "game/content/class_sets.hpp"

namespace game {

/** The looks of the seven world boss collections and of the Finsternis, which every boss may leave behind. A relic look sits on top of an ordinary class piece in the same slot:
 * it swaps the model and the colours of that piece and leaves the item underneath untouched. */
constexpr int RELIC_COLLECTIONS = 8;
constexpr int RELIC_CLASSES = 4;  // in the order of ClassId: Bollwerk, Feldscher, Klinge, Schuetze
constexpr int RELIC_LOOKS = RELIC_COLLECTIONS * RELIC_CLASSES;
constexpr int RELIC_EMBELLISHMENTS = 2;

/** One byte of Appearance::relics: 0 = none, else look + 1 in the low bits and the upgrade ornaments above them. */
struct RelicLook {
    int collection = 0, cls = 0, embellishment = 0;
    static uint8_t pack(int look, int embellishment);
    static std::optional<RelicLook> unpack(uint8_t byte);
};

const char* relicCollectionName(int collection);
/** The class piece a relic look needs underneath in a slot, ITEM_NONE where relics have no look (backpack). */
int relicBaseItem(int collection, int cls, EquipSlot slot);
/** The relic shown in a slot; empty as soon as the slot holds another item than the one the relic belongs on. */
std::optional<RelicLook> relicIn(const Appearance& a, EquipSlot slot);
/** Shows look number `look` (collection * RELIC_CLASSES + class) in a slot, a weapon kit in both hands. */
void wearRelic(Appearance& a, EquipSlot slot, int look, int embellishment);

/** Dresses a figure in class pieces in the full set and weapons of a collection; others stay as they are. */
void wearRelicSet(Appearance& a, int collection, int embellishment);
/** "admiral" or "admiral,2" (with the ornaments of the upgrades). */
bool parseRelicSet(const std::string& text, int& collection, int& embellishment);

std::string relicAssetName(const RelicLook& relic, const char* piece);
/** The collection of which all five armour pieces are shown, -1 for none. */
int wholeRelicLook(const Appearance& a);
/** Women wear an open crown in some collections where men wear a closed helm. */
bool wearsRelicCrown(const Appearance& a);
/** The Finsternis hangs another piece on the back of every class. */
std::string relicOrnamentName(const RelicLook& relic);
/** Women's heavy helms leave the face open, like the rest of their armour. */
bool wearsOpenWarHelm(const Appearance& a);
std::string relicHeadName(const Appearance& a, const RelicLook& relic);
std::string relicGarmentName(const RelicLook& relic, EquipSlot slot, bool feminine);
/** Weapon files are shared by all looks of a collection: "<collection>_<weapon>". */
const char* relicWeaponPrefix(const Appearance& a);
/** Hands of the RigidParts that belong to no weapon: the ever-moving ornaments of the pauldrons and of the coat. */
constexpr uint8_t RELIC_ORNAMENT_HAND = 3, RELIC_MEDAL_HAND = 4;
constexpr bool heldInHand(uint8_t hand) { return hand == 1 || hand == 2; }
/** sRGB colour a relic gives to a weapon or ornament part. */
std::optional<mm::Vec3> relicPartColour(const Appearance& a, uint8_t hand, CharSlot slot);

/** sRGB colour a relic brings for a material; empty for materials it leaves to the wearer. */
std::optional<mm::Vec3> relicColour(const RelicLook& relic, CharSlot slot);

}  // namespace game
