#pragma once
#include <array>
#include <bitset>
#include <cstdint>

#include "game/sim/legendary_defs.hpp"

namespace game {

/** In a slot: the hero's own clothes or weapon show. */
constexpr int NO_ITEM = -1;

using GearSlots = std::array<int, size_t(GEAR_SLOTS)>;

/** The legendary looks a hero owns and shows, for all four wardrobes. There is never a second one: a duplicate becomes material. */
struct EquipmentState {
    std::bitset<LEGENDARY_ITEMS> looks;
    std::array<int, BOSS_COLLECTIONS> materials{};
    std::array<GearSlots, size_t(CLASS_COUNT)> shown{};

    EquipmentState();
    bool operator==(const EquipmentState&) const = default;
};

struct EquipmentRequest {
    enum class Kind : uint8_t { Show, TakeOff, Exchange } kind = Kind::Show;
    ClassId cls = ClassId::Klinge;
    GearSlot slot = GearSlot::Head;
    int item = NO_ITEM;
};
enum class EquipmentAnswer : uint8_t { Granted, UnknownItem, NotOwned, WrongClass, WrongSlot, AlreadyDone, NoMaterials };
const char* equipmentAnswerText(EquipmentAnswer answer);

/** The one place where a hero's legendary looks change. The server owns it; clients only send requests. */
class EquipmentManager {
public:
    const EquipmentState& state() const { return state_; }
    void adopt(const EquipmentState& state) { state_ = state; }

    bool owns(int item) const;
    int materials(int collection) const { return state_.materials[size_t(collection)]; }
    int ownedOf(int set) const;
    int shown(ClassId cls, GearSlot slot) const { return ownsLooksFor(cls, slot) ? state_.shown[size_t(wardrobeOf(cls))][size_t(slot)] : NO_ITEM; }
    /** Armour pieces of a collection the class shows; weapons do not count. */
    int shownOf(int collection, ClassId cls) const;
    /** The collection whose five pieces the class shows, or -1. */
    int fullLook(ClassId cls) const;

    void addMaterials(int collection, int amount);
    /** True if the look is new; a duplicate turns into materials. */
    bool acquire(int item);
    EquipmentAnswer check(const EquipmentRequest& request) const;
    EquipmentAnswer apply(const EquipmentRequest& request);

private:
    EquipmentState state_;
};

struct SaveGame;
/** Looks, materials and choices by id, so that a save outlives changes to the tables. */
class CharacterEquipmentPersistence {
public:
    static void store(const EquipmentState& state, SaveGame& save);
    static EquipmentState restore(const SaveGame& save);
};

}
