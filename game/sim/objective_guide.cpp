#include "game/sim/objective_guide.hpp"

#include <algorithm>
#include <optional>

#include "game/sim/event_reach.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float RAIDERS_IN_SIGHT = 30.0f;
constexpr float PRESSURE_ALARM = 0.6f;
constexpr float ABOVE_RAIDER = 2.5f, ABOVE_FOOT = 6.0f, ABOVE_PART = 1.6f;

Vec2 flat(const Actor& a) { return {a.anim.pos.x, a.anim.pos.z}; }

std::string labelOr(const std::string& label, const char* usual) { return label.empty() ? usual : label; }

const Actor* nearestRaider(const WorldSim& sim, const WorldEvent& event, Vec2 from) {
    const Actor* best = nullptr;
    float bestDistance = 1e9f;
    for (const int id : event.actors) {
        const Actor* raider = sim.find(id);
        if (!raider || !raider->alive()) continue;
        if (const float distance = length(flat(*raider) - from); distance < bestDistance) best = raider, bestDistance = distance;
    }
    return best;
}

ObjectiveGuide attack(const std::string& instruction, const Actor& raider) { return {instruction, "GEGNER", flat(raider), 0, false, true}; }

struct EventGuideWriter {
    const WorldSim& sim;
    const WorldEvent& event;
    const EventStage& stage;
    const Actor& hero;

    float distanceTo(Vec2 at) const { return length(at - flat(hero)); }

    std::optional<size_t> nearestOpenItem() const {
        std::optional<size_t> best;
        for (size_t i = 0; i < event.items.size(); ++i)
            if (!event.turned[i] && (!best || distanceTo(event.items[i]) < distanceTo(event.items[*best]))) best = i;
        return best;
    }

    ObjectiveGuide hunt() const {
        if (const Actor* raider = nearestRaider(sim, event, flat(hero))) return attack("Besiege die Gegner am Marker", *raider);
        return {"Warte hier, gleich kommen Gegner", "HIER", sim.eventFocus(event), 0, false, true};
    }

    ObjectiveGuide chase() const {
        if (const Actor* thief = nearestRaider(sim, event, flat(hero))) return {"Lauf ihm nach und schlag ihn nieder", labelOr(stage.marker, "DIEB"), flat(*thief)};
        return {"Halte Ausschau, er taucht gleich auf", "HIER", sim.eventFocus(event), 0, false, true};
    }

    ObjectiveGuide defend() const {
        Vec2 post = sim.eventObjective(event, 0);
        for (size_t i = 1; i < sim.eventSite(event).objectives.size(); ++i)
            if (const Vec2 other = sim.eventObjective(event, i); distanceTo(other) < distanceTo(post)) post = other;
        const Actor* raider = nearestRaider(sim, event, flat(hero));
        if (raider && distanceTo(flat(*raider)) < RAIDERS_IN_SIGHT) return attack("Besiege die Angreifer, bevor sie die Marker erreichen", *raider);
        return {"Warte bei den Markern, gleich kommen Angreifer", labelOr(stage.marker, "SCHUETZEN"), post};
    }

    ObjectiveGuide valves() const {
        const size_t count = sim.eventSite(event).objectives.size();
        size_t next = count;
        for (size_t i = 0; i < count; ++i)
            if (!event.turned[i] && (next == count || distanceTo(sim.eventObjective(event, i)) < distanceTo(sim.eventObjective(event, next)))) next = i;
        if (next == count) return {stage.text, "", sim.eventFocus(event)};
        const Vec2 at = sim.eventObjective(event, next);
        const std::string action = labelOr(stage.action, "Ventil schliessen");
        const bool there = distanceTo(at) < VALVE_REACH;
        return {there ? "Druecke E: " + action : "Geh zu jedem Marker und druecke dort E", labelOr(stage.marker, "VENTIL"), at};
    }

    ObjectiveGuide escort() const {
        const Vec2 wagon = sim.eventFocus(event);
        const std::string name = labelOr(stage.marker, "WAGEN");
        if (distanceTo(wagon) > ESCORT_REACH) return {"Geh in den Kreis, nur mit dir geht es voran", name, wagon, ESCORT_REACH};
        if (sim.raidersWithin(event, wagon, ESCORT_BLOCK_RANGE)) return {"Besiege die Gegner, sie versperren den Weg", name, wagon, ESCORT_REACH, true};
        if (stage.gentle) return {"Geh langsam mit, wer rennt, zerbricht die Ladung", name, wagon, ESCORT_REACH};
        return {"Bleib im Kreis und geh mit bis zum Ziel", name, wagon, ESCORT_REACH};
    }

    ObjectiveGuide collect() const {
        const std::optional<size_t> item = nearestOpenItem();
        if (!item) return {stage.text, "", sim.eventFocus(event)};
        return {stage.flee > 0 ? "Lauf den Markern nach und beruehre sie" : "Lauf zu jedem Marker und beruehre ihn", labelOr(stage.marker, "FANG MICH"), event.items[*item]};
    }

    ObjectiveGuide hold() const {
        const Vec2 post = sim.eventFocus(event);
        const std::string name = labelOr(stage.marker, "BEWACHEN");
        if (distanceTo(post) > HOLD_RADIUS) return {"Stell dich in den Kreis", name, post, HOLD_RADIUS};
        if (sim.raidersWithin(event, post, HOLD_RADIUS)) return {"Vertreibe die Gegner aus dem Kreis", name, post, HOLD_RADIUS, true};
        return {"Bleib im Kreis, bis die Zeit voll ist", name, post, HOLD_RADIUS};
    }

    ObjectiveGuide jump() const {
        const Vec2 post = sim.eventFocus(event);
        return {distanceTo(post) > JUMP_RANGE ? "Geh in den Kreis und spring dort" : "Spring immer wieder mit der Leertaste", "HUEPF!", post, JUMP_RANGE};
    }

    ObjectiveGuide work() const {
        const std::optional<size_t> item = nearestOpenItem();
        if (!item) return {stage.text, "", sim.eventFocus(event)};
        const Vec2 at = event.items[*item];
        const float reach = stage.reach > 0 ? stage.reach : WORK_REACH;
        const std::string name = labelOr(stage.marker, "HILF MIT");
        if (sim.raidersWithin(event, at, std::max(reach, WORK_THREAT_RANGE))) return {"Besiege erst die Gegner am Marker", name, at, reach, true};
        if (distanceTo(at) > reach) return {"Stell dich in den Kreis, die Arbeit geht von selbst", name, at, reach};
        return {"Bleib im Kreis stehen, bis 100 % erreicht sind", name, at, reach};
    }

    ObjectiveGuide deliver() const {
        const Vec2 home = sim.eventFocus(event);
        if (std::find(event.carriers.begin(), event.carriers.end(), hero.id) != event.carriers.end()) return {"Trag die Last hierher", "HIERHER BRINGEN", home};
        std::optional<size_t> load;
        for (size_t i = 0; i < event.items.size(); ++i)
            if (!event.turned[i] && !event.carriers[i] && (!load || distanceTo(event.items[i]) < distanceTo(event.items[*load]))) load = i;
        if (!load) return {"Schuetze die Traeger", "HIERHER BRINGEN", home};
        return {"Lauf zum Marker, um die Last aufzuheben", labelOr(stage.marker, "AUFNEHMEN"), event.items[*load]};
    }

    std::vector<Vec3> raidersInSight() const {
        std::vector<Vec3> out;
        for (const int id : event.actors)
            if (const Actor* raider = sim.find(id); raider && raider->alive() && distanceTo(flat(*raider)) < RAIDERS_IN_SIGHT)
                out.push_back(raider->anim.pos + Vec3{0, ABOVE_RAIDER * raider->anim.scale, 0});
        return out;
    }

    bool mustFight(const ObjectiveGuide& guide) const {
        return guide.urgent || stage.goal == EventGoal::Hunt || stage.goal == EventGoal::Chase || stage.goal == EventGoal::Defend;
    }

    ObjectiveGuide write() const {
        ObjectiveGuide guide = task();
        if (mustFight(guide)) guide.strikes = raidersInSight();
        return guide;
    }

    ObjectiveGuide task() const {
        switch (stage.goal) {
            case EventGoal::Defend: return defend();
            case EventGoal::Valves: return valves();
            case EventGoal::Escort: return escort();
            case EventGoal::Hunt: return hunt();
            case EventGoal::Chase: return chase();
            case EventGoal::Collect: return collect();
            case EventGoal::Hold: return hold();
            case EventGoal::Jump: return jump();
            case EventGoal::Work: return work();
            case EventGoal::Deliver: return deliver();
        }
        return {stage.text, "", sim.eventFocus(event)};
    }
};

struct TitanGuideWriter {
    const WorldSim& sim;
    const ColossalDef& titan;
    const EncounterStatus& encounter;
    const Actor& hero;

    std::optional<size_t> nearestPart(PartRole role) const {
        std::optional<size_t> best;
        float bestDistance = 1e9f;
        for (size_t i = 0; i < titan.parts.size(); ++i) {
            if (titan.parts[i].role != role || encounter.parts[i].health <= 0) continue;
            if (const float distance = length(sim.colossalPartAt(i) - flat(hero)); distance < bestDistance) best = i, bestDistance = distance;
        }
        return best;
    }

    int standing(PartRole role) const {
        int count = 0;
        for (size_t i = 0; i < titan.parts.size(); ++i) count += titan.parts[i].role == role && encounter.parts[i].health > 0 ? 1 : 0;
        return count;
    }

    ObjectiveGuide strike(const std::string& instruction, bool urgent = false) const {
        Vec2 at = sim.colossus().at;
        float best = 1e9f;
        for (const ColossalFoot& foot : sim.colossus().feet)
            if (const float distance = length(foot.at - flat(hero)); foot.planted() && distance < best) at = foot.at, best = distance;
        ObjectiveGuide guide{instruction, "HIER ANGREIFEN", at, 0, urgent, true, {}};
        for (const ColossalFoot& foot : sim.colossus().feet)
            if (foot.planted()) guide.strikes.push_back({foot.at.x, foot.floor + ABOVE_FOOT, foot.at.y});
        return guide;
    }

    ObjectiveGuide destroy(PartRole role, const std::string& instruction, size_t nearest) const {
        ObjectiveGuide guide{instruction, titan.parts[nearest].name, sim.colossalPartAt(nearest), 0, false, false, {}};
        for (size_t i = 0; i < titan.parts.size(); ++i) {
            if (titan.parts[i].role != role || encounter.parts[i].health <= 0) continue;
            const Vec2 at = sim.colossalPartAt(i);
            guide.strikes.push_back({at.x, sim.floorAt(at) + titan.parts[i].height + ABOVE_PART, at.y});
        }
        return guide;
    }

    ObjectiveGuide useDevice(size_t device, const std::string& purpose) const {
        const ColossalPartDef& part = titan.parts[device];
        const bool there = sim.nearbyDevice(hero.anim.pos) == int(device);
        return {there ? "Druecke E: " + part.action : purpose + ": Lauf zum Marker und druecke E", part.name, sim.colossalPartAt(device), 0, true};
    }

    ObjectiveGuide breakShield(size_t shield) const {
        const ColossalPartDef& part = titan.parts[shield];
        const std::string left = part.name + " (noch " + std::to_string(standing(PartRole::Shield)) + ")";
        if (!sim.colossusMarches()) return destroy(PartRole::Shield, "Er ist geschuetzt! Zerstoere zuerst: " + left, shield);
        const BossRouteNode& next = titan.route.nodes[size_t(titan.route.edges[size_t(sim.colossalRoute().edge)].to)];
        return destroy(PartRole::Shield, "Lauf voraus: " + next.name + ". Dort zerstoeren: " + left, shield);
    }

    ObjectiveGuide write() const {
        const std::optional<size_t> device = nearestPart(PartRole::Device), shield = nearestPart(PartRole::Shield), mender = nearestPart(PartRole::Mender);
        const bool settled = !sim.colossusMarches();
        if (sim.colossus().channel > 0 && device) return useDevice(*device, "Unterbrich das Ritual");
        if (sim.colossus().channel > 0 && !shield) return strike("Unterbrich das Ritual: Schlag auf ihn ein", true);
        if (sim.colossus().stagger > 0) return strike("Er ist verwundbar: Jetzt zuschlagen", true);
        if (settled && device && sim.colossusAtGoal() && encounter.pressure > PRESSURE_ALARM) return useDevice(*device, "Senke " + titan.meter);
        if (shield) return breakShield(*shield);
        if (settled && mender) return destroy(PartRole::Mender, "Zerstoere zuerst: " + titan.parts[*mender].name + ". Es heilt ihn", *mender);
        return strike("Er ist ungeschuetzt: Greif ihn am Marker an");
    }
};
}

ObjectiveGuide guideThroughEvent(const WorldSim& sim, const WorldEvent& event, const Actor& hero) {
    const EventStage& stage = sim.eventDefs()->events[size_t(event.def)].stages[size_t(event.stage)];
    return EventGuideWriter{sim, event, stage, hero}.write();
}

ObjectiveGuide guideThroughTitanFight(const WorldSim& sim, const Actor& hero) {
    const DistrictDef* district = sim.district();
    if (!district || !sim.colossusFights()) return {};
    return TitanGuideWriter{sim, district->colossus, sim.districts()->status(district->map).encounter, hero}.write();
}

}
