#pragma once
#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/vecmath.hpp"
#include "engine/world/mesh_collision.hpp"

namespace mm {

struct CameraCollisionConfig {
    float focusWallMargin = 0.20f;
    float shoulderMargin = 0.25f;
    float probeRadius = 0.20f;
    float lateralProbeEps = 0.04f;
    float hitPullback = 0.22f;
    float minClearance = 0.12f;
    float minDistance = 0.35f;
    float hardMinDistance = 0.08f;
    float floorProbeStepUp = 0.10f;
    float floorClearance = 0.30f;
    float ceilingClearance = 0.20f;
    float reachEaseOutRate = 7.0f;
    float shoulderEaseOutRate = 10.0f;
    float snapJumpDistance = 4.0f;
    bool passesWalls = false;
};

struct CameraCollisionState {
    float reach = 0.0f;
    float shoulder = 0.0f;
    Vec3 lastFocus{};
    bool initialized = false;
};

struct CameraCollisionResult {
    Vec3 focus{};
    Vec3 pivot{};
    Vec3 eye{};
    float reach = 0.0f;
    float shoulder = 0.0f;
    bool obstructed = false;
    bool wallBetween = false;
};

namespace camera_collision_detail {

inline float easeOutFactor(float dt, float rate) {
    return dt > 0.0f ? 1.0f - std::exp(-dt * rate) : 1.0f;
}

inline Vec3 safeNormalize(Vec3 v, Vec3 fallback) {
    const float len = length(v);
    return len > 1e-5f ? v * (1.0f / len) : fallback;
}

inline Vec3 clampFocusInsideRoom(const MeshCollisionBvh& collision, Vec3 anchor, Vec3 desiredFocus, float margin) {
    const Vec3 delta = desiredFocus - anchor;
    const float dist = length(delta);
    if (dist <= 1e-4f) return desiredFocus;
    const Vec3 dir = delta * (1.0f / dist);
    float hitT = 0.0f;
    if (!collision.raycast(anchor, dir, dist + margin, hitT)) return desiredFocus;
    const float safeDist = std::clamp(hitT - margin, 0.0f, dist);
    return anchor + dir * safeDist;
}

inline float clearShoulderOffset(const MeshCollisionBvh& collision, Vec3 focus, Vec3 right, float wantedShoulder, float margin) {
    if (wantedShoulder <= 1e-4f) return 0.0f;
    float hitT = 0.0f;
    if (!collision.raycast(focus, right, wantedShoulder + margin, hitT)) return wantedShoulder;
    return std::clamp(hitT - margin, 0.0f, wantedShoulder);
}

inline float pulledDistance(float hitT, float wantedDist, const CameraCollisionConfig& cfg) {
    const float preferred = hitT - cfg.hitPullback;
    const float safeFloor = std::min(cfg.minDistance, hitT - cfg.minClearance);
    return std::clamp(std::max(preferred, safeFloor), cfg.hardMinDistance, wantedDist);
}

inline bool castCameraBundle(const MeshCollisionBvh& collision, Vec3 pivot, Vec3 back, Vec3 right, Vec3 up, float maxDist,
                             const CameraCollisionConfig& cfg, float& outHitT) {
    constexpr float DIAG = 0.70710678f;
    const std::array<Vec3, 8> sideDirs{
        right,
        -right,
        up,
        -up,
        (right + up) * DIAG,
        (right - up) * DIAG,
        (-right + up) * DIAG,
        (-right - up) * DIAG,
    };
    float bestT = maxDist;
    bool hit = false;
    float t = 0.0f;
    if (collision.raycast(pivot, back, bestT, t)) {
        bestT = t;
        hit = true;
    }
    const float sideSpan = cfg.probeRadius + cfg.lateralProbeEps;
    for (const Vec3& sideDir : sideDirs) {
        float sideDist = cfg.probeRadius;
        float sideHit = 0.0f;
        if (collision.raycast(pivot, sideDir, sideSpan, sideHit)) {
            sideDist = std::max(0.0f, sideHit - cfg.lateralProbeEps);
        }
        if (sideDist <= 1e-4f) continue;
        const Vec3 origin = pivot + sideDir * sideDist;
        if (collision.raycast(origin, back, bestT, t)) {
            bestT = t;
            hit = true;
        }
    }
    if (hit) outHitT = bestT;
    return hit;
}

inline float liftEyeAboveFloor(const MeshCollisionBvh& collision, Vec3 eye, const CameraCollisionConfig& cfg) {
    float floorY = 0.0f;
    if (!collision.groundHeight(eye.x, eye.z, eye.y, cfg.floorProbeStepUp, floorY)) return eye.y;
    const float wantY = floorY + cfg.floorClearance;
    if (wantY <= eye.y) return eye.y;
    float maxY = wantY;
    float ceilHit = 0.0f;
    const float upSpan = (wantY - eye.y) + cfg.ceilingClearance;
    if (collision.raycast(eye, {0.0f, 1.0f, 0.0f}, upSpan, ceilHit)) {
        maxY = std::min(maxY, eye.y + std::max(0.0f, ceilHit - cfg.ceilingClearance));
    }
    return std::max(eye.y, maxY);
}

inline float smoothSnapInEaseOut(float current, float target, float dt, float rate, bool snap) {
    if (snap || target < current) return target;
    const float next = current + (target - current) * easeOutFactor(dt, rate);
    return std::min(next, target);
}

}

inline CameraCollisionResult resolveAuthoredCamera(const MeshCollisionBvh& collision, Vec3 anchor, Vec3 desiredFocus, Vec3 back,
                                                   Vec3 right, float wantedShoulder, float wantedDist, float dt,
                                                   CameraCollisionState& state,
                                                   const CameraCollisionConfig& cfg = CameraCollisionConfig{}) {
    const Vec3 backDir = camera_collision_detail::safeNormalize(back, {0.0f, 0.0f, 1.0f});
    const Vec3 rightDir = camera_collision_detail::safeNormalize(right, {1.0f, 0.0f, 0.0f});
    const Vec3 upDir = camera_collision_detail::safeNormalize(cross(backDir, rightDir), {0.0f, 1.0f, 0.0f});
    const float clampedWantedDist = std::max(cfg.hardMinDistance, wantedDist);
    const float clampedWantedShoulder = std::max(0.0f, wantedShoulder);

    const Vec3 safeFocus = camera_collision_detail::clampFocusInsideRoom(collision, anchor, desiredFocus, cfg.focusWallMargin);
    const bool snap = !state.initialized || dt <= 0.0f || length(safeFocus - state.lastFocus) > cfg.snapJumpDistance;

    const float clearShoulder =
        camera_collision_detail::clearShoulderOffset(collision, safeFocus, rightDir, clampedWantedShoulder, cfg.shoulderMargin);
    state.shoulder =
        camera_collision_detail::smoothSnapInEaseOut(state.shoulder, clearShoulder, dt, cfg.shoulderEaseOutRate, snap);

    const Vec3 pivot = safeFocus + rightDir * state.shoulder;

    float hitT = 0.0f;
    const bool hit = camera_collision_detail::castCameraBundle(collision, pivot, backDir, rightDir, upDir,
                                                               clampedWantedDist + cfg.hitPullback, cfg, hitT);
    const float clearReach = hit && !cfg.passesWalls ? camera_collision_detail::pulledDistance(hitT, clampedWantedDist, cfg) : clampedWantedDist;
    state.reach = camera_collision_detail::smoothSnapInEaseOut(state.reach, clearReach, dt, cfg.reachEaseOutRate, snap);

    Vec3 eye = pivot + backDir * state.reach;
    eye.y = camera_collision_detail::liftEyeAboveFloor(collision, eye, cfg);

    state.lastFocus = safeFocus;
    state.initialized = true;

    const bool shoulderPulled = clearShoulder < clampedWantedShoulder - 1e-3f;
    return {safeFocus, pivot, eye, state.reach, state.shoulder, hit || shoulderPulled, hit};
}

}
