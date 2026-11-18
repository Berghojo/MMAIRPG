#pragma once
#include <array>
#include <cstdint>

#include "game/sim/classes.hpp"

namespace game {

/** A group is five seats; a raid is two groups. Seats 0-4 form group 1, 5-9 group 2. */
constexpr int GROUP_SIZE = 5;
constexpr int RAID_SIZE = 10;
constexpr int PARTY_SIZE = RAID_SIZE;  // seats in the party (the raid)
/** Group (0 or 1) of a seat. */
constexpr int groupOf(int slot) { return slot / GROUP_SIZE; }

/**
 * One seat in a group. Today the only player is the local one (localId 0); a networked player later
 * takes a seat by turning a Bot slot into a Player slot: the actor stays, only the source of its intent
 * changes (bot brain -> that player's input).
 */
struct PartySlot {
    enum class Kind : uint8_t { Empty, Player, Bot };
    Kind kind = Kind::Empty;
    int localId = -1;   // Player: which local/network player drives it
    ClassId cls = ClassId::Klinge;
    int actorId = 0;    // the WorldSim actor sitting in this slot (0 = not spawned yet)
    int roster = -1;    // Bot: index into the companion roster (name, look)
};

struct Party {
    std::array<PartySlot, PARTY_SIZE> slots{};
    int members() const;
    int bots() const;
    int count(PartyRole r) const;
    /** First empty slot, or -1. */
    int freeSlot() const;
};

/** A named companion that can fill a slot. `look` picks the character model (client side). */
struct BotProfile {
    const char* name;
    ClassId cls;
    int look;  // 0 tinker (hero look), 1 watch enforcer, 2 ratfolk apothecary, 3 brass automaton
};
int botRosterSize();
/** The companion look that wears a class (BotProfile::look): players and bots of a class look alike. */
int classLook(ClassId cls);
const BotProfile& botProfile(int roster);

/** Seats a player; returns the slot index or -1 when the group is full. */
int addPlayer(Party& party, int localId, ClassId cls);
/**
 * Fills empty slots with bots until the party has `targetSize` members. Each group of five gets a tank and a
 * healer first; the second group of a raid also gets a second healer (a raid of ten: 2 tanks, 3 healers,
 * 5 damage); the rest is damage (alternating melee and ranged, ties broken by the seed).
 * Deterministic in (party, seed). Returns the number of bots added.
 */
int fillWithBots(Party& party, uint32_t seed, int targetSize = PARTY_SIZE);
/**
 * Retrains seat `slot` (a player) to `cls`. A bot of that class, if any, takes the seat's old class instead (and a
 * companion of it from the roster), so the group keeps its roles. Returns that bot's slot, or -1.
 */
int swapClass(Party& party, int slot, ClassId cls);
/** Empties the last bot slot (returns its actor id, 0 if there was no bot). */
int removeBot(Party& party);
/** Raid enemy health and damage factor by party size: x0.5 alone up to x1.0 with a full raid of ten. */
float partyScale(int members);

}  // namespace game
