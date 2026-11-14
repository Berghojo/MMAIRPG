#include "engine/gfx/particles.hpp"

#include <cmath>

#include "engine/core/math.hpp"

namespace mm {

void ParticleSystem::emit(const ParticleSpec& s) {
    if (live_.size() >= max_) return;
    Particle p;
    static_cast<ParticleSpec&>(p) = s;
    live_.push_back(p);
}

void ParticleSystem::update(float dt) {
    for (size_t i = live_.size(); i-- > 0;) {
        Particle& p = live_[i];
        p.age += dt;
        if (p.age >= p.life) {
            live_[i] = live_.back();
            live_.pop_back();
            continue;
        }
        const float d = std::exp(-p.drag * dt);
        p.vx *= d;
        p.vy = p.vy * d + p.gravity * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
    }
}

void ParticleSystem::draw(SpriteBatch& batch, const Texture& tex, const UvRect& uv) const {
    for (bool additive : {false, true}) {
        batch.setBlend(additive ? BlendMode::Additive : BlendMode::Alpha);
        for (const Particle& p : live_) {
            if (p.additive != additive) continue;
            const float t = p.age / p.life;
            const float size = p.size * (1 + (p.grow - 1) * t);
            const auto a = uint32_t(255 * (1 - t * t));
            batch.draw(tex, p.x, p.y, size, size, uv, packColor(p.r, p.g, p.b, a));
        }
    }
    batch.setBlend(BlendMode::Alpha);
}

}  // namespace mm
