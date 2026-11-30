#include <algorithm>
#include <cmath>

#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float DRAW_DISTANCE = 500.0f;
constexpr float EFFECT_DISTANCE = 220.0f;
constexpr float SHAKE_DISTANCE = 70.0f, SHAKE_STRENGTH = 0.55f;
constexpr float THUD_DISTANCE = 220.0f;
constexpr float FUNNEL_PUFFS_PER_SECOND = 7.0f;
constexpr float LAMP_RADIUS = 34.0f;
constexpr int DUST_PUFFS_PER_STEP = 12, STEAM_PUFFS_PER_STEP = 9;

float fadeWithDistance(float distance, float reach) {
    const float t = std::clamp(1.0f - distance / reach, 0.0f, 1.0f);
    return t * t;
}

}  // namespace

void Game::buildWalkerMeshes() {
    walkerMeshes_.clear();
    for (const MeshData& mesh : buildWalkerModel()) walkerMeshes_.push_back(meshes_->add(mesh));
}

void Game::addWalker() {
    const StreetWalker* walker = sim_->walker();
    if (!walker || sim_->run().active || !renderer_->settings.city || walkerMeshes_.empty()) return;
    if (length(walker->pose().body - camera_.eye) > DRAW_DISTANCE) return;
    if (pbrBank_.find("models/characters/street_walker.glb") != nullptr) {
        const Mat4 root = Mat4::translate(walker->pose().body) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, walker->pose().yaw));
        pbrBank_.appendPropPbr("models/characters/street_walker.glb", root, true, renderer_->pbrItems);
        renderer_->dynamicLights.push_back({walker->lampPosition(), LAMP_RADIUS, Vec3{9.0f, 6.2f, 2.8f}, 0.08f});
        return;
    }
    walkerPlacements(walker->pose(), walkerDraws_);
    for (const WalkerPlacement& placement : walkerDraws_) {
        const WalkerSurface surface = walkerSurface(placement.part);
        DynamicInstance d;
        d.mesh = walkerMeshes_[size_t(placement.part)];
        d.model = placement.model;
        d.albedo = surface.albedo;
        d.roughness = surface.roughness;
        d.metallic = surface.metallic;
        d.emissive = surface.emissive;
        d.material = surface.material;
        d.seed = surface.seed;
        dynamic_.push_back(d);
    }
    renderer_->dynamicLights.push_back({walker->lampPosition(), LAMP_RADIUS, Vec3{9.0f, 6.2f, 2.8f}, 0.08f});
}

void Game::updateWalkerEffects(float dt) {
    const StreetWalker* walker = sim_->walker();
    if (!walker || sim_->run().active) return;
    const Vec3 listener = camera_.eye;
    const float distance = length(walker->pose().body - listener);
    if (distance > EFFECT_DISTANCE) return;
    for (const WalkerFootstep& step : walker->footsteps()) walkerStepEffects(*walker, step);
    walkerFunnelPuffs_ += dt * FUNNEL_PUFFS_PER_SECOND;
    for (; walkerFunnelPuffs_ >= 1.0f; walkerFunnelPuffs_ -= 1.0f) {
        const Vec3 wind{float(fx_.range(-0.4, 0.8)), float(fx_.range(2.6, 4.2)), float(fx_.range(-0.6, 0.6))};
        sparks_.push_back({walker->funnelTop(), wind, float(fx_.range(2.6, 4.0)), 0, float(fx_.range(0.9, 1.5)), {0.5f, 0.5f, 0.5f}, false, -0.4f});
    }
}

void Game::walkerStepEffects(const StreetWalker& walker, const WalkerFootstep& step) {
    const float distance = length(step.pos - camera_.eye);
    const float fade = fadeWithDistance(distance, SHAKE_DISTANCE);
    shake_ = std::min(1.0f, shake_ + SHAKE_STRENGTH * fade);
    for (int i = 0; i < DUST_PUFFS_PER_STEP; ++i) {
        const float angle = float(fx_.range(0, 2 * PI));
        const Vec3 velocity{std::cos(angle), float(fx_.range(0.1, 0.5)), std::sin(angle)};
        sparks_.push_back({step.pos + Vec3{0, 0.1f, 0}, velocity * float(fx_.range(1.0, 2.8)), float(fx_.range(0.8, 1.5)), 0, float(fx_.range(0.3, 0.6)), {0.36f, 0.33f, 0.29f}, false, 0.6f});
    }
    const WalkerLegPose& leg = walker.pose().legs[size_t(step.leg)];
    const Vec3 vent = leg.knee + (leg.ankle - leg.knee) * 0.3f;
    for (int i = 0; i < STEAM_PUFFS_PER_STEP; ++i) {
        const Vec3 velocity{float(fx_.range(-1.4, 1.4)), float(fx_.range(0.4, 1.8)), float(fx_.range(-1.4, 1.4))};
        sparks_.push_back({vent, velocity, float(fx_.range(0.9, 1.6)), 0, float(fx_.range(0.5, 0.9)), {0.8f, 0.8f, 0.78f}, false, -0.8f});
    }
    PlayParams thud;
    thud.gain = 1.9f;
    thud.pitch = 0.3f;
    thud.minDist = 14.0f;
    thud.maxDist = THUD_DISTANCE;
    thud.priority = 6.0f;
    mixer_.play(int(Sfx::Land), step.pos, thud);
    PlayParams clank = thud;
    clank.gain = 0.8f;
    clank.pitch = 0.55f;
    mixer_.play(int(Sfx::ShieldBash), step.pos + Vec3{0, 1.0f, 0}, clank);
}

}  // namespace game
