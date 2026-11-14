#pragma once
#include <cstdint>
#include <vector>

#include "engine/gfx/sprite_batch.hpp"

namespace mm {

struct ParticleSpec {
    double x = 0, y = 0;
    float vx = 0, vy = 0;
    float life = 1, size = 2, grow = 1, gravity = 0, drag = 0;
    uint8_t r = 255, g = 255, b = 255;
    bool additive = false;
};

/** CPU particle system rendered through the sprite batch (swap-remove, no allocations). */
class ParticleSystem {
public:
    explicit ParticleSystem(size_t max = 4000) : max_(max) { live_.reserve(max); }
    void emit(const ParticleSpec& s);
    void update(float dt);
    void draw(SpriteBatch& batch, const Texture& tex, const UvRect& uv) const;
    size_t count() const { return live_.size(); }

private:
    struct Particle : ParticleSpec {
        float age = 0;
    };
    size_t max_;
    std::vector<Particle> live_;
};

}  // namespace mm
