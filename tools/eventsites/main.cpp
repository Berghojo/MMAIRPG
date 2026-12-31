#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/content/authored_map.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/content/maps.hpp"
#include "game/sim/open_way.hpp"
#include "game/sim/world_sim.hpp"

using namespace mm;
using namespace game;

namespace {

constexpr float GROUP_REACH = 20.0f, THINGS_APART = 4.0f, SPOT_NEAREST = 1.2f, SPOT_FARTHEST = 4.6f, SPOT_STEP = 0.4f, SPOT_SHIFT = 0.35f, ROUNDING = 0.2f, STOREY = 2.5f;
constexpr float ENTRY_NEAREST = 20.0f, ENTRY_STEP = 4.0f, ENTRY_FARTHEST = 32.0f, HEIGHT_TOLERANCE = 0.8f;
constexpr float HAUL_NEAREST = 9.0f, HAUL_FARTHEST = 26.0f, TRIP_NEAREST = 55.0f, TRIP_FARTHEST = 125.0f, WAGON_RADIUS = 1.0f, LONGEST_DETOUR = 1.45f;
constexpr float NEAR_TITAN = 260.0f, STRETCH = 1.7f, CLEAR_OF_PARTS = 9.0f, SAME_PLACE = 45.0f;
constexpr int DIRECTIONS = 16, ORDINARY_SITES = 7, PHASE_SITES = 3, TRIES_PER_SITE = 220;

struct Thing {
    std::string kind;
    Vec2 at;
    float height;
};

struct Placed {
    EventSite site;
    std::vector<Vec2> fixtures;
};

std::string kindOf(const std::string& glb) {
    const size_t slash = glb.find_last_of('/'), start = slash == std::string::npos ? 0 : slash + 1;
    const std::string stem = glb.substr(start, glb.find_last_of('.') - start);
    return stem.rfind("prop_", 0) == 0 ? stem.substr(5) : "";
}

class Surveyor {
public:
    explicit Surveyor(MapId id) : id_(id) {
        if (!loadAuthoredMap(id, 1337, plan_, data_)) std::exit(1);
        sim_ = std::make_unique<WorldSim>(plan_.hf, 7, [](float, float, float, std::vector<Collider>&) {});
        sim_->setMap(&plan_);
        sim_->setAuthoredCollision(&data_.collision);
        sim_->spawnPlayer("Held", sim_->findSpawn(plan_.spawn.x, plan_.spawn.y));
        for (const AuthoredProp& p : data_.scene.props)
            if (const std::string kind = kindOf(p.glb); !kind.empty() && p.visible && p.building < 0) things_.push_back({kind, {p.pos.x, p.pos.z}, p.pos.y});
        district_ = districtCatalog().of(id);
    }

    void survey() {
        std::printf("  \"%s\": {", mapInfo(id_).key);
        std::vector<Vec2> ordinary;
        bool first = true;
        for (const EventDef& event : eventCatalog().events) {
            if (event.map != mapInfo(id_).key || event.things.empty()) continue;
            const bool everyday = (event.phases & phaseBit(DistrictPhase::Normal)) != 0;
            const int wanted = everyday ? ORDINARY_SITES : PHASE_SITES;
            lenient_ = false;
            std::vector<Placed> sites = sitesFor(event, wanted, ordinary);
            lenient_ = true;
            if (int(sites.size()) < (wanted + 1) / 2)
                if (std::vector<Placed> more = sitesFor(event, wanted, ordinary); more.size() > sites.size()) sites = std::move(more);
            std::fprintf(stderr, "%s %s: %zu Orte\n", mapInfo(id_).key, event.id.c_str(), sites.size());
            std::printf("%s\n    \"%s\": [", first ? "" : ",", event.id.c_str());
            first = false;
            for (size_t i = 0; i < sites.size(); ++i) print(sites[i], i > 0);
            std::printf("]");
            if (everyday)
                for (const Placed& p : sites) ordinary.push_back(p.site.at);
        }
        std::printf("\n  }");
    }

private:
    MapId id_;
    MapPlan plan_;
    AuthoredMapData data_;
    std::unique_ptr<WorldSim> sim_;
    std::vector<Thing> things_;
    const DistrictDef* district_ = nullptr;
    bool lenient_ = false;

    float stretched(float reach) const { return lenient_ ? STRETCH * reach : reach; }

    static void print(const Placed& p, bool more) {
        const auto points = [](const char* key, const std::vector<Vec2>& list) {
            if (list.empty()) return;
            std::printf(", \"%s\": [", key);
            for (size_t i = 0; i < list.size(); ++i) std::printf("%s[%.1f, %.1f]", i ? ", " : "", double(list[i].x), double(list[i].y));
            std::printf("]");
        };
        std::printf("%s\n      {\"at\": [%.1f, %.1f]", more ? "," : "", double(p.site.at.x), double(p.site.at.y));
        points("entries", p.site.entries);
        points("objectives", p.site.objectives);
        points("path", p.site.path);
        points("fixtures", p.fixtures);
        std::printf("}");
    }

    std::optional<Vec2> standable(Vec2 at) const {
        for (const Vec2 shift : {Vec2{0, 0}, {ROUNDING, ROUNDING}, {-ROUNDING, ROUNDING}, {ROUNDING, -ROUNDING}, {-ROUNDING, -ROUNDING}, {ROUNDING, 0}, {-ROUNDING, 0}, {0, ROUNDING}, {0, -ROUNDING}})
            if (const Vec2 near = at + shift; length(sim_->findSpawn(near.x, near.y) - near) > SPOT_SHIFT) return std::nullopt;
        return at;
    }

    bool walkable(Vec2 from, Vec2 to, float detour = LONGEST_DETOUR) const {
        const std::vector<Vec2> way = findOpenWay(data_.collision, {from.x, sim_->floorAt(from), from.y}, to);
        if (way.empty() || length(way.back() - to) > 2.0f) return false;
        float walked = length(way.front() - from);
        for (size_t i = 1; i < way.size(); ++i) walked += length(way[i] - way[i - 1]);
        return walked < 6.0f + detour * length(to - from);
    }

    std::optional<Vec2> spotBeside(const Thing& thing, Vec2 towards) const {
        std::optional<Vec2> best;
        for (float r = SPOT_NEAREST; r < SPOT_FARTHEST && !best; r += SPOT_STEP) {
            float nearest = 1e9f;
            for (int k = 0; k < DIRECTIONS; ++k) {
                const float a = 2 * PI * float(k) / float(DIRECTIONS);
                const Vec2 at = thing.at + Vec2{std::sin(a), std::cos(a)} * r;
                if (length(at - towards) >= nearest || std::abs(sim_->floorAt(at) - thing.height) > HEIGHT_TOLERANCE || !standable(at)) continue;
                best = at, nearest = length(at - towards);
            }
        }
        return best;
    }

    bool clearOfTitan(Vec2 at) const {
        for (const BossRouteNode& node : district_->colossus.route.nodes) {
            if (length(node.field - at) < 2 * CLEAR_OF_PARTS) return false;
            for (const Vec2 part : node.parts)
                if (length(part - at) < CLEAR_OF_PARTS) return false;
        }
        return true;
    }

    bool inTheRuins(Vec2 at) const {
        return std::any_of(district_->colossus.route.nodes.begin(), district_->colossus.route.nodes.end(), [&](const BossRouteNode& n) { return length(n.at - at) < stretched(NEAR_TITAN); });
    }

    std::vector<const Thing*> around(const std::vector<const Thing*>& all, const Thing& seed, float nearest, float farthest) const {
        std::vector<const Thing*> out;
        for (const Thing* t : all)
            if (const float d = length(t->at - seed.at); d >= nearest && d <= farthest && std::abs(t->height - seed.height) < 0.2f * d + 0.5f) out.push_back(t);
        std::sort(out.begin(), out.end(), [&](const Thing* a, const Thing* b) { return length(a->at - seed.at) < length(b->at - seed.at); });
        return out;
    }

    std::vector<Vec2> entriesOf(Vec2 at, const std::vector<Vec2>& goals) const {
        std::vector<Vec2> out;
        const float turn = std::fmod(std::abs(at.x * 0.37f + at.y * 0.61f), 2 * PI);
        for (int k = 0; k < DIRECTIONS && out.size() < 3; ++k) {
            const float a = turn + 2 * PI * float((k * 5) % DIRECTIONS) / float(DIRECTIONS);
            const Vec2 out1{std::sin(a), std::cos(a)};
            if (std::any_of(out.begin(), out.end(), [&](Vec2 e) { return dot(e * (1.0f / length(e)), out1) > 0.5f; })) continue;
            for (float r = ENTRY_NEAREST; r <= ENTRY_FARTHEST; r += ENTRY_STEP) {
                const Vec2 from = at + out1 * r;
                if (!standable(from) || !std::all_of(goals.begin(), goals.end(), [&](Vec2 goal) { return walkable(from, goal); })) continue;
                out.push_back(out1 * r);
                break;
            }
        }
        return out;
    }

    std::optional<Placed> gather(const EventDef& event, const Thing& seed, const std::vector<const Thing*>& kin, size_t wanted) const {
        std::vector<const Thing*> chosen{&seed};
        for (const Thing* t : around(kin, seed, THINGS_APART, stretched(GROUP_REACH))) {
            if (chosen.size() >= wanted) break;
            if (std::all_of(chosen.begin(), chosen.end(), [&](const Thing* c) { return length(c->at - t->at) >= THINGS_APART; })) chosen.push_back(t);
        }
        if (chosen.size() < 2 && wanted > 1 && !lenient_) return std::nullopt;
        Vec2 middle{0, 0};
        for (const Thing* t : chosen) middle = middle + t->at * (1.0f / float(chosen.size()));
        Placed placed;
        std::vector<Vec2> spots;
        for (const Thing* t : chosen) {
            const std::optional<Vec2> spot = spotBeside(*t, middle);
            if (!spot || !clearOfTitan(*spot)) continue;
            spots.push_back(*spot);
            placed.fixtures.push_back(t->at);
        }
        if (spots.empty() || (wanted > 1 && spots.size() < 2 && !lenient_)) return std::nullopt;
        for (size_t i = 0; spots.size() < wanted && i < 24; ++i) {
            const float a = 2 * PI * float(i) / 8.0f + 0.3f, r = 2.4f + 1.1f * float(i / 8);
            const Vec2 extra = spots[i % spots.size()] + Vec2{std::sin(a), std::cos(a)} * r;
            if (!standable(extra) || std::any_of(spots.begin(), spots.end(), [&](Vec2 s) { return length(s - extra) < 2.2f; })) continue;
            const Vec2 owner = placed.fixtures[i % placed.fixtures.size()];
            spots.push_back(extra);
            placed.fixtures.push_back(owner);
        }
        if (spots.size() < wanted) return std::nullopt;
        const bool hauled = event.stages.front().goal == EventGoal::Deliver;
        std::optional<Vec2> centre;
        if (hauled) {
            const std::vector<const Thing*> targets = around(ofKinds(event.towards), seed, HAUL_NEAREST, stretched(HAUL_FARTHEST));
            for (const Thing* t : targets)
                if ((centre = spotBeside(*t, middle))) {
                    placed.fixtures.push_back(t->at);
                    break;
                }
        } else {
            for (float r = 0; r < 9.0f && !centre; r += 1.0f)
                for (int k = 0; k < 8 && !centre; ++k) {
                    const Vec2 at = middle + Vec2{std::sin(float(k) * PI / 4), std::cos(float(k) * PI / 4)} * r;
                    if (std::abs(sim_->floorAt(at) - seed.height) < 1.5f) centre = standable(at);
                }
        }
        if (!centre || !clearOfTitan(*centre)) return std::nullopt;
        for (const Vec2 spot : spots)
            if (!walkable(spot, *centre)) return std::nullopt;
        placed.site.at = *centre;
        for (const Vec2 spot : spots) placed.site.objectives.push_back(spot - *centre);
        for (Vec2& f : placed.fixtures) f = f - *centre;
        std::vector<Vec2> goals = spots;
        goals.push_back(*centre);
        placed.site.entries = entriesOf(*centre, goals);
        return placed.site.entries.size() >= 2 ? std::optional(placed) : std::nullopt;
    }

    std::optional<Placed> stage(const Thing& seed) const {
        const std::optional<Vec2> at = spotBeside(seed, seed.at + Vec2{0.1f, 0.2f});
        if (!at || !clearOfTitan(*at)) return std::nullopt;
        Placed placed;
        placed.site.at = *at;
        placed.fixtures.push_back(seed.at - *at);
        placed.site.entries = entriesOf(*at, {*at});
        return placed.site.entries.size() >= 2 ? std::optional(placed) : std::nullopt;
    }

    std::optional<Placed> trip(const EventDef& event, const Thing& seed) const {
        const std::optional<Vec2> start = spotBeside(seed, seed.at + Vec2{0.1f, 0.2f});
        if (!start) return std::nullopt;
        OpenWayLimits limits;
        limits.bodyRadius = WAGON_RADIUS;
        int tries = 0;
        for (const Thing* target : around(ofKinds(event.towards), seed, TRIP_NEAREST, stretched(TRIP_FARTHEST))) {
            if (++tries > 6) break;
            const std::optional<Vec2> end = spotBeside(*target, seed.at);
            if (!end) continue;
            std::vector<Vec2> way = findOpenWay(data_.collision, {start->x, sim_->floorAt(*start), start->y}, *end, limits);
            if (way.size() < 2 || length(way.back() - *end) > 3.0f) continue;
            if (length(way.front() - *start) > 0.5f) way.insert(way.begin(), *start);
            float walked = 0;
            for (size_t i = 1; i < way.size(); ++i) walked += length(way[i] - way[i - 1]);
            if (walked > LONGEST_DETOUR * length(*end - *start) || walked < 0.8f * TRIP_NEAREST) continue;
            if (!std::all_of(way.begin(), way.end(), [&](Vec2 p) { return length(sim_->findSpawn(p.x, p.y) - p) < 3.0f; })) continue;
            Placed placed;
            placed.site.at = *start;
            for (const Vec2 p : way) placed.site.path.push_back(p - *start);
            placed.site.path.front() = {0, 0};
            placed.fixtures = {seed.at - *start, target->at - *start};
            placed.site.entries = entriesOf(*start, {*start});
            if (placed.site.entries.size() >= 2) return placed;
        }
        return std::nullopt;
    }

    std::vector<const Thing*> ofKinds(const std::vector<std::string>& kinds) const {
        std::vector<const Thing*> out;
        for (const Thing& t : things_)
            if (std::find(kinds.begin(), kinds.end(), t.kind) != kinds.end()) out.push_back(&t);
        return out;
    }

    std::optional<Placed> place(const EventDef& event, const Thing& seed, const std::vector<const Thing*>& kin, size_t objectives) const {
        const bool travels = event.stages.front().goal == EventGoal::Escort;
        const std::optional<Placed> found = travels ? trip(event, seed) : objectives == 0 ? stage(seed) : gather(event, seed, kin, objectives);
        return found && freeAsWritten(found->site) ? found : std::nullopt;
    }

    bool onRoof(Vec2 at) const {
        const float floor = sim_->floorAt(at);
        float below = 0;
        return data_.collision.groundHeight(at.x, at.y, floor - STOREY, 0.0f, below) && floor - below > STOREY;
    }

    /** The file holds one decimal, which is enough to end up inside a narrow gap. */
    bool freeAsWritten(const EventSite& site) const {
        const auto written = [](Vec2 at) { return Vec2{std::round(at.x * 10.0f) / 10.0f, std::round(at.y * 10.0f) / 10.0f}; };
        if (onRoof(written(site.at))) return false;
        return std::all_of(site.objectives.begin(), site.objectives.end(), [&](Vec2 o) {
            const Vec2 at = written(site.at) + written(o);
            return length(sim_->findSpawn(at.x, at.y) - at) < SPOT_SHIFT && !onRoof(at);
        });
    }

    std::vector<Placed> sitesFor(const EventDef& event, int wanted, const std::vector<Vec2>& taken) const {
        const std::vector<const Thing*> kin = ofKinds(event.things);
        const size_t objectives = event.sites.front().objectives.size();
        const bool amongRuins = (event.phases & (phaseBit(DistrictPhase::Aftermath) | phaseBit(DistrictPhase::Reconstruction))) != 0;
        std::vector<const Thing*> open;
        for (const Thing* t : kin)
            if (!amongRuins || inTheRuins(t->at)) open.push_back(t);
        std::vector<Placed> out;
        while (int(out.size()) < wanted && !open.empty()) {
            const auto merit = [&](const Thing* t) {
                if (out.empty()) return -length(t->at - plan_.spawn);
                float room = 1e9f;
                for (const Placed& p : out) room = std::min(room, 0.6f * length(p.site.at - t->at));
                for (const Vec2 at : taken) room = std::min(room, length(at - t->at));
                return room;
            };
            std::vector<std::pair<float, const Thing*>> ranked;
            for (const Thing* t : open) ranked.push_back({merit(t), t});
            std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            std::optional<Placed> found;
            size_t tried = 0;
            std::vector<const Thing*> failed;
            for (const auto& [value, thing] : ranked) {
                if (tried++ >= TRIES_PER_SITE || (!out.empty() && 0.6f * SAME_PLACE > value)) break;
                failed.push_back(thing);
                if ((found = place(event, *thing, kin, objectives))) break;
            }
            std::erase_if(open, [&](const Thing* t) { return std::find(failed.begin(), failed.end(), t) != failed.end(); });
            if (!found) break;
            out.push_back(*found);
        }
        return out;
    }
};

}

int main(int argc, char** argv) {
    std::printf("{\n");
    for (int i = 1; i < argc; ++i) {
        int id = 0;
        while (id < MAP_COUNT && std::string(mapInfo(MapId(id)).key) != argv[i]) ++id;
        if (id == MAP_COUNT) return std::fprintf(stderr, "unbekannte Karte %s\n", argv[i]), 1;
        if (i > 1) std::printf(",\n");
        Surveyor(MapId(id)).survey();
    }
    std::printf("\n}\n");
}
