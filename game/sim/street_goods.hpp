#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/world/authored_scene.hpp"
#include "game/content/floor_kind.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** What a kind of street furniture stands up to: blows of a basic weapon until it breaks, footprint and height in metres. */
struct BreakableKind {
    const char* name;
    float toughness, radius, height;
    FloorKind matter;
};
const BreakableKind* breakableKind(const std::string& glb);

/** Something on the street that attacks can smash and a townsperson puts back up; `brokenFor` counts seconds (below 0 = whole), `work` runs from rubble (0) to mended (1). */
struct StreetGood {
    mm::Vec3 at;
    float radius = 0.7f, height = 1.0f, toughness = 2;
    FloorKind matter = FloorKind::Wood;
    int prop = -1, structure = -1;
    float blowsLeft = 2;
    float sinceBlow = 1e9f;
    float brokenFor = -1;
    float work = 0;
    bool whole() const { return brokenFor < 0; }
};

/** Everything an attack sweeps at one moment. */
struct Blow {
    mm::Vec3 at;
    mm::Vec2 ahead{0, 1};
    float reach = 1, halfAngle = 4, power = 1;
    float rise = 0;  // metres it reaches further up and down than a hand
};

class StreetGoods {
public:
    static constexpr float LIES_BEFORE_REPAIR = 4.0f;

    void clear();
    int add(StreetGood good);
    void addFrom(const mm::AuthoredScene& scene);

    void strike(const Blow& blow);
    void update(float dt);
    void smash(int good, mm::Vec2 away);
    void work(int good, float share);
    void restore(int good);

    const std::vector<StreetGood>& all() const { return goods_; }
    const std::vector<int>& broken() const { return broken_; }
    struct Hit {
        int good = 0;
        mm::Vec2 away;
        bool smashed = false;
    };
    /** Blows that landed and goods that stand again since the last `forgetNews`. */
    const std::vector<Hit>& hits() const { return hits_; }
    const std::vector<int>& mended() const { return mended_; }
    void forgetNews() { hits_.clear(), mended_.clear(); }
    int revision() const { return revision_; }

private:
    std::vector<StreetGood> goods_;
    std::unordered_map<int64_t, std::vector<int>> cells_;
    std::vector<int> broken_, mended_, shaken_;
    std::vector<Hit> hits_;
    int revision_ = 0;
};

/** Turns the events of the fight into blows on the street; a swing lands when the weapon does, not when it starts. */
class StreetBlows {
public:
    void read(const WorldSim& world, float dt, std::vector<Blow>& out);

private:
    struct Swing {
        int attacker = 0;
        float wait = 0, reach = 2, halfAngle = 1;
    };
    std::vector<Swing> swings_;
};

}  // namespace game
