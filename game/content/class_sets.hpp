#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "game/content/appearance.hpp"

namespace game {

enum class ClassSet : uint8_t { Messing, Kupfer, Koenigsgold, Nachtstahl, Rubinglut, Herzbrecher, Count };

const char* classSetName(ClassSet set);
/** Prefix of the set's own weapon files; a weapon without such a file keeps the standard shape. */
const char* classSetAssetPrefix(ClassSet set);
bool parseClassSet(std::string_view text, ClassSet& out);

/** The set a hand-modelled class piece belongs to; empty for every other item. */
std::optional<ClassSet> classSetOf(int item);
int standardPieceOf(int item);
/** Palette index a set piece brings along for a material slot; empty when the piece keeps the wearer's colour. */
std::optional<int> classSetColour(int item, CharSlot slot);
/** The modelled headgear a set puts in place of the plain hat, cap or helm; `asset` is null when the item keeps its own. */
struct SetHeadgear {
    const char* asset = nullptr;
    const char* ornament = nullptr;
    int material = CLOTH;
};
SetHeadgear classSetHeadgear(const Appearance& a);
/** A heavy helm on a woman: bowl and cheek plates, the face and the hair below it stay free. */
bool wearsOpenHelm(const Appearance& a);
/** Swaps the class pieces a figure wears for the same pieces of `set`, with matching headgear and colours. */
void wearClassSet(Appearance& a, ClassSet set);

}  // namespace game
