#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace game {

/** What the player can turn up and down on its own. */
enum class MixGroup : uint8_t { Master, Effects, Ambience, Music, Voices, Count };
constexpr int MIX_GROUPS = int(MixGroup::Count);

constexpr std::array<const char*, MIX_GROUPS> MIX_KEYS{"master", "effects", "ambience", "music", "voices"};
constexpr std::array<const char*, MIX_GROUPS> MIX_LABELS{"GESAMT", "EFFEKTE", "UMGEBUNG", "MUSIK", "STIMMEN"};

/** Volumes in percent; 100 is how the game was mixed, single groups may go beyond it. */
struct SoundMix {
    static constexpr int STEP = 10, USUAL_MASTER = 80;
    std::array<int, MIX_GROUPS> percent{USUAL_MASTER, 100, 100, 100, 100};

    static constexpr int most(MixGroup group) { return group == MixGroup::Master ? 100 : 200; }
    int of(MixGroup group) const { return percent[size_t(group)]; }
    float gain(MixGroup group) const { return float(of(group)) / 100.0f; }
    void set(MixGroup group, int value) { percent[size_t(group)] = std::clamp(value, 0, most(group)); }
    void step(MixGroup group, int steps) { set(group, of(group) + steps * STEP); }
    /** `share` 0..1 along the slider, on whole steps. */
    void slide(MixGroup group, float share) { set(group, int(std::clamp(share, 0.0f, 1.0f) * float(most(group)) / float(STEP) + 0.5f) * STEP); }
    bool operator==(const SoundMix&) const = default;
};

}
