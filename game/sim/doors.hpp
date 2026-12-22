#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/world/authored_scene.hpp"

namespace game {

struct WorldDoor {
    mm::Vec3 center{0, 0, 0};
    mm::Vec2 outward{0, 1};
    mm::Vec2 right{1, 0};
    float yaw = 0.0f;
    float halfWidth = 0.80f;
    float height = 2.35f;
    bool open = false;
    bool active = false;
    float openFrac = 0.0f;
    float autoCloseTimer = 0.0f;
};

class DoorSystem {
public:
    static constexpr float CELL_SIZE = 16.0f;
    static constexpr float INTERACT_RADIUS = 2.6f;
    static constexpr float OPEN_PASS_THRESHOLD = 0.55f;
    static constexpr float SWING_SPEED = 3.2f;
    static constexpr float MAX_SWING_RAD = 1.78f;

    void clear();
    void build(const mm::AuthoredScene& scene);
    void update(float dt);

    int nearestDoor(mm::Vec3 pos, float maxDist = INTERACT_RADIUS) const;
    bool toggle(int index);
    void openTemporarily(int index, float holdSeconds = 2.5f);
    void setOpen(int index, bool open, bool instant = false);

    bool resolveCollision(mm::Vec3& pos, mm::Vec2& vel, float radius, float actorHeight) const;
    bool blocksSegment(mm::Vec3 a, mm::Vec3 b, float radius = 0.25f) const;
    void doorsNear(float x, float z, float radius, std::vector<int>& out) const;

    const std::vector<WorldDoor>& doors() const { return doors_; }
    size_t count() const { return doors_.size(); }

private:
    static int64_t cellKey(int cx, int cz);
    void activate(int index);

    std::vector<WorldDoor> doors_;
    std::unordered_map<int64_t, std::vector<int>> grid_;
    std::vector<int> active_;
};

}  // namespace game
