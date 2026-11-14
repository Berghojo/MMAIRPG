#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/core/math.hpp"
#include "engine/gfx3d/renderer3d.hpp"

namespace mm {

struct Particle3DSpec {
    double x = 0, y = 0, z = 0;
    float vx = 0, vy = 0, vz = 0;
    float life = 1, size = 0.1f, grow = 1, gravity = 0, drag = 0;
    uint8_t r = 255, g = 255, b = 255;
    bool additive = false;
};

/** CPU particle simulation; produces billboard instances for the renderer. */
class ParticleSystem3D {
public:
    explicit ParticleSystem3D(size_t max = 4000) : max_(max) { live_.reserve(max); }

    void emit(const Particle3DSpec& s) {
        if (live_.size() < max_) live_.push_back({s, 0});
    }

    void update(float dt) {
        for (size_t i = live_.size(); i-- > 0;) {
            P& p = live_[i];
            p.age += dt;
            if (p.age >= p.s.life) {
                live_[i] = live_.back();
                live_.pop_back();
                continue;
            }
            const float d = std::exp(-p.s.drag * dt);
            p.s.vx *= d;
            p.s.vz *= d;
            p.s.vy = p.s.vy * d - p.s.gravity * dt;
            p.s.x += p.s.vx * dt;
            p.s.y += p.s.vy * dt;
            p.s.z += p.s.vz * dt;
        }
    }

    void collect(std::vector<ParticleInstance>& out) const {
        for (const P& p : live_) {
            const float t = p.age / p.s.life;
            out.push_back({p.s.x, p.s.y, p.s.z, p.s.size * (1 + (p.s.grow - 1) * t),
                           packColor(p.s.r, p.s.g, p.s.b, uint32_t(255 * (1 - t * t))), p.s.additive});
        }
    }

    size_t count() const { return live_.size(); }

private:
    struct P {
        Particle3DSpec s;
        float age;
    };
    size_t max_;
    std::vector<P> live_;
};

}  // namespace mm
