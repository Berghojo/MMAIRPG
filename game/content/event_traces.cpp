#include "game/content/event_traces.hpp"

#include <array>

#include "game/content/event_defs.hpp"

namespace game {

namespace {
struct TraceLook {
    const char* name;
    float reach;
    const char* news;
};
constexpr std::array<TraceLook, size_t(TraceKind::Count)> LOOKS{{
    {"keine", 0, ""},
    {"fest", 9.0f, "Die Leute feiern! Am Festplatz erholt ihr euch schneller."},
    {"instandgesetzt", 8.0f, "Die Anlage laeuft wieder. Hier fuellen sich Dampf und Energie schneller auf."},
    {"gesichert", 45.0f, "Der Platz ist gesichert. Hier lagern vorerst keine Gegner mehr."},
    {"feuer", 2.4f, "Es brennt! Haltet euch von den Flammen fern."},
    {"dampf", 2.6f, "Die Leitungen sind geplatzt. Heisser Dampf versperrt den Weg."},
    {"sporen", 3.2f, "Die Sporen haben sich festgesetzt. Wer hindurchlaeuft, wird langsam."},
    {"fluch", 3.0f, "Der Boden ist verflucht. Er zehrt an eurer Energie."},
    {"zeitriss", 3.4f, "Ein Zeitriss bleibt offen. Darin vergeht alles langsamer."},
    {"lager", 7.0f, "Die Gegner schlagen hier ihr Lager auf. Vertreibt sie!"},
    {"truemmer", 12.0f, "Der Platz ist verwuestet. Die Leute raeumen auf."},
}};

TraceKind lossOf(const EventDef& def, const std::string& theme) {
    if (theme == "glut") return TraceKind::Fire;
    if (theme == "dampf") return TraceKind::Steam;
    if (theme == "sporen") return TraceKind::Spores;
    if (theme == "kult" || theme == "maskerade") return TraceKind::Curse;
    if (theme == "zeit") return TraceKind::Rift;
    if (theme == "diebe" || theme == "entern") return TraceKind::Camp;
    const EventGoal goal = def.stages.empty() ? EventGoal::Defend : def.stages.back().goal;
    if (goal == EventGoal::Hunt || goal == EventGoal::Chase || goal == EventGoal::Defend) return TraceKind::Camp;
    return goal == EventGoal::Valves ? TraceKind::Steam : TraceKind::Wreck;
}

TraceKind gainOf(const EventDef& def) {
    switch (def.stages.empty() ? EventGoal::Defend : def.stages.back().goal) {
        case EventGoal::Valves:
        case EventGoal::Work: return TraceKind::Repaired;
        case EventGoal::Defend:
        case EventGoal::Hunt:
        case EventGoal::Chase: return TraceKind::Guarded;
        default: return TraceKind::Feast;
    }
}
}

const char* traceName(TraceKind kind) { return LOOKS[size_t(kind)].name; }

bool parseTraceKind(const std::string& name, TraceKind& out) {
    for (size_t k = 0; k < LOOKS.size(); ++k)
        if (name == LOOKS[k].name) return out = TraceKind(k), true;
    return false;
}

TraceKind traceOf(const EventDef& def, const std::string& theme, EventOutcome outcome) {
    const Consequence* const results[] = {&def.success, &def.partial, &def.failure, &def.timeout};
    if (const std::string& own = results[size_t(outcome)]->trace; !own.empty()) {
        TraceKind kind = TraceKind::None;
        parseTraceKind(own, kind);
        return kind;
    }
    if (outcome == EventOutcome::Failure || outcome == EventOutcome::Timeout) return lossOf(def, theme);
    const TraceKind gain = gainOf(def);
    return gain == TraceKind::Feast && def.zone != EncounterZone::Count ? TraceKind::Guarded : gain;
}

bool traceHarms(TraceKind kind) { return kind >= TraceKind::Fire && kind < TraceKind::Count; }
float traceReach(TraceKind kind) { return LOOKS[size_t(kind)].reach; }
const char* traceNews(TraceKind kind) { return LOOKS[size_t(kind)].news; }
std::string factionSign(const std::string& faction, const std::string& piece) { return "events/faction_" + faction + "_" + piece + ".glb"; }

}
