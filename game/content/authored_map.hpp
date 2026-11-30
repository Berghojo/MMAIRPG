#pragma once
#include <string>

#include "engine/world/authored_scene.hpp"
#include "engine/world/mesh_collision.hpp"
#include "engine/world/navmesh.hpp"
#include "game/content/city.hpp"
#include "game/content/maps.hpp"

namespace game {

struct AuthoredMapData {
    mm::AuthoredScene scene;
    mm::MeshCollisionBvh collision;
    mm::NavMesh navmesh;
    CityNav cityNav;
    bool loaded = false;
};

const char* authoredMapKey(MapId id);
bool loadAuthoredMap(MapId id, uint32_t worldSeed, MapPlan& outPlan, AuthoredMapData& outData);
CityNav navMeshToCityNav(const mm::NavMesh& nav, const mm::AuthoredScene& scene);

}
