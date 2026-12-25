#pragma once
#include <memory>

#include "game/content/authored_map.hpp"
#include "tests/test.hpp"

namespace mmtest {

constexpr uint32_t MAP_SEED = 1337;

struct LoadedMap {
    game::MapPlan plan;
    game::AuthoredMapData data;
};

inline const LoadedMap& loadedMap(game::MapId id) {
    static std::unique_ptr<LoadedMap> kept;
    static game::MapId keptId = game::MapId::Count;
    if (!kept || keptId != id) {
        kept = nullptr;
        auto fresh = std::make_unique<LoadedMap>();
        CHECK(game::loadAuthoredMap(id, MAP_SEED, fresh->plan, fresh->data));
        kept = std::move(fresh);
        keptId = id;
    }
    return *kept;
}

/** A private copy of a map: loading takes seconds, copying a fraction of one. */
inline bool copyMap(game::MapId id, game::MapPlan& plan, game::AuthoredMapData& data) {
    const LoadedMap& source = loadedMap(id);
    plan = source.plan;
    data = source.data;
    plan.city.authoredGround = &data.collision;
    return data.loaded;
}

}
