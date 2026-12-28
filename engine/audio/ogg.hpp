#pragma once
#include <string>

#include "engine/audio/mixer.hpp"

namespace mm {

/** Reads a whole Ogg Vorbis file at Mixer::RATE, mixed down to one channel; false if it is missing, broken or has another rate. */
bool readOgg(const std::string& path, SoundBuffer& out);

}  // namespace mm
