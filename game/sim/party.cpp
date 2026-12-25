#include "game/sim/party.hpp"

#include <algorithm>
#include <cctype>

namespace game {

namespace {
constexpr int LOOK_SCHUETZE_M = 0, LOOK_BOLLWERK_M = 1, LOOK_FELDSCHER_F = 2, LOOK_KLINGE_F = 3;
constexpr int LOOK_SCHUETZE_F = 4, LOOK_BOLLWERK_F = 5, LOOK_FELDSCHER_M = 6, LOOK_KLINGE_M = 7;
constexpr int LOOK_RONIN_M = 8, LOOK_RONIN_F = 9;
constexpr int OTHER_SEX_OFFSET = 4;

const BotProfile ROSTER[] = {
    {"Konstanze", ClassId::Bollwerk, LOOK_BOLLWERK_F},
    {"Salbei", ClassId::Feldscher, LOOK_FELDSCHER_F},
    {"Ventil", ClassId::Klinge, LOOK_KLINGE_M},
    {"Kimme", ClassId::Schuetze, LOOK_SCHUETZE_F},
    {"Bruno", ClassId::Bollwerk, LOOK_BOLLWERK_M},
    {"Mirko", ClassId::Feldscher, LOOK_FELDSCHER_M},
    {"Sporn", ClassId::Klinge, LOOK_KLINGE_F},
    {"Lunte", ClassId::Schuetze, LOOK_SCHUETZE_M},
    {"Gerlinde", ClassId::Bollwerk, LOOK_BOLLWERK_F},
    {"Ottilie", ClassId::Feldscher, LOOK_FELDSCHER_F},
    {"Rasp", ClassId::Klinge, LOOK_KLINGE_M},
    {"Zunder", ClassId::Schuetze, LOOK_SCHUETZE_M},
    {"Kolben", ClassId::Klinge, LOOK_KLINGE_F},
    {"Hahn", ClassId::Schuetze, LOOK_SCHUETZE_F},
    {"Akio", ClassId::Ronin, LOOK_RONIN_M},
    {"Hisame", ClassId::Ronin, LOOK_RONIN_F},
    {"Tetsuo", ClassId::Ronin, LOOK_RONIN_M},
};
uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
bool isMeleeDamage(ClassId cls) { return cls == ClassId::Klinge || cls == ClassId::Ronin; }
int groupRoleCount(const Party& party, int group, PartyRole role) {
    int count = 0;
    for (int k = group * GROUP_SIZE; k < (group + 1) * GROUP_SIZE; ++k) {
        const PartySlot& o = party.slots[size_t(k)];
        if (o.kind != PartySlot::Kind::Empty && classDef(o.cls).role == role) ++count;
    }
    return count;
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
        case ClassId::Schuetze: return LOOK_SCHUETZE_M;
        case ClassId::Bollwerk: return LOOK_BOLLWERK_M;
        case ClassId::Feldscher: return LOOK_FELDSCHER_F;
        case ClassId::Klinge: return LOOK_KLINGE_F;
        case ClassId::Ronin: return LOOK_RONIN_M;
        case ClassId::Count: break;
    }
    return LOOK_SCHUETZE_M;
}

Sex lookSex(int look) {
    if (look >= LOOK_RONIN_M) return look == LOOK_RONIN_F ? Sex::Female : Sex::Male;
    const int first = look % OTHER_SEX_OFFSET;
    const bool firstIsFemale = first == LOOK_FELDSCHER_F || first == LOOK_KLINGE_F;
    const bool other = look >= OTHER_SEX_OFFSET;
    return firstIsFemale != other ? Sex::Female : Sex::Male;
}

int classLook(ClassId cls, Sex sex) {
    if (cls == ClassId::Ronin) return sex == Sex::Female ? LOOK_RONIN_F : LOOK_RONIN_M;
    const int first = classLook(cls);
    return lookSex(first) == sex ? first : first + OTHER_SEX_OFFSET;
}

bool parseSex(const std::string& s, Sex& out) {
    std::string k;
    for (char ch : s) k += char(std::tolower(static_cast<unsigned char>(ch)));
    if (k == "m" || k == "maennlich" || k == "mann") out = Sex::Male;
    else if (k == "w" || k == "f" || k == "weiblich" || k == "frau") out = Sex::Female;
    else return false;
    return true;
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
        const int g = groupOf(i);
        const int gTank = groupRoleCount(party, g, PartyRole::Tank), gHeal = groupRoleCount(party, g, PartyRole::Healer);
        const int healers = targetSize >= RAID_SIZE ? 3 : targetSize > GROUP_SIZE ? 2 : 1;
        if (gTank == 0) cls = ClassId::Bollwerk;
        else if (gHeal == 0) cls = ClassId::Feldscher;
        else if (g > 0 && party.count(PartyRole::Healer) < healers) cls = ClassId::Feldscher;
        else {
            int melee = 0, ranged = 0;
            for (const PartySlot& s : party.slots)
                if (s.kind != PartySlot::Kind::Empty) melee += isMeleeDamage(s.cls), ranged += s.cls == ClassId::Schuetze;
            const uint32_t draw = mix(seed + uint32_t(i) * 0x9e3779b9u);
            const ClassId fighter = draw & 2u ? ClassId::Ronin : ClassId::Klinge;
            if (melee != ranged) cls = melee < ranged ? fighter : ClassId::Schuetze;
            else cls = draw & 1u ? ClassId::Schuetze : fighter;
        }
        int roster = -1;
        for (int r = 0; r < botRosterSize() && roster < 0; ++r) {
            if (ROSTER[r].cls != cls) continue;
            bool used = false;
            for (const PartySlot& s : party.slots) used = used || (s.kind == PartySlot::Kind::Bot && s.roster == r);
            if (!used) roster = r;
        }
        if (roster < 0) break;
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
