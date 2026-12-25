#include <algorithm>
#include <cmath>
#include <sstream>

#include "engine/core/json.hpp"
#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
float numberOf(const JsonVal& v, const char* key, float most) {
    const JsonVal* found = v.get(key);
    const float value = found ? found->asFloat() : 0.0f;
    return std::isfinite(value) ? std::clamp(value, 0.0f, most) : 0.0f;
}

std::string textOf(const JsonVal& v, const char* key) {
    const JsonVal* found = v.get(key);
    return found ? found->asStr() : std::string();
}
}

std::string WorldSim::writeEvents() const {
    std::ostringstream out;
    out << "{\"map\": \"" << (map_ ? map_->info().key : "") << "\", \"running\": [";
    bool first = true;
    for (const WorldEvent& e : worldEvents_) {
        if (e.def < 0) continue;
        const EventDef& def = eventDefs_->events[size_t(e.def)];
        out << (first ? "" : ", ") << "{\"event\": \"" << def.id << "\", \"stage\": \"" << def.stages[size_t(e.stage)].id << "\", \"site\": " << e.site << ", \"structure\": \""
            << (e.structure >= 0 && district() ? district()->structures[size_t(e.structure)].id : "") << "\", \"patience\": " << e.patienceLeft << ", \"time\": " << e.stageTime
            << ", \"travelled\": " << e.travelled << ", \"count\": " << e.count << ", \"integrity\": " << e.integrity << ", \"done\": [";
        for (size_t i = 0; i < e.turned.size(); ++i) out << (i ? ", " : "") << int(e.turned[i]);
        out << "]}";
        first = false;
    }
    out << "]}";
    return out.str();
}

bool WorldSim::readEvents(const JsonVal& stored) {
    const JsonVal* running = stored.get("running");
    if (!running || !eventDefs_ || !map_ || textOf(stored, "map") != map_->info().key) return false;
    worldEvents_.clear();
    for (const JsonVal& v : running->arr) {
        const int def = eventDefs_->index(textOf(v, "event"));
        const EventDef* d = eventDefs_->event(def);
        if (!d) continue;
        const std::string ruin = textOf(v, "structure");
        const int structure = ruin.empty() || !district() ? -1 : district()->structure(ruin);
        const int site = int(numberOf(v, "site", 1000.0f));
        if (d->ruins.empty() ? site >= int(d->sites.size()) : structure < 0) continue;
        beginEvent(def, site, structure, d->zone);
        WorldEvent& e = worldEvents_.back();
        const std::string stage = textOf(v, "stage");
        for (size_t k = 0; k < d->stages.size(); ++k)
            if (d->stages[k].id == stage) enterStage(e, int(k));
        e.patienceLeft = numberOf(v, "patience", d->patience);
        e.stageTime = numberOf(v, "time", d->stages[size_t(e.stage)].time);
        e.travelled = numberOf(v, "travelled", 1.0e5f);
        e.count = numberOf(v, "count", 1.0e5f);
        e.integrity = numberOf(v, "integrity", e.maxIntegrity);
        if (const JsonVal* done = v.get("done"))
            for (size_t i = 0; i < e.turned.size() && i < done->arr.size(); ++i) e.turned[i] = done->arr[i].asInt() != 0 ? 1 : 0;
    }
    return true;
}

}
