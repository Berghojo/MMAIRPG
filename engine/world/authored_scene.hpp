#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

struct AuthoredProp {
    std::string glb;
    Vec3 pos{0, 0, 0};
    Vec3 rotEuler{0, 0, 0};
    Vec3 scale{1, 1, 1};
    bool collides = true;
    bool walkable = false;
    bool castsShadow = true;
    bool visible = true;
    uint8_t variant = 0;
    uint8_t lod = 0;
    /** Where the draw tier is measured from (shared by every piece of a building, or of a shell chunk). */
    Vec3 anchor{0, 0, 0};
};

/** Draw tier of a prop: always (district chunks), exterior (near), deco (small, nearer), interior (only inside reach), shell (far stand-in). */
enum AuthoredLod : uint8_t { LOD_ALWAYS = 0, LOD_EXTERIOR = 1, LOD_DECO = 2, LOD_INTERIOR = 3, LOD_SHELL = 4 };

struct AuthoredTerrainLayer {
    std::string png;
    float x0 = 0.0f, z0 = 0.0f, cell = 1.0f, minY = 0.0f, step = 0.01f;
};
struct AuthoredTerrain {
    std::vector<std::string> materials;
    std::vector<float> tiles;
    std::string palette;
    std::vector<AuthoredTerrainLayer> layers;
};

struct AuthoredLight {
    Vec3 pos{0, 2, 0};
    Vec3 color{1.0f, 0.7f, 0.4f};
    float radius = 14.0f;
    float intensity = 2.0f;
};

struct AuthoredProbe {
    Vec3 pos{0, 3, 0};
    float radius = 35.0f;
    Vec3 tint{1.0f, 1.0f, 1.0f};
};

struct AuthoredSteamVent {
    Vec3 pos{0, 0, 0};
    Vec3 dir{0, 1, 0};
    float radius = 1.0f;
    Vec3 color{0.92f, 0.90f, 0.86f};
};

struct AuthoredPoi {
    std::string id;
    std::string kind;
    Vec3 pos{0, 0, 0};
    float yaw = 0.0f;
    std::string targetMap;
    int targetSite = -1;
    int building = -1;
};

/** Walking graph of the townsfolk, laid out with the district (streets, stairs, bridges, doors, rooms). */
struct AuthoredNavNode {
    Vec3 pos{0, 0, 0};
    int kind = 0;
};
struct AuthoredNavEdge {
    int a = 0, b = 0;
    float width = 2.0f;
    int kind = 0;
};

/** Where townsfolk sit, serve or work inside a building (world position, facing, storey). */
struct AuthoredSpot {
    Vec3 pos{0, 0, 0};
    float yaw = 0.0f;
    int floor = 0;
    std::string kind;
};
struct AuthoredDoor {
    Vec3 outside{0, 0, 0};
    Vec3 inside{0, 0, 0};
    int floor = 0;
};
struct AuthoredBuilding {
    std::string name;
    std::string use;
    float baseY = 0.0f;
    int floors = 1;
    std::vector<Vec2> outline;
    std::vector<AuthoredSpot> spots;
    std::vector<AuthoredDoor> doors;
};

struct AuthoredScene {
    std::string id;
    std::string name;
    std::string motto;
    std::string skybox;
    std::string navmesh;
    Vec3 sunDir{0.55f, 0.55f, 0.62f};
    Vec3 sunColor{2.8f, 2.1f, 1.4f};
    Vec3 fogColor{0.34f, 0.40f, 0.48f};
    float fogDensity = 0.0045f;
    Vec3 ambientBounce{0.18f, 0.14f, 0.11f};
    float iblIntensity = 1.0f;
    float timeOfDay = 0.65f;
    float groundY = 0.0f;
    float bounds[4]{-120.0f, -120.0f, 120.0f, 120.0f};
    Vec3 playerSpawn{0, 0, 0};
    float spawnYaw = 0.0f;
    AuthoredTerrain terrain;
    std::vector<AuthoredProp> props;
    std::vector<AuthoredLight> lights;
    std::vector<AuthoredProbe> probes;
    std::vector<AuthoredSteamVent> steamVents;
    std::vector<AuthoredPoi> pois;
    std::vector<AuthoredNavNode> navNodes;
    std::vector<AuthoredNavEdge> navEdges;
    std::vector<AuthoredBuilding> buildings;
};

bool loadAuthoredScene(const std::string& jsonPath, AuthoredScene& out, std::string* err = nullptr);

}
