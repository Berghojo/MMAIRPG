#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr int CELLS_PER_STEP = 30;
constexpr float GOAL_MOVED = 14.0f;
constexpr float PROBE_BODY = 0.6f;
constexpr float ESCORT_AHEAD = 35.0f;
constexpr float SLOWEST_MARCH = 2.6f, FASTEST_MARCH = 3.6f, MARCH_SHARE = 0.6f, CATCH_UP = 0.7f;
constexpr float CHARGE_FROM = 24.0f, CHARGE_PACE = 0.92f;
constexpr float MEETING_RANGE = 17.0f;
constexpr float GATHER_SECONDS = 1.5f;
constexpr float ROOM_TO_EMERGE = 28.0f;
constexpr float STRIDE_AHEAD = 2.4f, POINT_REACHED = 1.6f, WAY_END = 6.0f;
constexpr float PASSING_AHEAD = 12.0f, PASSING_BESIDE = 13.0f;
constexpr float STRAGGLER_PATIENCE = 1.2f, STRAGGLER_LOST = 4.0f, STRAGGLER_SEARCH = 9.0f, UNSEEN = 32.0f, OFF_THE_WAY = 15.0f;
constexpr float FOOT_BERTH = 2.5f, FOOT_SHYNESS = 0.15f;
constexpr float STRIDE_IN_FILE = 1.2f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }

const HordeColumn* columnOf(const WorldEvent& e, int id) {
    for (const HordeColumn& c : e.columns)
        if (id != 0 && c.id == id) return &c;
    return nullptr;
}
}

GroundProbe WorldSim::hordeProbe() const {
    return [this](Vec2 to, float& floor) { return groundStep(to, floor, PROBE_BODY); };
}

/** A moving goal is met where it will be once the horde has come up. */
Vec2 WorldSim::hordeGoal(const WorldEvent& e) const {
    if (eventSite(e).path.empty()) return eventFocus(e);
    WorldEvent later = e;
    later.travelled += ESCORT_AHEAD;
    return eventFocus(later);
}

void WorldSim::updateScouts() {
    std::erase_if(hordeScouts_, [&](const auto& entry) { return std::none_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.id == entry.first; }); });
    const GroundProbe probe = hordeProbe();
    for (auto& [event, scout] : hordeScouts_) {
        if (scout.finished()) continue;
        scout.search(probe, CELLS_PER_STEP);
        return;
    }
}

/** True once the ground around the goal is known. A goal in a walled yard is approached from its entries. */
bool WorldSim::scoutForHorde(const WorldEvent& e) {
    const Vec2 goal = hordeGoal(e);
    const auto known = hordeScouts_.find(e.id);
    const bool fresh = known != hordeScouts_.end() && length(known->second.goal() - goal) < GOAL_MOVED;
    if (known != hordeScouts_.end() && !known->second.finished()) return false;
    const std::vector<Vec2>& entries = eventSite(e).entries;
    const size_t attempt = fresh ? known->second.attempt() + 1 : 0;
    if (fresh && (!known->second.walledIn() || attempt > entries.size())) return true;
    const Vec2 from = attempt == 0 ? goal : goal + entries[attempt - 1], start = findSpawn(from.x, from.y);
    hordeScouts_.insert_or_assign(e.id, HordeScout(goal, start, floorAt(start), attempt));
    return false;
}

int WorldSim::openColumn(WorldEvent& e, const EventWave& wave) {
    const auto scout = hordeScouts_.find(e.id);
    if (scout == hordeScouts_.end()) return 0;
    std::vector<Vec2> heroes;
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive()) heroes.push_back(flat(a.anim.pos));
    const EventSite& site = eventSite(e);
    const Vec2 wanted = site.entries[size_t(e.wavesSpawned) % site.entries.size()];
    HordeColumn column;
    column.way = scout->second.choose(hordeProbe(), wanted, e.usedSides, heroes);
    if (!column.way) return 0;
    column.id = nextColumn_++;
    column.pace = FASTEST_MARCH;
    for (const WaveMember& m : wave.members)
        if (const EnemyDef* def = enemies_->enemy(m.enemy)) column.pace = std::min(column.pace, def->run * MARCH_SHARE), column.strength += m.count;
    column.pace = std::max(column.pace, SLOWEST_MARCH);
    const Vec2 out = flat(column.way->points.front().at) - eventFocus(e);
    if (length(out) > 1.0f) e.usedSides.push_back(normalize(out));
    e.columns.push_back(column);
    return column.id;
}

void WorldSim::placeInColumn(Actor& a, const HordeColumn& column) {
    const float behind = float(a.enemy.rank / HORDE_FILES) * HORDE_ROW_SPACING;
    const float depth = float(hordeRows(column.strength)) * HORDE_ROW_SPACING;
    a.enemy.column = column.id;
    a.enemy.marched = column.age < GATHER_SECONDS ? std::max(0.0f, depth - behind) : 0.0f;
    const HordeWay::Point spot = column.way->pointAt(a.enemy.marched);
    Vec2 at = column.way->placeAt(a.enemy.marched, hordeSide(a.enemy.rank));
    float floor = spot.at.y;
    if (!groundStep(at, floor, PROBE_BODY)) at = flat(spot.at), floor = spot.at.y;
    const Vec2 heading = column.way->headingAt(a.enemy.marched);
    a.anim.pos = {at.x, floor, at.y};
    a.anim.yaw = std::atan2(heading.x, heading.y);
    a.home = at;
    a.enemy.homeFloor = floor;
    a.enemy.footing = a.anim.pos;
    a.stuckAt = at;
    const Actor* near = nearestPartyMember(at);
    if (near && length(flat(near->anim.pos) - at) < ROOM_TO_EMERGE) emerge(a);
}

bool WorldSim::columnMet(const WorldEvent& e, const HordeColumn& column) const {
    const Vec2 head = flat(column.way->pointAt(column.front).at);
    const Actor* hero = nearestPartyMember(head);
    if (hero && length(flat(hero->anim.pos) - head) < MEETING_RANGE) return true;
    return std::any_of(actors_.begin(), actors_.end(), [&](const Actor& a) { return a.enemy.event == e.id && a.enemy.column == column.id && a.alive() && !a.threat.empty(); });
}

void WorldSim::updateColumns(WorldEvent& e, float dt) {
    for (HordeColumn& c : e.columns) {
        if (c.age == 0) c.front = float(hordeRows(c.strength)) * HORDE_ROW_SPACING;
        c.age += dt;
        if (!c.heralded && announcementTime_ <= 0 && !c.charging) {
            c.heralded = true;
            events_.push_back({CombatEvent::HordeHorn, 0, 0, 0, c.way->pointAt(c.front).at});
            announce(std::string("Eine Horde naht aus dem ") + compassName(flat(c.way->points.front().at) - eventFocus(e)) + "!");
        }
        if (c.charging || c.age < GATHER_SECONDS) continue;
        c.front = std::min(c.way->length(), c.front + c.pace * dt);
        if (c.front < c.way->length() - CHARGE_FROM && !columnMet(e, c)) continue;
        c.charging = true;
        events_.push_back({CombatEvent::HordeHorn, 0, 0, 0, c.way->pointAt(c.front).at});
    }
    std::erase_if(e.columns, [&](const HordeColumn& c) {
        const bool more = std::any_of(e.reserves.begin(), e.reserves.end(), [&](const RaidReserve& r) { return r.column == c.id; });
        return !more && c.age > GATHER_SECONDS && std::none_of(actors_.begin(), actors_.end(), [&](const Actor& a) { return a.enemy.column == c.id && a.alive(); });
    });
}

std::vector<HordeSighting> WorldSim::approachingHordes() const {
    std::vector<HordeSighting> out;
    for (const WorldEvent& e : worldEvents_)
        for (const HordeColumn& c : e.columns) {
            if (c.charging) continue;
            const auto alive = std::count_if(actors_.begin(), actors_.end(), [&](const Actor& a) { return a.enemy.column == c.id && a.alive(); });
            if (alive > 0) out.push_back({c.way->pointAt(c.front).at, int(alive)});
        }
    return out;
}

bool WorldSim::marching(const Actor& a) const { return a.enemy.column != 0; }

/** Where to step next: along the way, or around a titan's foot standing on it, on the side that leads past it sooner. */
Vec2 WorldSim::stepPastFeet(const Actor& a, const HordeWay& way, Vec2 next) const {
    const Vec2 here = flat(a.anim.pos);
    for (const ColossalFoot& foot : colossus_.feet) {
        const Actor* leg = find(foot.actor);
        const Vec2 toFoot = foot.at - here;
        const float girth = leg ? leg->girth : 0.0f, distance = length(toFoot);
        if (distance >= girth + FOOT_BERTH || distance < 0.1f) continue;
        const Vec2 beyond = flat(way.pointAt(way.nearestAlong(foot.at, 0, way.length()) + girth + FOOT_BERTH).at) - here;
        if (dot(toFoot, beyond) <= 0) continue;
        const Vec2 inward = toFoot * (1.0f / distance), beside{-inward.y, inward.x};
        const float side = dot(beside, beyond) < 0 ? -1.0f : 1.0f;
        return here + (beside * side - inward * FOOT_SHYNESS) * STRIDE_AHEAD;
    }
    return clearOfFeet(next);
}

/** Someone caught on a corner goes back to the middle of the way, one nobody watches is simply put there. */
void WorldSim::freeStraggler(Actor& a, const HordeWay& way) {
    EnemyState& s = a.enemy;
    if (a.stuckTime < STRAGGLER_PATIENCE) return;
    const Vec2 here = flat(a.anim.pos);
    if (!s.singleFile) {
        s.singleFile = true;
        s.marched = way.nearestAlong(here, s.marched - STRAGGLER_SEARCH, s.marched + STRAGGLER_SEARCH);
    }
    const Actor* watcher = nearestPartyMember(here);
    if (a.stuckTime < STRAGGLER_LOST || (watcher && length(flat(watcher->anim.pos) - here) < UNSEEN)) return;
    a.anim.pos = way.pointAt(s.marched).at;
    a.stuckTime = 0;
}

/** Walks the actor along its column's way. False once it has arrived and goes for the objective itself. */
bool WorldSim::marchInColumn(Actor& a, const EnemyDef& def, const WorldEvent& e, float dt) {
    EnemyState& s = a.enemy;
    const HordeColumn* column = columnOf(e, s.column);
    if (!column) {
        s.column = 0;
        return false;
    }
    const HordeWay& way = *column->way;
    const Vec2 here = flat(a.anim.pos);
    const auto strayed = [&] { return length(flat(way.pointAt(s.marched).at) - here) > OFF_THE_WAY; };
    if (strayed()) s.marched = way.nearestAlong(here, 0, way.length());
    if (strayed() || s.marched >= way.length() - WAY_END || length(s.objective - here) < WAY_END) {
        s.column = 0;
        return false;
    }
    freeStraggler(a, way);
    const float side = s.singleFile ? 0.0f : hordeSide(s.rank);
    const float slot = column->front - float(s.rank / HORDE_FILES) * HORDE_ROW_SPACING;
    const float most = column->charging ? way.length() : std::max(0.0f, slot);
    while (s.marched < most && length(way.placeAt(s.marched, side) - here) < POINT_REACHED) s.marched += 0.5f;
    const float passed = std::min(most, way.nearestAlong(here, s.marched, s.marched + PASSING_AHEAD));
    if (passed > s.marched && length(flat(way.pointAt(passed).at) - here) < PASSING_BESIDE) s.marched = passed;
    const float lag = slot - s.marched;
    const float pace = column->charging ? def.run * CHARGE_PACE : std::clamp(column->pace + lag * CATCH_UP, 0.0f, def.run);
    const float stride = s.singleFile ? STRIDE_IN_FILE : STRIDE_AHEAD;
    const Vec2 ahead = stepPastFeet(a, way, way.placeAt(std::min(way.length(), s.marched + stride), side));
    const bool waits = !column->charging && (column->age < GATHER_SECONDS || pace < 0.2f);
    a.home = here;
    s.homeFloor = a.anim.pos.y;
    watchProgress(a, !waits, dt);
    moveActor(a, waits ? Vec2{0, 0} : steer(a, ahead), pace, dt, !waits);
    return true;
}

}
