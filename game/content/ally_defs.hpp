#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/civil_defs.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/maps.hpp"

namespace game {

enum class AllyRole : uint8_t { Line, Specialist, Support, Champion, Count };
constexpr int ALLY_ROLES = int(AllyRole::Count);
constexpr int ALLY_ABILITIES = 3;
constexpr int ALLY_BARKS = 3;

enum class AllyBody : uint8_t { Humanoid, Floater, Crawler };

/** Whom an ability is meant for. */
enum class AllyAim : uint8_t { Enemy, Self, Friend, Heroes, Pool, Trap };

/** The state of an enemy that a mark waits for; ordinary hero hits use it up while it lasts. */
enum class Opening : uint8_t {
    Any,
    Threat,
    Barrier,
    Caster,
    Heat,
    Armour,
    Glider,
    Pod,
    Grapple,
    Hidden,
    Arrival,
    Forecast,
    Rewound,
    Regrowth,
    Source,
    Count
};

/** Harm a hero can be shielded from; of several helpers only the strongest counts. */
enum class ReliefFrom : uint8_t { Curse, Ranged, Hazard, Slow, Stall, Count };
constexpr int RELIEFS = int(ReliefFrom::Count);

enum class AllyIcon : uint8_t { Chevron, Seal, Docket, Shield, Drop, Gauge, Hook, Lamp, Latch, Clock, Furrow, Valve, Stitch, Arrow, Count };

struct AllyMarkDef {
    Opening opening = Opening::Any;
    float bonus = 0, titan = 0;
    int hits = 1;
    float seconds = 5;
    std::optional<PartRole> part;
    float prolongs = 0;
    float dries = 0, driesElite = 0, driesTitan = 0, drySeconds = 0;
    float delaysCurse = 0;
    float grounds = 0;

    bool active() const { return seconds > 0 && (bonus > 0 || dries > 0 || delaysCurse > 0); }
};

struct AllyPoolRelief {
    float seconds = 0;
    float mend = 0, slow = 0, damage = 0, stall = 0;
};

struct AllyAbility {
    std::string id, name;
    AllyAim aim = AllyAim::Enemy;
    AllyIcon icon = AllyIcon::Chevron;
    SkillAnim anim = SkillAnim::ShieldBash;
    float windup = 0.6f, cooldown = 3, reach = 2.5f;
    int most = 1;
    float damage = 0;
    float armoured = 1;
    bool turns = false, jolts = false;
    float slow = 0, slowSeconds = 0;
    float guard = 0, seconds = 0;
    bool holds = false, shifts = false;
    float heal = 0, healCap = 0;
    float shield = 0, shieldCap = 0;
    int liftsCurse = 0;
    float eases = 0;
    std::array<float, RELIEFS> relief{};
    AllyPoolRelief pool;
    float latch = 0;
    std::optional<AllyMarkDef> mark;

    bool relieves() const;
};

struct AllyWear {
    int garment = -1;
    mm::Vec3 primary, accent, strap;
};

/** Worn pieces follow their bone from the bind pose, gripped tools lie in the hand frame like weapons, plumb ones hang or stand upright from the hand. */
enum class AllyHold : uint8_t { Worn, Fitted, Grip, Plumb };

struct AllyGear {
    std::string model, bone;
    AllyHold hold = AllyHold::Worn;
};

struct AllyAppearance {
    Species species = Species::Human;
    Sex sex = Sex::Male;
    bool fixed = false;
    std::optional<int> face, hair, hairColour, beard, head, skin;
    uint8_t girth = 128, height = 128;
    std::vector<AllyWear> wear;
};

struct AllyUnit {
    std::string id, name;
    AllyRole role = AllyRole::Line;
    AllyBody body = AllyBody::Humanoid;
    int force = 0;
    float health = 1.2f;
    ValueRange preferred{0, 3};
    float walk = 1.6f, run = 4.6f;
    float scale = 1;
    std::array<AllyAbility, ALLY_ABILITIES> abilities;
    std::array<std::string, ALLY_BARKS> barks;
    AllyAppearance look;
    std::vector<AllyGear> gear;
};

struct AllyPalette {
    mm::Vec3 cloth{0.5f, 0.5f, 0.5f}, enamel{0.9f, 0.86f, 0.75f}, dark{0.2f, 0.2f, 0.2f}, strap{0.2f, 0.13f, 0.09f};
};

struct AllyForce {
    std::string id, name, motto;
    MapId map = MapId::Innenstadt;
    AllyPalette palette;
    std::array<int, ALLY_ROLES> units{-1, -1, -1, -1};

    int unit(AllyRole role) const { return units[size_t(role)]; }
};

struct AllyCatalog {
    std::vector<AllyForce> forces;
    std::vector<AllyUnit> units;

    const AllyForce* of(MapId map) const;
    const AllyUnit* unit(int index) const { return index >= 0 && index < int(units.size()) ? &units[size_t(index)] : nullptr; }
    int unitIndex(const std::string& id) const;
};

bool addAllyForce(const std::string& json, AllyCatalog& catalog, std::vector<std::string>& problems);
AllyCatalog loadAllyCatalog(const std::string& directory, std::vector<std::string>& problems);
const AllyCatalog& allyCatalog();
const char* allyRoleName(AllyRole role);

}  // namespace game
