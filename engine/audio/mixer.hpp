#pragma once
// Software mixer (GL-free, in mm_core): the game thread queues commands into a lock-free SPSC ring, the
// audio callback thread drains it and mixes up to VOICES voices into 48 kHz stereo float. No locks and no
// allocations on the audio thread. Without an output device the mixer is disabled and every call is a no-op.
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include "engine/audio/reverb.hpp"
#include "engine/core/vecmath.hpp"

namespace mm {

/** Single-producer single-consumer ring (power-of-two capacity). push() fails when full. */
template <class T, size_t N>
class SpscQueue {
    static_assert((N & (N - 1)) == 0, "capacity must be a power of two");

public:
    bool push(const T& v) {
        const size_t h = head_.load(std::memory_order_relaxed);
        if (h - tail_.load(std::memory_order_acquire) >= N) return false;
        buf_[h & (N - 1)] = v;
        head_.store(h + 1, std::memory_order_release);
        return true;
    }
    bool pop(T& v) {
        const size_t t = tail_.load(std::memory_order_relaxed);
        if (t == head_.load(std::memory_order_acquire)) return false;
        v = buf_[t & (N - 1)];
        tail_.store(t + 1, std::memory_order_release);
        return true;
    }

private:
    std::array<T, N> buf_{};
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};
};

enum class Bus : uint8_t { Sfx, Ambience, Ui, Music, Voice, Count };

/** A mono 16-bit PCM buffer at Mixer::RATE (immutable once the mixer runs). 16 bits halve the bank's
 * memory against float; the synthesis is normalised to <= 0.9, so the quantisation stays ~-90 dB down. */
struct SoundBuffer {
    std::vector<int16_t> pcm;
    static constexpr float SCALE = 1.0f / 32767.0f;
    float sample(size_t i) const { return float(pcm[i]) * SCALE; }
    size_t size() const { return pcm.size(); }
    /** Quantises float samples (clamped to [-1, 1], rounded). */
    static SoundBuffer fromFloat(const std::vector<float>& x);
    std::vector<float> toFloat() const;
};

/** Sounds by id, each with a few variations. Built once at load time (engine/audio/sounds.cpp). */
struct SoundBank {
    std::vector<std::vector<SoundBuffer>> sounds;
    std::vector<uint8_t> recorded;  // per sound: 1 = the variations came from WAV files, 0 = synthesised
    size_t bytes() const;
    int recordedCount() const;
};

constexpr float NEVER_STEAL = 100;

/** Streamed music, mixed into the Music bus. `mix` runs on the audio thread and overwrites `stereo`. */
class MusicSource {
public:
    virtual ~MusicSource() = default;
    virtual void mix(float* stereo, int frames) = 0;
};

struct PlayParams {
    float gain = 1, pitch = 1;
    Bus bus = Bus::Sfx;
    bool spatial = true;  // false: centred, no distance attenuation (UI)
    bool loop = false;
    float minDist = 2, maxDist = 40;
    float priority = 1;   // stealing: lowest priority * audibility goes first; >= NEVER_STEAL: kept (ambience beds)
    float reverb = 1;     // send level into the environment reverb (the Ui and Music buses never send)
    float bright = 1;     // 0..1: scales the voice's low-pass (1 = open)
    float duck = 0;
    bool vary = true;     // subtle per-play variation: pitch +-3 %, level -1.4..0 dB, brightness 0.8..1
};

class Mixer {
public:
    static constexpr int RATE = 48000;
    static constexpr int VOICES = 48;
    static constexpr int BLOCK = 256;
    static constexpr int VOICES_PER_SOUND = 6;
    static constexpr float DUCK_RECOVERY_SECONDS = 0.4f;
    using Handle = uint32_t;

    explicit Mixer(const SoundBank* bank = nullptr) : bank_(bank) {}

    // ---- game thread
    /** Without a consumer (no device, --no-audio) nothing is queued and play() returns 0. */
    void setEnabled(bool on) { enabled_ = on; }
    bool enabled() const { return enabled_; }
    void setBank(const SoundBank* bank) { bank_ = bank; }
    /** Only before the output device starts. */
    void setMusic(MusicSource* music) { music_ = music; }
    Handle play(int sound, Vec3 pos, const PlayParams& p = {});
    void stop(Handle h);
    void setPosition(Handle h, Vec3 pos);
    void setGain(Handle h, float gain);
    /** Camera: position, forward and up (unit). Distances are measured from the camera too. */
    void setListener(Vec3 pos, Vec3 fwd, Vec3 up) { setListener(pos, fwd, up, pos); }
    /** Directions are heard from the camera, distances from `focus` (the hero in front of it). */
    void setListener(Vec3 pos, Vec3 fwd, Vec3 up, Vec3 focus);
    void setBusVolume(Bus b, float v);
    void setMasterVolume(float v);
    void setSilence(float share);
    /** Environment reverb on the send (see Reverb::set); glides, so it can be set every frame. */
    void setReverb(float wet, float room, float damp);
    int droppedCommands() const { return dropped_; }

    // ---- audio thread
    /** Interleaved stereo; any frame count. */
    void render(float* out, int frames);
    int activeVoices() const { return active_.load(std::memory_order_relaxed); }
    /** Ids of the voices playing (tests: stealing order). */
    std::vector<int> playingSounds() const;

    /** Distance gain (inverse with min radius, fades to 0 at max) and equal-power pan; pure, for tests. */
    static void spatialGains(Vec3 listener, Vec3 right, Vec3 src, float minDist, float maxDist, float& l, float& r) {
        spatialGains(listener, right, listener, src, minDist, maxDist, l, r);
    }
    static void spatialGains(Vec3 listener, Vec3 right, Vec3 focus, Vec3 src, float minDist, float maxDist, float& l, float& r);

private:
    struct Command {
        enum Type : uint8_t { Play, Stop, Pos, Gain, Listener, BusVol, Master, Verb, Silence } type = Play;
        Handle handle = 0;
        int sound = 0;
        const SoundBuffer* buf = nullptr;
        Vec3 a, b, c, d;
        float value = 0;
        PlayParams params;
    };
    struct Voice {
        bool on = false;
        Handle handle = 0;
        int sound = -1;
        const SoundBuffer* buf = nullptr;
        double pos = 0;
        PlayParams p;
        Vec3 at;
        float gain = 1;
        float l = 0, r = 0;     // last block's channel gains (ramped)
        float lp = 0, lpCoef = 1;
        float fade = 1;         // stop fade-out (1 -> 0)
        bool stopping = false;
    };
    void push(const Command& c);
    void apply(const Command& c);
    float audibility(const Voice& v) const;
    void mixVoice(Voice& v, float* dst, float* send, int frames);
    void mixMusic(float* dst, int frames);
    void retireOldestTake(int sound);
    float busGain(Bus bus) const;
    float openness(const Voice& v) const;
    size_t nextTake(int sound, size_t takes);

    const SoundBank* bank_;
    MusicSource* music_ = nullptr;
    bool enabled_ = false;
    Handle next_ = 1;
    std::vector<size_t> lastTake_;
    int dropped_ = 0;
    SpscQueue<Command, 1024> queue_;
    // audio thread state
    std::array<Voice, VOICES> voices_{};
    Vec3 lPos_, lFocus_, lFwd_{0, 0, -1}, lRight_{1, 0, 0};
    std::array<float, size_t(Bus::Count)> bus_{1, 1, 1, 1, 1};
    float master_ = 1, masterSmooth_ = 1, limEnv_ = 0;
    Reverb reverb_;
    std::array<float, BLOCK> send_{};
    std::array<float, 2 * BLOCK> musicBlock_{};
    float duck_ = 0, musicGain_ = 0;
    float silence_ = 0, silenceSmooth_ = 0;
    std::atomic<int> active_{0};
};

}  // namespace mm
