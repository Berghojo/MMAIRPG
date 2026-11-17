#pragma once
// Output device glue (client only): miniaudio pulls 48 kHz stereo float from the Mixer in its callback.
#include <memory>
#include <string>

#include "engine/audio/mixer.hpp"

namespace mm {

class AudioDevice {
public:
    /** Opens the default playback device; null (and `error` set) when there is none. Enables the mixer. */
    static std::unique_ptr<AudioDevice> open(Mixer& mixer, std::string& error);
    ~AudioDevice();
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;
    std::string name() const;

private:
    AudioDevice() = default;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace mm
