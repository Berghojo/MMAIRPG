#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "game/sim/classes.hpp"

namespace game {

constexpr int PARTY_SIZE = 5;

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

enum class Sex : uint8_t { Male, Female };

/** Party looks: 0..3 the classes' first variants (Schuetze, Bollwerk, Feldscherin, Klinge), 4..7 the other sex
 * (Schuetzin, Bollwerk-Kriegerin, Feldscher, Klinge-Kaempfer). Game::archetypeOf maps them to character models. */
constexpr int CLASS_LOOKS = 8;

/** A named companion that can fill a slot. `look` picks the character model (client side). */
struct BotProfile {
    const char* name;
    ClassId cls;
    int look;  // classLook(cls, sex)
};
int botRosterSize();
/** The class's first look (Schuetze and Bollwerk male, Feldscher and Klinge female). */
int classLook(ClassId cls);
/** The look of a class in one sex: players and bots of a class and sex look alike. */
int classLook(ClassId cls, Sex sex);
/** The sex of a party look (classLook). */
Sex lookSex(int look);
/** Parses "m"/"maennlich"/"w"/"weiblich" (case-insensitive). */
bool parseSex(const std::string& s, Sex& out);
const BotProfile& botProfile(int roster);

/** Seats a player; returns the slot index or -1 when the group is full. */
int addPlayer(Party& party, int localId, ClassId cls);
/**
 * Fills empty slots with bots until the group has `targetSize` members: a tank if there is none,
 * then a healer if there is none, then damage (alternating melee and ranged, ties broken by the seed).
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
/** Dungeon enemy health and damage factor by group size: x0.5 alone up to x1.0 with five. */
float partyScale(int members);

}  // namespace game
