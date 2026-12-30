#pragma once
#include <array>
#include <cstdint>

namespace game {

/** How loud people speak. */
enum class VoiceLevel : uint8_t { Full, Half, Quiet, Off, Count };
/** How the own hero sounds. */
enum class VoiceTone : uint8_t { Deep, Natural, Bright, Count };

constexpr std::array<const char*, size_t(VoiceLevel::Count)> VOICE_LEVEL_NAMES{"voll", "halb", "leise", "aus"};
constexpr std::array<const char*, size_t(VoiceTone::Count)> VOICE_TONE_NAMES{"tiefer", "normal", "heller"};

constexpr float voiceVolume(VoiceLevel level) {
    constexpr std::array<float, size_t(VoiceLevel::Count)> VOLUMES{1.0f, 0.55f, 0.28f, 0.0f};
    return VOLUMES[size_t(level)];
}
constexpr float tonePitch(VoiceTone tone) {
    constexpr std::array<float, size_t(VoiceTone::Count)> PITCHES{0.92f, 1.0f, 1.07f};
    return PITCHES[size_t(tone)];
}
constexpr VoiceLevel nextVoiceLevel(VoiceLevel level) { return VoiceLevel((int(level) + 1) % int(VoiceLevel::Count)); }
constexpr VoiceTone nextVoiceTone(VoiceTone tone) { return VoiceTone((int(tone) + 1) % int(VoiceTone::Count)); }

}
