#include "game/sim/doors.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {
constexpr float OUTSIDE_OFFSET = 1.4f;
constexpr float INSIDE_OFFSET = 1.5f;
constexpr float WALL_HALF = 0.21f;
constexpr float THRESHOLD_Y = 0.035f;
constexpr float DOOR_HALF_THICK = 0.14f;
constexpr float INTERACT_HEIGHT = 2.2f;
}  // namespace

int64_t DoorSystem::cellKey(int cx, int cz) {
    return (int64_t(cx) << 32) ^ int64_t(uint32_t(cz));
}

void DoorSystem::clear() {
    doors_.clear();
    grid_.clear();
    active_.clear();
}

void DoorSystem::build(const mm::AuthoredScene& scene) {
    clear();
    const float frameT = (OUTSIDE_OFFSET + WALL_HALF) / (OUTSIDE_OFFSET + INSIDE_OFFSET);
    for (const mm::AuthoredBuilding& b : scene.buildings) {
        const bool isHall = b.use == "hall";
        const bool isGate = b.use == "warehouse" || b.use == "factory" || b.use == "foundry" || b.use == "market";
        for (const mm::AuthoredDoor& dr : b.doors) {
            const mm::Vec2 diff{dr.outside.x - dr.inside.x, dr.outside.z - dr.inside.z};
            const float len = mm::length(diff);
            if (len < 1e-3f) continue;
            WorldDoor wd;
            wd.outward = diff * (1.0f / len);
            wd.right = {wd.outward.y, -wd.outward.x};
            wd.yaw = std::atan2(wd.outward.x, wd.outward.y);
            wd.center = dr.outside + (dr.inside - dr.outside) * frameT;
            wd.center.y = dr.outside.y + THRESHOLD_Y;
            if (isHall && dr.floor == 0) {
                wd.halfWidth = 1.20f;
                wd.height = 3.60f;
            } else if (isGate && dr.floor == 0) {
                wd.halfWidth = 1.15f;
                wd.height = 3.00f;
            } else {
                wd.halfWidth = 0.80f;
                wd.height = 2.35f;
            }
            const int idx = int(doors_.size());
            doors_.push_back(wd);
            const int cx = int(std::floor(wd.center.x / CELL_SIZE));
            const int cz = int(std::floor(wd.center.z / CELL_SIZE));
            grid_[cellKey(cx, cz)].push_back(idx);
        }
    }
}

void DoorSystem::activate(int index) {
    if (index < 0 || size_t(index) >= doors_.size()) return;
    WorldDoor& d = doors_[size_t(index)];
    if (!d.active) {
        d.active = true;
        active_.push_back(index);
    }
}

void DoorSystem::update(float dt) {
    if (dt <= 0.0f || active_.empty()) return;
    size_t write = 0;
    for (size_t i = 0; i < active_.size(); ++i) {
        const int idx = active_[i];
        WorldDoor& d = doors_[size_t(idx)];
        if (d.autoCloseTimer > 0.0f) {
            d.autoCloseTimer -= dt;
            if (d.autoCloseTimer <= 0.0f) {
                d.autoCloseTimer = 0.0f;
                d.open = false;
            }
        }
        const float target = d.open ? 1.0f : 0.0f;
        const float step = SWING_SPEED * dt;
        if (d.openFrac < target) d.openFrac = std::min(target, d.openFrac + step);
        else if (d.openFrac > target) d.openFrac = std::max(target, d.openFrac - step);
        const bool stillNeeded = std::abs(d.openFrac - target) > 1e-4f || d.autoCloseTimer > 0.0f;
        if (stillNeeded) {
            active_[write++] = idx;
        } else {
            d.openFrac = target;
            d.active = false;
        }
    }
    active_.resize(write);
}

int DoorSystem::nearestDoor(mm::Vec3 pos, float maxDist) const {
    if (doors_.empty()) return -1;
    const int r = int(std::ceil(maxDist / CELL_SIZE));
    const int cx0 = int(std::floor(pos.x / CELL_SIZE));
    const int cz0 = int(std::floor(pos.z / CELL_SIZE));
    int best = -1;
    float bestD2 = maxDist * maxDist;
    for (int dz = -r; dz <= r; ++dz) {
        for (int dx = -r; dx <= r; ++dx) {
            const auto it = grid_.find(cellKey(cx0 + dx, cz0 + dz));
            if (it == grid_.end()) continue;
            for (const int idx : it->second) {
                const WorldDoor& d = doors_[size_t(idx)];
                if (std::abs(pos.y - d.center.y) > INTERACT_HEIGHT) continue;
                const float ex = pos.x - d.center.x;
                const float ez = pos.z - d.center.z;
                const float d2 = ex * ex + ez * ez;
                if (d2 < bestD2) {
                    bestD2 = d2;
                    best = idx;
                }
            }
        }
    }
    return best;
}

bool DoorSystem::toggle(int index) {
    if (index < 0 || size_t(index) >= doors_.size()) return false;
    WorldDoor& d = doors_[size_t(index)];
    d.open = !d.open;
    d.autoCloseTimer = 0.0f;
    activate(index);
    return d.open;
}

void DoorSystem::openTemporarily(int index, float holdSeconds) {
    if (index < 0 || size_t(index) >= doors_.size()) return;
    WorldDoor& d = doors_[size_t(index)];
    if (!d.open || d.autoCloseTimer > 0.0f) {
        d.open = true;
        d.autoCloseTimer = std::max(d.autoCloseTimer, holdSeconds);
        activate(index);
    }
}

void DoorSystem::setOpen(int index, bool open, bool instant) {
    if (index < 0 || size_t(index) >= doors_.size()) return;
    WorldDoor& d = doors_[size_t(index)];
    d.open = open;
    d.autoCloseTimer = 0.0f;
    if (instant) {
        d.openFrac = open ? 1.0f : 0.0f;
    } else {
        activate(index);
    }
}

bool DoorSystem::resolveCollision(mm::Vec3& pos, mm::Vec2& vel, float radius, float actorHeight) const {
    if (doors_.empty()) return false;
    const int cx0 = int(std::floor(pos.x / CELL_SIZE));
    const int cz0 = int(std::floor(pos.z / CELL_SIZE));
    bool hit = false;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            const auto it = grid_.find(cellKey(cx0 + dx, cz0 + dz));
            if (it == grid_.end()) continue;
            for (const int idx : it->second) {
                const WorldDoor& d = doors_[size_t(idx)];
                if (d.openFrac >= OPEN_PASS_THRESHOLD) continue;
                if (pos.y + actorHeight <= d.center.y || pos.y >= d.center.y + d.height) continue;
                const mm::Vec2 rel{pos.x - d.center.x, pos.z - d.center.z};
                const float alongRight = mm::dot(rel, d.right);
                if (std::abs(alongRight) > d.halfWidth + radius * 0.55f) continue;
                const float alongOut = mm::dot(rel, d.outward);
                const float limit = DOOR_HALF_THICK + radius;
                if (std::abs(alongOut) >= limit) continue;
                const float sign = alongOut >= 0.0f ? 1.0f : -1.0f;
                const float push = limit - std::abs(alongOut);
                pos.x += d.outward.x * (sign * push);
                pos.z += d.outward.y * (sign * push);
                const float vn = mm::dot(vel, d.outward) * sign;
                if (vn < 0.0f) vel = vel - d.outward * (vn * sign);
                hit = true;
            }
        }
    }
    return hit;
}

bool DoorSystem::blocksSegment(mm::Vec3 a, mm::Vec3 b, float radius) const {
    if (doors_.empty()) return false;
    const float midX = 0.5f * (a.x + b.x);
    const float midZ = 0.5f * (a.z + b.z);
    const float halfLen = 0.5f * mm::length(mm::Vec2{b.x - a.x, b.z - a.z}) + 2.0f;
    const int r = int(std::ceil(halfLen / CELL_SIZE));
    const int cx0 = int(std::floor(midX / CELL_SIZE));
    const int cz0 = int(std::floor(midZ / CELL_SIZE));
    for (int dz = -r; dz <= r; ++dz) {
        for (int dx = -r; dx <= r; ++dx) {
            const auto it = grid_.find(cellKey(cx0 + dx, cz0 + dz));
            if (it == grid_.end()) continue;
            for (const int idx : it->second) {
                const WorldDoor& d = doors_[size_t(idx)];
                if (d.openFrac >= OPEN_PASS_THRESHOLD) continue;
                const float da = mm::dot(mm::Vec2{a.x - d.center.x, a.z - d.center.z}, d.outward);
                const float db = mm::dot(mm::Vec2{b.x - d.center.x, b.z - d.center.z}, d.outward);
                if ((da > DOOR_HALF_THICK + radius && db > DOOR_HALF_THICK + radius) ||
                    (da < -(DOOR_HALF_THICK + radius) && db < -(DOOR_HALF_THICK + radius)))
                    continue;
                const float denom = da - db;
                const float t = std::abs(denom) > 1e-5f ? std::clamp(da / denom, 0.0f, 1.0f) : 0.5f;
                const mm::Vec3 p = a + (b - a) * t;
                if (p.y < d.center.y - 0.2f || p.y > d.center.y + d.height) continue;
                const float alongRight = mm::dot(mm::Vec2{p.x - d.center.x, p.z - d.center.z}, d.right);
                if (std::abs(alongRight) <= d.halfWidth + radius) return true;
            }
        }
    }
    return false;
}

void DoorSystem::doorsNear(float x, float z, float radius, std::vector<int>& out) const {
    out.clear();
    if (doors_.empty()) return;
    const int r = int(std::ceil(radius / CELL_SIZE));
    const int cx0 = int(std::floor(x / CELL_SIZE));
    const int cz0 = int(std::floor(z / CELL_SIZE));
    const float r2 = radius * radius;
    for (int dz = -r; dz <= r; ++dz) {
        for (int dx = -r; dx <= r; ++dx) {
            const auto it = grid_.find(cellKey(cx0 + dx, cz0 + dz));
            if (it == grid_.end()) continue;
            for (const int idx : it->second) {
                const WorldDoor& d = doors_[size_t(idx)];
                const float ex = d.center.x - x;
                const float ez = d.center.z - z;
                if (ex * ex + ez * ez <= r2) out.push_back(idx);
            }
        }
    }
}

}  // namespace game
