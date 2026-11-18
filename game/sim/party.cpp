#include "game/sim/party.hpp"

#include <algorithm>

namespace game {

namespace {
const BotProfile ROSTER[] = {
    {"Konstanze", ClassId::Bollwerk, 1},  // city-watch enforcer with the riot shield
    {"Salbei", ClassId::Feldscher, 2},    // ratfolk apothecary
    {"Ventil", ClassId::Klinge, 3},       // brass errand automaton
    {"Kimme", ClassId::Schuetze, 0},      // tinker with a steam rifle
    {"Bruno", ClassId::Bollwerk, 1},
    {"Mirte", ClassId::Feldscher, 2},
    {"Sporn", ClassId::Klinge, 3},
    {"Lunte", ClassId::Schuetze, 0},
    // raid companions (the second group)
    {"Gerlinde", ClassId::Bollwerk, 1},
    {"Ottilie", ClassId::Feldscher, 2},
    {"Rasp", ClassId::Klinge, 3},
    {"Zunder", ClassId::Schuetze, 0},
    {"Kolben", ClassId::Klinge, 3},
    {"Hahn", ClassId::Schuetze, 0},
};
uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
}  // namespace

int Party::members() const {
    int n = 0;
    for (const PartySlot& s : slots) n += s.kind != PartySlot::Kind::Empty ? 1 : 0;
    return n;
}

int Party::bots() const {
    int n = 0;
    for (const PartySlot& s : slots) n += s.kind == PartySlot::Kind::Bot ? 1 : 0;
    return n;
}

int Party::count(PartyRole r) const {
    int n = 0;
    for (const PartySlot& s : slots) n += s.kind != PartySlot::Kind::Empty && classDef(s.cls).role == r ? 1 : 0;
    return n;
}

int Party::freeSlot() const {
    for (int i = 0; i < PARTY_SIZE; ++i)
        if (slots[size_t(i)].kind == PartySlot::Kind::Empty) return i;
    return -1;
}

int botRosterSize() { return int(std::size(ROSTER)); }
const BotProfile& botProfile(int roster) { return ROSTER[size_t(std::clamp(roster, 0, botRosterSize() - 1))]; }

int classLook(ClassId cls) {
    switch (cls) {
        case ClassId::Schuetze: return 0;
        case ClassId::Bollwerk: return 1;
        case ClassId::Feldscher: return 2;
        case ClassId::Klinge: return 3;
        case ClassId::Count: break;
    }
    return 0;
}

int swapClass(Party& party, int slot, ClassId cls) {
    if (slot < 0 || slot >= PARTY_SIZE) return -1;
    PartySlot& me = party.slots[size_t(slot)];
    const ClassId old = me.cls;
    if (me.kind == PartySlot::Kind::Empty || old == cls) return -1;
    me.cls = cls;
    for (int i = 0; i < PARTY_SIZE; ++i) {
        PartySlot& s = party.slots[size_t(i)];
        if (s.kind != PartySlot::Kind::Bot || s.cls != cls) continue;
        s.cls = old;
        for (int r = 0; r < botRosterSize(); ++r) {  // a companion of the old class not seated yet (keeps the name if none)
            if (ROSTER[r].cls != old) continue;
            bool used = false;
            for (const PartySlot& o : party.slots) used = used || (o.kind == PartySlot::Kind::Bot && o.roster == r);
            if (!used) {
                s.roster = r;
                break;
            }
        }
        return i;
    }
    return -1;
}

int addPlayer(Party& party, int localId, ClassId cls) {
    const int i = party.freeSlot();
    if (i < 0) return -1;
    PartySlot& s = party.slots[size_t(i)];
    s = {};
    s.kind = PartySlot::Kind::Player;
    s.localId = localId;
    s.cls = cls;
    return i;
}

int fillWithBots(Party& party, uint32_t seed, int targetSize) {
    targetSize = std::clamp(targetSize, 0, PARTY_SIZE);
    int added = 0;
    while (party.members() < targetSize) {
        const int i = party.freeSlot();
        if (i < 0) break;
        ClassId cls;
        // role need of the seat's group first, then the raid's extra healer (only once the second group is filled)
        const int g = groupOf(i);
        int gTank = 0, gHeal = 0;
        for (int k = g * GROUP_SIZE; k < (g + 1) * GROUP_SIZE; ++k) {
            const PartySlot& o = party.slots[size_t(k)];
            if (o.kind == PartySlot::Kind::Empty) continue;
            gTank += classDef(o.cls).role == PartyRole::Tank ? 1 : 0;
            gHeal += classDef(o.cls).role == PartyRole::Healer ? 1 : 0;
        }
        const int healers = targetSize >= RAID_SIZE ? 3 : targetSize > GROUP_SIZE ? 2 : 1;
        if (gTank == 0) cls = ClassId::Bollwerk;
        else if (gHeal == 0) cls = ClassId::Feldscher;
        else if (g > 0 && party.count(PartyRole::Healer) < healers) cls = ClassId::Feldscher;
        else {
            int melee = 0, ranged = 0;
            for (const PartySlot& s : party.slots)
                if (s.kind != PartySlot::Kind::Empty) melee += s.cls == ClassId::Klinge, ranged += s.cls == ClassId::Schuetze;
            if (melee != ranged) cls = melee < ranged ? ClassId::Klinge : ClassId::Schuetze;
            else cls = (mix(seed + uint32_t(i) * 0x9e3779b9u) & 1u) ? ClassId::Schuetze : ClassId::Klinge;
        }
        // first companion of that class not seated yet
        int roster = -1;
        for (int r = 0; r < botRosterSize() && roster < 0; ++r) {
            if (ROSTER[r].cls != cls) continue;
            bool used = false;
            for (const PartySlot& s : party.slots) used = used || (s.kind == PartySlot::Kind::Bot && s.roster == r);
            if (!used) roster = r;
        }
        if (roster < 0) break;  // roster exhausted (cannot happen: three or more companions of every class)
        PartySlot& s = party.slots[size_t(i)];
        s = {};
        s.kind = PartySlot::Kind::Bot;
        s.cls = cls;
        s.roster = roster;
        ++added;
    }
    return added;
}

int removeBot(Party& party) {
    for (int i = PARTY_SIZE - 1; i >= 0; --i) {
        PartySlot& s = party.slots[size_t(i)];
        if (s.kind != PartySlot::Kind::Bot) continue;
        const int id = s.actorId;
        s = {};
        return id ? id : -1;
    }
    return 0;
}

float partyScale(int members) { return 0.5f + 0.5f * float(std::clamp(members, 1, RAID_SIZE) - 1) / float(RAID_SIZE - 1); }

}  // namespace game
