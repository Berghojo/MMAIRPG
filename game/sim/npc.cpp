#include "game/sim/npc.hpp"
#include "game/sim/anim_layers.hpp"


#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "engine/core/jobs.hpp"
#include "engine/core/rng.hpp"
#include "game/content/items.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/sim/npc_anim.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;
using PK = CityNav::PoiKind;

namespace {
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 dirOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float hash01(uint32_t h) { return float(h >> 8) * (1.0f / 16777216.0f); }
bool inHours(float h, float a, float b) {  // [a, b) on a 24 h clock, wrapping
    a = std::fmod(a + 48.0f, 24.0f), b = std::fmod(b + 48.0f, 24.0f);
    return a <= b ? (h >= a && h < b) : (h >= a || h < b);
}
double msSince(std::chrono::steady_clock::time_point t0) {  // profiling only, never feeds the sim
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

constexpr float FEAST_DRAWS = 90.0f, FEAST_GUESTS = 0.55f, FEAST_INNER = 3.5f, FEAST_RING = 5.0f, HAZARD_SCARES = 6.5f;
constexpr float RADIUS = 0.32f;
constexpr float SHORTEST_WALK = 0.35f;
constexpr int NODE_TRIES = 12;
constexpr int NODES_SEARCHED_PER_TICK = 8000;
constexpr float LEAVES_UNSEEN = 60.0f;
constexpr float DESERTED_WITHIN = 180.0f, CALM_AGAIN = 320.0f;
constexpr float SHORT_REST = 20.0f;
constexpr float CLOSE_BY = 12.0f;
constexpr float MOVING_OBSTACLE_REACH = 3.0f;
constexpr uint64_t LAMP_ROUND_TICKS = 32;
constexpr int LAMP_MINUTE_SALT = 7919;
constexpr float LAMPS_FROM = 18.2f, LAMPS_SPREAD = 1.4f, LAMPS_LATEST = 20.5f;
constexpr float DAWN_FROM = 5.6f, DAWN_SPREAD = 1.4f, DAWN_LATEST = 8.0f;
constexpr float WATCHED_LAMP_METRES = 45.0f;
constexpr const char* FIRST[] = {"Ada", "Bertram", "Clara", "Detlef", "Edda", "Friedrich", "Greta", "Hugo", "Ilse", "Jakob", "Klara",
                                 "Ludwig", "Magda", "Nikolaus", "Ottilie", "Paul", "Rosa", "Siegfried", "Theda", "Ulrich", "Vera", "Wilhelm"};
constexpr const char* LAST[] = {"Kesselring", "Ventilmann", "Russ", "Kolbe", "Zahnrad", "Messing", "Dampfer", "Schmied", "Nietner",
                                "Brenner", "Kohl", "Stahl", "Funke", "Schieber"};

// ---- barks: [trigger] -> lines; some triggers have role-specific variants
struct Lines {
    NpcTrigger trigger;
    int role;  // -1: any role
    std::initializer_list<const char*> lines;
};
const Lines LINES[] = {
    {NpcTrigger::Greet, -1, {"Guten Tag.", "Moin.", "Dampf auf!", "Ach, hallo!", "Na, auch unterwegs?", "Schoenen Tag noch!"}},
    {NpcTrigger::Greet, int(NpcRole::Guard), {"Guten Tag, Buerger.", "Alles in Ordnung hier?", "Weitergehen, bitte.", "Ich hab Euch im Auge."}},
    {NpcTrigger::Greet, int(NpcRole::Porter), {"Ich gruesse Euch, Buerger.", "Dampf ab. Guten Tag.", "Ich trage eine Ladung."}},
    {NpcTrigger::Greet, int(NpcRole::Urchin), {"He, du da vorne!", "Hast du mal einen Groschen?", "Wetten, ich bin schneller?"}},
    {NpcTrigger::Talk, -1, {"Heute laufen die Kessel wieder heiss.", "Seit die Fabrik Doppelschichten faehrt, sieht man kaum noch die Sonne.",
                            "In der Taverne gibt's warmes Kohlenbrot.", "Passt bei den Ventilen auf, die zischen ohne Vorwarnung."}},
    {NpcTrigger::Talk, int(NpcRole::Vendor), {"Zahnraeder, so gut wie neu! Nur drei Groschen.", "Frisches Oel, gefiltert und nicht gestreckt!",
                                              "Schaut ruhig, schaut! Echtes Messing aus der Oberstadt."}},
    {NpcTrigger::Talk, int(NpcRole::Guard), {"Da draussen treibt sich Gesindel herum. Haltet die Augen offen.", "In meinem Viertel gibt's keinen Aerger.",
                                             "Wenn Euch was Verdaechtiges auffaellt, ab zur Wache damit."}},
    {NpcTrigger::Talk, int(NpcRole::Beggar), {"Habt Ihr eine Muenze fuer einen alten Kesselflicker?", "Frueher hab ich Lokomotiven gebaut..."}},
    {NpcTrigger::Talk, int(NpcRole::Lamplighter), {"Ohne mich waer's hier stockfinster.", "Jede Laterne ist ein kleines Feuer."}},
    {NpcTrigger::Talk, int(NpcRole::Porter), {"Mein Auftrag sind Kisten. Sie sind schwer.", "Mein Kessel braucht Wasser. Spaeter."}},
    {NpcTrigger::Vend, -1, {"Zahnraeder! Federn! Ventile!", "Kohlenbrot, frisch aus dem Ofen!", "Messingknoepfe! Drei Stueck ein Groschen!",
                            "Frisches Oel fuer Mensch und Maschine!", "Brillen und Monokel, gleich hier!", "Heisser Russtee, frisch gebrueht!"}},
    {NpcTrigger::Flee, -1, {"Hilfe! Wachen!", "Lauft! Schnell!", "Sie sind in der Stadt!", "Bloss weg hier!", "Oh nein, nicht schon wieder!"}},
    {NpcTrigger::Flee, int(NpcRole::Porter), {"Gefahr erkannt. Ich ziehe mich zurueck.", "Alarm! Alarm!"}},
    {NpcTrigger::Engage, -1, {"Im Namen der Stadtwache!", "Halt! Keinen Schritt weiter!", "Fuer die Stadt!", "Raus aus meiner Stadt!", "Zu den Waffen!", "Nicht in meinem Viertel!", "Schilde hoch, Knueppel raus!", "Das ist Ruhestoerung!"}},
    {NpcTrigger::Investigate, -1, {"Was war das?", "Da wird gekaempft! Mir nach!", "Ich sehe einmal nach."}},
    {NpcTrigger::Lamp, -1, {"So, jetzt sieht man wieder was.", "Schon wieder Nacht...", "Brenn schoen, Kleine.", "Auf zur naechsten Laterne."}},
    {NpcTrigger::Beg, -1, {"Eine Muenze, bitte...", "Habt Ihr was uebrig?", "Vergelt es Euch Gott."}},
    {NpcTrigger::Play, -1, {"Fang mich doch!", "Ich hab dich!", "Du bist dran!", "Schneller, schneller!"}},
    {NpcTrigger::Carry, -1, {"Bitte ausweichen.", "Ladung unterwegs.", "Vorsicht, die Kiste ist schwer."}},
    {NpcTrigger::Work, -1, {"Dann mal an die Arbeit.", "Endlich Feierabend!", "Ich muss los, die Schicht faengt an."}},
    {NpcTrigger::StepAside, -1, {"Verzeihung.", "Pass doch auf!", "Oh, Entschuldigung!", "Hoppla!"}},
    {NpcTrigger::StepAside, int(NpcRole::Porter), {"Zusammenstoss vermieden.", "Bitte macht Platz."}},
    {NpcTrigger::Smashed, -1, {"He! Spinnt Ihr?!", "Das war fast neu!", "Und wer bezahlt mir das?", "Haende weg davon!", "Habt Ihr noch alle Zahnraeder beisammen?!"}},
    {NpcTrigger::Mend, -1, {"Immer muss ich alles flicken!", "Schon wieder kaputt? Ich fass es nicht!", "Das darf doch nicht wahr sein!",
                            "Helden! Nichts als Aerger mit denen!", "Andere hauen drauf, und ich darf schuften!", "Und das kurz vor Feierabend!"}},
    {NpcTrigger::Mended, -1, {"So! Und jetzt Finger weg!", "Noch einmal, und ich hole die Wache!", "Wehe, das geht wieder kaputt!"}},
    {NpcTrigger::InTheWay, -1, {"Aus dem Weg, ich arbeite hier!"}},
};

NpcPosture spotPosture(SpotKind k) {
    switch (k) {
        case SpotKind::Seat: return NpcPosture::Sit;
        case SpotKind::Counter:
        case SpotKind::Craft: return NpcPosture::Vend;
        case SpotKind::Browse: return NpcPosture::Look;
        default: return NpcPosture::Stand;
    }
}

bool interiorWallClear(const BuildingInterior& in, Vec2 a, Vec2 b) {
    const Vec2 d = b - a;
    const float len = length(d);
    const int steps = std::max(1, int(std::ceil(len / 0.35f)));
    for (int i = 0; i <= steps; ++i) {
        const Vec2 q = a + d * (float(i) / float(steps));
        if (in.wallBlocked(q.x, q.y, 0.20f)) return false;
    }
    return true;
}

constexpr const char* INDOOR_LINES[] = {
    "Willkommen! Setzt Euch doch.",
    "Schoen warm am Kamin, was? Draussen zieht's.",
    "Russtee und warmes Brot sind gleich fertig.",
    "Seht Euch ruhig die Regale an.",
    "Oben im zweiten Stock ist es herrlich ruhig.",
    "Heute laeuft die Werkbank wie geschmiert.",
    "Ein gutes Buch und Lampenlicht. Was will man mehr?",
    "Kommt rein, macht's Euch gemuetlich!",
};
}

namespace {
bool mendsStreets(NpcRole role) { return role == NpcRole::Worker || role == NpcRole::Loiterer || role == NpcRole::Vendor; }

bool npcSays(NpcRole role, NpcTrigger trigger) {
    using T = NpcTrigger;
    using R = NpcRole;
    switch (trigger) {
        case T::Greet:
        case T::Talk:
        case T::StepAside: return true;
        case T::Vend: return role == R::Vendor;
        case T::Flee: return role != R::Guard;
        case T::Engage:
        case T::Investigate: return role == R::Guard;
        case T::Lamp: return role == R::Lamplighter;
        case T::Beg: return role == R::Beggar;
        case T::Play: return role == R::Urchin;
        case T::Carry: return role == R::Porter;
        case T::Work: return role == R::Worker;
        case T::Smashed: return mendsStreets(role) || role == R::Beggar || role == R::Lamplighter;
        case T::Mend:
        case T::Mended:
        case T::InTheWay: return mendsStreets(role);
        default: return false;
    }
}

bool welcomesIndoors(NpcRole role, NpcTrigger trigger) {
    const bool greeting = trigger == NpcTrigger::Greet || trigger == NpcTrigger::Talk || trigger == NpcTrigger::Vend;
    return greeting && role != NpcRole::Porter && role != NpcRole::Urchin;
}

const Lines* linesFor(NpcRole role, NpcTrigger trigger) {
    const Lines* best = nullptr;
    for (const Lines& l : LINES)
        if (l.trigger == trigger && (l.role == int(role) || (l.role < 0 && !best))) best = &l;
    return best;
}
}

std::vector<std::string> npcBarkTexts() {
    std::vector<std::string> texts;
    for (const Lines& of : LINES) texts.insert(texts.end(), of.lines.begin(), of.lines.end());
    texts.insert(texts.end(), std::begin(INDOOR_LINES), std::end(INDOOR_LINES));
    return texts;
}

std::vector<std::string> npcBarkTexts(NpcRole role) {
    std::vector<std::string> texts;
    bool indoors = false;
    for (int t = 0; t < int(NpcTrigger::Count); ++t) {
        const NpcTrigger trigger = NpcTrigger(t);
        if (!npcSays(role, trigger)) continue;
        if (const Lines* of = linesFor(role, trigger)) texts.insert(texts.end(), of->lines.begin(), of->lines.end());
        indoors = indoors || welcomesIndoors(role, trigger);
    }
    if (indoors) texts.insert(texts.end(), std::begin(INDOOR_LINES), std::end(INDOOR_LINES));
    return texts;
}

// ------------------------------------------------------------------ looks

int npcLookVariants(NpcRole r) { return npcWardrobe(r).variants; }

Appearance npcVariantLook(NpcRole r, int v) { return composeNpcLook(r, v); }

Appearance npcLook(NpcRole r, uint32_t seed) {
    Appearance a = npcVariantLook(r, npcVariantOf(r, seed));
    Rng rng(seed * 2246822519u + 77u);
    for (int c = 0; c < C_COUNT; ++c) a.colours[size_t(c)] = uint8_t(rng.nextU32() % uint32_t(paletteSize(ColourSlot(c), a.species)));
    auto col = [&](ColourSlot c, int v) { a.colours[c] = uint8_t(std::min(v, paletteSize(c, a.species) - 1)); };
    if (r == NpcRole::Guard) col(C_CLOTH, 3), col(C_CLOTH2, 1), col(C_LEATHER, 0), col(C_METAL, 1), col(C_TRIM, 0), col(C_GLOW, 3);
    if (r == NpcRole::Lamplighter) col(C_CLOTH, 0), col(C_CLOTH2, 0), col(C_METAL, 2), col(C_GLOW, 0);
    if (r == NpcRole::Beggar) col(C_CLOTH, 7), col(C_CLOTH2, 10);
    col(C_LIPS, 0);
    // semi-random piece colours: civilians mix garments that were not bought together (each piece keeps the wearer's
    // colours, or gets its own main colour and now and then its own fittings); uniforms stay uniform
    if (r != NpcRole::Guard && r != NpcRole::Lamplighter)
        for (int e = 0; e < EQ_ARMOUR_SLOTS; ++e) {
            const uint32_t roll = rng.nextU32();
            if (!a.equipment[size_t(e)] || roll % 100 >= 45) continue;
            const auto ch = pieceChannels(a.equipment[size_t(e)]);
            a.pieceColours[size_t(e)][0] = uint8_t(1 + rng.nextU32() % uint32_t(paletteSize(colourOf(ch[0]), a.species)));
            if (roll % 100 < 12) a.pieceColours[size_t(e)][1] = uint8_t(1 + rng.nextU32() % uint32_t(paletteSize(colourOf(ch[1]), a.species)));
        }
    return a;
}

const char* npcRoleName(NpcRole r) {
    static constexpr const char* N[] = {"ARBEITER", "HAENDLER", "LATERNENANZUENDER", "STADTWACHE", "BETTLER", "FLANEUR", "GASSENKIND", "TRAEGERAUTOMAT"};
    return r < NpcRole::Count ? N[int(r)] : "?";
}

const char* npcActivityName(NpcActivity a) {
    static constexpr const char* N[] = {"ZUHAUSE", "ARBEIT", "ESSEN", "BUMMELN", "SITZEN", "VERKAUFEN", "LATERNEN", "STREIFE", "POSTEN",
                                        "BETTELN", "SPIELEN", "TRAGEN", "NACHSEHEN", "KAMPF", "FLUCHT", "AM BODEN", "REPARIEREN", "ZWANGSARBEIT"};
    return a < NpcActivity::Count ? N[int(a)] : "?";
}

bool RuleMind::respond(const NpcSituation& s, NpcReply& out) {
    if (s.indoors && welcomesIndoors(s.role, s.trigger)) {
        out.text = INDOOR_LINES[hashU32(s.seed) % std::size(INDOOR_LINES)];
        out.duration = std::clamp(1.6f + float(out.text.size()) * 0.06f, 2.0f, 5.0f);
        out.intent = NpcActivity::Count;
        return true;
    }
    const Lines* best = linesFor(s.role, s.trigger);
    if (!best) return false;
    out.text = *(best->lines.begin() + hashU32(s.seed) % best->lines.size());
    out.duration = std::clamp(1.6f + float(out.text.size()) * 0.06f, 2.0f, 5.0f);
    out.intent = NpcActivity::Count;
    if (s.trigger == NpcTrigger::Talk && s.role == NpcRole::Urchin) out.intent = NpcActivity::Play;  // runs off
    return true;
}

// ------------------------------------------------------------------ schedule (utility AI)

NpcActivity NpcSim::scheduleActivity(NpcRole role, float shift, float h, const NpcNeeds& nd, NpcActivity current, uint32_t noise) {
    using A = NpcActivity;
    const bool night = inHours(h, 22.5f, 5.5f), evening = inHours(h, 18.0f, 22.5f);
    const bool onShift = inHours(h, shift, shift + 8.0f), lunch = inHours(h, shift + 4.0f, shift + 4.6f);
    const bool dusk = inHours(h, 17.6f, 20.5f), dawn = inHours(h, 5.6f, 7.0f);
    float score[int(A::Count)] = {};
    auto set = [&](A a, float v) { score[int(a)] = v; };
    const float hungry = nd.hunger, tired = 1.0f - nd.energy, lonely = nd.social;
    switch (role) {
        case NpcRole::Worker:
            set(A::Work, onShift && !lunch ? 1.0f : 0.0f);
            set(A::Eat, lunch ? 1.2f : onShift ? 0.0f : (evening ? 0.45f : 0.1f) + hungry * 0.6f);
            set(A::Home, !onShift && night ? 1.1f : 0.05f + tired * 0.5f * !onShift);
            set(A::Stroll, onShift ? 0.0f : 0.45f + lonely * 0.3f);
            set(A::Sit, onShift ? 0.0f : 0.3f + tired * 0.4f);
            break;
        case NpcRole::Vendor:
            set(A::Vend, inHours(h, 7.0f, 19.5f) ? 1.0f : 0.0f);
            set(A::Eat, evening ? 0.6f + hungry * 0.3f : 0.0f);
            set(A::Home, night ? 1.1f : 0.1f);
            set(A::Stroll, 0.2f);
            break;
        case NpcRole::Lamplighter:
            set(A::LightLamps, dusk || dawn ? 1.3f : 0.0f);
            set(A::Home, inHours(h, 21.0f, 5.6f) ? 1.0f : 0.1f + tired * 0.4f);
            set(A::Stroll, 0.45f);
            set(A::Sit, 0.3f + tired * 0.3f);
            set(A::Eat, 0.1f + hungry * 0.6f);
            break;
        case NpcRole::Guard:  // the watch never sleeps: shifts are modelled by patrol/post alternation
            set(A::Patrol, 0.7f);
            set(A::Post, 0.62f);
            break;
        case NpcRole::Beggar:
            set(A::Beg, inHours(h, 6.5f, 23.0f) ? 0.85f : 0.0f);
            set(A::Sit, night ? 0.9f : 0.2f);  // sleeps on a bench
            set(A::Stroll, 0.25f);
            break;
        case NpcRole::Loiterer:
            set(A::Stroll, inHours(h, 8.0f, 23.0f) ? 0.6f + lonely * 0.2f : 0.0f);
            set(A::Sit, inHours(h, 8.0f, 23.0f) ? 0.45f + tired * 0.3f : 0.0f);
            set(A::Eat, (inHours(h, 11.5f, 13.5f) || evening ? 0.5f : 0.1f) + hungry * 0.5f);
            set(A::Home, inHours(h, 23.0f, 8.0f) ? 1.0f : 0.05f);
            break;
        case NpcRole::Urchin:
            set(A::Play, inHours(h, 7.5f, 20.5f) ? 0.9f : 0.0f);
            set(A::Home, inHours(h, 20.5f, 7.5f) ? 1.0f : 0.0f);
            set(A::Eat, hungry * 0.5f);
            break;
        case NpcRole::Porter:
            set(A::Carry, inHours(h, 2.0f, 4.0f) ? 0.0f : 1.0f);
            set(A::Home, inHours(h, 2.0f, 4.0f) ? 1.0f : 0.0f);  // maintenance shed
            break;
        default: break;
    }
    // considerations multiply into one score; hysteresis keeps the current choice unless clearly beaten
    A best = current;
    float bestScore = -1;
    for (int a = 0; a < int(A::Investigate); ++a) {
        if (score[a] <= 0) continue;
        float s = score[a] + (hash01(hashCombine(noise, a)) - 0.5f) * 0.16f;
        if (A(a) == current) s *= 1.25f;
        if (s > bestScore) bestScore = s, best = A(a);
    }
    return bestScore > 0 ? best : A::Stroll;
}

// ------------------------------------------------------------------ setup

NpcSim::NpcSim(const CityNav& nav, uint32_t seed, NpcWorld world) : nav_(nav), seed_(seed), world_(std::move(world)) {
    const auto& pois = nav_.data().pois;
    lampLit_.assign(pois.size(), 0);
    seats_.assign(pois.size(), {0, 0});
    if (world_.city) {
        indoorOccupants_.resize(world_.city->interiors.size());
        for (size_t b = 0; b < world_.city->interiors.size(); ++b)
            indoorOccupants_[b].assign(world_.city->interiors[b].spots.size(), 0);
    }
    // lamp tour: greedy nearest neighbour from the first lamp (deterministic)
    std::vector<int> lamps;
    for (size_t i = 0; i < pois.size(); ++i)
        if (pois[i].kind == PK::LampPost) lamps.push_back(int(i));
    if (!lamps.empty()) {
        std::vector<char> used(lamps.size(), 0);
        size_t cur = 0;
        used[0] = 1;
        lampTour_.push_back(lamps[0]);
        for (size_t k = 1; k < lamps.size(); ++k) {
            size_t best = 0;
            float bd = 1e30f;
            for (size_t j = 0; j < lamps.size(); ++j)
                if (!used[j]) {
                    const float d = length(pois[size_t(lamps[j])].pos - pois[size_t(lamps[cur])].pos);
                    if (d < bd) bd = d, best = j;
                }
            used[best] = 1;
            cur = best;
            lampTour_.push_back(lamps[best]);
        }
    }
    // the open square spanned by the plaza nodes (free points for strolling and loitering)
    for (int i = 0; i < nav_.nodeCount(); ++i)
        if (nav_.data().nodes[size_t(i)].kind == CityNav::NodeKind::Plaza) {
            const Vec2 p = nav_.nodePos(i);
            plazaLo_ = {std::min(plazaLo_.x, p.x), std::min(plazaLo_.y, p.y)};
            plazaHi_ = {std::max(plazaHi_.x, p.x), std::max(plazaHi_.y, p.y)};
            plazaNodes_.push_back(i);
        }
}

Vec2 NpcSim::plazaPoint(uint32_t h) const {
    if (plazaNodes_.empty()) {
        const int n = nav_.nodeCount();
        if (n <= 0) return {};
        const int start = int(h % uint32_t(n));
        for (int i = 0; i < n; ++i) {
            const int idx = (start + i) % n;
            if (nav_.data().nodes[size_t(idx)].kind != CityNav::NodeKind::Indoor) return nav_.nodePos(idx);
        }
        return nav_.nodePos(start);
    }
    const Vec2 lo = plazaLo_ - Vec2{3, 3}, hi = plazaHi_ + Vec2{3, 3};
    for (int t = 0; t < 8; ++t) {
        const uint32_t k = hashU32(h + uint32_t(t) * 0x9e3779b9u);
        const Vec2 p{lo.x + (hi.x - lo.x) * hash01(k), lo.y + (hi.y - lo.y) * hash01(k >> 7 ^ 0x5bd1e995u)};
        if ((!world_.blocked || !world_.blocked(p.x, p.y)) && (!world_.reachable || world_.reachable(p.x, p.y))) return p;
    }
    return nav_.nodePos(plazaNodes_[h % plazaNodes_.size()]);
}

Vec2 NpcSim::clearGoal(Vec2 goal, Vec2 anchor) const {
    if (!world_.blocked) return goal;
    auto free = [&](Vec2 p) { return !world_.blocked(p.x, p.y); };
    auto ok = [&](Vec2 p) { return free(p) && (!world_.reachable || world_.reachable(p.x, p.y)); };
    if (ok(goal)) return goal;
    for (int pass = 0; pass < 2; ++pass)  // reachable and free, else at least free (the reach mask is a coarse 1 m grid)
        for (int k = 1; k <= 8; ++k) {
            const Vec2 p = goal + (anchor - goal) * (float(k) / 8.0f);
            if (pass == 0 ? ok(p) : free(p)) return p;
        }
    return anchor;
}

bool NpcSim::clearLine(Vec2 a, Vec2 b, float maxLen) const {
    if (!world_.blocked) return true;
    const Vec2 d = b - a;
    const float len = std::min(length(d), maxLen);
    if (len < 1e-3f) return true;
    const Vec2 u = d * (1.0f / length(d));
    const int steps = int(std::ceil(len / 0.35f));
    for (int k = 1; k <= steps; ++k) {
        const Vec2 p = a + u * (len * float(k) / float(steps));
        if (world_.blocked(p.x, p.y)) return false;
    }
    return true;
}

void NpcSim::releaseSeat(Npc& n) {
    if (n.poi >= 0 && n.seat >= 0 && n.activity != NpcActivity::Vend) {
        auto& s = seats_[size_t(n.poi)][size_t(n.seat)];
        if (s == n.id) s = 0;
    }
    if (n.activity != NpcActivity::Vend) n.seat = -1;
}

void NpcSim::releaseIndoorSpot(Npc& n) {
    if (n.building >= 0 && size_t(n.building) < indoorOccupants_.size() && n.indoorSpot >= 0 &&
        size_t(n.indoorSpot) < indoorOccupants_[size_t(n.building)].size()) {
        int& occ = indoorOccupants_[size_t(n.building)][size_t(n.indoorSpot)];
        if (occ == n.id) occ = 0;
    }
    n.indoorSpot = -1;
}

bool NpcSim::closed(int building) const { return std::find(closed_.begin(), closed_.end(), building) != closed_.end(); }

void NpcSim::closeBuildings(std::vector<int> buildings) {
    if (buildings == closed_) return;
    closed_ = std::move(buildings);
    for (Npc& n : npcs_)
        if (n.indoors && closed(n.building)) setActivity(n, NpcActivity::Flee, hour_);
}

int NpcSim::claimIndoorSpot(int building, int npcId, uint32_t h, int preferFloor) {
    if (closed(building)) return -1;
    if (!world_.city || building < 0 || size_t(building) >= world_.city->interiors.size()) return -1;
    const auto& spots = world_.city->interiors[size_t(building)].spots;
    if (size_t(building) >= indoorOccupants_.size() || spots.empty()) return -1;
    auto& occ = indoorOccupants_[size_t(building)];
    if (occ.size() != spots.size()) return -1;
    const size_t n = spots.size();
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 0 && preferFloor < 0) continue;
        for (size_t k = 0; k < n; ++k) {
            const size_t idx = (k + size_t(h)) % n;
            if (occ[idx] != 0) continue;
            if (pass == 0 && int(spots[idx].floor) != preferFloor) continue;
            occ[idx] = npcId;
            return int(idx);
        }
    }
    return -1;
}

void NpcSim::buildIndoorPath(Npc& n, int spotIdx) {
    n.path.clear();
    if (!world_.city || n.building < 0 || size_t(n.building) >= world_.city->interiors.size()) return;
    const BuildingInterior& in = world_.city->interiors[size_t(n.building)];
    if (spotIdx < 0 || size_t(spotIdx) >= in.spots.size()) return;
    const IndoorSpot& sp = in.spots[size_t(spotIdx)];
    Vec2 cur = n.pos;
    if (!in.inner.contains(cur.x, cur.y) && !in.doors.empty()) {
        const InteriorDoor* bestD = nullptr;
        float bd = 1e9f;
        for (const InteriorDoor& d : in.doors)
            if (d.exterior && length(d.pos - cur) < bd) bd = length(d.pos - cur), bestD = &d;
        if (bestD) {
            cur = bestD->pos - bestD->normal * 0.7f;
            n.path.push_back(cur);
        }
    }
    if (sp.floor != n.indoorFloor && !in.stairs.empty()) {
        const StairFlight& sf = in.stairs[0];
        const Vec2 dir = normalize(sf.top - sf.bottom);
        const Vec2 entry0 = sf.bottom - dir * 0.45f;
        const Vec2 entry1 = sf.top + dir * 0.55f;
        if (n.indoorFloor == 0 && sp.floor == 1) {
            if (!interiorWallClear(in, cur, entry0))
                for (const InteriorDoor& d : in.doors)
                    if (!d.exterior && interiorWallClear(in, cur, d.pos) && interiorWallClear(in, d.pos, entry0)) {
                        n.path.push_back(d.pos);
                        break;
                    }
            n.path.push_back(entry0);
            n.path.push_back(sf.bottom);
            n.path.push_back(sf.top);
            n.path.push_back(entry1);
            cur = entry1;
        } else if (n.indoorFloor == 1 && sp.floor == 0) {
            n.path.push_back(entry1);
            n.path.push_back(sf.top);
            n.path.push_back(sf.bottom);
            n.path.push_back(entry0);
            cur = entry0;
        }
    }
    const Vec2 dst{sp.pos.x, sp.pos.z};
    if (sp.floor == 0 && !interiorWallClear(in, cur, dst)) {
        for (const InteriorDoor& d : in.doors)
            if (!d.exterior && interiorWallClear(in, cur, d.pos) && interiorWallClear(in, d.pos, dst)) {
                n.path.push_back(d.pos);
                break;
            }
    }
    n.path.push_back(dst);
    n.pathIndex = 0;
}

void NpcSim::enterBuilding(Npc& n, int building, int spotIdx, bool teleport) {
    releaseIndoorSpot(n);
    if (!world_.city || building < 0 || size_t(building) >= world_.city->interiors.size()) return;
    const auto& spots = world_.city->interiors[size_t(building)].spots;
    if (spotIdx < 0 || size_t(spotIdx) >= spots.size()) return;
    indoorOccupants_[size_t(building)][size_t(spotIdx)] = n.id;
    const IndoorSpot& sp = spots[size_t(spotIdx)];
    n.indoors = true;
    n.hidden = false;
    n.building = building;
    n.indoorSpot = spotIdx;
    n.goal = {sp.pos.x, sp.pos.z};
    n.goalYaw = sp.yaw;
    n.idle = 14.0f + float(roll(n, 201) % 18);
    n.stuck = 0, n.stuckIndex = -1, n.unstick = 0, n.ghost = 0, n.giveUp = false;
    if (teleport) {
        n.indoorFloor = sp.floor;
        n.pos = n.goal;
        n.y = world_.city->buildings[size_t(building)].baseY + sp.pos.y;
        n.yaw = sp.yaw;
        n.vel = {0, 0};
        n.speed = 0;
        n.arrived = true;
        n.reached = false;
        n.wantPath = false;
        n.path.clear();
        n.posture = spotPosture(sp.kind);
        n.anchored = sp.kind == SpotKind::Seat || sp.kind == SpotKind::Counter;
    } else {
        if (!world_.city->interiors[size_t(building)].inner.contains(n.pos.x, n.pos.y)) n.indoorFloor = 0;
        n.arrived = false;
        n.reached = false;
        n.anchored = false;
        n.wantPath = false;
        n.posture = NpcPosture::Stand;
        buildIndoorPath(n, spotIdx);
    }
}

void NpcSim::leaveBuilding(Npc& n) {
    releaseIndoorSpot(n);
    if (world_.city && n.building >= 0 && size_t(n.building) < world_.city->interiors.size()) {
        const BuildingInterior& in = world_.city->interiors[size_t(n.building)];
        for (const InteriorDoor& d : in.doors)
            if (d.exterior) {
                n.pos = d.pos + d.normal * 0.9f;
                n.y = world_.city->groundAt(n.pos.x, n.pos.y);
                break;
            }
    }
    n.indoors = false;
    n.building = -1;
    n.indoorFloor = 0;
    n.anchored = false;
}

uint32_t NpcSim::roll(const Npc& n, uint32_t salt) const { return hash3(seed_ ^ n.seed, int32_t(n.decisions), int32_t(salt), n.id); }

Npc* NpcSim::find(int id) {
    for (Npc& n : npcs_)
        if (n.id == id) return &n;
    return nullptr;
}

int NpcSim::randomPoi(const Npc& n, PK kind, uint32_t salt, float maxDist) const {
    const auto& pois = nav_.data().pois;
    int count = 0;
    for (const auto& p : pois) count += p.kind == kind && length(p.pos - n.pos) <= maxDist;
    if (count == 0) {
        if (maxDist < 1e8f) return randomPoi(n, kind, salt);
        return -1;
    }
    int pick = int(roll(n, salt) % uint32_t(count));
    for (size_t i = 0; i < pois.size(); ++i)
        if (pois[i].kind == kind && length(pois[i].pos - n.pos) <= maxDist && pick-- == 0) return int(i);
    return -1;
}

bool NpcSim::inside(NpcActivity a, NpcRole r) const {
    return a == NpcActivity::Home || a == NpcActivity::Eat || (a == NpcActivity::Work && r == NpcRole::Worker) ||
           (a == NpcActivity::Flee && r != NpcRole::Guard);
}

Vec2 NpcSim::standPoint(const Npc& n, int poi, float& yaw) const {
    const CityNav::Poi& p = nav_.data().pois[size_t(poi)];
    yaw = p.facing;
    const Vec2 f = dirOf(p.facing), right{f.y, -f.x};
    const float jitter = (hash01(hashCombine(n.seed, poi)) - 0.5f);
    switch (p.kind) {
        case PK::Bench: {  // seat: the bench prop sits 0.7 m behind the POI, two places
            const float sx = n.seat == 1 ? -0.42f : 0.42f;
            return p.pos - f * 0.62f + right * sx;
        }
        case PK::MarketStall:
            if (n.activity == NpcActivity::Vend) {  // behind the counter, facing the customers
                yaw = p.facing + PI;
                return p.pos + f * 2.05f;
            }
            return p.pos + right * (jitter * 2.0f);  // a customer in front of the counter
        case PK::LampPost: {
            const Vec2 toNode = p.node >= 0 ? normalize(nav_.nodePos(p.node) - p.pos) : f;
            yaw = std::atan2(-toNode.x, -toNode.y);
            return p.pos + toNode * 0.75f;
        }
        case PK::TramStop: return p.pos + right * (jitter * 3.0f) - f * 0.3f;
        default: return p.pos;
    }
}

int NpcSim::spawn(NpcRole role, Vec2 at, float hour) {
    Npc n;
    n.id = nextId_++;
    n.role = role;
    n.seed = hash2(seed_, n.id, int(role));
    n.name = role == NpcRole::Porter ? "Traeger " + std::to_string(n.seed % 90 + 10) + "-" + char('A' + n.seed % 26)
                                     : std::string(FIRST[n.seed % std::size(FIRST)]) + " " + LAST[(n.seed >> 8) % std::size(LAST)];
    n.pos = at;
    n.y = world_.height ? world_.height(at.x, at.y) : 0.0f;
    n.yaw = hash01(hashU32(n.seed)) * 2 * PI;
    n.side = n.seed & 1 ? 1.0f : -1.0f;
    n.walkPhase = hash01(hashU32(n.seed ^ 77u));
    n.needs.hunger = 0.15f + 0.4f * hash01(hashU32(n.seed ^ 1u));
    n.needs.energy = 0.55f + 0.4f * hash01(hashU32(n.seed ^ 2u));
    n.needs.social = 0.2f + 0.5f * hash01(hashU32(n.seed ^ 3u));
    n.thinkTimer = hash01(hashU32(n.seed ^ 4u)) * 0.5f;  // staggered
    static constexpr float SHIFTS[] = {6, 6, 7, 8, 14, 22};
    n.shift = SHIFTS[(n.seed >> 4) % std::size(SHIFTS)];
    const auto& pois = nav_.data().pois;
    // home: a door near the spawn; workplace by role
    n.home = randomPoi(n, (n.seed >> 3) % 2 ? PK::TavernDoor : PK::WorkshopDoor, 11, 120.0f);
    if (n.home < 0) n.home = randomPoi(n, PK::TavernDoor, 12);
    switch (role) {
        case NpcRole::Worker: n.work = randomPoi(n, (n.seed >> 5) % 3 ? PK::FactoryGate : PK::WorkshopDoor, 13); break;
        case NpcRole::Vendor: {  // a stall nobody else sells at
            for (size_t i = 0; i < pois.size() && n.work < 0; ++i) {
                const size_t k = (i + n.seed) % pois.size();
                if (pois[k].kind == PK::MarketStall && seats_[k][0] == 0) n.work = int(k);
            }
            if (n.work >= 0) seats_[size_t(n.work)][0] = n.id;
            break;
        }
        case NpcRole::Guard: n.work = randomPoi(n, PK::GuardPost, 14); break;
        case NpcRole::Porter:
            n.work = randomPoi(n, (n.seed >> 5) % 2 ? PK::FactoryGate : PK::WorkshopDoor, 15);
            n.drop = randomPoi(n, PK::MarketStall, 16);
            if (n.drop < 0) n.drop = randomPoi(n, PK::TramStop, 17);
            break;
        default: break;
    }
    npcs_.push_back(n);
    statics_.emplace_back();
    staticsAt_.push_back({1e9f, 1e9f});
    Npc& m = npcs_.back();
    hour_ = hour;
    setActivity(m, scheduleActivity(role, m.shift, hour, m.needs, NpcActivity::Count, roll(m, 1)), hour);
    return m.id;
}

void NpcSim::populate(int count, float hour, NpcRoleMix mix) {
    if (nav_.empty() || count <= 0) return;
    const auto& pois = nav_.data().pois;
    int stalls = 0;
    for (const auto& p : pois) stalls += p.kind == PK::MarketStall;
    if (inHours(hour, 18.0f, 5.6f))
        for (size_t i = 0; i < pois.size(); ++i)
            if (pois[i].kind == PK::LampPost) lampLit_[i] = 1;
    std::vector<NpcRole> roles;
    auto add = [&](NpcRole r, int k) {
        for (int i = 0; i < k && int(roles.size()) < count; ++i) roles.push_back(r);
    };
    add(NpcRole::Vendor, std::min(stalls, mix.vendor > 0 ? std::max(1, count * mix.vendor / 100) : 0));
    add(NpcRole::Guard, mix.guard > 0 ? std::max(1, count * mix.guard / 100) : 0);
    add(NpcRole::Lamplighter, std::clamp(count / 80, 1, 4));
    add(NpcRole::Porter, count * mix.porter / 100);
    add(NpcRole::Urchin, count * mix.urchin / 100);
    add(NpcRole::Beggar, count * mix.beggar / 100);
    add(NpcRole::Loiterer, count * mix.loiterer / 100);
    add(NpcRole::Worker, count);
    std::vector<int> starts;
    for (int i = 0; i < nav_.nodeCount(); ++i) {
        const auto k = nav_.data().nodes[size_t(i)].kind;
        if (k == CityNav::NodeKind::Plaza || k == CityNav::NodeKind::Sidewalk || k == CityNav::NodeKind::Street) {
            starts.push_back(i);
            if (k == CityNav::NodeKind::Plaza) starts.push_back(i), starts.push_back(i);
        }
    }
    if (starts.empty())
        for (int i = 0; i < nav_.nodeCount(); ++i)
            if (nav_.data().nodes[size_t(i)].kind != CityNav::NodeKind::Indoor) starts.push_back(i);
    const int indoorTarget = (world_.city && !world_.city->interiors.empty()) ? (count * 38 / 100) : 0;
    const int outdoorCount = count - indoorTarget;
    for (int i = 0; i < outdoorCount && i < int(roles.size()); ++i) {
        const uint32_t h = hash2(seed_, i, 991);
        const int node = starts[h % starts.size()];
        Vec2 at = nav_.nodePos(node) + Vec2{hash01(h >> 3) - 0.5f, hash01(h >> 11) - 0.5f} * 3.0f;
        if ((world_.blocked && world_.blocked(at.x, at.y)) || (world_.reachable && !world_.reachable(at.x, at.y))) at = nav_.nodePos(node);
        const uint32_t share = roles[size_t(i)] == NpcRole::Loiterer || roles[size_t(i)] == NpcRole::Urchin ? 60u : roles[size_t(i)] == NpcRole::Worker ? 25u : 0u;
        if (hash2(seed_, i, 992) % 100 < share) at = plazaPoint(hash2(seed_, i, 993));
        spawn(roles[size_t(i)], at, hour);
    }
    if (indoorTarget > 0) {
        const auto& ins = world_.city->interiors;
        std::vector<int> order;
        order.reserve(ins.size());
        const size_t head = std::min<size_t>(24, ins.size());
        for (size_t b = 0; b < head; ++b)
            if (ins[b].walkable() && !ins[b].spots.empty()) order.push_back(int(b));
        std::vector<int> rest;
        const Vec2 pc = world_.city->plaza.center();
        for (size_t b = head; b < ins.size(); ++b)
            if (ins[b].walkable() && !ins[b].spots.empty()) rest.push_back(int(b));
        std::sort(rest.begin(), rest.end(), [&](int a, int b) {
            return length(world_.city->buildings[size_t(a)].r.center() - pc) < length(world_.city->buildings[size_t(b)].r.center() - pc);
        });
        order.insert(order.end(), rest.begin(), rest.end());
        int placed = 0;
        for (int pass = 0; pass < 4 && placed < indoorTarget && !order.empty(); ++pass) {
            const int perBldg = pass == 0 ? 3 : 2;
            for (int b : order) {
                for (int k = 0; k < perBldg && placed < indoorTarget; ++k) {
                    const uint32_t h = hash2(seed_, b * 17 + k, 701 + pass);
                    const int prefer = (ins[size_t(b)].hasUpperFloor && (k % 2 == 1)) ? 1 : 0;
                    const int sp = claimIndoorSpot(b, nextId_, h, prefer);
                    if (sp < 0) break;
                    const NpcRole r = (placed % 5 == 0) ? NpcRole::Vendor : (placed % 3 == 0) ? NpcRole::Loiterer : NpcRole::Worker;
                    const IndoorSpot& isp = ins[size_t(b)].spots[size_t(sp)];
                    const int id = spawn(r, {isp.pos.x, isp.pos.z}, hour);
                    if (Npc* npc = find(id)) {
                        npc->activity = NpcActivity::Home;
                        npc->commit = 55.0f + float(roll(*npc, 205) % 60);
                        enterBuilding(*npc, b, sp, true);
                    }
                    ++placed;
                }
            }
        }
    }
}

void NpcSim::setActivity(Npc& n, NpcActivity a, float hour) {
    releaseSeat(n);
    if (n.hidden && !inside(a, n.role)) n.hidden = false;
    if (n.indoors) {
        if (!inside(a, n.role)) {
            leaveBuilding(n);
        } else {
            n.activity = a;
            n.activityTime = 0;
            n.commit = 35.0f + float(roll(n, 2) % 35);
            const int prefer = (world_.city && n.building >= 0 && world_.city->interiors[size_t(n.building)].hasUpperFloor) ? (1 - int(n.indoorFloor)) : 0;
            const int sp = claimIndoorSpot(n.building, n.id, roll(n, 206), prefer);
            if (sp >= 0) enterBuilding(n, n.building, sp, false);
            return;
        }
    }
    const bool wasWork = n.activity == NpcActivity::Work;
    n.activity = a;
    n.activityTime = 0;
    n.commit = 25.0f + float(roll(n, 2) % 30);
    n.seat = -1;
    n.anchored = false;
    n.posture = NpcPosture::Stand;
    n.postureTime = 0;
    n.decisions++;
    if (a == NpcActivity::Work && n.role == NpcRole::Worker && !n.hidden) n.pending = NpcTrigger::Work;
    if (wasWork && a != NpcActivity::Work && n.role == NpcRole::Worker) n.pending = NpcTrigger::Work;
    chooseDestination(n, hour);
}

int NpcSim::nodeAround(const Npc& n, Vec2 centre, float nearest, float farthest, uint32_t salt) {
    scratchGoals_.clear();
    nav_.nodesNear(centre, farthest, scratchGoals_);
    int best = nav_.nearestNode(n.pos);
    float longest = 0;
    for (int t = 0; t < NODE_TRIES && !scratchGoals_.empty(); ++t) {
        const int node = scratchGoals_[roll(n, salt + uint32_t(t)) % scratchGoals_.size()];
        const auto kind = nav_.data().nodes[size_t(node)].kind;
        if (kind == CityNav::NodeKind::Indoor || kind == CityNav::NodeKind::Door) continue;
        const float walk = length(nav_.nodePos(node) - n.pos);
        if (walk > longest) longest = walk, best = node;
        if (walk >= nearest) return node;
    }
    return best;
}

void NpcSim::chooseDestination(Npc& n, float hour) {
    using A = NpcActivity;
    const auto& pois = nav_.data().pois;
    n.arrived = n.reached = false;
    n.poi = -1;
    n.idle = 0;
    n.wantPath = true;
    n.path.clear();
    n.pathIndex = 0;
    n.goalYaw = n.yaw;
    n.stuck = 0, n.stuckIndex = -1, n.unstick = 0, n.ghost = 0, n.giveUp = false;
    auto toPoi = [&](int p) {
        if (p < 0) return false;
        n.poi = p;
        n.goal = standPoint(n, p, n.goalYaw);
        return true;
    };
    auto toNode = [&](int node) {
        n.goal = nav_.nodePos(node) + Vec2{hash01(roll(n, 31)) - 0.5f, hash01(roll(n, 32)) - 0.5f} * 1.6f;
        n.poi = -1;
    };
    auto nodeNear = [&](float radius, uint32_t salt) { return nodeAround(n, n.pos, radius * SHORTEST_WALK, radius, salt); };
    switch (n.activity) {
        case A::Home:
            if (!toPoi(n.home)) toNode(nodeNear(60, 40));
            break;
        case A::Work: toPoi(n.work) || toPoi(randomPoi(n, PK::FactoryGate, 41)); break;
        case A::Eat: toPoi(randomPoi(n, PK::TavernDoor, 42, 90.0f)) || toPoi(n.home); break;
        case A::Vend:
            if (!toPoi(n.work)) n.activity = A::Stroll;
            else break;
            [[fallthrough]];
        case A::Stroll: {
            const uint32_t r = roll(n, 43) % 100;
            const auto feast = std::find_if(mood_.feasts.begin(), mood_.feasts.end(), [&](Vec2 at) { return length(at - n.pos) < FEAST_DRAWS; });
            if (feast != mood_.feasts.end() && hash01(roll(n, 53)) < FEAST_GUESTS) {
                const float angle = 2 * PI * hash01(roll(n, 50)), reach = FEAST_INNER + FEAST_RING * hash01(roll(n, 51));
                const Vec2 want = *feast + Vec2{std::sin(angle), std::cos(angle)} * reach;
                n.goal = clearGoal(want, nav_.nodePos(nav_.nearestNode(want)));
                n.goalYaw = std::atan2(feast->x - n.goal.x, feast->y - n.goal.y);
                n.idle = 10.0f + float(roll(n, 48) % 20);
                break;
            }
            if (hash01(roll(n, 49)) < mood_.gathering) {
                const float angle = 2 * PI * hash01(roll(n, 50)), reach = mood_.gatherRadius * (0.35f + 0.65f * hash01(roll(n, 51)));
                const Vec2 want = mood_.centre + Vec2{std::sin(angle), std::cos(angle)} * reach;
                n.goal = clearGoal(want, nav_.nodePos(nav_.nearestNode(want)));
                n.goalYaw = std::atan2(mood_.centre.x - n.goal.x, mood_.centre.y - n.goal.y);
                n.idle = 6.0f + float(roll(n, 48) % 12);
                break;
            }
            if (r < 45 && !plazaNodes_.empty()) {  // somewhere on the open square, not just at its nodes
                n.goal = plazaPoint(roll(n, 44));
                n.poi = -1;
            }
            else if (r < 75 && toPoi(randomPoi(n, PK::MarketStall, 45, 150.0f))) {}
            else if (r < 82 && toPoi(randomPoi(n, PK::TramStop, 46, 120.0f))) {}
            else toNode(nodeNear(60, 47));
            n.idle = roll(n, 52) % 4 == 0 ? 5.0f + float(roll(n, 48) % 6) : 0.5f + float(roll(n, 48) % 3);
            break;
        }
        case A::Sit:
        case A::Beg: {
            int b = -1;
            for (int t = 0; t < 6 && b < 0; ++t) {
                const int c = randomPoi(n, PK::Bench, 50 + uint32_t(t), 140.0f);
                if (c >= 0 && (seats_[size_t(c)][0] == 0 || seats_[size_t(c)][1] == 0)) b = c;
            }
            if (b < 0) {  // benches full: hang around instead
                n.activity = A::Stroll;
                chooseDestination(n, hour);
                return;
            }
            n.seat = seats_[size_t(b)][0] == 0 ? 0 : 1;
            seats_[size_t(b)][size_t(n.seat)] = n.id;
            toPoi(b);
            break;
        }
        case A::LightLamps: {
            if (lampTour_.empty()) {
                n.activity = A::Stroll;
                chooseDestination(n, hour);
                return;
            }
            // lamplighters split the tour; skip lamps already in the wanted state
            int lighters = 0, me = 0;
            for (const Npc& o : npcs_)
                if (o.role == NpcRole::Lamplighter) {
                    ++lighters;
                    me += o.id < n.id ? 1 : 0;
                }
            lighters = std::max(1, lighters);
            const bool wantLit = !inHours(hour, 5.6f, 7.0f);
            // the nearest lamp of my share of the tour that is not in the wanted state yet
            int found = -1;
            float bd = 1e30f;
            for (int idx = 0; idx < int(lampTour_.size()); ++idx) {
                if (idx % lighters != me % lighters) continue;
                const int lp = lampTour_[size_t(idx)];
                const float d = length(pois[size_t(lp)].pos - n.pos);
                if ((lampLit_[size_t(lp)] != 0) != wantLit && d < bd) found = idx, bd = d;
            }
            if (found < 0) {  // round done: stroll a while before looking again (commit 0 flip-flopped
                                  // LightLamps -> Stroll -> LightLamps on every think, a new goal each time)
                n.commit = 40.0f + float(roll(n, 49) % 40);
                n.activity = A::Stroll;
                chooseDestination(n, hour);
                return;
            }
            n.step = found;
            toPoi(lampTour_[size_t(found)]);
            n.idle = 2.6f;
            break;
        }
        case A::Patrol: {
            const Vec2 c = n.work >= 0 ? pois[size_t(n.work)].pos : n.pos;
            toNode(nodeAround(n, c, 12.0f, 70.0f, 60));
            n.idle = 2.0f + float(roll(n, 61) % 3);
            break;
        }
        case A::Post:
            if (!toPoi(n.work)) toNode(nodeNear(40, 62));
            n.idle = 1e9f;
            break;
        case A::Play: {
            // chase another urchin now and then, else dash to a node nearby
            const Npc* other = nullptr;
            if (roll(n, 70) % 3 == 0)
                for (const Npc& o : npcs_)
                    if (o.role == NpcRole::Urchin && o.id != n.id && !o.hidden && length(o.pos - n.pos) < 30.0f) other = &o;
            if (other) {
                n.goal = other->pos;
                n.poi = -1;
                if (n.pending == NpcTrigger::Count) n.pending = NpcTrigger::Play;
            } else {
                toNode(nodeNear(28, 71));
            }
            n.idle = 0.3f + 0.5f * float(roll(n, 72) % 4);
            break;
        }
        case A::Carry:
            if (!toPoi(n.loaded ? n.drop : n.work)) toNode(nodeNear(50, 80));
            n.idle = 2.5f;
            break;
        case A::Investigate:
            n.goal = n.threat;
            n.idle = 6.0f;
            break;
        case A::Flee: {
            const Vec2 away = normalize(n.pos - n.threat);
            if (n.role != NpcRole::Guard && n.home >= 0) {
                const Vec2 door = pois[size_t(n.home)].pos;
                if (length(door - n.pos) < 150.0f && dot(normalize(door - n.pos), away) > -0.4f && toPoi(n.home)) break;
            }
            int best = nav_.nearestNode(n.pos);
            float bs = -1e9f;
            scratchGoals_.clear();
            nav_.nodesNear(n.pos, 70.0f, scratchGoals_);
            for (int t = 0; t < 16 && !scratchGoals_.empty(); ++t) {
                const int k = scratchGoals_[roll(n, 90 + uint32_t(t)) % scratchGoals_.size()];
                const float d = length(nav_.nodePos(k) - n.pos);
                const float s = length(nav_.nodePos(k) - n.threat) - 0.3f * d + 25.0f * hash01(roll(n, 110 + uint32_t(t)));
                if (s > bs) bs = s, best = k;
            }
            toNode(best);
            // spread out around the refuge instead of all crowding onto one node
            const Vec2 off{hash01(roll(n, 120)) - 0.5f, hash01(roll(n, 121)) - 0.5f};
            const Vec2 spread = n.goal + off * 9.0f;
            if (!world_.blocked || !world_.blocked(spread.x, spread.y)) n.goal = spread;
            n.idle = 1e9f;
            break;
        }
        case A::Repair:
            if (const Repair* job = repairOf(n)) n.goal = repairStand(n, job->site);
            n.idle = 1e9f;
            break;
        case A::Toil:
            n.goal = toilStand(n);
            n.idle = 1e9f;
            break;
        case A::Engage:
        case A::Down:
            n.wantPath = false;
            n.goal = n.pos;
            break;
        default: break;
    }
    // a goal must be standable: node jitter, stand points and free points can land in a building's margin
    // or a sealed yard, and an NPC that can never come within arrival distance walks on the spot forever
    if (n.wantPath && n.activity != A::Repair && n.activity != A::Toil && !inside(n.activity, n.role)) {
        const int anchor = n.poi >= 0 && pois[size_t(n.poi)].node >= 0 ? pois[size_t(n.poi)].node : nav_.nearestNode(n.goal);
        if (anchor >= 0) n.goal = clearGoal(n.goal, nav_.nodePos(anchor));
    }
}

void NpcSim::arrive(Npc& n, float hour) {
    using A = NpcActivity;
    n.reached = false;
    n.arrived = true;
    n.path.clear();
    n.activityTime = std::min(n.activityTime, 1e6f);
    if (n.indoors) {
        n.pos = n.goal;
        n.vel = {0, 0};
        n.speed = 0;
        n.yaw = n.goalYaw;
        if (world_.city && n.building >= 0 && size_t(n.building) < world_.city->interiors.size() &&
            n.indoorSpot >= 0 && size_t(n.indoorSpot) < world_.city->interiors[size_t(n.building)].spots.size()) {
            const IndoorSpot& sp = world_.city->interiors[size_t(n.building)].spots[size_t(n.indoorSpot)];
            n.indoorFloor = sp.floor;
            n.y = world_.city->buildings[size_t(n.building)].baseY + sp.pos.y;
            n.posture = spotPosture(sp.kind);
            n.anchored = sp.kind == SpotKind::Seat || sp.kind == SpotKind::Counter;
        } else {
            n.posture = NpcPosture::Stand;
        }
        n.idle = 14.0f + float(roll(n, 209) % 20);
        n.postureTime = 0;
        return;
    }
    if (inside(n.activity, n.role) && n.poi >= 0) {
        if (world_.city) {
            const int b = nav_.data().pois[size_t(n.poi)].building;
            if (b >= 0 && size_t(b) < world_.city->interiors.size()) {
                const int sp = claimIndoorSpot(b, n.id, roll(n, 203));
                if (sp >= 0) {
                    enterBuilding(n, b, sp, false);
                    return;
                }
            }
        }
        n.hidden = true;
        n.pos = nav_.data().pois[size_t(n.poi)].pos;
        n.vel = {0, 0};
        n.speed = 0;
        return;
    }
    switch (n.activity) {
        case A::Sit:
        case A::Beg:
            n.posture = NpcPosture::Sit;
            n.anchored = true;
            n.pos = n.goal;
            break;
        case A::Vend:
            n.posture = NpcPosture::Vend;
            n.anchored = true;
            n.pos = n.goal;
            break;
        case A::LightLamps: n.posture = NpcPosture::LampPole; break;
        case A::Investigate:
        case A::Stroll: n.posture = n.activity == A::Investigate || roll(n, 100) % 3 == 0 ? NpcPosture::Look : NpcPosture::Stand; break;
        case A::Carry: n.posture = NpcPosture::Stand; break;
        case A::Flee: n.posture = NpcPosture::Cower; break;
        case A::Repair:
            n.posture = NpcPosture::Hammer;
            if (Repair* job = repairOf(n); job && job->scolds == 0) n.pending = NpcTrigger::Mend, job->scolds = 1;
            break;
        default: n.posture = NpcPosture::Stand; break;
    }
    n.postureTime = 0;
    (void)hour;
}

void NpcSim::perceive(Npc& n) {
    if (n.hidden && n.activity != NpcActivity::Flee) return;
    const bool guard = n.role == NpcRole::Guard;
    const Vec2 fwd = dirOf(n.yaw);
    const float sight = guard ? 28.0f : 18.0f;
    for (const Observer& h : hostiles_) {
        if (!h.alive) continue;
        const Vec2 d = h.pos - n.pos;
        const float dist = std::max(0.0f, length(d) - h.girth);
        if (dist > sight) continue;
        if (dist > 4.0f && !n.drafted && dot(d, fwd) < dist * std::cos(1.15f)) continue;
        if (n.threatAge > 0.0f || dist < length(n.threat - n.pos)) {
            n.threat = h.pos;
            n.threatActor = h.id;
        }
        n.threatAge = 0;
    }
    if (!guard && mood_.alarm > 0 && n.threatAge > 0.5f && length(n.pos - mood_.centre) < mood_.alarm) {
        n.threat = mood_.centre;
        n.threatActor = 0;
        n.threatAge = 0.55f;
    }
    if (!guard && n.threatAge > 0.5f)
        for (const Vec2 hazard : mood_.hazards)
            if (length(n.pos - hazard) < HAZARD_SCARES) n.threat = hazard, n.threatActor = 0, n.threatAge = 0.55f;
    // hearing: combat noise carries further than sight, in every direction
    const float hear = guard ? 42.0f : 22.0f;
    for (const Noise& z : noise_)
        if (length(z.from - n.pos) < hear && z.age < 1.0f && n.threatAge > 0.5f) {
            n.threat = z.pos;
            n.threatActor = 0;
            n.threatAge = 0.5f;  // heard, not seen
        }
    // players: look at the nearest one in front within 8 m
    n.lookActor = 0;
    float best = 8.0f;
    for (const Observer& p : players_) {
        const Vec2 d = p.pos - n.pos;
        const float dist = length(d);
        if (p.alive && dist < best && dot(d, fwd) > -0.2f * dist) best = dist, n.lookActor = p.id;
    }
}

void NpcSim::think(Npc& n, float hour) {
    using A = NpcActivity;
    const bool guard = n.role == NpcRole::Guard;
    // ---- reactions
    if (n.activity == A::Down) return;
    if (guard) {
        if (n.drafted && marchToFront(n, hour)) return;
        if (n.threatAge < 0.1f && n.threatActor != 0 && n.activity != A::Engage) {
            setActivity(n, A::Engage, hour);
            n.pending = NpcTrigger::Engage;
            return;
        }
        if (n.threatAge >= 0.4f && n.threatAge < 0.6f && n.activity != A::Engage && n.activity != A::Investigate) {
            setActivity(n, A::Investigate, hour);
            n.commit = 25;
            n.pending = NpcTrigger::Investigate;
            return;
        }
    } else if (n.threatAge < 0.6f && n.activity != A::Flee) {
        // a civilian who saw the hostile cries for help: guards in earshot of the cry come to look
        if (n.threatActor != 0 && !n.hidden) noise_.push_back({n.threat, 0, n.pos});
        setActivity(n, A::Flee, hour);
        n.commit = 1e9f;
        n.posture = NpcPosture::Stand;
        if (!n.hidden) n.pending = NpcTrigger::Flee;
        return;
    }
    if (n.activity == A::Flee) {
        if (n.threatAge < 18.0f) return;  // wait until it has been quiet for a while, then return
        n.commit = 0;
    }
    if (n.activity == A::Engage) return;  // handled by syncGuard
    if (movedOut(n)) {
        if (n.activity != A::Home) setActivity(n, A::Home, hour);
        return;
    }
    // ---- schedule
    if (n.activityTime > n.commit) {
        const A next = scheduleActivity(n.role, n.shift, hour, n.needs, n.activity, roll(n, 3));
        if (next != n.activity) setActivity(n, next, hour);
        else n.commit = n.activityTime + 20.0f;
        return;
    }
    // ---- at the destination: linger, then the next leg of a multi-stop activity
    if (n.arrived && !n.hidden) {
        if (n.indoors && n.idle <= 0) {
            const int prefer = (world_.city && n.building >= 0 && world_.city->interiors[size_t(n.building)].hasUpperFloor)
                                   ? (1 - int(n.indoorFloor))
                                   : 0;
            const int sp = claimIndoorSpot(n.building, n.id, roll(n, 207), prefer);
            if (sp >= 0) enterBuilding(n, n.building, sp, false);
            else n.idle = 12.0f;
        } else if (n.idle <= 0) {
            switch (n.activity) {
                case A::LightLamps:
                    lampLit_[size_t(n.poi)] = inHours(hour, 5.6f, 7.0f) ? 0 : 1;
                    if (roll(n, 110) % 3 == 0) n.pending = NpcTrigger::Lamp;
                    n.step++;
                    chooseDestination(n, hour);
                    break;
                case A::Carry:
                    n.loaded = !n.loaded;
                    chooseDestination(n, hour);
                    break;
                case A::Investigate: n.commit = 0; break;
                case A::Stroll:
                case A::Patrol:
                case A::Play:
                    n.decisions++;
                    chooseDestination(n, hour);
                    break;
                default: break;
            }
        }
    }
    // ---- social: greet players, call out wares
    if (n.lod == 0 && !n.hidden && n.lookActor != 0) {
        const Observer* p = nullptr;
        for (const Observer& o : players_)
            if (o.id == n.lookActor) p = &o;
        if (p) {
            const float d = length(p->pos - n.pos);
            if (n.activity == A::Vend && d < 14.0f && n.barkCooldown <= 0) n.pending = NpcTrigger::Vend;
            else if (n.activity == A::Beg && d < 7.0f && n.barkCooldown <= 0) n.pending = NpcTrigger::Beg;
            else if (n.activity == A::Carry && n.loaded && d < 5.0f && n.barkCooldown <= 0) n.pending = NpcTrigger::Carry;
            else if (d < 4.5f && n.greetCooldown <= 0) {
                n.pending = NpcTrigger::Greet;
                n.pendingOther = p->id;
                n.greetCooldown = 40.0f + float(roll(n, 120) % 40);
                if (!n.anchored && n.arrived) n.posture = NpcPosture::Wave, n.postureTime = 0;
            }
        }
    }
}

void NpcSim::emitBark(Npc& n, NpcTrigger t, int other, float hour) {
    NpcSituation s;
    s.npc = n.id;
    s.role = n.role;
    s.name = n.name;
    s.activity = n.activity;
    s.trigger = t;
    s.hour = hour;
    s.needs = n.needs;
    s.fear = std::clamp(1.0f - n.threatAge / 20.0f, 0.0f, 1.0f);
    s.indoors = n.indoors;
    s.other = other;
    s.seed = hash3(n.seed, int(t), int(n.decisions), int(tick_ / 60));
    NpcReply r;
    if (!mind_->respond(s, r) || r.text.empty()) return;
    barks_.push_back({n.id, {n.pos.x, n.y + 2.05f, n.pos.y}, r.text, r.duration, t});
    n.barkCooldown = 6.0f + float(roll(n, 130) % 8);
    if (r.intent != NpcActivity::Count && r.intent != n.activity) {
        setActivity(n, r.intent, hour);
        if (r.poi >= 0) {
            n.poi = r.poi;
            n.goal = standPoint(n, r.poi, n.goalYaw);
        }
    }
}

bool NpcSim::talk(int npcId, int playerActorId) {
    Npc* n = find(npcId);
    if (!n || n->hidden) return false;
    n->lookActor = playerActorId;
    n->barkCooldown = 0;
    const size_t before = barks_.size();
    emitBark(*n, NpcTrigger::Talk, playerActorId, hour_);
    return barks_.size() > before;
}

// ------------------------------------------------------------------ movement

void NpcSim::pushOutOfMovingObstacles(Npc& n) const {
    constexpr int SLIDE_STEPS = 6;
    constexpr float SLIDE_ANGLE = 0.26f;
    for (const Collider& c : movingObstacles_) {
        const Vec2 centre{c.x, c.z};
        const Vec2 d = n.pos - centre;
        const float dist = length(d), minDist = c.radius + RADIUS;
        if (dist >= minDist) continue;
        const float baseAngle = dist > 1e-4f ? std::atan2(d.y, d.x) : 0.0f;
        for (int k = 0; k <= 2 * SLIDE_STEPS; ++k) {
            const int signedStep = (k + 1) / 2 * (k % 2 == 1 ? 1 : -1);
            const float angle = baseAngle + float(signedStep) * SLIDE_ANGLE;
            const Vec2 candidate = centre + Vec2{std::cos(angle), std::sin(angle)} * minDist;
            if (world_.blocked && world_.blocked(candidate.x, candidate.y)) continue;
            n.pos = candidate;
            break;
        }
    }
}

void NpcSim::move(size_t i, float dt) {
    using A = NpcActivity;
    Npc& n = npcs_[i];
    if (n.hidden) return;
    n.sinceMove += dt;
    // AI LOD: near every tick, mid every 2nd, far every 4th (staggered); render extrapolates with vel
    const int every = n.lod == 0 ? 1 : n.lod == 1 ? 2 : 4;
    if ((tick_ + uint64_t(n.id)) % uint64_t(every) != 0) return;
    const float step = n.sinceMove;
    n.sinceMove = 0;
    n.postureTime += step;
    n.activityTime += step;
    if (n.arrived) n.idle -= step;
    n.greetCooldown -= step, n.barkCooldown -= step, n.stepAsideCooldown -= step;

    // ---- preferred velocity
    float maxSpeed = 1.3f + 0.25f * hash01(n.seed >> 9);
    switch (n.activity) {
        case A::Flee: maxSpeed = 3.6f + 0.6f * hash01(n.seed >> 5); break;
        case A::Engage: maxSpeed = 3.8f; break;
        case A::Investigate: maxSpeed = n.drafted ? 4.4f : 2.6f; break;
        case A::Play: maxSpeed = 3.0f + 0.8f * hash01(n.seed >> 7); break;
        case A::Carry: maxSpeed = 1.05f; break;
        case A::Patrol: maxSpeed = 1.25f; break;
        case A::Repair: maxSpeed = 2.1f; break;
        case A::Toil: maxSpeed = 1.5f; break;
        case A::Work:
        case A::Home: maxSpeed += 0.15f; break;
        default: break;
    }
    if (n.role == NpcRole::Beggar) maxSpeed *= 0.75f;
    Vec2 pref{0, 0};
    float faceYaw = n.yaw;
    bool face = false;
    if (n.activity == A::Down) {
        maxSpeed = 0;
    } else if (n.activity == A::Engage) {
        Vec2 tgt = n.threat;
        float girth = 0;
        for (const Observer& h : hostiles_)
            if (h.id == n.threatActor) tgt = h.pos, girth = h.girth;
        const Vec2 d = tgt - n.pos;
        const float dist = std::max(0.0f, length(d) - girth);
        if (dist > 1.6f) pref = d * (maxSpeed / dist);
        else if (dist < 1.0f) pref = d * (-0.8f / std::max(dist, 1e-3f));
        faceYaw = std::atan2(d.x, d.y), face = true;
    } else if (!n.arrived && !n.path.empty()) {
        // follow the string-pulled path; switch to the next corner once close or past it
        // (only near the corner - "past" a far corner on the next leg's axis is not past it - and only when
        // the way to the next corner is free: string-pulled corners hug building corners, cutting them walks
        // into the wall)
        while (n.pathIndex + 1 < int(n.path.size())) {
            const Vec2 c = n.path[size_t(n.pathIndex)], nx = n.path[size_t(n.pathIndex) + 1];
            const float dc = length(c - n.pos);
            const bool past = dc < 2.0f && dot(n.pos - c, nx - c) > 0;
            if (n.indoors ? (dc < 0.45f) : ((dc < 0.8f || past) && (dc < 0.3f || clearLine(n.pos, nx, 3.0f)))) n.pathIndex++;
            else break;
        }
        Vec2 tgt = n.path[size_t(n.pathIndex)];
        bool rejoin = false;
        // pushed out of the lane behind a corner (no free line to the waypoint): rejoin the leg first
        if (n.stuck > 0.5f && n.pathIndex > 0 && !clearLine(n.pos, tgt, 1.2f)) {
            const Vec2 a = n.path[size_t(n.pathIndex) - 1], ab = tgt - a;
            const float t = std::clamp(dot(n.pos - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
            const Vec2 back = a + ab * t;
            if (length(back - n.pos) > 0.3f && clearLine(n.pos, back, 1e9f)) tgt = back, rejoin = true;
        }
        const Vec2 d = tgt - n.pos;
        const float dist = length(d);
        const bool last = n.pathIndex + 1 == int(n.path.size()) && !rejoin;
        // close enough when the last metre is taken (a seat behind a prop, a crowd on the spot)
        if (last && (dist < 0.25f || (n.stuck > 1.0f && dist < std::min(0.25f + 0.35f * n.stuck, 2.5f)))) {
            n.reached = true;
        } else {
            const float slow = last ? std::clamp(dist / 1.2f, 0.25f, 1.0f) : 1.0f;
            pref = d * (maxSpeed * slow / std::max(dist, 1e-4f));
        }
        // unstick, stage 1-2: detour sideways (the other side after a while)
        if (n.stuck > 1.0f && n.ghost <= 0) pref = pref + Vec2{-d.y, d.x} * (n.side * maxSpeed * 0.7f / std::max(dist, 1e-4f));
    } else if (n.arrived) {
        faceYaw = n.goalYaw, face = true;
    }

    // ---- local avoidance (near tier only): other NPCs, players, static obstacles
    Vec2 v = pref;
    if (n.ghost > 0) n.ghost -= step;
    if (n.lod == 0 && !n.anchored && n.ghost <= 0) {
        thread_local std::vector<OrcaAgent> others;
        others.clear();
        hash_.query(n.pos, 3.5f, [&](int j) {
            if (size_t(j) == i || others.size() >= 10) return;
            const Npc& o = npcs_[size_t(j)];
            if (o.hidden || o.indoors != n.indoors || std::abs(o.y - n.y) > 1.8f) return;
            others.push_back({positions_[size_t(j)], velocities_[size_t(j)], RADIUS, o.anchored ? 1.0f : 0.5f, 2.0f});
        });
        bool playerClose = false;
        for (const Observer& p : players_) {
            if (length(p.pos - n.pos) > 4.0f) continue;
            others.push_back({p.pos, p.vel, 0.4f, 1.0f, 1.5f});  // players don't avoid us: we take it all
            playerClose = playerClose || length(p.pos - n.pos) < 1.4f;
        }
        const bool nearGoal = length(n.goal - n.pos) < 3.0f && (n.activity == A::Vend || n.activity == A::Sit || n.activity == A::Beg);
        if (!nearGoal)
            for (const Collider& c : statics_[i]) others.push_back({{c.x, c.z}, {0, 0}, c.radius, 1.0f, 0.6f});
        for (const Collider& c : movingObstacles_)
            if (length(Vec2{c.x, c.z} - n.pos) < c.radius + MOVING_OBSTACLE_REACH) others.push_back({{c.x, c.z}, {0, 0}, c.radius, 1.0f, 0.6f});
        v = orcaVelocity(n.pos, n.vel, RADIUS, pref, std::max(maxSpeed, 1.4f), others.data(), int(others.size()), step);
        if (playerClose && length(v - pref) > 0.6f && n.stepAsideCooldown <= 0 && n.pending == NpcTrigger::Count) {
            n.pending = NpcTrigger::StepAside;
            n.stepAsideCooldown = 25.0f;
        }
    }
    if (n.anchored) v = {0, 0};
    // ---- integrate
    const float k = n.lod == 0 ? 1.0f - std::exp(-step * 9.0f) : 1.0f;
    n.vel = n.vel + (v - n.vel) * k;
    auto blockedMove = [&](Vec2 p) {
        if (n.indoors && world_.city && n.building >= 0 && size_t(n.building) < world_.city->interiors.size()) {
            if (length(p - n.goal) < 0.45f) return false;
            const BuildingInterior& in = world_.city->interiors[size_t(n.building)];
            const float localY = n.y - world_.city->buildings[size_t(n.building)].baseY;
            return in.blockedAt(p.x, p.y, localY, 0.22f);
        }
        return world_.blocked && world_.blocked(p.x, p.y);
    };
    Vec2 delta = n.vel * step;
    if (length(delta) > 1e-5f && blockedMove(n.pos + delta) && !blockedMove(n.pos)) {
        if (!blockedMove({n.pos.x + delta.x, n.pos.y})) delta.y = 0, n.vel.y = 0;
        else if (!blockedMove({n.pos.x, n.pos.y + delta.y})) delta.x = 0, n.vel.x = 0;
        else delta = {0, 0}, n.vel = {0, 0};
    }
    n.pos = n.pos + delta;
    if (!n.indoors) pushOutOfMovingObstacles(n);
    n.speed = length(n.vel);
    if (n.lod == 0 || length(delta) > 0.01f) {
        if (world_.city) n.y = world_.city->floorHeight(n.pos.x, n.pos.y, n.y);
        else if (world_.height) n.y = world_.height(n.pos.x, n.pos.y);
    }
    n.walkPhase = std::fmod(n.walkPhase + n.speed * step / (2.0f * npcStepLength(n.speed)), 1.0f);
    // facing: along the walk, or towards the goal / opponent when standing
    if (!face && n.speed > 0.25f) faceYaw = std::atan2(n.vel.x, n.vel.y), face = true;
    if (face) n.yaw += angleDiff(n.yaw, faceYaw) * (1.0f - std::exp(-step * (n.speed > 2.5f ? 10.0f : 6.0f)));
    // stuck detection: no progress towards the current waypoint (speed alone is no measure: a sidestep or
    // sliding along a wall moves without getting anywhere). Escalation, once per stage and spell:
    // 1 s sidestep, 2.5 s the other side, 4 s new path, 7 s new destination, 10 s nudge without avoidance
    // (+ new path), 16 s start over.
    if (!n.arrived && !n.path.empty() && length(pref) > 0.3f && n.activity != A::Engage) {
        const float dWay = length(n.path[size_t(n.pathIndex)] - n.pos);
        if (n.pathIndex != n.stuckIndex || dWay < n.stuckDist - 0.75f) {
            n.stuckIndex = n.pathIndex, n.stuckDist = dWay;
            n.stuck = 0, n.unstick = 0;
            n.trapped = false;
        } else {
            n.stuck += step;
        }
    } else if (n.unstick == 0) {
        n.stuck = 0, n.stuckIndex = -1;
    }
    auto stage = [&](uint8_t s, float after) {
        if (n.unstick >= s || n.stuck < after) return false;
        n.unstick = s;
        return true;
    };
    if (stage(1, 1.0f)) {}
    if (stage(2, 2.5f)) n.side = -n.side;
    if (stage(3, 4.0f)) n.wantPath = true;
    if (stage(4, 7.0f)) n.giveUp = true;  // serial: chooseDestination claims seats
    if (stage(5, 10.0f)) n.ghost = 4.0f, n.wantPath = true;
    if (n.stuck > 16.0f) n.stuck = 0, n.unstick = 0, n.trapped = true;
    // head: towards the player we look at (near only)
    float head = 0;
    if (n.lod == 0 && n.lookActor != 0)
        for (const Observer& p : players_)
            if (p.id == n.lookActor) head = std::clamp(angleDiff(n.yaw, std::atan2(p.pos.x - n.pos.x, p.pos.y - n.pos.y)), -1.1f, 1.1f);
    n.headYaw += (head - n.headYaw) * (1.0f - std::exp(-step * 5.0f));
    // posture while moving
    if (!n.arrived && n.activity != A::Engage && n.activity != A::Down)
        n.posture = n.activity == A::Carry && n.loaded ? NpcPosture::Carry : NpcPosture::Stand;  // fleeing: run, also when jammed
    else if (n.posture == NpcPosture::Wave && n.postureTime > 2.0f) n.posture = NpcPosture::Stand;
    else if (n.posture == NpcPosture::Cower && (n.threatAge > 6.0f || n.postureTime > 8.0f)) n.posture = NpcPosture::Look, n.postureTime = 0;
    else if (n.activity == A::Carry && n.arrived) n.posture = n.loaded ? NpcPosture::Carry : NpcPosture::Stand;
    // needs drift with the game clock (100 s per game hour at normal speed; scaled per step)
    const float hours = step / 100.0f;
    const bool resting = n.hidden || n.posture == NpcPosture::Sit;
    n.needs.hunger = std::clamp(n.needs.hunger + hours * 0.08f, 0.0f, 1.0f);
    n.needs.energy = std::clamp(n.needs.energy + hours * (resting ? 0.12f : -0.05f), 0.0f, 1.0f);
    n.needs.social = std::clamp(n.needs.social + hours * (n.activity == A::Stroll || n.activity == A::Sit ? -0.1f : 0.04f), 0.0f, 1.0f);
}

void NpcSim::syncGuard(Npc& n, WorldSim& world, float dt) {
    using A = NpcActivity;
    if (n.actorId != 0 && n.activity != A::Engage && n.activity != A::Down) {
        world.removeActor(n.actorId);
        n.actorId = 0;
    }
    if (n.activity == A::Down) {
        n.downTime += dt;
        n.posture = NpcPosture::Down;
        if (Actor* a = world.find(n.actorId)) {
            a->anim.pos = {n.pos.x, n.y, n.pos.y};
        }
        if (n.downTime > 25.0f) {  // back on the feet
            world.removeActor(n.actorId);
            n.actorId = 0;
            n.threatAge = 1e9f;
            setActivity(n, A::Patrol, hour_);
        }
        return;
    }
    if (n.activity != A::Engage) return;
    Actor* target = n.threatActor ? world.find(n.threatActor) : nullptr;
    const bool targetOk = target && target->alive() && length(Vec2{target->anim.pos.x, target->anim.pos.z} - n.pos) < 32.0f;
    if (!targetOk) {
        // look for another hostile close by, otherwise stand down after a moment
        n.threatActor = 0;
        for (const Observer& h : hostiles_)
            if (h.alive && length(h.pos - n.pos) < 20.0f) n.threatActor = h.id, n.threatAge = 0;
        if (n.threatActor == 0 && n.activityTime > 3.0f) {
            n.threatAge = 1e9f;
            setActivity(n, A::Patrol, hour_);
            return;
        }
    }
    if (n.actorId == 0) n.actorId = world.addExternal(n.name, n.pos, 170.0f, 1.25f);
    Actor* a = world.find(n.actorId);
    if (!a) {
        n.actorId = 0;
        return;
    }
    if (!a->alive() && mood_.soldiers > 0) return fall(n, world);
    if (!a->alive()) {
        setActivity(n, A::Down, hour_);
        n.downTime = 0;
        n.posture = NpcPosture::Down;
        return;
    }
    n.posture = NpcPosture::Fight;
    a->anim.pos = {n.pos.x, n.y, n.pos.y};
    a->anim.yaw = n.yaw;
    a->anim.velocity = n.vel;
    a->anim.walkPhase = n.walkPhase;
    n.attackCooldown -= dt;
    if (target && target->alive()) {
        const Vec2 d = Vec2{target->anim.pos.x, target->anim.pos.z} - n.pos;
        if (length(d) < 2.1f + colossalGirth(*target) && std::abs(angleDiff(n.yaw, std::atan2(d.x, d.y))) < 0.6f && n.attackCooldown <= 0 && world.externalAttack(n.actorId))
            n.attackCooldown = 0.9f + 0.7f * hash01(roll(n, 140 + uint32_t(a->swingId)));
    }
}

// ------------------------------------------------------------------ tick

float NpcSim::residentsAt(Vec2 at) const {
    if (mood_.troubled.empty()) return mood_.residents;
    float nearest = CALM_AGAIN;
    for (const Vec2 place : mood_.troubled) nearest = std::min(nearest, length(place - at));
    return mood_.residents + (1.0f - mood_.residents) * smoothRange(DESERTED_WITHIN, CALM_AGAIN, nearest);
}

bool NpcSim::movedOut(const Npc& n) const {
    return mood_.residents < 1 && n.role != NpcRole::Guard && hash01(hashU32(n.seed ^ 5u)) >= residentsAt(n.pos);
}

void NpcSim::emptyStreets() {
    if (mood_.residents >= 1) return;
    const bool opening = tick_ <= 1;
    for (Npc& n : npcs_) {
        if (n.hidden || n.fallen || n.activity == NpcActivity::Down || !movedOut(n)) continue;
        if (!opening && nearestPlayer(n.pos) < LEAVES_UNSEEN) continue;
        goIndoorsUnseen(n);
    }
}

void NpcSim::goIndoorsUnseen(Npc& n) {
    releaseSeat(n);
    if (n.indoors) leaveBuilding(n);
    if (n.home >= 0) n.pos = nav_.data().pois[size_t(n.home)].pos;
    n.activity = NpcActivity::Home;
    n.activityTime = 0;
    n.commit = SHORT_REST;
    n.hidden = true;
    n.arrived = true;
    n.wantPath = n.trapped = n.giveUp = false;
    n.path.clear();
    n.stuck = 0, n.stuckIndex = -1, n.unstick = 0, n.ghost = 0;
    n.pending = NpcTrigger::Count;
    n.vel = {0, 0};
    n.speed = 0;
}

bool NpcSim::unseen(Vec2 at) const {
    return std::none_of(players_.begin(), players_.end(), [&](const Observer& p) {
        const Vec2 to = at - p.pos;
        const float d = length(to);
        return d < CLOSE_BY || (d < NPC_BUBBLE_SPAWN_MIN && dot(to, dirOf(p.yaw)) > NPC_BUBBLE_VIEW_COS * d);
    });
}

/** Four lamplighters cannot serve a whole city: a lamp nobody watches changes by itself at its own minute of dusk or dawn. */
void NpcSim::tendUnattendedLamps(float hour) {
    if (tick_ % LAMP_ROUND_TICKS != 0 || players_.empty()) return;
    const auto& pois = nav_.data().pois;
    for (const int lamp : lampTour_) {
        const float own = float(hash2(seed_, lamp, LAMP_MINUTE_SALT) % 1000) / 1000.0f;
        const bool night = inHours(hour, LAMPS_FROM + own * LAMPS_SPREAD, 24.0f) || hour < DAWN_FROM + own * DAWN_SPREAD;
        if ((lampLit_[size_t(lamp)] != 0) == night) continue;
        const bool late = inHours(hour, LAMPS_LATEST, 24.0f) || inHours(hour, DAWN_LATEST, LAMPS_FROM);
        const bool watched = std::any_of(players_.begin(), players_.end(), [&](const Observer& p) { return length(p.pos - pois[size_t(lamp)].pos) < WATCHED_LAMP_METRES; });
        if (late || !watched) lampLit_[size_t(lamp)] = night ? 1 : 0;
    }
}

void NpcSim::freeTrapped() {
    for (Npc& n : npcs_)
        if (n.trapped && !n.hidden && !n.indoors && !n.fallen && n.actorId == 0 && n.role != NpcRole::Guard && unseen(n.pos)) goIndoorsUnseen(n);
}

bool NpcSim::recyclable(const Npc& n) const {
    if (movedOut(n) || n.hidden || n.indoors || n.actorId != 0 || n.pending != NpcTrigger::Count) return false;
    switch (n.role) {
        case NpcRole::Guard:
        case NpcRole::Vendor:
        case NpcRole::Lamplighter: return false;
        default: break;
    }
    switch (n.activity) {
        case NpcActivity::Investigate:
        case NpcActivity::Engage:
        case NpcActivity::Flee:
        case NpcActivity::Repair:
        case NpcActivity::Toil:
        case NpcActivity::Down: return false;
        default: return true;
    }
}

bool NpcSim::bubbleSpot(const Npc& n, const Observer& p, bool preferInner, Vec2& out) const {
    if (scratchNodes_.empty()) return false;
    const Vec2 view = dirOf(p.yaw);
    for (int t = 0; t < NPC_BUBBLE_SPOT_TRIES; ++t) {
        const size_t pool = preferInner && t < NPC_BUBBLE_BEHIND_TRIES && bubbleInner_ > 0 ? bubbleInner_ : scratchNodes_.size();
        const int node = scratchNodes_[hash3(seed_, int32_t(tick_), n.id, t) % pool];
        const Vec2 at = nav_.nodePos(node);
        const Vec2 to = at - p.pos;
        const float d = length(to);
        const bool inView = dot(to, view) > NPC_BUBBLE_VIEW_COS * d;
        if (d < (inView ? NPC_BUBBLE_SPAWN_MIN : NPC_BUBBLE_SPAWN_MIN_HIDDEN)) continue;
        if (t < NPC_BUBBLE_BEHIND_TRIES && inView) continue;
        if (world_.blocked && world_.blocked(at.x, at.y)) continue;
        bool clear = true;
        for (const Npc& o : npcs_) clear = clear && (o.id == n.id || length(o.pos - at) > NPC_BUBBLE_SPOT_CLEARANCE);
        if (!clear) continue;
        out = at;
        return true;
    }
    return false;
}

void NpcSim::recycleAroundPlayers(float dt, float hour) {
    bubbleClock_ += dt;
    if (bubbleTarget <= 0 || bubbleClock_ < NPC_BUBBLE_INTERVAL || npcs_.empty() || nav_.empty()) return;
    bubbleClock_ = 0;
    const size_t count = npcs_.size();
    for (const Observer& p : players_) {
        if (!p.alive) continue;
        int have = 0, haveInner = 0;
        for (const Npc& n : npcs_) {
            if (n.hidden || n.indoors) continue;
            const float d = length(n.pos - p.pos);
            have += d < bubbleRadius;
            haveInner += d < NPC_BUBBLE_NEAR_RING;
        }
        const int innerWant = bubbleNearTarget - haveInner;
        int need = std::min(std::max(bubbleTarget - have, innerWant), NPC_BUBBLE_PER_PASS);
        if (need <= 0) continue;
        scratchNodes_.clear();
        nav_.nodesNear(p.pos, bubbleRadius, scratchNodes_);
        std::erase_if(scratchNodes_, [&](int node) {
            const auto kind = nav_.data().nodes[size_t(node)].kind;
            return kind == CityNav::NodeKind::Indoor || kind == CityNav::NodeKind::Door;
        });
        bubbleInner_ = 0;
        while (bubbleInner_ < scratchNodes_.size() && length(nav_.nodePos(scratchNodes_[bubbleInner_]) - p.pos) < NPC_BUBBLE_NEAR_RING) ++bubbleInner_;
        const size_t first = hash3(seed_, int32_t(tick_), p.id, 5) % count;
        for (size_t k = 0; k < count && need > 0; ++k) {
            Npc& n = npcs_[(first + k) % count];
            if (!recyclable(n)) continue;
            bool far = true;
            for (const Observer& o : players_) far = far && length(n.pos - o.pos) > NPC_BUBBLE_DESPAWN;
            Vec2 at;
            if (!far || !bubbleSpot(n, p, innerWant > 0, at)) continue;
            releaseSeat(n);
            n.pos = at;
            n.y = world_.height ? world_.height(at.x, at.y) : n.y;
            n.vel = {0, 0};
            n.speed = 0;
            n.sinceMove = 0;
            n.lookActor = 0;
            n.loaded = false;
            n.step = 0;
            n.threatAge = 1e9f;
            setActivity(n, scheduleActivity(n.role, n.shift, hour, n.needs, NpcActivity::Count, roll(n, 207)), hour);
            --need;
        }
    }
}

void NpcSim::update(float dt, float hour, WorldSim* world, JobSystem* jobs) {
    const auto t0 = std::chrono::steady_clock::now();
    ++tick_;
    hour_ = hour;
    barks_.clear();
    profile_ = {};
    // ---- observe the world: players, hostiles, combat noise
    players_.clear();
    hostiles_.clear();
    overseers_.clear();
    for (Noise& z : noise_) z.age += dt;
    std::erase_if(noise_, [](const Noise& z) { return z.age > 3.0f; });
    if (world) {
        for (const Actor& a : world->actors()) {
            if (a.colossal == COLOSSAL_BODY) continue;
            const Observer o{a.id, {a.anim.pos.x, a.anim.pos.z}, a.anim.velocity, a.anim.yaw, a.alive(), colossalGirth(a)};
            if (a.slot >= 0 && !a.bot && !a.external) players_.push_back(o);  // INTEGRATION: classes replaced Role::Hero
            else if (a.enemy.peaceful() && a.alive()) overseers_.push_back(o);
            else if (a.faction == Faction::Draugr && !a.instance && a.alive() && !a.enemy.hidden()) hostiles_.push_back(o);
        }
        for (const CombatEvent& e : world->events())
            if (e.type == CombatEvent::Hit || e.type == CombatEvent::Kill || e.type == CombatEvent::Absorb) noise_.push_back({{e.where.x, e.where.z}, 0, {e.where.x, e.where.z}});
    }
    emptyStreets();
    tendUnattendedLamps(hour);
    freeTrapped();
    recycleAroundPlayers(dt, hour);
    assignRepairs(dt, hour);
    assignToilers(dt, hour);
    // ---- AI LOD from the distance to the nearest player (things behind a player count as further away)
    const size_t count = npcs_.size();
    positions_.resize(count);
    velocities_.resize(count);
    for (size_t i = 0; i < count; ++i) {
        Npc& n = npcs_[i];
        float d = 1e9f;
        for (const Observer& p : players_) {
            const Vec2 to = n.pos - p.pos;
            const float behind = dot(to, dirOf(p.yaw)) < 0 ? 1.5f : 1.0f;
            d = std::min(d, length(to) * behind);
        }
        n.lod = d < nearRadius ? 0 : d < midRadius ? 1 : 2;
        positions_[i] = n.pos;
        velocities_[i] = n.vel;
        n.threatAge += dt;
        if (n.hidden) profile_.hidden++;
        else (n.lod == 0 ? profile_.near : n.lod == 1 ? profile_.mid : profile_.far)++;
    }
    hash_.build(positions_, 4.0f);

    // ---- think: perception in parallel, decisions serially (they claim seats, light lamps, spawn actors)
    const auto t1 = std::chrono::steady_clock::now();
    std::vector<int>& due = scratchDue_;
    due.clear();
    for (size_t i = 0; i < count; ++i) {
        Npc& n = npcs_[i];
        n.thinkTimer -= dt;
        if (n.thinkTimer > 0 && !(n.lod == 0 && n.threatAge < dt * 1.5f)) continue;
        n.thinkTimer += n.hidden ? 4.0f : n.lod == 0 ? 0.25f : n.lod == 1 ? 1.0f : 3.0f;
        if (n.thinkTimer < 0) n.thinkTimer = 0.25f;
        due.push_back(int(i));
    }
    auto perceiveRange = [&](int b, int e) {
        for (int k = b; k < e; ++k) perceive(npcs_[size_t(due[size_t(k)])]);
    };
    if (jobs && due.size() > 64) jobs->parallelFor(int(due.size()), 32, perceiveRange);
    else perceiveRange(0, int(due.size()));
    for (int i : due) {
        Npc& n = npcs_[size_t(i)];
        if (n.hidden) n.activityTime += 4.0f;  // hidden NPCs don't run move(): their clock advances here
        think(n, hour);
    }
    for (size_t i = 0; i < count; ++i)
        if (npcs_[i].reached) arrive(npcs_[i], hour);
    profile_.thinks = int(due.size());
    profile_.thinkMs = msSince(t1);

    // ---- paths (serial, budgeted per tick: the rest waits for the next tick) + static obstacle cache
    const auto t2 = std::chrono::steady_clock::now();
    int budget = maxPathsPerTick;
    const auto searchedBefore = nav_.stats.expanded;
    for (size_t i = 0; i < count && budget > 0 && nav_.stats.expanded - searchedBefore < NODES_SEARCHED_PER_TICK; ++i) {
        Npc& n = npcs_[i];
        if (!n.wantPath || n.hidden || n.indoors) continue;
        n.wantPath = false;
        --budget;
        profile_.paths++;
        const int goalNode = n.poi >= 0 && nav_.data().pois[size_t(n.poi)].node >= 0 ? nav_.data().pois[size_t(n.poi)].node : nav_.nearestNode(n.goal);
        const float keepRight = 0.3f + 0.3f * hash01(n.seed >> 13);
        if (length(n.goal - n.pos) < 12.0f && clearLine(n.pos, n.goal, 1e9f)) {
            n.path.assign(1, n.goal);  // close and in plain sight: no detour over the nodes of the network
        } else if (!nav_.findPath(n.pos, goalNode, n.goal, RADIUS, keepRight, n.path)) {
            n.path.assign(1, n.goal);  // unreachable: walk straight (the unstick ladder gives up on it)
        }
        n.pathIndex = 0;
        // off the corridor (pushed into a doorway or a gap between buildings by a crowd or a detour): the funnel
        // assumes we stand in the lane, so the first leg may cut a building corner. Back to a node in plain sight first.
        if (!clearLine(n.pos, n.path[0], 1e9f)) {
            scratchNodes_.clear();
            nav_.nodesNear(n.pos, 14.0f, scratchNodes_);
            for (int c : scratchNodes_)
                if (clearLine(n.pos, nav_.nodePos(c), 1e9f) && clearLine(nav_.nodePos(c), n.path[0], 1e9f)) {
                    n.path.insert(n.path.begin(), nav_.nodePos(c));
                    break;
                }
        }
        if (n.unstick > 0) n.stuckIndex = 0, n.stuckDist = length(n.path[0] - n.pos);  // a repath does not end the spell
    }
    for (size_t i = 0; i < count; ++i) {
        Npc& n = npcs_[i];
        if (n.lod != 0 || n.hidden || !world_.colliders || length(n.pos - staticsAt_[i]) < 1.5f) continue;
        statics_[i].clear();
        world_.colliders(n.pos.x, n.pos.y, 3.0f, statics_[i]);  // <= 3 m: CityPlan's grid, not a scan of all props
        staticsAt_[i] = n.pos;
    }
    profile_.pathMs = msSince(t2);

    // ---- move (parallel: every NPC reads the snapshot of the others, writes only itself)
    const auto t3 = std::chrono::steady_clock::now();
    auto moveRange = [&](int b, int e) {
        for (int k = b; k < e; ++k) move(size_t(k), dt);
    };
    if (jobs && count > 96) jobs->parallelFor(int(count), 48, moveRange);
    else moveRange(0, int(count));
    profile_.moveMs = msSince(t3);

    // ---- serial: barks, guards in the combat sim, NPCs that gave up their destination (unstick stage 4)
    const auto t4 = std::chrono::steady_clock::now();
    for (Npc& n : npcs_) {
        if (!n.giveUp) continue;
        if (n.indoors) {
            n.giveUp = false;
            arrive(n, hour);
            continue;
        }
        const float stuck = n.stuck;
        const uint8_t stage = n.unstick;
        n.decisions++;  // a different roll than the destination that failed
        releaseSeat(n);
        chooseDestination(n, hour);
        n.stuck = stuck, n.unstick = stage;  // the spell goes on: a wedged NPC still reaches the nudge
    }
    tendRepairs(dt);
    tendToilers(dt);
    int barkBudget = 3;  // a crowd should not all talk at once
    for (Npc& n : npcs_) {
        if (n.pending == NpcTrigger::Count) continue;
        const NpcTrigger t = n.pending;
        n.pending = NpcTrigger::Count;
        bool audience = false;
        for (const Observer& p : players_) audience = audience || length(p.pos - n.pos) < 30.0f;
        const bool angry = t == NpcTrigger::Smashed || t == NpcTrigger::Mend || t == NpcTrigger::Mended;
        const bool urgent = angry || t == NpcTrigger::Flee || t == NpcTrigger::Engage || t == NpcTrigger::Greet;
        if (!audience || (n.barkCooldown > 0 && !urgent) || barkBudget <= 0) continue;
        --barkBudget;
        emitBark(n, t, n.pendingOther, hour);
        n.pendingOther = 0;
    }
    if (world) strikeDown(*world);
    muster(dt);
    for (Npc& n : npcs_)
        if (n.fallen) tendFallen(n, dt);
        else if (world && n.role == NpcRole::Guard) syncGuard(n, *world, dt);
    profile_.syncMs = msSince(t4);
    profile_.totalMs = msSince(t0);
}

uint64_t NpcSim::stateHash() const {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) {
        const auto* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    };
    for (const Npc& n : npcs_) {
        mix(&n.id, sizeof n.id);
        mix(&n.pos, sizeof n.pos);
        mix(&n.vel, sizeof n.vel);
        mix(&n.yaw, sizeof n.yaw);
        mix(&n.walkPhase, sizeof n.walkPhase);
        mix(&n.activity, sizeof n.activity);
        mix(&n.hidden, sizeof n.hidden);
        mix(&n.indoors, sizeof n.indoors);
        mix(&n.building, sizeof n.building);
        mix(&n.indoorSpot, sizeof n.indoorSpot);
        mix(&n.y, sizeof n.y);
        mix(&n.poi, sizeof n.poi);
        mix(&n.fallen, sizeof n.fallen);
        mix(&n.drafted, sizeof n.drafted);
        const size_t ps = n.path.size();
        mix(&ps, sizeof ps);
    }
    for (uint8_t l : lampLit_) mix(&l, 1);
    return h;
}

}  // namespace game
