#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/anim/skeleton.hpp"

namespace mm {

struct ClipEvent {
    std::string name;
    float time = 0;
};

struct AnimClip {
    std::string name;
    float fps = 30;
    bool loop = false;
    int frames = 0;
    int bones = 0;
    std::vector<Vec3> root;
    std::vector<Quat> rotation;
    std::vector<ClipEvent> events;
    float duration() const;
    float event(std::string_view eventName, float fallback) const;
};

struct ClipSet {
    std::vector<AnimClip> clips;
    const AnimClip* find(std::string_view clipName) const;
    void merge(ClipSet&& other);
};

std::optional<ClipSet> parseClipSet(std::vector<uint8_t> bytes, const Skeleton& skel);
std::optional<ClipSet> loadClipSet(const std::string& path, const Skeleton& skel);
std::vector<uint8_t> serializeClipSet(std::span<const std::string> boneNames, std::span<const AnimClip> clips);

float clipTime(const AnimClip& clip, float time);
void sampleClip(const AnimClip& clip, float time, Pose& out);

void blendInto(Pose& a, const Pose& b, float w);
void blendInto(Pose& a, const Pose& b, std::span<const float> mask, float w);
void addAdditive(Pose& base, const Pose& additive, const Pose& reference, float w);

struct BlendPair {
    int lower = 0, upper = 0;
    float t = 0;
};
BlendPair blendSpace1D(std::span<const float> thresholds, float x);
float crossFadeWeight(float elapsed, float duration);
float warpTime(std::span<const Vec2> keys, float time);

}  // namespace mm
