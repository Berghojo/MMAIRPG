#include "engine/audio/music.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#include "third_party/stb/stb_vorbis_wrap.h"

namespace mm {

struct MusicTrack::Decoder {
    stb_vorbis* vorbis = nullptr;
    ~Decoder() {
        if (vorbis) stb_vorbis_close(vorbis);
    }
};

MusicTrack::MusicTrack() : decoder_(std::make_unique<Decoder>()) {}
MusicTrack::~MusicTrack() = default;

std::unique_ptr<MusicTrack> MusicTrack::load(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = path + ": nicht lesbar";
        return nullptr;
    }
    std::unique_ptr<MusicTrack> track(new MusicTrack());
    track->file_.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    int problem = 0;
    track->decoder_->vorbis = stb_vorbis_open_memory(track->file_.data(), int(track->file_.size()), &problem, nullptr);
    if (!track->decoder_->vorbis) {
        error = path + ": kein Ogg Vorbis";
        return nullptr;
    }
    if (int(stb_vorbis_get_info(track->decoder_->vorbis).sample_rate) != Mixer::RATE || track->lengthInFrames() <= 0) {
        error = path + ": braucht 48 kHz";
        return nullptr;
    }
    return track;
}

void MusicTrack::rewind() { stb_vorbis_seek_start(decoder_->vorbis); }

int MusicTrack::lengthInFrames() const { return int(stb_vorbis_stream_length_in_samples(decoder_->vorbis)); }

void MusicTrack::read(float* stereo, int frames) {
    bool rewound = false;
    for (int done = 0; done < frames;) {
        const int got = stb_vorbis_get_samples_float_interleaved(decoder_->vorbis, 2, stereo + 2 * done, 2 * (frames - done));
        if (got == 0 && rewound) {
            std::fill(stereo + 2 * done, stereo + 2 * frames, 0.0f);
            return;
        }
        rewound = got == 0;
        if (rewound) rewind();
        done += got;
    }
}

void MusicPlayer::setTrack(int slot, std::unique_ptr<MusicTrack> track, bool resumes) {
    slots_[size_t(slot)].track = std::move(track);
    slots_[size_t(slot)].resumes = resumes;
}

void MusicPlayer::play(int slot, float fadeSeconds) {
    fadeSeconds_.store(std::max(fadeSeconds, 0.01f), std::memory_order_relaxed);
    wanted_.store(slot, std::memory_order_release);
}

void MusicPlayer::addSlot(Slot& slot, float target, float step, float* stereo, int frames) {
    if (slot.level <= 0 && !slot.resumes) slot.track->rewind();
    slot.track->read(decoded_.data(), frames);
    for (int i = 0; i < frames; ++i) {
        slot.level += std::clamp(target - slot.level, -step, step);
        const float gain = std::sin(0.5f * PI * slot.level);
        stereo[2 * i] += decoded_[size_t(2 * i)] * gain;
        stereo[2 * i + 1] += decoded_[size_t(2 * i + 1)] * gain;
    }
}

void MusicPlayer::mix(float* stereo, int frames) {
    std::fill(stereo, stereo + 2 * frames, 0.0f);
    const int wanted = wanted_.load(std::memory_order_acquire);
    const float step = 1.0f / (fadeSeconds_.load(std::memory_order_relaxed) * float(Mixer::RATE));
    for (int done = 0; done < frames;) {
        const int part = std::min(Mixer::BLOCK, frames - done);
        for (int i = 0; i < TRACKS; ++i) {
            Slot& slot = slots_[size_t(i)];
            const float target = i == wanted ? 1.0f : 0.0f;
            if (slot.track && (slot.level > 0 || target > 0)) addSlot(slot, target, step, stereo + 2 * done, part);
        }
        done += part;
    }
}

}  // namespace mm
