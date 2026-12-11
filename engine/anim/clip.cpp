#include "engine/anim/clip.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/bytes.hpp"

namespace mm {

namespace {
constexpr uint32_t CLIP_FILE_VERSION = 1;
constexpr uint32_t MAX_TRACKS = 256;
constexpr uint32_t MAX_CLIPS = 1024;
constexpr uint32_t MAX_FRAMES = 1u << 16;
constexpr uint32_t MAX_EVENTS = 64;
constexpr float MIN_FPS = 1.0f;
constexpr float MAX_FPS = 240.0f;

bool finiteQuat(const Quat& q) { return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w); }
bool finiteVec(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

Quat normalized(Quat q) {
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return l > 1e-8f ? Quat{q.x / l, q.y / l, q.z / l, q.w / l} : Quat{};
}

void putString(ByteWriter& w, const std::string& s) {
    w.put(uint8_t(s.size()));
    w.bytes(s.data(), s.size());
}

bool readHeader(ByteReader& r, const Skeleton& skel, std::vector<int>& trackBone) {
    if (!r.magic("MMAC") || r.get<uint32_t>() != CLIP_FILE_VERSION) return false;
    const uint32_t tracks = r.get<uint32_t>();
    if (!r.good() || tracks > MAX_TRACKS) return false;
    trackBone.resize(tracks);
    for (int& bone : trackBone) bone = skel.find(r.str());
    return r.good();
}

bool readEvents(ByteReader& r, AnimClip& clip) {
    const uint32_t count = r.get<uint32_t>();
    if (!r.good() || count > MAX_EVENTS) return false;
    clip.events.resize(count);
    for (ClipEvent& e : clip.events) {
        e.name = r.str();
        e.time = r.get<float>();
        if (!std::isfinite(e.time)) return false;
    }
    return r.good();
}

bool readFrames(ByteReader& r, const std::vector<int>& trackBone, AnimClip& clip) {
    clip.root.assign(size_t(clip.frames), Vec3{});
    clip.rotation.assign(size_t(clip.frames) * size_t(clip.bones), Quat{});
    for (int f = 0; f < clip.frames; ++f) {
        const Vec3 root = r.get<Vec3>();
        if (!finiteVec(root)) return false;
        clip.root[size_t(f)] = root;
        for (const int bone : trackBone) {
            const Quat q = r.get<Quat>();
            if (!finiteQuat(q)) return false;
            if (bone >= 0) clip.rotation[size_t(f) * size_t(clip.bones) + size_t(bone)] = normalized(q);
        }
    }
    return r.good();
}

bool readClip(ByteReader& r, const std::vector<int>& trackBone, int bones, AnimClip& clip) {
    clip.name = r.str();
    clip.fps = r.get<float>();
    clip.loop = r.get<uint8_t>() != 0;
    const uint32_t frames = r.get<uint32_t>();
    if (!r.good() || !(clip.fps >= MIN_FPS && clip.fps <= MAX_FPS) || frames == 0 || frames > MAX_FRAMES) return false;
    clip.frames = int(frames);
    clip.bones = bones;
    return readEvents(r, clip) && readFrames(r, trackBone, clip);
}

Quat scaledRotation(const Quat& q, float w) { return Quat::slerp(Quat{}, q, w); }
}  // namespace

float AnimClip::duration() const {
    if (frames <= 0) return 0;
    return float(loop ? frames : frames - 1) / fps;
}

float AnimClip::event(std::string_view eventName, float fallback) const {
    for (const ClipEvent& e : events)
        if (e.name == eventName) return e.time;
    return fallback;
}

const AnimClip* ClipSet::find(std::string_view clipName) const {
    for (const AnimClip& c : clips)
        if (c.name == clipName) return &c;
    return nullptr;
}

void ClipSet::merge(ClipSet&& other) {
    for (AnimClip& c : other.clips)
        if (!find(c.name)) clips.push_back(std::move(c));
}

std::optional<ClipSet> parseClipSet(std::vector<uint8_t> bytes, const Skeleton& skel) {
    ByteReader r(std::move(bytes));
    std::vector<int> trackBone;
    if (!readHeader(r, skel, trackBone)) return std::nullopt;
    const uint32_t count = r.get<uint32_t>();
    if (!r.good() || count > MAX_CLIPS) return std::nullopt;
    ClipSet set;
    set.clips.resize(count);
    for (AnimClip& c : set.clips)
        if (!readClip(r, trackBone, int(skel.size()), c)) return std::nullopt;
    if (r.left() != 0) return std::nullopt;
    return set;
}

std::optional<ClipSet> loadClipSet(const std::string& path, const Skeleton& skel) {
    std::vector<uint8_t> bytes = readFileBytes(path);
    if (bytes.empty()) return std::nullopt;
    return parseClipSet(std::move(bytes), skel);
}

std::vector<uint8_t> serializeClipSet(std::span<const std::string> boneNames, std::span<const AnimClip> clips) {
    ByteWriter w;
    w.bytes("MMAC", 4);
    w.put(CLIP_FILE_VERSION);
    w.put(uint32_t(boneNames.size()));
    for (const std::string& n : boneNames) putString(w, n);
    w.put(uint32_t(clips.size()));
    for (const AnimClip& c : clips) {
        putString(w, c.name);
        w.put(c.fps);
        w.put(uint8_t(c.loop ? 1 : 0));
        w.put(uint32_t(c.frames));
        w.put(uint32_t(c.events.size()));
        for (const ClipEvent& e : c.events) {
            putString(w, e.name);
            w.put(e.time);
        }
        for (int f = 0; f < c.frames; ++f) {
            w.put(c.root[size_t(f)]);
            for (size_t b = 0; b < boneNames.size(); ++b) w.put(c.rotation[size_t(f) * size_t(c.bones) + b]);
        }
    }
    return w.b;
}

float clipTime(const AnimClip& clip, float time) {
    const float d = clip.duration();
    if (d <= 0) return 0;
    if (!clip.loop) return std::clamp(time, 0.0f, d);
    const float wrapped = std::fmod(time, d);
    return wrapped < 0 ? wrapped + d : wrapped;
}

namespace {
int frameAt(const AnimClip& clip, int i) {
    if (clip.loop) return ((i % clip.frames) + clip.frames) % clip.frames;
    return std::clamp(i, 0, clip.frames - 1);
}

float dotQuat(const Quat& a, const Quat& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
Quat alignedTo(const Quat& q, const Quat& reference) { return dotQuat(q, reference) < 0 ? Quat{-q.x, -q.y, -q.z, -q.w} : q; }

float catmullRom(float p0, float p1, float p2, float p3, float t) {
    const float t2 = t * t, t3 = t2 * t;
    return 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 + (3.0f * (p1 - p2) + p3 - p0) * t3);
}

Vec3 catmullRom(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, float t) {
    return {catmullRom(p0.x, p1.x, p2.x, p3.x, t), catmullRom(p0.y, p1.y, p2.y, p3.y, t), catmullRom(p0.z, p1.z, p2.z, p3.z, t)};
}

Quat catmullRom(const Quat& q0, const Quat& q1, const Quat& q2, const Quat& q3, float t) {
    const Quat a = alignedTo(q0, q1), c = alignedTo(q2, q1), d = alignedTo(q3, c);
    return normalized({catmullRom(a.x, q1.x, c.x, d.x, t), catmullRom(a.y, q1.y, c.y, d.y, t), catmullRom(a.z, q1.z, c.z, d.z, t),
                       catmullRom(a.w, q1.w, c.w, d.w, t)});
}
}  // namespace

void sampleClip(const AnimClip& clip, float time, Pose& out) {
    if (clip.frames <= 0) return;
    const float f = clipTime(clip, time) * clip.fps;
    const int i1 = std::min(int(std::floor(f)), clip.frames - 1);
    const float t = std::clamp(f - float(i1), 0.0f, 1.0f);
    const int i0 = frameAt(clip, i1 - 1), i2 = frameAt(clip, i1 + 1), i3 = frameAt(clip, i1 + 2);
    const size_t bones = std::min(out.rotation.size(), size_t(clip.bones)), stride = size_t(clip.bones);
    const Quat* q0 = clip.rotation.data() + size_t(i0) * stride;
    const Quat* q1 = clip.rotation.data() + size_t(i1) * stride;
    const Quat* q2 = clip.rotation.data() + size_t(i2) * stride;
    const Quat* q3 = clip.rotation.data() + size_t(i3) * stride;
    for (size_t i = 0; i < bones; ++i) out.rotation[i] = catmullRom(q0[i], q1[i], q2[i], q3[i], t);
    out.rootOffset = catmullRom(clip.root[size_t(i0)], clip.root[size_t(i1)], clip.root[size_t(i2)], clip.root[size_t(i3)], t);
}

void blendInto(Pose& a, const Pose& b, float w) {
    if (w <= 0) return;
    const size_t n = std::min(a.rotation.size(), b.rotation.size());
    for (size_t i = 0; i < n; ++i) a.rotation[i] = Quat::slerp(a.rotation[i], b.rotation[i], w);
    a.rootOffset = lerp3(a.rootOffset, b.rootOffset, w);
}

void blendInto(Pose& a, const Pose& b, std::span<const float> mask, float w) {
    if (w <= 0) return;
    const size_t n = std::min({a.rotation.size(), b.rotation.size(), mask.size()});
    for (size_t i = 0; i < n; ++i) a.rotation[i] = Quat::slerp(a.rotation[i], b.rotation[i], w * mask[i]);
    const float rootW = mask.empty() ? 0.0f : w * mask[0];
    a.rootOffset = lerp3(a.rootOffset, b.rootOffset, rootW);
}

void addAdditive(Pose& base, const Pose& additive, const Pose& reference, float w) {
    if (w == 0) return;
    const size_t n = std::min({base.rotation.size(), additive.rotation.size(), reference.rotation.size()});
    for (size_t i = 0; i < n; ++i)
        base.rotation[i] = base.rotation[i] * scaledRotation(reference.rotation[i].conjugate() * additive.rotation[i], w);
    base.rootOffset = base.rootOffset + (additive.rootOffset - reference.rootOffset) * w;
}

BlendPair blendSpace1D(std::span<const float> thresholds, float x) {
    BlendPair p;
    if (thresholds.empty()) return p;
    const int last = int(thresholds.size()) - 1;
    if (x <= thresholds[0]) return p;
    if (x >= thresholds[size_t(last)]) return {last, last, 0};
    int hi = 1;
    while (hi < last && x > thresholds[size_t(hi)]) ++hi;
    const float lo = thresholds[size_t(hi - 1)], span = thresholds[size_t(hi)] - lo;
    return {hi - 1, hi, span > 0 ? (x - lo) / span : 1.0f};
}

float crossFadeWeight(float elapsed, float duration) {
    if (duration <= 0) return 1;
    const float t = std::clamp(elapsed / duration, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

float warpTime(std::span<const Vec2> keys, float time) {
    if (keys.empty()) return time;
    if (time <= keys.front().x) return keys.front().y;
    for (size_t i = 1; i < keys.size(); ++i) {
        if (time > keys[i].x) continue;
        const float span = keys[i].x - keys[i - 1].x;
        const float t = span > 0 ? (time - keys[i - 1].x) / span : 1.0f;
        return keys[i - 1].y + (keys[i].y - keys[i - 1].y) * t;
    }
    return keys.back().y;
}

}  // namespace mm
