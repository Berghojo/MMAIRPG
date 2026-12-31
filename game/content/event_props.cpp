#include "game/content/event_props.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MOST_DEGREES = 3600;
constexpr const char* KIT_PROP = "prop_";

const NameTable<EventGoal> GOALS{{"defend", EventGoal::Defend}, {"valves", EventGoal::Valves}, {"escort", EventGoal::Escort}, {"hunt", EventGoal::Hunt}, {"collect", EventGoal::Collect},
                                 {"hold", EventGoal::Hold},     {"chase", EventGoal::Chase},   {"jump", EventGoal::Jump},     {"work", EventGoal::Work}, {"deliver", EventGoal::Deliver}};
const NameTable<NpcPosture> POSTURES{{"stehen", NpcPosture::Stand}, {"gehen", NpcPosture::Stand}, {"haemmern", NpcPosture::Hammer}, {"ducken", NpcPosture::Cower}, {"winken", NpcPosture::Wave}};
const NameTable<WorkTrace> TRACES{{"funken", WorkTrace::Sparks}, {"dampf", WorkTrace::Steam}, {"staub", WorkTrace::Dust}, {"holz", WorkTrace::Wood}, {"stein", WorkTrace::Stone}, {"erde", WorkTrace::Earth}};

EventPropPart readPart(const JsonReader& r) {
    EventPropPart part;
    part.model = r.text("modell", true);
    r.colour("ort", part.at);
    r.colour("achse", part.axis);
    r.number("quer", part.across, -180, 180);
    r.number("ab", part.from, -MOST_DEGREES, MOST_DEGREES);
    r.number("grad", part.swing, -MOST_DEGREES, MOST_DEGREES);
    r.number("laeuft", part.runsWhenDone, -MOST_DEGREES, MOST_DEGREES);
    r.number("staendig", part.runs, -MOST_DEGREES, MOST_DEGREES);
    r.number("rollt", part.rollRadius, 0.05f, 3);
    return part;
}

EventPropCrew readCrew(const JsonReader& r) {
    EventPropCrew crew;
    r.whole("zahl", crew.count, 1, 8, true);
    r.choice("haltung", crew.posture, POSTURES, true);
    crew.walks = r.text("haltung") == "gehen";
    r.number("abstand", crew.distance, 0, 6);
    r.flag("danach", crew.onlyAfterwards);
    r.flag("wache", crew.guards);
    return crew;
}

EventPropLook readLook(const std::string& id, const JsonVal& value, const std::string& where, std::vector<std::string>& problems) {
    const JsonReader r(value, where, problems);
    EventPropLook look;
    look.id = id;
    look.model = r.text("modell");
    r.whole("stufen", look.stages, 1, 8);
    r.number("quer", look.across, -180, 180);
    r.flag("verschwindet", look.leaves);
    r.flag("leuchtet", look.lit);
    r.choice("arbeit", look.trace, TRACES, true);
    if (const JsonVal* kinds = value.get("statt"))
        for (const JsonVal& kind : kinds->arr) look.standsFor.push_back(kind.str);
    if (const JsonVal* parts = value.get("teile"))
        for (const JsonVal& part : parts->arr) look.parts.push_back(readPart(JsonReader(part, where + ".teile", problems)));
    if (const JsonVal* crew = value.get("leute")) look.crew = readCrew(JsonReader(*crew, where + ".leute", problems));
    if (look.model.empty() && look.crew.count == 0) r.complain("weder 'modell' noch 'leute'");
    return look;
}

std::map<std::string, int> readNames(const JsonVal& root, const char* key, const EventPropBook& book, const std::string& path, std::vector<std::string>& problems) {
    std::map<std::string, int> out;
    const JsonVal* names = root.get(key);
    if (!names) {
        problems.push_back(path + ": '" + key + "' fehlt");
        return out;
    }
    for (const auto& [word, look] : names->obj) {
        const int index = indexOfId(book.looks, look.str);
        if (index < 0) problems.push_back(path + ": '" + word + "' nennt das unbekannte Ding '" + look.str + "'");
        else out[word] = index;
    }
    return out;
}

/** These goals happen around people and enemies, the event's own prop says nothing about them. */
bool ignoresOwnProp(EventGoal goal) { return goal == EventGoal::Hunt || goal == EventGoal::Chase; }
}

const char* eventGoalName(EventGoal goal) {
    const auto named = std::find_if(GOALS.begin(), GOALS.end(), [&](const auto& entry) { return entry.second == goal; });
    return named == GOALS.end() ? "" : named->first;
}

float EventPropPart::angle(float progress, bool done, float seconds, float way) const {
    const float rolled = rollRadius > 0 ? -way / rollRadius * 180.0f / PI : 0.0f;
    return from + swing * progress + (done ? runsWhenDone * seconds : 0.0f) + runs * seconds + rolled;
}

int EventPropLook::stageAt(float progress, bool done) const {
    const int last = stages - 1;
    if (done || last == 0) return last;
    return std::clamp(int(std::floor(progress * float(last))), 0, last - 1);
}

std::string EventPropLook::modelAt(float progress, bool done) const { return stages > 1 ? model + "_" + std::to_string(stageAt(progress, done)) : model; }

std::vector<std::string> EventPropLook::models() const {
    std::vector<std::string> out;
    if (model.empty()) return out;
    if (stages <= 1) return {model};
    for (int stage = 0; stage < stages; ++stage) out.push_back(model + "_" + std::to_string(stage));
    return out;
}

const EventPropLook* EventPropBook::named(const std::string& id) const {
    const int index = indexOfId(looks, id);
    return index < 0 ? nullptr : &looks[size_t(index)];
}

const EventPropLook* EventPropBook::lookOf(const EventDef& def, const EventStage& stage) const {
    if (!ignoresOwnProp(stage.goal))
        if (const EventPropLook* own = named(def.prop)) return own;
    const std::string goal = eventGoalName(stage.goal);
    for (const std::string& word : {goal + ":" + stage.marker, stage.marker})
        if (const auto known = words.find(word); known != words.end()) return &looks[size_t(known->second)];
    if (!def.prop.empty() && !ignoresOwnProp(stage.goal)) return nullptr;
    const auto usual = goals.find(goal);
    return usual == goals.end() ? nullptr : &looks[size_t(usual->second)];
}

bool mapShowsIt(const EventDef& def, const EventStage& stage, const EventPropLook* look) {
    const bool stays = stage.goal == EventGoal::Valves || stage.goal == EventGoal::Work || stage.goal == EventGoal::Defend || stage.goal == EventGoal::Hold;
    if (!stays || def.things.empty()) return false;
    const auto among = [](const std::vector<std::string>& kinds, const std::string& kind) { return std::find(kinds.begin(), kinds.end(), kind) != kinds.end(); };
    if (look) return std::all_of(def.things.begin(), def.things.end(), [&](const std::string& kind) { return among(look->standsFor, kind); });
    return def.prop.rfind(KIT_PROP, 0) == 0 && among(def.things, def.prop.substr(std::string(KIT_PROP).size()));
}

EventPropBook readEventProps(const std::string& path, std::vector<std::string>& problems) {
    EventPropBook book;
    JsonVal root;
    if (!readJsonFile(path, root, problems)) return book;
    book.destination = JsonReader(root, path, problems).text("ziel", true);
    if (const JsonVal* things = root.get("dinge"))
        for (const auto& [id, value] : things->obj) book.looks.push_back(readLook(id, value, path + "." + id, problems));
    book.words = readNames(root, "woerter", book, path, problems);
    book.goals = readNames(root, "ohne_wort", book, path, problems);
    return book;
}

}
