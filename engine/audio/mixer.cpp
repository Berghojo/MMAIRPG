#include "engine/audio/mixer.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"

namespace mm {

SoundBuffer SoundBuffer::fromFloat(const std::vector<float>& x) {
    SoundBuffer b;
    b.pcm.resize(x.size());
    for (size_t i = 0; i < x.size(); ++i) b.pcm[i] = int16_t(std::lround(std::clamp(x[i], -1.0f, 1.0f) * 32767.0f));
    return b;
}

std::vector<float> SoundBuffer::toFloat() const {
    std::vector<float> x(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) x[i] = sample(i);
    return x;
}

size_t SoundBank::bytes() const {
    size_t n = 0;
    for (const auto& s : sounds)
        for (const SoundBuffer& b : s) n += b.pcm.size() * sizeof(int16_t);
    return n;
}

int SoundBank::recordedCount() const {
    int n = 0;
    for (uint8_t r : recorded) n += r;
    return n;
}

// ---------------------------------------------------------------------------------------------- game thread
void Mixer::push(const Command& c) {
    if (!enabled_) return;
    if (!queue_.push(c)) ++dropped_;
}

size_t Mixer::nextTake(int sound, size_t takes) {
    if (lastTake_.size() <= size_t(sound)) lastTake_.resize(bank_->sounds.size(), SIZE_MAX);
    size_t& last = lastTake_[size_t(sound)];
    const uint32_t roll = hash2(0x51f0, int(next_), sound);
    if (last >= takes || takes == 1) last = roll % takes;
    else last = (last + 1 + roll % (takes - 1)) % takes;
    return last;
}

Mixer::Handle Mixer::play(int sound, Vec3 pos, const PlayParams& p) {
    if (!enabled_ || !bank_ || sound < 0 || size_t(sound) >= bank_->sounds.size() || bank_->sounds[size_t(sound)].empty()) return 0;
    const auto& vars = bank_->sounds[size_t(sound)];
    Command c;
    c.type = Command::Play;
    c.buf = &vars[nextTake(sound, vars.size())];
    c.handle = next_++;
    if (next_ == 0) next_ = 1;
    c.sound = sound;
    c.a = pos;
    c.params = p;
    if (p.vary) {  // deterministic per handle: no two plays of a sample are quite the same
        auto u = [&](int k) { return float(hashToFloat(hash2(0x7a11, int(c.handle), k))); };
        c.params.pitch *= 0.97f + 0.06f * u(0);
        c.params.gain *= 0.85f + 0.15f * u(1);
        c.params.bright *= 0.8f + 0.2f * u(2);
    }
    if (!queue_.push(c)) {
        ++dropped_;
        return 0;
    }
    return c.handle;
}

void Mixer::stop(Handle h) {
    Command c;
    c.type = Command::Stop;
    c.handle = h;
    if (h) push(c);
}

void Mixer::setPosition(Handle h, Vec3 pos) {
    Command c;
    c.type = Command::Pos;
    c.handle = h;
    c.a = pos;
    if (h) push(c);
}

void Mixer::setGain(Handle h, float gain) {
    Command c;
    c.type = Command::Gain;
    c.handle = h;
    c.value = gain;
    if (h) push(c);
}

void Mixer::setListener(Vec3 pos, Vec3 fwd, Vec3 up, Vec3 focus) {
    Command c;
    c.type = Command::Listener;
    c.a = pos;
    c.b = fwd;
    c.c = up;
    c.d = focus;
    push(c);
}

void Mixer::setBusVolume(Bus b, float v) {
    Command c;
    constexpr float LOUDEST_BUS = 2.0f;
    c.type = Command::BusVol;
    c.sound = int(b);
    c.value = std::clamp(v, 0.0f, LOUDEST_BUS);
    push(c);
}

void Mixer::setMasterVolume(float v) {
    Command c;
    c.type = Command::Master;
    c.value = std::clamp(v, 0.0f, 1.0f);
    push(c);
}

void Mixer::setSilence(float share) {
    Command c;
    c.type = Command::Silence;
    c.value = std::clamp(share, 0.0f, 1.0f);
    push(c);
}

void Mixer::setReverb(float wet, float room, float damp) {
    Command c;
    c.type = Command::Verb;
    c.a = {wet, room, damp};
    push(c);
}

// --------------------------------------------------------------------------------------------- audio thread
void Mixer::spatialGains(Vec3 listener, Vec3 right, Vec3 focus, Vec3 src, float minDist, float maxDist, float& l, float& r) {
    const Vec3 d = src - listener;
    const float dist = length(src - focus);
    const float eyeDist = length(d);
    float g = minDist / std::max(dist, minDist);
    const float fadeFrom = maxDist * 0.7f;  // fade to silence over the last 30 % of the range
    if (dist > fadeFrom) g *= std::clamp(1.0f - (dist - fadeFrom) / (maxDist - fadeFrom), 0.0f, 1.0f);
    // equal power: centre = 0.707 each; a source inside the min radius pans less (it surrounds you)
    float pan = eyeDist > 1e-4f ? dot(d, right) / eyeDist : 0.0f;
    pan *= std::clamp(dist / minDist, 0.0f, 1.0f);
    const float th = (pan + 1) * 0.25f * PI;
    l = g * std::cos(th);
    r = g * std::sin(th);
}

float Mixer::audibility(const Voice& v) const {
    if (!v.p.spatial) return v.gain;
    float l, r;
    spatialGains(lPos_, lRight_, lFocus_, v.at, v.p.minDist, v.p.maxDist, l, r);
    return v.gain * (l + r);
}

float Mixer::busGain(Bus bus) const {
    const bool yields = bus == Bus::Ambience || bus == Bus::Music;
    return bus_[size_t(bus)] * (yields ? 1.0f - duck_ : 1.0f);
}

float Mixer::openness(const Voice& v) const {
    constexpr float FULLY_MUFFLED = 0.12f, MUFFLED_REACH = 1.1f, BEHIND = 0.8f;
    const float bright = std::clamp(v.p.bright, 0.05f, 1.0f);
    if (!v.p.spatial) return bright;
    const float open = std::clamp(1.0f - length(v.at - lFocus_) / (v.p.maxDist * MUFFLED_REACH), FULLY_MUFFLED, 1.0f);
    return open * bright * (dot(v.at - lPos_, lFwd_) < 0 ? BEHIND : 1.0f);
}

void Mixer::retireOldestTake(int sound) {
    Voice* oldest = nullptr;
    int playing = 0;
    for (Voice& v : voices_) {
        if (!v.on || v.stopping || v.p.loop || v.sound != sound) continue;
        ++playing;
        if (!oldest || v.pos > oldest->pos) oldest = &v;
    }
    if (playing >= VOICES_PER_SOUND) oldest->stopping = true;
}

void Mixer::apply(const Command& c) {
    auto find = [&](Handle h) -> Voice* {
        for (Voice& v : voices_)
            if (v.on && v.handle == h) return &v;
        return nullptr;
    };
    switch (c.type) {
        case Command::Play: {
            Voice nv;
            nv.on = true;
            nv.handle = c.handle;
            nv.sound = c.sound;
            nv.buf = c.buf;
            nv.p = c.params;
            nv.at = c.a;
            nv.gain = c.params.gain;
            nv.lpCoef = openness(nv);
            if (!nv.p.loop) retireOldestTake(nv.sound);
            duck_ = std::max(duck_, std::clamp(nv.p.duck, 0.0f, 1.0f));
            Voice* slot = nullptr;
            for (Voice& v : voices_)
                if (!v.on) {
                    slot = &v;
                    break;
                }
            if (!slot) {  // steal the least important voice if the new one matters more
                const float mine = nv.p.priority * audibility(nv);
                float worst = 1e30f;
                for (Voice& v : voices_) {
                    if (v.p.priority >= NEVER_STEAL && !v.stopping) continue;  // beds play at gain 0 while faded out
                    const float s = v.p.priority * audibility(v) * (v.stopping ? 0.1f : 1.0f);
                    if (s < worst) worst = s, slot = &v;
                }
                if (worst >= mine) slot = nullptr;
            }
            if (slot) {
                // start from the target gains (no ramp from silence for one-shots: transients stay sharp)
                if (nv.p.spatial) spatialGains(lPos_, lRight_, lFocus_, nv.at, nv.p.minDist, nv.p.maxDist, nv.l, nv.r);
                else nv.l = nv.r = 0.7071f;
                nv.l *= nv.gain * busGain(nv.p.bus);
                nv.r *= nv.gain * busGain(nv.p.bus);
                *slot = nv;
            }
            break;
        }
        case Command::Stop:
            if (Voice* v = find(c.handle)) v->stopping = true;
            break;
        case Command::Pos:
            if (Voice* v = find(c.handle)) v->at = c.a;
            break;
        case Command::Gain:
            if (Voice* v = find(c.handle)) v->gain = c.value;
            break;
        case Command::Listener: {
            lPos_ = c.a;
            lFocus_ = c.d;
            lFwd_ = normalize(c.b);
            lRight_ = normalize(cross(lFwd_, normalize(c.c)));
            break;
        }
        case Command::BusVol: bus_[size_t(c.sound)] = c.value; break;
        case Command::Master: master_ = c.value; break;
        case Command::Silence: silence_ = c.value; break;
        case Command::Verb: reverb_.set(c.a.x, c.a.y, c.a.z); break;
    }
}

void Mixer::mixVoice(Voice& v, float* dst, float* send, int frames) {
    float tl, tr;
    if (v.p.spatial) {
        spatialGains(lPos_, lRight_, lFocus_, v.at, v.p.minDist, v.p.maxDist, tl, tr);
        v.lpCoef = openness(v);
    } else {
        tl = tr = 0.7071f;
    }
    const float g = v.gain * busGain(v.p.bus);
    tl *= g;
    tr *= g;
    const int16_t* pcm = v.buf->pcm.data();
    const size_t n = v.buf->pcm.size();
    const double len = double(n);
    const double step = double(std::clamp(v.p.pitch, 0.25f, 4.0f));
    const float dl = (tl - v.l) / float(frames), dr = (tr - v.r) / float(frames);
    const float fadeStep = 1.0f / (0.03f * RATE);  // 30 ms stop fade
    // send level: Ui and Music stay dry; mono send = the voice's mean channel gain
    const float sendK = v.p.bus == Bus::Ui || v.p.bus == Bus::Music ? 0.0f : std::max(0.0f, v.p.reverb) * 0.5f;
    float l = v.l, r = v.r, lp = v.lp;
    const float k = v.lpCoef;
    for (int i = 0; i < frames; ++i) {
        size_t i0, i1;
        if (v.p.loop) {
            // a loop's period is the whole buffer: the last sample interpolates into the first (seamless
            // loops are synthesised so that pcm[n-1] -> pcm[0] is an ordinary step)
            if (v.pos >= len) v.pos -= len * std::floor(v.pos / len);
            i0 = size_t(v.pos);
            if (i0 >= n) i0 = 0;
            i1 = i0 + 1 < n ? i0 + 1 : 0;
        } else {
            if (v.pos >= len - 1) {
                v.on = false;
                break;
            }
            i0 = size_t(v.pos);
            i1 = i0 + 1;
        }
        const float f = float(v.pos - double(i0));
        const float a = float(pcm[i0]) * SoundBuffer::SCALE, b = float(pcm[i1]) * SoundBuffer::SCALE;
        const float s = a + (b - a) * f;
        lp += (s - lp) * k;
        l += dl;
        r += dr;
        float fs = lp;
        if (v.stopping) {
            v.fade -= fadeStep;
            if (v.fade <= 0) {
                v.on = false;
                break;
            }
            fs *= v.fade;
        }
        dst[2 * i] += fs * l;
        dst[2 * i + 1] += fs * r;
        send[i] += fs * (l + r) * sendK;
        v.pos += step;
    }
    v.l = tl;
    v.r = tr;
    v.lp = lp;
}

void Mixer::mixMusic(float* dst, int frames) {
    const float target = busGain(Bus::Music);
    if (!music_) return;
    music_->mix(musicBlock_.data(), frames);
    const float step = (target - musicGain_) / float(frames);
    for (int i = 0; i < frames; ++i) {
        musicGain_ += step;
        dst[2 * i] += musicBlock_[size_t(2 * i)] * musicGain_;
        dst[2 * i + 1] += musicBlock_[size_t(2 * i + 1)] * musicGain_;
    }
}

void Mixer::render(float* out, int frames) {
    Command c;
    while (queue_.pop(c)) apply(c);
    int done = 0;
    while (done < frames) {
        const int n = std::min(BLOCK, frames - done);
        float* dst = out + 2 * done;
        std::fill(dst, dst + 2 * n, 0.0f);
        std::fill(send_.begin(), send_.begin() + n, 0.0f);
        int active = 0;
        for (Voice& v : voices_)
            if (v.on && v.buf && v.buf->pcm.size() > 1) {
                mixVoice(v, dst, send_.data(), n);
                ++active;
            } else {
                v.on = false;
            }
        active_.store(active, std::memory_order_relaxed);
        reverb_.process(send_.data(), dst, n);
        mixMusic(dst, n);
        duck_ *= std::exp(-float(n) / (DUCK_RECOVERY_SECONDS * float(RATE)));
        // master volume (smoothed) + peak limiter: instant attack, ~150 ms release, never above 0.98
        constexpr float CEIL = 0.98f;
        constexpr float FALLING_SILENT = 0.003f, BREAKING_SILENCE = 0.05f, DEPTH_OF_SILENCE = 0.96f;
        const float release = std::exp(-1.0f / (0.15f * RATE));
        for (int i = 0; i < n; ++i) {
            masterSmooth_ += (master_ - masterSmooth_) * 0.002f;
            silenceSmooth_ += (silence_ - silenceSmooth_) * (silence_ > silenceSmooth_ ? FALLING_SILENT : BREAKING_SILENCE);
            const float loudness = masterSmooth_ * (1.0f - DEPTH_OF_SILENCE * silenceSmooth_);
            float a = dst[2 * i] * loudness, b = dst[2 * i + 1] * loudness;
            if (!std::isfinite(a)) a = 0;
            if (!std::isfinite(b)) b = 0;
            const float peak = std::max(std::abs(a), std::abs(b));
            limEnv_ = std::max(peak, limEnv_ * release);
            const float gl = limEnv_ > CEIL ? CEIL / limEnv_ : 1.0f;
            dst[2 * i] = std::clamp(a * gl, -CEIL, CEIL);
            dst[2 * i + 1] = std::clamp(b * gl, -CEIL, CEIL);
        }
        done += n;
    }
}

std::vector<int> Mixer::playingSounds() const {
    std::vector<int> r;
    for (const Voice& v : voices_)
        if (v.on) r.push_back(v.sound);
    return r;
}

}  // namespace mm
