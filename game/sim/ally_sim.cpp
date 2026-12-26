#include <algorithm>
#include <cmath>
#include <tuple>

#include "engine/core/rng.hpp"
#include "game/content/maps.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float EVENT_CREDIT_SHARE = 0.2f, TITAN_CREDIT_SHARE = 0.06f;
constexpr float START_CREDIT_PER_ALLY = 1.0f, MOST_START_CREDIT = 4.0f, MOST_CREDIT = 8.0f;
constexpr float CALL_RANGE = 60.0f, TITAN_CALL_RANGE = 110.0f, SUPPORT_RANGE = 45.0f;
constexpr float ALLY_LEASH = 12.0f, ANCHOR_REACH = 10.0f;
constexpr float RETREAT_BELOW = 0.3f, RESUME_ABOVE = 0.5f;
constexpr float SAFE_AFTER = 4.0f, RECOVERY_PER_SECOND = 0.06f;
constexpr float WIPE_PATIENCE = 5.0f, ABANDONED_AFTER = 60.0f;
constexpr float CHEER_SECONDS = 4.0f, LEAVE_SECONDS = 10.0f, STRAND_SECONDS = 2.0f, BODY_SECONDS = 6.0f;
constexpr float RETRY_SECONDS = 1.0f, PAUSE_BETWEEN_CASTS = 0.5f;
constexpr float SAME_LINE_REST = 15.0f, SQUAD_QUIET = 3.0f;
constexpr float JOLT_REST = 8.0f, FACE_SECONDS = 2.0f, INTERCEPT_SECONDS = 3.0f, INTERCEPT_RANGE = 3.0f;
constexpr float TITAN_BLOWS_ON_ALLIES = 0.25f;
constexpr float THREAT_RANGE = 10.0f, PRESSED_RANGE = 6.0f;
constexpr float FOCUS_MOVED = 2.0f, NEAR_POST = 0.6f, GATE_REACH = 2.0f;
constexpr float DISTANCE_STEP = 3.0f;
constexpr float WORTH_HEALING = 0.85f, WORTH_SHIELDING = 0.9f;
constexpr float SMALL_POOL = 5.0f, POOL_EDGE = 1.5f;
constexpr float NEARLY_OVERHEATED = 0.6f;
constexpr float MIGHT_SHARE = 0.5f;
constexpr float PART_STANDOFF = 7.0f;
constexpr int AID_TICKS = 3;
constexpr float TURN = 2.0f * PI;
constexpr std::array<float, 3> CHECKPOINTS{0.20f, 0.45f, 0.70f};
constexpr std::array<float, 4> GATE_DISTANCES{24.0f, 18.0f, 13.0f, 8.0f};
constexpr int GATE_BEARINGS = 24;
constexpr float GATE_STEP = 0.5f, GATE_CLIMB = 0.35f, SAME_FLOOR = 1.6f;
constexpr std::array<float, ALLY_ROLES> RING_METRES{4.5f, 7.0f, 6.0f, 5.5f};
constexpr std::array<float, 5> RING_SHIFTS{0.0f, 1.5f, -1.5f, 3.0f, -3.0f};
constexpr std::array<float, 5> BEARING_SHIFTS{0.0f, 0.3f, -0.3f, 0.7f, -0.7f};
constexpr float LINE_SPREAD = 0.62f, REAR_SPREAD = 0.7f;
constexpr float DETOUR_AFTER = 1.2f, DETOUR_TIME = 1.0f;
constexpr int MOST_DETOURS = 5;
constexpr float LANE_LEAD = 4.0f, LANE_END = 6.0f;

enum BarkLine : int { CALL_LINE, DEED_LINE, VICTORY_LINE };

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float bearingOf(Vec2 d) { return std::atan2(d.x, d.y); }
float turnBetween(float a, float b) { return std::remainder(b - a, TURN); }
float distanceBetween(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }
bool offensive(const AllyAbility& ability) { return ability.damage > 0 || (ability.mark && ability.aim == AllyAim::Enemy) || ability.slow > 0; }

int anchorOf(AllyRole role, int nth) {
    constexpr std::array<int, ALLY_ROLES> FIRST{0, 5, 8, 11};
    return FIRST[size_t(role)] + nth;
}

float anchorBearing(AllyRole role, int anchor, float front) {
    constexpr std::array<float, 5> LINE_SLOTS{0, -1, 1, -2, 2};
    if (role == AllyRole::Line) return front + LINE_SLOTS[size_t(anchor) % LINE_SLOTS.size()] * LINE_SPREAD;
    if (role == AllyRole::Champion) return front + LINE_SPREAD * 0.5f;
    if (role == AllyRole::Specialist) return front + PI + (anchor % 2 ? 1.0f : -1.0f) * REAR_SPREAD;
    return front + PI + (anchor % 2 ? -0.2f : 0.2f) * REAR_SPREAD;
}

Vec2 alongLane(Vec2 at, const AllySquad& squad) {
    const Vec2 lane = squad.focus - squad.gate;
    const float metres = std::max(0.1f, length(lane));
    const Vec2 ahead = lane * (1.0f / metres), walked = at - squad.gate;
    const float along = walked.x * ahead.x + walked.y * ahead.y;
    return squad.gate + ahead * std::clamp(along + LANE_LEAD, 0.0f, metres);
}

void face(CharacterState& s, Vec2 toward, float dt) {
    if (length(toward) > 1e-3f) s.yaw += turnBetween(s.yaw, bearingOf(toward)) * (1.0f - std::exp(-dt * 9.0f));
}
}  // namespace

AllyRoster allyRoster(int readiness, AllyCall call, bool championReady, uint32_t lot) {
    AllyRoster r;
    readiness = std::clamp(readiness, LOWEST_READINESS, HIGHEST_READINESS);
    constexpr std::array<int, 4> LINE{2, 3, 4, 5};
    constexpr int LONGEST_LINE = 5;
    r.line = LINE[size_t(readiness)];
    if (readiness == 1) (lot & 1u ? r.specialist : r.support) = 1;
    if (readiness >= 2) r.specialist = r.support = 1;
    if (readiness >= 2 && call != AllyCall::Event) r.line = std::min(LONGEST_LINE, r.line + 1);
    if (readiness >= 2 && call == AllyCall::Titan) r.specialist = 2;
    const bool joins = call == AllyCall::Titan || (lot >> 1) % 2u == 0;
    if (readiness == HIGHEST_READINESS && championReady && joins) r.champion = true, --r.line;
    return r;
}

void WorldSim::setAllies(const AllyCatalog* catalog) {
    allies_ = catalog;
    squads_.clear();
    allyCues_.clear();
    titanCheckpoint_ = -1;
    std::erase_if(actors_, [](const Actor& a) { return a.ally.active(); });
}

const AllyAbility* WorldSim::allyMarkOf(const Actor& a) const {
    const AllyUnit* unit = allies_ && a.mark.active() ? allies_->unit(a.mark.unit) : nullptr;
    return unit ? &unit->abilities[size_t(a.mark.ability)] : nullptr;
}

int WorldSim::allyReadiness() const { return district() ? districts_->status(map_->id).readiness : USUAL_READINESS; }

int WorldSim::alliesOnMap() const {
    return int(std::count_if(actors_.begin(), actors_.end(), [](const Actor& a) { return a.ally.active(); }));
}

AllySquad* WorldSim::squadOf(int id) {
    const auto found = std::find_if(squads_.begin(), squads_.end(), [&](const AllySquad& s) { return s.id == id; });
    return found == squads_.end() ? nullptr : &*found;
}

const EnemyDef* WorldSim::localCommon() const {
    if (!enemies_ || !map_) return nullptr;
    int home = -1, most = 0;
    for (size_t f = 0; f < enemies_->factions.size(); ++f)
        if (const int groups = enemies_->factions[f].groupsOn(mapInfo(map_->id).key); groups > most) home = int(f), most = groups;
    const EnemyDef* any = nullptr;
    for (const EnemyDef& e : enemies_->enemies) {
        if (e.rank != EnemyRank::Common) continue;
        if (e.faction == home) return &e;
        if (!any) any = &e;
    }
    return any;
}

float WorldSim::partyMight(Vec2 at) const {
    float might = 1;
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flat(a.anim.pos) - at) < TITAN_CALL_RANGE) might = std::max(might, heroMight(a));
    return std::pow(might, MIGHT_SHARE);
}

int WorldSim::allyCheckpoint() const {
    if (!district() || !colossusFights() || colossusMarches() || colossus_.rising > 0) return -1;
    const RouteProgress& route = colossalRoute();
    const float remaining = district()->colossus.route.remaining(route.node(), route.visited);
    const float covered = remaining >= NO_ROUTE ? 0.0f : route.travelled / std::max(1.0f, route.travelled + remaining);
    int reached = -1;
    for (size_t i = 0; i < CHECKPOINTS.size(); ++i)
        if (covered >= CHECKPOINTS[i] - 1e-4f) reached = int(i);
    return reached;
}

Vec2 WorldSim::allyFocus(const AllySquad& squad) const {
    if (!squad.titan()) {
        for (const WorldEvent& e : worldEvents_)
            if (e.id == squad.event && e.def >= 0) return eventFocus(e);
        return squad.focus;
    }
    if (!colossusFights() || colossusMarches()) return squad.focus;
    const Vec2 field = colossalField();
    const Actor* nearest = nullptr;
    for (const int id : colossus_.parts)
        if (const Actor* part = id ? find(id) : nullptr; part && part->alive() && (!nearest || length(flat(part->anim.pos) - field) < length(flat(nearest->anim.pos) - field))) nearest = part;
    if (!nearest) return field;
    const Vec2 toward = flat(nearest->anim.pos) - field;
    const float reach = length(toward);
    return reach <= PART_STANDOFF ? field : field + toward * ((reach - PART_STANDOFF) / reach);
}

bool WorldSim::allyMayStand(Vec2 at, float floor) const {
    if (map_ && !map_->inBounds(at.x, at.y, ACTOR_RADIUS)) return false;
    float height = floor;
    if (authoredCol_ && !authoredCol_->empty())
        return authoredCol_->supportHeight(at.x, at.y, floor, Ground::STEP_UP, Ground::FOOT_RADIUS, height) && std::abs(height - floor) < SAME_FLOOR;
    return !(city_ && city_->blockedAt(at.x, at.y, floor, ACTOR_RADIUS)) && std::abs(ground_.height(at.x, at.y, floor) - floor) < SAME_FLOOR;
}

bool WorldSim::openBetween(Vec2 from, Vec2 to, float floor) const {
    if (!authoredCol_ || authoredCol_->empty() || length(to - from) < 0.1f) return true;
    return !wallBetween({from.x, floor, from.y}, {to.x, floor, to.y});
}

bool WorldSim::allyApproach(AllySquad& squad) const {
    const float away = bearingOf(flat(actors_.front().anim.pos) - squad.focus);
    Actor scout;
    const auto lane = [&](float bearing, float metres) {
        scout.anim.pos = {squad.focus.x, squad.floor, squad.focus.y};
        for (float along = GATE_STEP; along <= metres; along += GATE_STEP) {
            const Vec2 at = squad.focus + heading(bearing) * along;
            const Vec3 next{at.x, ground_.height(at.x, at.y, scout.anim.pos.y), at.y};
            const bool blocked = !walkable(scout, at.x, at.y) || std::abs(next.y - scout.anim.pos.y) > GATE_CLIMB || (authoredCol_ && !authoredCol_->empty() && wallBetween(scout.anim.pos, next));
            if (blocked && along > ANCHOR_REACH * 0.3f) return false;
            scout.anim.pos = next;
        }
        return true;
    };
    for (const float metres : GATE_DISTANCES)
        for (int k = 0; k < GATE_BEARINGS; ++k) {
            const float bearing = away + float((k + 1) / 2) * (k % 2 ? 1.0f : -1.0f) * (TURN / float(GATE_BEARINGS));
            if (!lane(bearing, metres)) continue;
            squad.gate = squad.focus + heading(bearing) * metres;
            squad.gateFloor = scout.anim.pos.y;
            return true;
        }
    return false;
}

int WorldSim::spawnAlly(int unit, const AllySquad& squad, int anchor, float strength) {
    const AllyUnit& def = allies_->units[size_t(unit)];
    const Vec2 inward = squad.focus - squad.gate;
    const Vec2 ahead = length(inward) > 1e-3f ? inward * (1.0f / length(inward)) : Vec2{0, 1};
    const Vec2 side{ahead.y, -ahead.x};
    const Vec2 row = squad.gate + ahead * (float(anchor / 3) * 1.1f);
    const float floor = ground_.height(row.x, row.y, squad.gateFloor);
    Vec2 at = row + side * (float(anchor % 3 - 1) * 1.1f);
    if (!allyMayStand(at, floor) || !openBetween(row, at, floor)) at = row;
    const int id = addExternal(def.name, at, def.health * localCommon()->health * strength, 1.0f);
    Actor& a = actors_.back();
    a.anim.pos.y = ground_.height(at.x, at.y, floor);
    a.anim.yaw = bearingOf(ahead);
    a.anim.scale = def.scale;
    a.ally.unit = unit;
    a.ally.squad = squad.id;
    a.ally.anchor = anchor;
    a.strafeDir = anchor % 2 ? 1.0f : -1.0f;
    for (int k = 0; k < ALLY_ABILITIES; ++k) a.ally.cooldown[size_t(k)] = 0.4f * float(anchor % 5) + def.abilities[size_t(k)].cooldown * (k == 0 ? 0.0f : 0.15f);
    allyCues_.push_back({AllyCue::Arrive, id});
    return id;
}

int WorldSim::musterSquad(AllySquad squad, const AllyRoster& roster) {
    const AllyForce* force = allies_ && map_ ? allies_->of(map_->id) : nullptr;
    if (!force || !localCommon() || actors_.empty()) return 0;
    int room = MOST_ALLIES - alliesOnMap();
    if (room <= 0) return 0;
    squad.id = nextSquad_++;
    squad.floor = ground_.height(squad.focus.x, squad.focus.y, floorAt(squad.focus));
    if (!allyApproach(squad)) return 0;
    const float strength = partyMight(squad.focus);
    int came = 0;
    const auto send = [&](AllyRole role, int count) {
        for (int k = 0; k < count && room > 0; ++k, --room, ++came) spawnAlly(force->unit(role), squad, anchorOf(role, k), strength);
    };
    send(AllyRole::Champion, roster.champion ? 1 : 0);
    send(AllyRole::Line, std::min(2, roster.line));
    send(AllyRole::Support, roster.support);
    send(AllyRole::Specialist, roster.specialist);
    for (int k = 2; k < roster.line && room > 0; ++k, --room, ++came) spawnAlly(force->unit(AllyRole::Line), squad, anchorOf(AllyRole::Line, k), strength);
    const float blow = localCommon()->damage * strength;
    float granted = 0;
    for (const AllySquad& s : squads_) granted += s.ledger.startup;
    squad.ledger.open(std::clamp(MOST_START_CREDIT * blow - granted, 0.0f, START_CREDIT_PER_ALLY * float(came) * blow));
    squads_.push_back(squad);
    return squad.id;
}

int WorldSim::callAlliesTo(Vec2 at, const AllyRoster& roster) {
    AllySquad squad;
    squad.focus = at;
    return musterSquad(squad, roster);
}

void WorldSim::musterForEvents() {
    for (const WorldEvent& e : worldEvents_) {
        if (e.def < 0 || !e.engaged || std::any_of(squads_.begin(), squads_.end(), [&](const AllySquad& s) { return s.event == e.id; })) continue;
        AllySquad squad;
        squad.event = e.id;
        squad.focus = eventFocus(e);
        if (partyMembersNear(squad.focus, CALL_RANGE) == 0) continue;
        const EventSite& site = eventSite(e);
        if (!site.entries.empty()) squad.front = site.at + site.entries.front() - squad.focus;
        const bool escalated = district() && districts_->status(map_->id).phase == DistrictPhase::Escalation;
        const bool rested = !district() || districts_->status(map_->id).championRest <= 0;
        const uint32_t lot = hashU32(seed_ ^ hashU32(uint32_t(e.id) * 0x9e3779b9u + uint32_t(map_->id)));
        if (musterSquad(squad, allyRoster(allyReadiness(), escalated ? AllyCall::Escalation : AllyCall::Event, rested, lot)) == 0 && alliesOnMap() < MOST_ALLIES) {
            squad.id = nextSquad_++;
            squads_.push_back(squad);
        }
    }
}

void WorldSim::musterForTitan() {
    if (colossus_.body == 0) {
        titanCheckpoint_ = -1;
        return;
    }
    const int checkpoint = allyCheckpoint();
    if (checkpoint <= titanCheckpoint_ || partyMembersNear(colossalField(), TITAN_CALL_RANGE) == 0) return;
    if (std::any_of(squads_.begin(), squads_.end(), [](const AllySquad& s) { return s.titan(); })) return;
    AllySquad squad;
    squad.checkpoint = checkpoint;
    squad.focus = allyFocus(squad);
    squad.front = colossus_.at - squad.focus;
    const uint32_t lot = hashU32(seed_ ^ uint32_t(checkpoint + 1) * 0x51ed27u);
    const AllyRoster roster = allyRoster(allyReadiness(), AllyCall::Titan, districts_->status(map_->id).championRest <= 0, lot);
    if (musterSquad(squad, roster) == 0) {
        squad.focus = colossalField();
        if (musterSquad(squad, roster) == 0) return;
    }
    titanCheckpoint_ = checkpoint;
}

void WorldSim::settleSquad(int event, bool won) {
    for (AllySquad& s : squads_)
        if (s.event == event && event != 0) s.settled = true, s.won = won;
}

void WorldSim::updateAllies(float dt) {
    if (!allies_ || !enemies_ || !map_ || actors_.empty()) return;
    tendMarks(dt);
    musterForEvents();
    musterForTitan();
    for (AllySquad& squad : squads_) tendSquad(squad, dt);
    for (size_t i = 0; i < actors_.size(); ++i)
        if (actors_[i].ally.active() && actors_[i].alive()) tendAlly(actors_[i], dt);
    std::erase_if(actors_, [&](const Actor& a) {
        if (!a.ally.active()) return false;
        const bool gone = a.alive() ? a.ally.mode == AllyMode::Leave && a.ally.modeTime <= 0 : a.deadTime > BODY_SECONDS;
        if (gone) allyCues_.push_back({AllyCue::Depart, a.id});
        return gone;
    });
    std::erase_if(squads_, [&](const AllySquad& s) {
        return s.settled && std::none_of(actors_.begin(), actors_.end(), [&](const Actor& a) { return a.ally.active() && a.ally.squad == s.id; });
    });
}

void WorldSim::tendSquad(AllySquad& squad, float dt) {
    squad.quiet = std::max(0.0f, squad.quiet - dt);
    if (squad.titan()) {
        const bool beaten = colossus_.body == 0 || !colossusFights();
        if (!squad.settled && (beaten || colossusMarches())) {
            squad.settled = true;
            squad.won = beaten && district() && titanFell(districts_->status(map_->id).outcome);
        }
    } else if (squad.event != 0 && !squad.settled) {
        squad.settled = std::none_of(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.id == squad.event && e.def >= 0; });
    }
    if (!squad.settled)
        if (const Vec2 focus = allyFocus(squad); length(focus - squad.focus) > FOCUS_MOVED) {
            squad.focus = focus;
            squad.floor = ground_.height(focus.x, focus.y, squad.floor);
        }
    const float range = squad.titan() ? TITAN_CALL_RANGE : CALL_RANGE;
    squad.absent = partyMembersNear(squad.focus, range) > 0 ? 0.0f : squad.absent + dt;
    for (Actor& a : actors_) {
        if (!a.ally.active() || !a.alive() || a.ally.squad != squad.id || a.ally.leaving()) continue;
        if (squad.settled && squad.won) {
            enterAllyMode(a, AllyMode::Cheer);
            barkAlly(a, squad, VICTORY_LINE, allyUnit(a)->role == AllyRole::Champion);
        } else if (squad.settled || squad.absent > ABANDONED_AFTER) {
            enterAllyMode(a, AllyMode::Leave);
        } else if (squad.absent > WIPE_PATIENCE && a.ally.mode != AllyMode::Retreat) {
            enterAllyMode(a, AllyMode::Retreat);
        }
    }
}

void WorldSim::enterAllyMode(Actor& a, AllyMode mode) {
    AllyState& s = a.ally;
    s.mode = mode;
    s.modeTime = mode == AllyMode::Cheer ? CHEER_SECONDS : mode == AllyMode::Leave ? LEAVE_SECONDS : 0.0f;
    s.turns = 0;
    s.detour = 0;
    a.stuckTime = 0;
}

Vec2 WorldSim::allyPost(const Actor& a, const AllySquad& squad) const {
    const AllyRole role = allyUnit(a)->role;
    const float front = bearingOf(squad.front);
    const Vec2 rear = squad.gate - squad.focus;
    const bool resting = a.ally.mode == AllyMode::Retreat;
    const float bearing = resting ? bearingOf(rear) + (float(a.ally.anchor % 5) - 2.0f) * 0.25f : anchorBearing(role, a.ally.anchor, front);
    const float metres = resting ? std::min(ANCHOR_REACH, length(rear)) : RING_METRES[size_t(role)];
    for (const float turn : BEARING_SHIFTS)
        for (const float shift : RING_SHIFTS) {
            const Vec2 at = squad.focus + heading(bearing + turn) * std::clamp(metres + shift, 2.0f, ANCHOR_REACH);
            if (allyMayStand(at, squad.floor) && openBetween(squad.focus, at, squad.floor)) return at;
        }
    return squad.focus;
}

void WorldSim::walkAlly(Actor& a, Vec2 goal, float speed, float dt) {
    AllyState& s = a.ally;
    if (s.detour > 0) {
        s.detour -= dt;
        const Vec2 ahead = goal - flat(a.anim.pos);
        const Vec2 aside = Vec2{-ahead.y, ahead.x} * (s.turns % 2 ? 1.0f : -1.0f);
        goal = flat(a.anim.pos) + aside * (3.0f / std::max(0.1f, length(aside)));
    } else {
        watchProgress(a, true, dt);
        if (a.stuckTime > DETOUR_AFTER) {
            ++s.turns;
            s.detour = DETOUR_TIME * float(s.turns);
            a.stuckTime = 0;
        }
    }
    moveActor(a, steer(a, goal), speed, dt, true);
}

void WorldSim::tendAlly(Actor& a, float dt) {
    AllyState& s = a.ally;
    AllySquad* squad = squadOf(s.squad);
    const AllyUnit* unit = allyUnit(a);
    if (!squad || !unit) {
        s.mode = AllyMode::Leave, s.modeTime = 0;
        return;
    }
    for (float& c : s.cooldown) c = std::max(0.0f, c - dt);
    for (float& c : s.barkRest) c = std::max(0.0f, c - dt);
    s.pause = std::max(0.0f, s.pause - dt);
    if (s.cast >= 0) {
        driveAllyCast(a, dt);
        return;
    }
    if (a.anim.action != Action::None) {
        holdStill(a, dt);
        return;
    }
    tendAllyMode(a, *squad, dt);
}

void WorldSim::tendAllyMode(Actor& a, const AllySquad& squad, float dt) {
    AllyState& s = a.ally;
    const AllyUnit& unit = *allyUnit(a);
    const float share = a.hp / a.maxHp;
    if (s.leaving()) {
        s.modeTime = std::max(0.0f, s.modeTime - dt);
        if (s.mode == AllyMode::Cheer) {
            holdStill(a, dt);
            if (s.modeTime <= 0) enterAllyMode(a, AllyMode::Leave);
            return;
        }
        if (length(squad.gate - flat(a.anim.pos)) < GATE_REACH || s.turns >= MOST_DETOURS) s.modeTime = std::min(s.modeTime, dt);
        walkAlly(a, squad.gate, unit.walk * 1.6f, dt);
        return;
    }
    if (s.mode == AllyMode::Retreat) {
        if (a.regenDelay < SAFE_AFTER - 2.0f) a.hp = std::min(a.maxHp, a.hp + a.maxHp * RECOVERY_PER_SECOND * dt);
        if (share > RESUME_ABOVE && squad.absent <= 0) enterAllyMode(a, AllyMode::Hold), s.postOf = {1e9f, 1e9f};
    } else if (share < RETREAT_BELOW) {
        enterAllyMode(a, AllyMode::Retreat);
        s.postOf = {1e9f, 1e9f};
    }
    if (length(s.postOf - squad.focus) > FOCUS_MOVED || (s.mode == AllyMode::Retreat && s.modeTime <= 0)) {
        s.post = allyPost(a, squad);
        s.postOf = squad.focus;
        s.modeTime = 1;
        s.turns = 0;
    }
    const float toFocus = length(squad.focus - flat(a.anim.pos));
    if (s.mode == AllyMode::Arrive && toFocus < ANCHOR_REACH && foePresses(a, PRESSED_RANGE)) takePost(a);
    if (chooseAllyCast(a, squad)) return;
    Vec2 goal = s.mode == AllyMode::Arrive && toFocus > LANE_END && length(squad.gate - squad.focus) > LANE_END && s.turns < MOST_DETOURS - 1 ? alongLane(flat(a.anim.pos), squad) : s.post;
    float slack = NEAR_POST, speed = s.mode == AllyMode::Arrive || s.mode == AllyMode::Retreat || length(goal - flat(a.anim.pos)) > 4.0f ? unit.run : unit.walk;
    const Actor* foe = nullptr;
    if (s.mode != AllyMode::Retreat && s.mode != AllyMode::Arrive) foe = find(allyFoe(a, squad, unit.abilities[0], ALLY_LEASH));
    if (foe && !(unit.role == AllyRole::Line && a.fx.guardTime > 0)) {
        const Vec2 from = flat(foe->anim.pos), away = flat(a.anim.pos) - from;
        const float gap = std::max(0.1f, length(away)), touch = ACTOR_RADIUS * foe->anim.scale;
        const float wanted = std::clamp(gap, unit.preferred.min + touch, std::max(unit.preferred.min + touch, std::min(unit.preferred.max, unit.abilities[0].reach) + touch - 0.4f));
        const Vec2 spot = from + away * (wanted / gap);
        if (length(spot - squad.focus) < ALLY_LEASH && allyMayStand(spot, squad.floor)) goal = spot, slack = 0.4f, speed = unit.run;
    }
    const Vec2 toGoal = goal - flat(a.anim.pos);
    if (length(toGoal) > slack) {
        walkAlly(a, goal, speed, dt);
        if (s.turns < MOST_DETOURS) return;
        if (length(squad.focus - flat(a.anim.pos)) < ALLY_LEASH) {
            s.post = flat(a.anim.pos);
            s.turns = 0;
        } else if (a.stuckTime > STRAND_SECONDS || s.turns > MOST_DETOURS) {
            enterAllyMode(a, AllyMode::Leave);
            s.modeTime = STRAND_SECONDS;
        }
        return;
    }
    a.stuckTime = 0;
    if (s.mode == AllyMode::Arrive) takePost(a);
    face(a.anim, foe ? flat(foe->anim.pos) - flat(a.anim.pos) : squad.front, dt);
    holdStill(a, dt);
}

void WorldSim::takePost(Actor& a) {
    enterAllyMode(a, AllyMode::Hold);
    if (AllySquad* own = squadOf(a.ally.squad)) barkAlly(a, *own, CALL_LINE, false);
}

bool WorldSim::foePresses(const Actor& a, float range) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) {
        return o.faction == Faction::Hostile && o.reachable() && distanceBetween(a, o) < range + colossalGirth(o) && (o.enemy.mode == EnemyMode::Fight || o.enemy.event != 0 || o.colossal != NOT_COLOSSAL);
    });
}

bool WorldSim::claimedByAlly(const Actor& by, int target) const {
    return std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) {
        if (!o.ally.active() || o.id == by.id || o.ally.cast < 0 || o.ally.target != target) return false;
        const bool mine = allyUnit(by)->role == AllyRole::Line, theirs = allyUnit(o)->role == AllyRole::Line;
        return !mine && !theirs;
    });
}

bool WorldSim::offersOpening(const Actor& foe, const AllySquad& squad, const AllyMarkDef& mark) const {
    if (foe.colossal != NOT_COLOSSAL) {
        if (foe.colossal < 0 || !district()) return false;
        return mark.titan > 0 || mark.driesTitan > 0 ? (!mark.part || district()->colossus.parts[size_t(foe.colossal)].role == *mark.part) : false;
    }
    const EnemyDef* def = enemyDef(foe);
    if (!def) return false;
    const EnemyState& e = foe.enemy;
    const auto any = [&](auto has) { return std::any_of(def->abilities.begin(), def->abilities.end(), has); };
    switch (mark.opening) {
        case Opening::Any: return true;
        case Opening::Threat: return e.event != 0 && length(flat(foe.anim.pos) - squad.focus) < THREAT_RANGE;
        case Opening::Barrier: return e.barrier > 0;
        case Opening::Caster: return any([](const EnemyAbility& x) { return x.curse.marks > 0; });
        case Opening::Heat: return def->heat.active() && (e.overheated > 0 || e.heat > NEARLY_OVERHEATED);
        case Opening::Armour: return def->armour.front > def->armour.back;
        case Opening::Glider: return def->flight.active();
        case Opening::Pod: return e.ambusher && e.mode != EnemyMode::Hidden;
        case Opening::Grapple: return e.ability >= 0 && !e.released && def->abilities[size_t(e.ability)].knockback < 0;
        case Opening::Hidden: return e.hidden() || e.mode == EnemyMode::Emerging || e.ambusher;
        case Opening::Arrival: return e.arrived > 0;
        case Opening::Forecast: {
            const EnemyAbility* ability = enemyAbility(foe);
            return ability && !e.released && (ability->kind == EnemyAbilityKind::Blink || ability->kind == EnemyAbilityKind::Rewind);
        }
        case Opening::Rewound: return e.rewound > 0;
        case Opening::Regrowth: return foe.hp < foe.maxHp && (e.poolMend > 0 || e.mendTime > 0 || def->regeneration.rate > 0);
        case Opening::Source: return any([](const EnemyAbility& x) { return x.pool.seconds > 0; }) || def->heat.pool.seconds > 0;
        case Opening::Count: break;
    }
    return false;
}

bool WorldSim::openingRipe(const Actor& foe, const AllyMarkDef& mark, Vec2 from) const {
    if (foe.colossal != NOT_COLOSSAL) return true;
    const EnemyState& e = foe.enemy;
    switch (mark.opening) {
        case Opening::Barrier: return e.barrier > 0;
        case Opening::Heat: return e.overheated > 0;
        case Opening::Armour: return !armourTurns(foe, from);
        case Opening::Hidden: return !e.hidden();
        case Opening::Grapple: return e.ability < 0 || e.released;
        case Opening::Forecast: return e.arrived > 0;
        default: return true;
    }
}

int WorldSim::allyFoe(const Actor& a, const AllySquad& squad, const AllyAbility& ability, float reach) const {
    int best = 0;
    std::tuple<int, int, int, int> bestRank{99, 99, 99, 0};
    for (const Actor& o : actors_) {
        if (o.faction != Faction::Hostile || !o.alive() || o.instance || (!o.enemy.active() && o.colossal == NOT_COLOSSAL)) continue;
        const bool sought = ability.mark.has_value() && offersOpening(o, squad, *ability.mark);
        if (ability.mark ? !sought || o.mark.active() || claimedByAlly(a, o.id) : !o.reachable()) continue;
        const float gap = std::max(0.0f, distanceBetween(a, o) - std::max(colossalGirth(o), ACTOR_RADIUS * o.anim.scale));
        if (gap > reach || length(flat(o.anim.pos) - squad.focus) > ALLY_LEASH + ability.reach || std::abs(o.anim.pos.y - o.enemy.lift - a.anim.pos.y) > 4.0f) continue;
        const bool met = std::any_of(actors_.begin(), actors_.end(), [&](const Actor& h) { return partyMember(h) && o.threat.of(h.id) > 0; });
        const bool threatens = o.enemy.event != 0 && length(flat(o.anim.pos) - squad.focus) < THREAT_RANGE;
        if (o.enemy.active() && !met && !threatens && o.enemy.mode != EnemyMode::Fight && !(sought && o.enemy.hidden())) continue;
        const std::tuple rank{threatens ? 0 : 1, met || o.colossal >= 0 ? 0 : 1, int(gap / DISTANCE_STEP), o.id};
        if (best == 0 || rank < bestRank) best = o.id, bestRank = rank;
    }
    return best;
}

int WorldSim::allyFriend(const Actor& a, const AllyAbility& ability) const {
    int best = 0;
    float need = 0;
    for (const Actor& o : actors_) {
        const bool hero = partyMember(o);
        if ((!hero && !o.ally.active()) || !o.alive() || o.ally.leaving() || distanceBetween(a, o) > ability.reach || claimedByAlly(a, o.id)) continue;
        const float share = o.hp / o.maxHp;
        float urgency = 0;
        if (ability.heal > 0 && share < WORTH_HEALING && o.fx.aid.ticks == 0) urgency = 1.0f - share;
        if (ability.shield > 0 && share < WORTH_SHIELDING && o.fx.shield <= 0) urgency = 1.0f - share;
        if (ability.liftsCurse > 0) urgency = float(o.fx.curse.marks);
        if (ability.eases > 0 && o.fx.slowTime > 0) urgency = o.fx.slow;
        if (urgency <= 0) continue;
        if (hero) urgency *= 1.5f;
        if (urgency > need + 1e-4f) need = urgency, best = o.id;
    }
    return best;
}

int WorldSim::relievedHero(const Actor& a, const AllyAbility& ability) const {
    int best = 0;
    std::tuple<int, int, int> bestRank{99, 99, 0};
    for (const Actor& o : actors_) {
        if (!partyMember(o) || !o.alive() || distanceBetween(a, o) > ability.reach || !foePresses(o, SUPPORT_RANGE * 0.4f)) continue;
        bool wanted = false;
        for (size_t k = 0; k < ability.relief.size(); ++k) {
            const AllyRelief& has = o.fx.relief[k];
            wanted |= ability.relief[k] > 0 && (has.left <= 0 || has.share < ability.relief[k]);
        }
        if (!wanted) continue;
        const std::tuple rank{o.fx.curse.marks > 0 ? 0 : 1, int(distanceBetween(a, o) / DISTANCE_STEP), o.id};
        if (best == 0 || rank < bestRank) best = o.id, bestRank = rank;
    }
    return best;
}

int WorldSim::easedPool(const Actor& a, const AllyAbility& ability) const {
    int best = -1;
    float nearest = ability.reach;
    for (size_t i = 0; i < pools_.size(); ++i) {
        const EnemyPool& p = pools_[i];
        const Actor* owner = find(p.owner);
        const EnemyDef* def = owner ? enemyDef(*owner) : nullptr;
        const AllyPoolRelief& ease = ability.pool;
        const bool helps = (ease.damage > 0 && p.damage > 0) || (ease.slow > 0 && p.slow > 0) || (ease.mend > 0 && p.mend > 0) || (ease.stall > 0 && p.stall > 0);
        if (p.radius > SMALL_POOL || p.eased.seconds > 0 || p.left < POOL_EDGE || !helps || (def && def->rank == EnemyRank::Boss)) continue;
        const float distance = std::max(0.0f, length(flat(p.pos) - flat(a.anim.pos)) - p.radius);
        if (distance < nearest) nearest = distance, best = int(i);
    }
    return best;
}

int WorldSim::latchedTrap(const Actor& a, const AllyAbility& ability) const {
    int best = 0;
    float nearest = ability.reach;
    for (const EnemyTrap& t : traps_) {
        const Actor* owner = find(t.owner);
        const EnemyDef* def = owner ? enemyDef(*owner) : nullptr;
        if (t.latched > 0 || (def && def->rank == EnemyRank::Boss)) continue;
        const float distance = length(flat(t.pos) - flat(a.anim.pos));
        if (distance < nearest) nearest = distance, best = t.id;
    }
    return best;
}

int WorldSim::allyTarget(const Actor& a, const AllySquad& squad, const AllyAbility& ability, float reach) const {
    switch (ability.aim) {
        case AllyAim::Enemy: return allyFoe(a, squad, ability, reach);
        case AllyAim::Self: return foePresses(a, PRESSED_RANGE) && a.fx.guardTime <= 0 ? a.id : 0;
        case AllyAim::Friend: return allyFriend(a, ability);
        case AllyAim::Heroes: return relievedHero(a, ability);
        case AllyAim::Pool:
            if (const int pool = easedPool(a, ability); pool >= 0) return pools_[size_t(pool)].owner;
            return ability.relieves() && std::any_of(pools_.begin(), pools_.end(), [&](const EnemyPool& p) { return length(flat(p.pos) - flat(a.anim.pos)) < ability.reach; })
                       ? relievedHero(a, ability)
                       : 0;
        case AllyAim::Trap: return latchedTrap(a, ability);
    }
    return 0;
}

bool WorldSim::chooseAllyCast(Actor& a, const AllySquad& squad) {
    AllyState& s = a.ally;
    if (s.pause > 0 || s.mode == AllyMode::Arrive || squad.absent > 0) return false;
    const AllyUnit& unit = *allyUnit(a);
    const float blow = localCommon()->damage * partyMight(squad.focus);
    constexpr std::array<int, ALLY_ABILITIES> SIGNATURE_FIRST{2, 1, 0};
    for (const int k : SIGNATURE_FIRST) {
        const AllyAbility& ability = unit.abilities[size_t(k)];
        if (s.cooldown[size_t(k)] > 0) continue;
        if (offensive(ability) && s.mode == AllyMode::Retreat) continue;
        if (ability.damage > 0 && squad.ledger.credit < ability.damage * blow * 0.5f) continue;
        const int target = allyTarget(a, squad, ability, ability.reach);
        if (target == 0) continue;
        beginAllyCast(a, k, target);
        return true;
    }
    return false;
}

void WorldSim::beginAllyCast(Actor& a, int index, int target) {
    const AllyAbility& ability = allyUnit(a)->abilities[size_t(index)];
    AllyState& s = a.ally;
    s.cast = index;
    s.released = false;
    s.target = target;
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.skillAnim = ability.anim;
    a.enemy.rate = skillAnimTiming(ability.anim).release / ability.windup;
    if (const Actor* t = find(target); t && t->id != a.id)
        if (const Vec2 toward = flat(t->anim.pos) - flat(a.anim.pos); length(toward) > 1e-3f) a.anim.yaw = bearingOf(toward);
    if (ability.shifts) shove(a, heading(a.anim.yaw + (a.strafeDir > 0 ? 0.5f : -0.5f) * PI), 1.6f, 0.3f);
    allyCues_.push_back({AllyCue::Cast, a.id, index, target});
}

void WorldSim::driveAllyCast(Actor& a, float dt) {
    AllyState& s = a.ally;
    const AllyAbility& ability = allyUnit(a)->abilities[size_t(s.cast)];
    const bool playing = a.anim.action == Action::Skill && a.anim.skillAnim == ability.anim;
    if (playing && !s.released && a.anim.actionTime >= skillAnimTiming(ability.anim).release) {
        s.released = true;
        a.enemy.rate = 1;
        s.cooldown[size_t(s.cast)] = ability.cooldown;
        releaseAllyCast(a, ability);
    }
    if (!playing) {
        if (!s.released) s.cooldown[size_t(s.cast)] = std::max(s.cooldown[size_t(s.cast)], RETRY_SECONDS);
        s.cast = -1;
        s.target = 0;
        s.pause = PAUSE_BETWEEN_CASTS;
        a.enemy.rate = 1;
    }
    holdStill(a, dt);
}

void WorldSim::releaseAllyCast(Actor& a, const AllyAbility& ability) {
    AllyState& s = a.ally;
    AllySquad* squad = squadOf(s.squad);
    if (!squad) return;
    Actor* target = find(s.target);
    const bool strikes = ability.aim == AllyAim::Enemy;
    if (strikes || ability.aim == AllyAim::Friend || ability.aim == AllyAim::Heroes) {
        const float slackened = ability.reach * 1.25f + 1.0f;
        if (!target || !target->alive() || distanceBetween(a, *target) - colossalGirth(*target) - ACTOR_RADIUS * target->anim.scale > slackened) return;
        if (strikes && target->colossal == NOT_COLOSSAL && wallBetween(a.anim.pos, target->anim.pos)) return;
        if (strikes && partyMembersNear(squad->focus, squad->titan() ? TITAN_CALL_RANGE : CALL_RANGE) == 0) return;
    }
    allyCues_.push_back({AllyCue::Release, a.id, s.cast, s.target});
    if (s.cast == 2) barkAlly(a, *squad, DEED_LINE, allyUnit(a)->role == AllyRole::Champion);
    if (ability.guard > 0) a.fx.guard = std::max(a.fx.guardTime > 0 ? a.fx.guard : 0.0f, ability.guard), a.fx.guardTime = std::max(a.fx.guardTime, ability.seconds);
    if (ability.holds) {
        for (Actor& o : actors_) {
            const EnemyDef* def = enemyDef(o);
            const Actor* prey = find(o.target);
            if (!def || def->rank != EnemyRank::Common || !o.reachable() || o.enemy.event == 0 || (prey && partyMember(*prey)) || distanceBetween(a, o) > INTERCEPT_RANGE) continue;
            o.fx.tauntTime = INTERCEPT_SECONDS, o.fx.tauntBy = a.id;
            break;
        }
    }
    switch (ability.aim) {
        case AllyAim::Enemy:
            if (ability.mark) layMarks(a, ability);
            if (ability.damage > 0 || ability.slow > 0) allyHits(a, ability, *target);
            break;
        case AllyAim::Self:
            for (size_t k = 0; k < ability.relief.size(); ++k) soothe(a, ReliefFrom(k), ability.relief[k], ability.seconds);
            break;
        case AllyAim::Friend: aidFriend(a, ability, *target); break;
        case AllyAim::Heroes: relieveHeroes(a, ability); break;
        case AllyAim::Pool:
            if (const int pool = easedPool(a, ability); pool >= 0) pools_[size_t(pool)].eased = ability.pool;
            else relieveHeroes(a, ability);
            break;
        case AllyAim::Trap:
            for (EnemyTrap& t : traps_)
                if (t.id == s.target) t.latched = ability.latch;
            break;
    }
}

void WorldSim::allyHits(Actor& a, const AllyAbility& ability, Actor& foe) {
    const AllySquad* squad = squadOf(a.ally.squad);
    const EnemyDef* def = enemyDef(foe);
    const bool common = def && def->rank == EnemyRank::Common;
    if (ability.slow > 0 && def && def->rank != EnemyRank::Boss) {
        foe.fx.slow = std::max(foe.fx.slowTime > 0 ? foe.fx.slow : 0.0f, ability.slow);
        foe.fx.slowTime = std::max(foe.fx.slowTime, ability.slowSeconds);
    }
    if (ability.damage <= 0) return;
    float amount = ability.damage * localCommon()->damage * partyMight(squad->focus);
    if (def && armourTurns(foe, flat(a.anim.pos)) && def->armour.front > 0) amount *= ability.armoured;
    damageFrom(a.id, a.anim.pos, foe, amount, 1.0f, false);
    if (!foe.alive() || !common) return;
    const Actor* prey = find(foe.target);
    if (ability.turns && !(prey && partyMember(*prey))) foe.fx.tauntTime = FACE_SECONDS, foe.fx.tauntBy = a.id;
    if (!ability.jolts || foe.enemy.joltRest > 0 || foe.enemy.mode == EnemyMode::Emerging || foe.enemy.lift > 0) return;
    foe.enemy.joltRest = JOLT_REST;
    cancelEnemyAbility(foe);
    startAction(foe, Action::Hit);
}

void WorldSim::layMark(Actor& foe, const Actor& by, int index) {
    const AllyMarkDef& mark = *allyUnit(by)->abilities[size_t(index)].mark;
    if (const AllyAbility* laid = allyMarkOf(foe); laid && laid->mark->bonus > mark.bonus) return;
    foe.mark = {by.ally.unit, index, mark.seconds, mark.hits};
}

void WorldSim::layMarks(Actor& a, const AllyAbility& ability) {
    const AllySquad& squad = *squadOf(a.ally.squad);
    const int index = a.ally.cast;
    if (Actor* first = find(a.ally.target)) layMark(*first, a, index);
    for (int k = 1; k < ability.most; ++k) {
        Actor* next = find(allyFoe(a, squad, ability, ability.reach));
        if (!next) return;
        layMark(*next, a, index);
    }
}

void WorldSim::aidFriend(const Actor& a, const AllyAbility& ability, Actor& target) {
    const float body = localCommon()->health * partyMight(flat(a.anim.pos));
    if (ability.heal > 0) {
        const float perTick = std::min(ability.heal * target.maxHp, ability.healCap * body) / float(AID_TICKS);
        AllyAid& aid = target.fx.aid;
        if (aid.ticks == 0 || perTick >= aid.amount) aid = {perTick, 1.0f, AID_TICKS};
    }
    if (ability.shield > 0) {
        const auto cover = [&](Actor& o) {
            const float amount = std::min(ability.shield * body, ability.shieldCap * o.maxHp);
            if (o.fx.shield > amount) return;
            o.fx.shield = amount;
            o.fx.shieldTime = std::max(o.fx.shieldTime, ability.seconds);
        };
        cover(target);
        for (int left = ability.most - 1; left > 0; --left)
            for (Actor& o : actors_) {
                if (o.id == target.id || (!partyMember(o) && !o.ally.active()) || !o.alive() || o.fx.shield > 0 || distanceBetween(a, o) > ability.reach) continue;
                cover(o);
                break;
            }
    }
    CurseState& curse = target.fx.curse;
    if (ability.liftsCurse > 0 && curse.marks > 0 && --curse.marks == 0) curse = {};
    if (ability.eases > 0) target.fx.slowTime *= 1.0f - ability.eases;
    for (size_t k = 0; k < ability.relief.size(); ++k) soothe(target, ReliefFrom(k), ability.relief[k], ability.seconds);
}

void WorldSim::relieveHeroes(const Actor& a, const AllyAbility& ability) {
    for (int k = 0; k < ability.most; ++k) {
        Actor* hero = find(relievedHero(a, ability));
        if (!hero) return;
        for (size_t r = 0; r < ability.relief.size(); ++r) soothe(*hero, ReliefFrom(r), ability.relief[r], ability.seconds);
    }
}

void WorldSim::soothe(Actor& target, ReliefFrom from, float share, float seconds) {
    AllyRelief& has = target.fx.relief[size_t(from)];
    if (share <= 0 || (has.left > 0 && has.share > share)) return;
    has.left = has.left > 0 && has.share == share ? std::max(has.left, seconds) : seconds;
    has.share = share;
}

float WorldSim::useMark(const Actor& attacker, Actor& target, Vec2 from) {
    const AllyAbility* laid = allyMarkOf(target);
    if (!laid || !partyMember(attacker) || !openingRipe(target, *laid->mark, from)) return 1.0f;
    const AllyMarkDef& mark = *laid->mark;
    const bool titan = target.colossal != NOT_COLOSSAL;
    const EnemyDef* def = enemyDef(target);
    if (--target.mark.hits <= 0) target.mark = {};
    EnemyState& e = target.enemy;
    if (mark.dries > 0) e.dry = titan ? mark.driesTitan : def && def->towering() ? mark.driesElite : mark.dries, e.dryTime = mark.drySeconds;
    if (def && mark.delaysCurse > 0)
        for (size_t k = 0; k < def->abilities.size(); ++k)
            if (def->abilities[k].curse.marks > 0) e.cooldown[k] += mark.delaysCurse;
    if (def && mark.prolongs > 0 && e.overheated > 0) {
        e.overheated += mark.prolongs;
        e.rate = std::max(0.05f, (skillAnimTiming(SkillAnim::Overheat).length - target.anim.actionTime) / e.overheated);
    }
    if (def && mark.grounds > 0) {
        e.rest = std::max(e.rest, 0.0f) + mark.grounds;
        if (def->rank == EnemyRank::Common) e.aloft = std::min(e.aloft, 0.1f);
    }
    events_.push_back({CombatEvent::Impact, attacker.id, target.id, 0, target.anim.pos + Vec3{0, target.anim.scale, 0}});
    return 1.0f + (titan ? mark.titan : mark.bonus);
}

float WorldSim::allyBooked(const Actor* attacker, const Actor& target, float amount) {
    if (!attacker || target.faction != Faction::Hostile || squads_.empty()) return amount;
    if (attacker->ally.active()) {
        AllySquad* squad = squadOf(attacker->ally.squad);
        if (!squad) return 0;
        const EnemyDef* def = enemyDef(target);
        const bool met = std::any_of(actors_.begin(), actors_.end(), [&](const Actor& h) { return partyMember(h) && target.threat.of(h.id) > 0; });
        const bool mayFinish = def && !def->towering() && met;
        return squad->ledger.spend(std::min(amount, mayFinish ? target.hp : std::max(0.0f, target.hp - 1.0f)));
    }
    if (!partyMember(*attacker)) return amount;
    const float dealt = std::min(amount, target.hp);
    for (AllySquad& squad : squads_) {
        const bool here = squad.titan() ? target.colossal != NOT_COLOSSAL || length(flat(target.anim.pos) - squad.focus) < SUPPORT_RANGE
                                        : target.enemy.event != 0 ? target.enemy.event == squad.event : length(flat(target.anim.pos) - squad.focus) < SUPPORT_RANGE;
        if (!here || !localCommon()) continue;
        squad.ledger.earn(dealt, squad.titan() ? TITAN_CREDIT_SHARE : EVENT_CREDIT_SHARE, MOST_CREDIT * localCommon()->damage * partyMight(squad.focus));
        break;
    }
    return amount;
}

void WorldSim::allyFell(const Actor& a) {
    const AllyUnit* unit = allyUnit(a);
    if (unit && unit->role == AllyRole::Champion && district()) districts_->restChampion(map_->id);
}

float WorldSim::allyDamageTaken(const Actor* attacker) const {
    return attacker && attacker->colossal != NOT_COLOSSAL ? TITAN_BLOWS_ON_ALLIES : 1.0f;
}

void WorldSim::tendMarks(float dt) {
    const auto age = [dt](float& left) { left = std::max(0.0f, left - dt); };
    for (Actor& a : actors_) {
        if (a.faction != Faction::Hostile) continue;
        if (a.mark.left > 0 && (a.mark.left -= dt) <= 0) a.mark = {};
        age(a.enemy.dryTime);
        age(a.enemy.arrived);
        age(a.enemy.rewound);
        age(a.enemy.joltRest);
    }
}

void WorldSim::barkAlly(Actor& a, AllySquad& squad, int line, bool urgent) {
    float& rest = a.ally.barkRest[size_t(line)];
    if (rest > 0 || (!urgent && squad.quiet > 0)) return;
    rest = SAME_LINE_REST;
    squad.quiet = SQUAD_QUIET;
    allyCues_.push_back({AllyCue::Bark, a.id, line});
}

}  // namespace game
