#include "engine/audio/device.hpp"

#include "third_party/miniaudio/miniaudio_wrap.h"

namespace mm {

struct AudioDevice::Impl {
    ma_context context;
    ma_device device;
    bool contextOk = false, deviceOk = false;
    Mixer* mixer = nullptr;
};

namespace {
void callback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
    static_cast<Mixer*>(dev->pUserData)->render(static_cast<float*>(out), int(frames));
}
}  // namespace

std::unique_ptr<AudioDevice> AudioDevice::open(Mixer& mixer, std::string& error) {
    std::unique_ptr<AudioDevice> d(new AudioDevice());
    d->impl_ = std::make_unique<Impl>();
    Impl& m = *d->impl_;
    m.mixer = &mixer;
    if (ma_context_init(nullptr, 0, nullptr, &m.context) != MA_SUCCESS) {
        error = "kein Audio-Backend";
        return nullptr;
    }
    m.contextOk = true;
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = Mixer::RATE;
    cfg.dataCallback = callback;
    cfg.pUserData = &mixer;
    cfg.periodSizeInMilliseconds = 10;
    if (ma_device_init(&m.context, &cfg, &m.device) != MA_SUCCESS) {
        error = "kein Ausgabegeraet";
        return nullptr;  // the destructor uninitialises the context
    }
    m.deviceOk = true;
    mixer.setEnabled(true);  // before start: the callback must never see a disabled producer's stale queue
    if (ma_device_start(&m.device) != MA_SUCCESS) {
        mixer.setEnabled(false);
        error = "Geraet startet nicht";
        return nullptr;
    }
    return d;
}

AudioDevice::~AudioDevice() {
    if (!impl_) return;
    if (impl_->deviceOk) {
        impl_->mixer->setEnabled(false);
        ma_device_uninit(&impl_->device);
    }
    if (impl_->contextOk) ma_context_uninit(&impl_->context);
}

std::string AudioDevice::name() const { return impl_ && impl_->deviceOk ? impl_->device.playback.name : ""; }

}  // namespace mm
