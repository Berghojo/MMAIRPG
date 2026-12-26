#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/mixer.hpp"

namespace mm {

/** One looping Ogg Vorbis track, held compressed and decoded while it plays (48 kHz, mono or stereo). */
class MusicTrack {
public:
    static std::unique_ptr<MusicTrack> load(const std::string& path, std::string& error);
    ~MusicTrack();
    void rewind();
    /** Fills `stereo` completely; the end flows into the start without a gap. */
    void read(float* stereo, int frames);
    int lengthInFrames() const;

private:
    struct Decoder;
    MusicTrack();
    std::vector<uint8_t> file_;
    std::unique_ptr<Decoder> decoder_;
};

/** Crossfades between tracks. `play` belongs to the game thread, `mix` to the audio thread. */
class MusicPlayer : public MusicSource {
public:
    static constexpr int TRACKS = 12;
    static constexpr int SILENCE = -1;

    /** `resumes`: the track goes on where it was left instead of starting over. Only before the first `mix`. */
    void setTrack(int slot, std::unique_ptr<MusicTrack> track, bool resumes);
    bool has(int slot) const { return slot >= 0 && slot < TRACKS && slots_[size_t(slot)].track; }
    /** An empty slot fades to silence. */
    void play(int slot, float fadeSeconds);
    void mix(float* stereo, int frames) override;
    float level(int slot) const { return slots_[size_t(slot)].level; }

private:
    struct Slot {
        std::unique_ptr<MusicTrack> track;
        bool resumes = false;
        float level = 0;
    };
    void addSlot(Slot& slot, float target, float step, float* stereo, int frames);

    std::array<Slot, TRACKS> slots_;
    std::array<float, 2 * Mixer::BLOCK> decoded_{};
    std::atomic<int> wanted_{SILENCE};
    std::atomic<float> fadeSeconds_{1.0f};
};

}  // namespace mm
