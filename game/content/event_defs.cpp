#include "game/content/event_defs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {

const NameTable<EventGoal> GOALS{{"defend", EventGoal::Defend}, {"valves", EventGoal::Valves}, {"escort", EventGoal::Escort}, {"hunt", EventGoal::Hunt},
                                 {"collect", EventGoal::Collect}, {"hold", EventGoal::Hold},    {"chase", EventGoal::Chase},   {"jump", EventGoal::Jump},
                                 {"work", EventGoal::Work},       {"deliver", EventGoal::Deliver}};
const NameTable<EncounterZone> ZONES{{"front", EncounterZone::Front}, {"active", EncounterZone::Active}, {"rear", EncounterZone::Rear}};
const NameTable<EventOutcome> OUTCOMES{{"success", EventOutcome::Success}, {"partial", EventOutcome::Partial}, {"failure", EventOutcome::Failure}, {"timeout", EventOutcome::Timeout}};
constexpr uint8_t PEACEFUL_PHASES = phaseBit(DistrictPhase::Normal) | phaseBit(DistrictPhase::Restored);

int readTheme(const JsonReader& r, const EnemyCatalog& enemies, int inherited) {
    return r.has("theme") ? r.reference("theme", enemies.themes) : inherited;
}

EventWave readWave(const JsonReader& r, const EnemyCatalog& enemies, int theme) {
    EventWave w;
    w.theme = readTheme(r, enemies, theme);
    r.number("delay", w.delay, 0.0f, 600.0f);
    r.number("progress", w.progress, 0.0f, 1.0f);
    for (const JsonReader& m : r.list("enemies")) {
        WaveMember member;
        member.enemy = m.reference("enemy", enemies.enemies, true);
        m.whole("count", member.count, 1, 20);
        m.number("perExtraMember", member.perExtraMember, 0.0f, 4.0f);
        w.members.push_back(member);
    }
    if (w.members.empty()) r.complain("Welle ohne Gegner");
    return w;
}

EventHazard readHazard(const JsonReader& r) {
    EventHazard h;
    r.number("gap", h.gap, 0.3f, 60.0f, true);
    r.number("radius", h.radius, 0.5f, 15.0f);
    r.number("windup", h.windup, 0.5f, 8.0f);
    r.number("damage", h.damage, 0.0f, 200.0f);
    r.whole("count", h.count, 1, 8);
    return h;
}

void readStages(const JsonReader& r, const EnemyCatalog& enemies, EventDef& event) {
    const std::vector<JsonReader> stages = r.list("stages");
    for (const JsonReader& s : stages) {
        EventStage stage;
        stage.id = s.text("id", true);
        stage.text = s.text("text", true);
        s.choice("goal", stage.goal, GOALS, true);
        s.number("time", stage.time, 10.0f, 1800.0f);
        s.number("amount", stage.amount, 1.0f, 600.0f);
        s.number("flee", stage.flee, 0.0f, 5.0f);
        s.number("reach", stage.reach, 0.5f, 25.0f);
        s.flag("gentle", stage.gentle);
        if (s.has("hazard")) stage.hazard = readHazard(s.child("hazard"));
        stage.alias = s.text("alias");
        stage.marker = s.text("marker");
        stage.action = s.text("action");
        stage.counter = s.text("counter");
        const int theme = readTheme(s, enemies, event.theme);
        for (const JsonReader& w : s.list("waves")) stage.waves.push_back(readWave(w, enemies, theme));
        event.stages.push_back(stage);
    }
    for (size_t i = 0; i < event.stages.size(); ++i) {
        event.stages[i].next = stages[i].reference("next", event.stages);
        event.stages[i].fallback = stages[i].reference("fallback", event.stages);
    }
    if (event.stages.empty()) r.complain("'stages' fehlt");
}

void checkStages(const JsonReader& r, const EventDef& event) {
    for (const EventStage& stage : event.stages) {
        const bool fights = stage.goal == EventGoal::Defend || stage.goal == EventGoal::Hunt || stage.goal == EventGoal::Chase;
        if (fights && stage.waves.empty()) r.complain("Stufe '" + stage.id + "' braucht 'waves'");
        const bool counted = stage.goal == EventGoal::Hold || stage.goal == EventGoal::Jump || stage.goal == EventGoal::Work;
        if (counted && stage.amount <= 0) r.complain("Stufe '" + stage.id + "' braucht 'amount'");
    }
}

void checkSites(const JsonReader& r, const EventDef& event) {
    for (const EventStage& stage : event.stages)
        if (!event.ruins.empty() && stage.goal == EventGoal::Escort) r.complain("ein Ereignis aus 'ruins' kennt keinen Weg zum Begleiten");
    for (const EventStage& stage : event.stages)
        for (const EventSite& site : event.sites) {
            const bool needsObjectives = stage.goal == EventGoal::Defend || stage.goal == EventGoal::Valves || stage.goal == EventGoal::Collect ||
                                         stage.goal == EventGoal::Chase || stage.goal == EventGoal::Work || stage.goal == EventGoal::Deliver;
            if (needsObjectives && site.objectives.empty()) r.complain("Stufe '" + stage.id + "' braucht 'objectives' an jedem Ort");
            if (stage.goal == EventGoal::Escort && site.path.size() < 2) r.complain("Stufe '" + stage.id + "' braucht einen 'path' an jedem Ort");
        }
}

EventTrigger readTrigger(const JsonReader& r) {
    EventTrigger t;
    r.range("health", t.health, 1.0f);
    r.whole("destroyed", t.destroyed, 0, 200);
    if (bool destination = false; r.has("destination")) {
        r.flag("destination", destination);
        t.destination = destination ? Tristate::Yes : Tristate::No;
    }
    return t;
}

EventFollowUp readFollowUp(const JsonReader& r) {
    EventFollowUp f;
    f.event = r.text("event", true);
    r.number("weight", f.weight, 1.0f, 50.0f);
    if (const JsonVal* after = r.json().get("after"))
        for (const JsonVal& name : after->arr)
            for (const auto& [key, outcome] : OUTCOMES)
                if (name.str == key) f.after |= outcomeBit(outcome);
    if (f.after == 0) r.complain("'after' nennt keinen Ausgang");
    return f;
}

/** What an unsolved event costs its district when its file names no price: ground lost to the titan, a slower rebuilding, a shorter feast. */
Consequence usualPrice(const EventDef& e) {
    constexpr float PRESSURE = 0.02f, PRESSURE_AT_TITAN = 0.03f, DANGER = 0.05f, SETBACK = 0.05f, FEAST_CUT = 0.1f;
    const auto during = [&](DistrictPhase p) { return (e.phases & phaseBit(p)) != 0; };
    Consequence c;
    if (during(DistrictPhase::Encounter)) c.pressure = e.zone == EncounterZone::Active ? PRESSURE_AT_TITAN : PRESSURE;
    else if (during(DistrictPhase::Normal) || during(DistrictPhase::Escalation)) c.progress = DANGER;
    else if (during(DistrictPhase::Aftermath) || during(DistrictPhase::Reconstruction)) c.progress = -SETBACK;
    else c.progress = FEAST_CUT;
    return c;
}

std::vector<std::string> namesIn(const JsonReader& r, const char* key) {
    std::vector<std::string> names;
    if (const JsonVal* list = r.json().get(key))
        for (const JsonVal& name : list->arr) names.push_back(name.str);
    return names;
}

EventDef readEvent(const JsonReader& r, const EnemyCatalog& enemies) {
    EventDef e;
    e.id = r.text("id", true);
    e.name = r.text("name", true);
    e.map = r.text("map", true);
    e.announce = r.text("announce", true);
    e.prop = r.text("prop");
    e.theme = readTheme(r, enemies, -1);
    r.number("patience", e.patience, 30.0f, 3600.0f);
    r.number("integrity", e.integrity, 1.0f, 10000.0f);
    r.number("weight", e.weight, 0.05f, 10.0f);
    r.whole("xp", e.xp, 0, 1000000);
    r.whole("coins", e.coins, 0, 1000000);
    e.phases = readPhases(r, "phases", PEACEFUL_PHASES);
    e.needs = readNeeds(r, "needs");
    r.number("chance", e.chance, 0.0f, 1.0f);
    r.number("cooldown", e.cooldown, 0.0f, 36000.0f);
    e.easedBy = r.text("easedBy");
    e.success = readConsequence(r.child("success"));
    e.failure = readConsequence(r.child("failure"));
    e.partial = readConsequence(r.child("partial"));
    e.timeout = readConsequence(r.child("timeout"));
    r.choice("zone", e.zone, ZONES);
    if (e.failure.empty()) e.failure = usualPrice(e);
    if (e.timeout.empty()) e.timeout = e.failure;
    r.number("partialFrom", e.partialFrom, 0.1f, 1.0f);
    if (r.has("when")) e.when = readTrigger(r.child("when"));
    if (r.has("scaling")) {
        r.child("scaling").number("amount", e.scaling.amount, 0.0f, 1.0f);
        r.child("scaling").number("time", e.scaling.time, -0.2f, 0.5f);
    }
    for (const JsonReader& f : r.list("followUps")) e.followUps.push_back(readFollowUp(f));
    for (const JsonReader& s : r.list("sites")) e.sites.push_back(readSite(s));
    e.ruins = namesIn(r, "ruins");
    e.things = namesIn(r, "things");
    e.towards = namesIn(r, "towards");
    if (e.sites.empty() == e.ruins.empty()) r.complain("genau eines von 'sites' und 'ruins' gehoert hierher");
    readStages(r, enemies, e);
    checkStages(r, e);
    checkSites(r, e);
    return e;
}

}

int EventCatalog::index(const std::string& id) const { return indexOfId(events, id); }

bool addEventDefinitions(const std::string& json, const EnemyCatalog& enemies, EventCatalog& catalog, std::vector<std::string>& problems) {
    const size_t before = problems.size();
    JsonVal value;
    if (!parseJson(json, value) || value.kind != JsonVal::Obj) {
        problems.push_back(": kein gueltiges JSON");
        return false;
    }
    const JsonReader root(value, "", problems);
    EventCatalog merged = catalog;
    for (const JsonReader& r : root.list("events")) {
        const EventDef event = readEvent(r, enemies);
        if (merged.index(event.id) >= 0) r.complain("Ereignis '" + event.id + "' ist doppelt");
        merged.events.push_back(event);
    }
    for (const EventDef& event : merged.events)
        for (const EventFollowUp& next : event.followUps)
            if (merged.index(next.event) < 0) root.complain("Ereignis '" + event.id + "': Folge '" + next.event + "' ist nicht definiert");
    if (problems.size() != before) return false;
    catalog = std::move(merged);
    return true;
}

EventCatalog loadEventCatalog(const std::string& directory, const EnemyCatalog& enemies, std::vector<std::string>& problems) {
    namespace fs = std::filesystem;
    EventCatalog catalog;
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory, ec))
        if (entry.path().extension() == ".json") files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const fs::path& file : files) {
        std::ifstream in(file, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const size_t first = problems.size();
        addEventDefinitions(text, enemies, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = file.filename().string() + problems[i];
    }
    return catalog;
}

const EventCatalog& eventCatalog() {
    static const EventCatalog catalog = [] {
        std::vector<std::string> problems;
        EventCatalog loaded = loadEventCatalog(resolveAssetDir("events"), enemyCatalog(), problems);
        for (const std::string& p : problems) std::cerr << "[Ereignisse] " << p << "\n";
        return loaded;
    }();
    return catalog;
}

}
