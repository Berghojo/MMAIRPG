#pragma once
// Minimal RIFF/WAVE reader for recorded sounds (assets/audio): PCM 16/24-bit or 32-bit float, any channel
// count (mixed down to mono) and any sample rate (resampled linearly to Mixer::RATE). No dependencies.
#include <cstdint>
#include <string>
#include <vector>

namespace mm {

/** Reads `path` into mono float samples at Mixer::RATE; false (and `err`) if missing or unsupported. */
bool readWav(const std::string& path, std::vector<float>& out, std::string& err);
/** Writes mono or interleaved stereo float samples as 16-bit PCM at `rate`. */
bool writeWav(const std::string& path, const std::vector<float>& x, int channels, int rate);

}  // namespace mm
