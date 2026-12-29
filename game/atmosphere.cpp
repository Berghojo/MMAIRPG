#include <algorithm>
#include <cmath>

#include "game/game.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float DAMP_NIGHT = 0.07f;
constexpr float RAIN_SUN_LOSS = 0.72f, FOG_SUN_LOSS = 0.45f;
constexpr Vec3 RAIN_LIGHT{0.86f, 0.93f, 1.03f}, FOG_LIGHT{0.95f, 0.98f, 1.02f};

constexpr float DUST_METRES = 42.0f, DUST_SPEED = 1.6f, DUST_PER_SECOND = 2.6f;
constexpr size_t MOST_SPARKS = 900;
constexpr float RUMBLE_METRES = 48.0f, RUMBLE_FULL_TREAD = 18.0f, RUMBLE_SHAKE = 0.30f;
constexpr int FEWEST_RUMBLING = 8;

constexpr size_t MOST_SCORCHES = 20;
constexpr float SAME_BLOW_SECONDS = 3.0f;
constexpr float SCORCH_SECONDS = 28.0f, SCORCH_FADE = 6.0f, SCORCH_LARGEST = 5.0f;

constexpr float CHIMNEY_METRES = 170.0f;
constexpr int PUFFS = 8, MOST_CHIMNEYS = 44;
constexpr float SMOKING_SHARE = 0.78f;
constexpr float PUFF_SECONDS = 7.5f;
constexpr float CHIMNEY_TOP_SHARE = 0.85f;
constexpr Vec3 STEAM_WORKS_STACKS[] = {{-25.0f, 96.0f, -14.0f}, {-9.0f, 84.0f, -16.0f}, {9.0f, 90.0f, -16.0f}, {25.0f, 74.0f, -14.0f}};
constexpr int STACK_PUFFS = 14;
constexpr float STACK_PUFF_SECONDS = 26.0f, STACK_RISE = 34.0f, STACK_DRIFT = 46.0f, STACK_PUFF_START = 2.2f, STACK_PUFF_GROWTH = 11.0f;
constexpr float STACK_METRES = 1300.0f, STACK_THICKNESS = 0.55f;

constexpr float WINDOW_METRES = 85.0f, WINDOW_REFRESH_METRES = 6.0f;
constexpr float WINDOW_WALL_LEAST = 5.0f, WINDOW_WALL_EACH = 9.0f;
constexpr float WINDOW_OUT = 2.6f, WINDOW_HEIGHT = 3.0f, WINDOW_REACH = 13.0f, WINDOW_LIT_SHARE = 0.72f;
constexpr size_t MOST_WINDOW_LIGHTS = 64;
constexpr Vec3 WINDOW_COLOUR{24.0f, 13.2f, 5.2f};

constexpr int SPORES = 110;
constexpr float SPORE_BOX = 22.0f;

constexpr const char* BIRD_MODEL = "models/env/kit/any/prop_pigeon.glb";
constexpr const char* WING_MODEL = "models/env/kit/any/prop_pigeon_wing.glb";
constexpr size_t MOST_FLOCKS = 5;
constexpr float FLOCK_NEAREST = 15.0f, FLOCK_FARTHEST = 34.0f, FLOCK_FORGOTTEN = 70.0f;
constexpr float SCARED_BY_HERO = 6.5f, SCARED_BY_ENEMY = 10.0f;
constexpr float FLIGHT_SECONDS = 7.0f, FLOCK_SEARCH_SECONDS = 1.5f;
constexpr int CIRCLING_BIRDS = 14;

constexpr const char* AIRSHIP_MODEL = "models/env/kit/any/prop_airship.glb";
constexpr int CRUISING_AIRSHIPS = 3;
constexpr float AIRSHIP_SPEED = 5.5f, AIRSHIP_HEIGHT = 92.0f, AIRSHIP_TIER = 22.0f, AIRSHIP_NEAREST_ROUND = 150.0f, AIRSHIP_WIDER = 85.0f, AIRSHIP_SCALE = 1.1f, SEEN_FROM_AFAR = 3.0f;

constexpr float FOUNTAIN_METRES = 60.0f;
constexpr int FOUNTAIN_SPOUTS = 4, SPOUT_DROPS = 14, CURTAIN_DROPS = 64, CROWN_DROPS = 14, MIST_PUFFS = 6;
constexpr float SPOUT_REACH = 1.24f, SPOUT_TOP = 1.46f, BASIN_LEVEL = 0.76f, BOWL_EDGE = 1.70f, BOWL_LEVEL = 2.64f, CROWN_LEVEL = 4.05f;
constexpr float WATER_GRAVITY = 9.81f;
constexpr Vec3 WATER_LIGHT{0.80f, 0.92f, 1.0f};

float unitHash(uint32_t seed, int a, int b) { return float(hashToFloat(hash2(seed, a, b))); }

Vec3 towards(const Vec3& from, const Vec3& to, float share) { return from + (to - from) * share; }

Mat4 turned(Vec3 axis, float angle) { return Mat4::rotate(Quat::axisAngle(axis, angle)); }

}  // namespace

void Game::advanceWeather(float dt) {
    weatherSeconds_ += double(dt);
    if (sim_->run().active) {
        weather_ = {};
        return;
    }
    weather_ = opts_.weather ? steadyWeather(map_.id, *opts_.weather) : weatherAt(map_.id, weatherSeconds_);
}

void Game::applyWeather() {
    const float night = smoothstep(0.22f, -0.1f, env_.sunDir.y);
    const bool sheltered = activeIndoorBuilding_ >= 0;
    env_.wetness = opts_.lightsDemo > 0 ? 0.85f : std::max(weather_.wet, DAMP_NIGHT * night);
    env_.rain = sheltered ? 0.0f : weather_.rain;
    env_.fogDensity *= 1.0f + 1.2f * weather_.rain + 5.0f * weather_.fog;
    env_.haze += 0.010f * weather_.rain + 0.022f * weather_.fog;
    env_.overcast = std::max(weather_.rain, 0.6f * weather_.fog);
    env_.sunlight = 1.0f - RAIN_SUN_LOSS * weather_.rain - FOG_SUN_LOSS * weather_.fog;
    env_.wallTint = wallTintOf(map_.id);
    env_.lightTint = env_.lightTint * districtLight(map_.id, env_.sunDir.y) * towards({1, 1, 1}, RAIN_LIGHT, weather_.rain) * towards({1, 1, 1}, FOG_LIGHT, weather_.fog);
}

void Game::noteScorch(Vec3 at, float radius) {
    const bool fresh = std::none_of(scorches_.begin(), scorches_.end(), [&](const Scorch& s) { return s.age < SAME_BLOW_SECONDS && length(s.at - at) < 0.6f; });
    if (!fresh) return;
    if (scorches_.size() >= MOST_SCORCHES) scorches_.erase(scorches_.begin());
    scorches_.push_back({at, std::min(radius, SCORCH_LARGEST), 0});
}

void Game::addScorches(float dt) {
    for (const Telegraph& t : sim_->telegraphs()) {
        if (t.heal || t.arrival || t.arming > 0 || t.from == Faction::Player || t.progress() < 0.93f) continue;
        const bool cone = t.shape == Telegraph::Cone || t.shape == Telegraph::Lane;
        const Vec2 centre = cone ? t.center + Vec2{std::sin(t.yaw), std::cos(t.yaw)} * (t.radius * 0.55f) : t.center;
        const Actor* owner = sim_->find(t.owner);
        const float level = owner && owner->colossal == NOT_COLOSSAL ? owner->anim.pos.y : sim_->player().anim.pos.y;
        noteScorch({centre.x, sim_->ground().height(centre.x, centre.y, level), centre.y}, t.radius * (cone ? 0.5f : 0.9f));
    }
    for (Scorch& s : scorches_) {
        s.age += dt;
        GroundMarker m;
        m.center = s.at;
        m.radius = s.radius;
        m.pattern = GroundMarker::Scorch;
        m.color = Vec3{2.6f, 0.62f, 0.10f} * std::exp(-s.age * 0.9f);
        m.progress = std::min(1.0f, s.age * 12.0f) * std::clamp((SCORCH_SECONDS - s.age) / SCORCH_FADE, 0.0f, 1.0f);
        renderer_->markers.push_back(m);
    }
    std::erase_if(scorches_, [](const Scorch& s) { return s.age >= SCORCH_SECONDS; });
}

void Game::kickUpDust(const Actor& a, float dt) {
    if (a.anim.airborne || length(a.anim.velocity) < DUST_SPEED || sparks_.size() > MOST_SPARKS || fx_.range(0, 1) > DUST_PER_SECOND * dt) return;
    const bool splash = weather_.wet > 0.4f;
    const Vec3 at = a.anim.pos + Vec3{float(fx_.range(-0.3, 0.3)), 0.12f, float(fx_.range(-0.3, 0.3))};
    const Vec3 drift{-a.anim.velocity.x * 0.12f, float(fx_.range(0.3, 0.8)), -a.anim.velocity.y * 0.12f};
    if (splash) sparks_.push_back({at, drift * 2.2f, 0.35f, 0, 0.06f, {0.40f, 0.44f, 0.50f}, false, 7.0f});
    else sparks_.push_back({at, drift, float(fx_.range(0.9, 1.7)), 0, float(fx_.range(0.22, 0.42)), {0.36f, 0.31f, 0.25f}, false, 0.1f});
}

void Game::stirGround(float dt) {
    float tread = 0;
    int running = 0;
    for (const Actor& a : sim_->actors()) {
        if (a.faction != Faction::Hostile || !a.alive() || a.colossal != NOT_COLOSSAL) continue;
        const float distance = length(a.anim.pos - camera_.eye);
        if (distance < DUST_METRES) kickUpDust(a, dt);
        if (distance < RUMBLE_METRES && length(a.anim.velocity) > DUST_SPEED && !a.anim.airborne) ++running, tread += 1.0f - distance / RUMBLE_METRES;
    }
    if (running >= FEWEST_RUMBLING) shake_ = std::max(shake_, RUMBLE_SHAKE * std::min(1.0f, tread / RUMBLE_FULL_TREAD));
}

void Game::collectChimneys() {
    if (chimneysKnown_ == map_.id) return;
    chimneysKnown_ = map_.id;
    chimneys_.clear();
    stacks_.clear();
    fountains_.clear();
    if (!authoredMap_.loaded) return;
    for (const AuthoredProp& p : authoredMap_.scene.props) {
        if (p.visible && p.glb.ends_with("/prop_steam_works.glb"))
            for (const Vec3& mouth : STEAM_WORKS_STACKS) stacks_.push_back(p.pos + Quat::axisAngle({0, 1, 0}, p.rotEuler.y).rotate(mouth));
        if (p.visible && p.glb.ends_with("/prop_fountain.glb")) fountains_.push_back({p.pos, p.rotEuler.y});
        if (!p.visible || p.lod == LOD_SHELL || p.lod == LOD_INTERIOR || p.glb.find("/chimney.glb") == std::string::npos) continue;
        const UploadedGlb* model = pbrBank_.find(p.glb);
        if (!model || model->parts.empty()) continue;
        float top = 0;
        for (const UploadedSubmesh& part : model->parts) top = std::max(top, part.mesh.center.y + part.mesh.radius * CHIMNEY_TOP_SHARE);
        chimneys_.push_back(p.pos + Vec3{0, top * p.scale.y, 0});
    }
}

bool Game::houseLost(Vec3 at) const {
    return std::any_of(renderer_->ruins.begin(), renderer_->ruins.end(), [&](const RuinCut& r) {
        const Vec2 off = Vec2{at.x, at.z} - r.at;
        const float s = std::sin(r.yaw), c = std::cos(r.yaw);
        return std::abs(off.x * c - off.y * s) < r.half.x + 0.5f && std::abs(off.x * s + off.y * c) < r.half.y + 0.5f && r.level < at.y;
    });
}

void Game::addChimneySmoke() {
    collectChimneys();
    const float time = float(window_.time());
    const float day = std::clamp(env_.sunDir.y * 3.0f + 0.25f, 0.10f, 1.0f) * env_.sunlight;
    int smoking = 0;
    for (size_t c = 0; c < chimneys_.size() && smoking < MOST_CHIMNEYS; ++c) {
        const Vec3 mouth = chimneys_[c];
        const float distance = length(mouth - camera_.eye);
        if (unitHash(91, int(c), 1) > SMOKING_SHARE || distance > CHIMNEY_METRES || !camera_.frustum.sphereVisible(mouth + Vec3{0, 4, 0}, 8.0f) || houseLost(mouth)) continue;
        ++smoking;
        const float fade = 1.0f - smoothstep(CHIMNEY_METRES * 0.7f, CHIMNEY_METRES, distance);
        for (int i = 0; i < PUFFS; ++i) {
            const float t = std::fmod(time / PUFF_SECONDS + float(i) / float(PUFFS) + unitHash(92, int(c), 2), 1.0f);
            const float curl = std::sin(time * 0.7f + float(i) * 1.9f + float(c)) * 0.35f * t;
            const Vec3 at = mouth + Vec3{env_.windDir.x * t * t * 5.5f + curl, 0.3f + t * 6.5f, env_.windDir.y * t * t * 5.5f - curl};
            const float grey = 0.30f + 0.30f * t;
            ambientParticles_.push_back({at, 0.35f + 1.5f * t, Vec3{1.0f, 0.97f, 0.94f} * (grey * day), 0.42f * fade * std::min(1.0f, t * 8.0f) * (1.0f - t), false});
        }
    }
}

void Game::addStackSmoke() {
    const float time = float(window_.time());
    const float day = std::clamp(env_.sunDir.y * 3.0f + 0.25f, 0.10f, 1.0f) * env_.sunlight;
    for (size_t s = 0; s < stacks_.size(); ++s) {
        const float distance = length(stacks_[s] - camera_.eye);
        const float reach = STACK_RISE + STACK_DRIFT;
        if (distance > STACK_METRES || !camera_.frustum.sphereVisible(stacks_[s], reach)) continue;
        const float fade = 1.0f - smoothstep(STACK_METRES * 0.7f, STACK_METRES, distance);
        for (int i = 0; i < STACK_PUFFS; ++i) {
            const float t = std::fmod(time / STACK_PUFF_SECONDS + (float(i) + unitHash(93, int(s), i) * 0.6f) / float(STACK_PUFFS), 1.0f);
            const float curl = std::sin(float(i) * 2.3f + float(s) * 1.7f) * 3.0f * t;
            const Vec3 at = stacks_[s] + Vec3{env_.windDir.x * t * STACK_DRIFT + curl, 1.0f + std::sqrt(t) * STACK_RISE, env_.windDir.y * t * STACK_DRIFT - curl};
            const float grey = 0.34f + 0.30f * t;
            ambientParticles_.push_back({at, STACK_PUFF_START + STACK_PUFF_GROWTH * t, Vec3{1.0f, 0.95f, 0.90f} * (grey * day),
                                         STACK_THICKNESS * fade * std::min(1.0f, t * 12.0f) * (1.0f - t), false});
        }
    }
}

void Game::collectWindowGlows() {
    const Vec2 here{sim_->player().anim.pos.x, sim_->player().anim.pos.z};
    if (windowGlowsMap_ == map_.id && length(here - windowGlowsAround_) < WINDOW_REFRESH_METRES) return;
    windowGlowsMap_ = map_.id;
    windowGlowsAround_ = here;
    windowGlows_.clear();
    const float reach = WINDOW_METRES + WINDOW_REFRESH_METRES;
    std::vector<const AuthoredBuilding*> nearby;
    for (const AuthoredBuilding& b : authoredMap_.scene.buildings)
        if (b.outline.size() > 2 && std::any_of(b.outline.begin(), b.outline.end(), [&](Vec2 corner) { return length(corner - here) < reach + 40.0f; })) nearby.push_back(&b);
    for (const AuthoredBuilding* b : nearby) {
        for (size_t i = 0; i < b->outline.size(); ++i) {
            const Vec2 from = b->outline[i], to = b->outline[(i + 1) % b->outline.size()];
            const float wall = length(to - from);
            if (wall < WINDOW_WALL_LEAST) continue;
            const Vec2 along = (to - from) * (1.0f / wall);
            Vec2 out{along.y, -along.x};
            const Vec2 middle = (from + to) * 0.5f;
            if (b->containsXZ(middle.x + out.x * 0.3f, middle.y + out.y * 0.3f)) out = out * -1.0f;
            const int lights = std::max(1, int(wall / WINDOW_WALL_EACH));
            for (int k = 0; k < lights; ++k) {
                const Vec2 at = from + along * (wall * (float(k) + 0.5f) / float(lights)) + out * WINDOW_OUT;
                if (length(at - here) > reach || unitHash(57, int(at.x * 4.0f), int(at.y * 4.0f)) > WINDOW_LIT_SHARE) continue;
                if (std::any_of(nearby.begin(), nearby.end(), [&](const AuthoredBuilding* other) { return other->containsXZ(at.x, at.y); })) continue;
                windowGlows_.push_back({at.x, b->baseY + WINDOW_HEIGHT, at.y});
            }
        }
    }
    std::sort(windowGlows_.begin(), windowGlows_.end(), [&](const Vec3& a, const Vec3& b) { return length(Vec2{a.x, a.z} - here) < length(Vec2{b.x, b.z} - here); });
    if (windowGlows_.size() > MOST_WINDOW_LIGHTS) windowGlows_.resize(MOST_WINDOW_LIGHTS);
}

void Game::addWindowLight() {
    const float night = smoothstep(0.16f, -0.06f, env_.sunDir.y);
    if (night <= 0 || !authoredMap_.loaded || opts_.studio || map_.id == MapId::Atoxic) return;
    collectWindowGlows();
    const Vec2 here{sim_->player().anim.pos.x, sim_->player().anim.pos.z};
    for (const Vec3& at : windowGlows_) {
        const float near = 1.0f - smoothstep(WINDOW_METRES * 0.7f, WINDOW_METRES, length(Vec2{at.x, at.z} - here));
        if (near > 0 && !houseLost(at)) renderer_->dynamicLights.push_back({at, WINDOW_REACH, WINDOW_COLOUR * (night * near), 0.0f});
    }
}

void Game::addFallingWater(Vec3 from, Vec2 push, float floor, float phase, float size, float light) {
    const float fall = std::sqrt(2.0f * std::max(0.05f, from.y - floor) / WATER_GRAVITY);
    const float t = std::fmod(float(window_.time()) / fall + phase, 1.0f) * fall;
    const Vec3 at = from + Vec3{push.x * t, -0.5f * WATER_GRAVITY * t * t, push.y * t};
    const Vec3 way{push.x, -WATER_GRAVITY * t, push.y};
    ambientParticles_.push_back({at, size, WATER_LIGHT * light, 0.55f, false, way * 0.035f});
}

void Game::addFountains() {
    const float light = std::clamp(env_.sunDir.y * 2.5f + 0.30f, 0.14f, 0.95f) * env_.sunlight;
    const float time = float(window_.time());
    for (const Fountain& fountain : fountains_) {
        if (length(fountain.pos - camera_.eye) > FOUNTAIN_METRES || !camera_.frustum.sphereVisible(fountain.pos + Vec3{0, 2.2f, 0}, 5.0f)) continue;
        const auto around = [&](float angle, float reach, float height) { return fountain.pos + Vec3{std::sin(angle) * reach, height, std::cos(angle) * reach}; };
        for (int s = 0; s < FOUNTAIN_SPOUTS; ++s) {
            const float angle = fountain.yaw + (float(s) + 0.5f) * 2.0f * PI / float(FOUNTAIN_SPOUTS);
            const Vec2 out{std::sin(angle), std::cos(angle)};
            for (int i = 0; i < SPOUT_DROPS; ++i) addFallingWater(around(angle, SPOUT_REACH, SPOUT_TOP), out * 1.5f, fountain.pos.y + BASIN_LEVEL, float(i) / float(SPOUT_DROPS), 0.075f, light);
        }
        for (int i = 0; i < CURTAIN_DROPS; ++i) {
            const float angle = (float(i) + 0.7f * unitHash(61, i, 0)) * 2.0f * PI / float(CURTAIN_DROPS);
            const Vec2 out{std::sin(angle), std::cos(angle)};
            addFallingWater(around(angle, BOWL_EDGE, BOWL_LEVEL), out * (0.35f + 0.25f * unitHash(61, i, 1)), fountain.pos.y + BASIN_LEVEL, unitHash(61, i, 2), 0.060f, light);
        }
        for (int i = 0; i < CROWN_DROPS; ++i) {
            const float angle = float(i) * 2.0f * PI / float(CROWN_DROPS);
            const Vec2 out{std::sin(angle), std::cos(angle)};
            addFallingWater(around(angle, 0.1f, CROWN_LEVEL), out * 1.6f, fountain.pos.y + BOWL_LEVEL, unitHash(62, i, 0), 0.065f, light);
        }
        for (int i = 0; i < MIST_PUFFS; ++i) {
            const float t = std::fmod(time * 0.45f + float(i) / float(MIST_PUFFS), 1.0f);
            const float angle = float(i) * 2.4f;
            ambientParticles_.push_back({around(angle, 2.0f + 0.5f * t, BASIN_LEVEL + 0.1f + 0.35f * t), 0.30f + 0.45f * t, WATER_LIGHT * light, 0.13f * std::sin(PI * t), false});
        }
    }
}

void Game::addAirships() {
    if (map_.id == MapId::DieTiefe || map_.id == MapId::Atoxic || !authoredMap_.loaded) return;
    const float time = float(window_.time());
    for (int i = 0; i < CRUISING_AIRSHIPS; ++i) {
        const float radius = AIRSHIP_NEAREST_ROUND + AIRSHIP_WIDER * float(i);
        const float direction = i % 2 == 0 ? 1.0f : -1.0f;
        const float round = direction * time * AIRSHIP_SPEED / radius + unitHash(88, i, 0) * 2.0f * PI;
        const float bob = std::sin(time * 0.21f + float(i) * 2.0f) * 1.4f;
        const Vec3 at{std::sin(round) * radius, AIRSHIP_HEIGHT + AIRSHIP_TIER * float(i) + bob, std::cos(round) * radius};
        const Mat4 place = Mat4::translate(at) * turned({0, 1, 0}, round + direction * PI / 2) * Mat4::scale({AIRSHIP_SCALE, AIRSHIP_SCALE, AIRSHIP_SCALE});
        if (!spoilsEntrance(at)) submitModel(AIRSHIP_MODEL, place, SEEN_FROM_AFAR);
    }
}

void Game::addSpores() {
    if (weather_.spores <= 0 || activeIndoorBuilding_ >= 0) return;
    const float time = float(window_.time());
    const auto wrapped = [](float value, float centre) { return centre + (value - centre) - SPORE_BOX * std::floor((value - centre) / SPORE_BOX + 0.5f); };
    for (int i = 0; i < SPORES; ++i) {
        const float a = unitHash(71, i, 0), b = unitHash(71, i, 1), c = unitHash(71, i, 2);
        const Vec3 raw{a * SPORE_BOX + time * 0.22f + std::sin(time * 0.5f + c * 9.0f) * 0.6f, b * SPORE_BOX + time * (0.05f + 0.14f * c), c * SPORE_BOX + std::cos(time * 0.4f + a * 9.0f) * 0.7f};
        const Vec3 at{wrapped(raw.x, camera_.eye.x), wrapped(raw.y, camera_.eye.y), wrapped(raw.z, camera_.eye.z)};
        const float away = length(at - camera_.eye);
        const float shown = smoothstep(0.8f, 2.0f, away) * (1.0f - smoothstep(SPORE_BOX * 0.36f, SPORE_BOX * 0.5f, away));
        const float pulse = 0.55f + 0.45f * std::sin(time * 1.3f + a * 20.0f);
        ambientParticles_.push_back({at, 0.022f + 0.030f * b, Vec3{0.25f + 0.5f * c, 1.5f, 1.05f - 0.5f * c} * (pulse * shown * weather_.spores), 1.0f, true});
    }
}

bool Game::birdsWouldLandAt(Vec2 at, float level) const {
    constexpr float STEP = 2.4f, EVEN = 0.12f;
    const float ground = sim_->floorAt(at);
    if (std::abs(ground - level) > 1.2f) return false;
    for (const Vec2 off : {Vec2{STEP, 0}, Vec2{-STEP, 0}, Vec2{0, STEP}, Vec2{0, -STEP}})
        if (std::abs(sim_->floorAt(at + off) - ground) > EVEN) return false;
    return !map_.water.covers(at, ground);
}

void Game::settleFlock(float dt) {
    flockSearch_ -= dt;
    if (flockSearch_ > 0 || flocks_.size() >= MOST_FLOCKS || weather_.rain > 0.2f || env_.sunDir.y < -0.02f) return;
    flockSearch_ = FLOCK_SEARCH_SECONDS;
    const Vec3 hero = sim_->player().anim.pos;
    const float angle = float(fx_.range(0, 2 * PI)), away = float(fx_.range(FLOCK_NEAREST, FLOCK_FARTHEST));
    const Vec2 at{hero.x + std::sin(angle) * away, hero.z + std::cos(angle) * away};
    const bool seen = flocksSettled_ && camera_.frustum.sphereVisible({at.x, hero.y, at.y}, 3.0f);
    if (seen || !birdsWouldLandAt(at, hero.y)) return;
    flocks_.push_back({at, sim_->floorAt(at), {}, -1.0f, uint32_t(fx_.range(1, 1e6)), 6 + int(fx_.range(0, 6))});
}

void Game::scareFlock(BirdFlock& flock) const {
    const Vec3 centre{flock.at.x, flock.ground, flock.at.y};
    auto flee = [&](Vec3 from) {
        const Vec2 off{centre.x - from.x, centre.z - from.z};
        flock.away = length(off) > 0.1f ? off * (1.0f / length(off)) : Vec2{0, 1};
        flock.flight = 0;
    };
    const Vec3 hero = sim_->player().anim.pos;
    if (length(hero - centre) < SCARED_BY_HERO) return flee(hero);
    for (const Actor& a : sim_->actors())
        if (a.alive() && a.faction == Faction::Hostile && length(a.anim.pos - centre) < SCARED_BY_ENEMY) return flee(a.anim.pos);
}

void Game::addBird(Vec3 at, float yaw, float pitch, float wing, float size) {
    const Mat4 body = Mat4::translate(at) * turned({0, 1, 0}, yaw) * turned({1, 0, 0}, pitch) * Mat4::scale({size, size, size});
    submitModel(BIRD_MODEL, body, size);
    const bool folded = wing < -2.0f;
    for (const float side : {0.0f, PI}) {
        const float mirror = side > 0 ? -1.0f : 1.0f;
        const Mat4 hinge = Mat4::translate({mirror * 0.05f, 0.155f, 0.0f});
        const Mat4 swing = folded ? turned({0, 1, 0}, mirror * 1.35f) * turned({1, 0, 0}, 0.1f) : turned({0, 0, 1}, mirror * wing);
        submitModel(WING_MODEL, body * hinge * swing * turned({0, 0, 1}, side), size);
    }
}

void Game::addFlock(const BirdFlock& flock) {
    const float time = float(window_.time());
    for (int i = 0; i < flock.birds; ++i) {
        const float a = unitHash(flock.seed, i, 0), b = unitHash(flock.seed, i, 1), c = unitHash(flock.seed, i, 2);
        const float turn = a * 2 * PI, reach = 0.5f + 1.9f * std::sqrt(b);
        const Vec3 rest{flock.at.x + std::sin(turn) * reach, flock.ground, flock.at.y + std::cos(turn) * reach};
        const float t = flock.flight - 0.25f * c;
        if (t < 0) {
            const float peck = std::max(0.0f, std::sin(time * (3.0f + 2.0f * c) + a * 30.0f)) * (std::sin(time * 0.6f + b * 20.0f) > 0 ? 0.75f : 0.0f);
            addBird(rest, c * 2 * PI + std::sin(time * 0.3f + a * 9.0f), peck, -9.0f, 1.0f);
            continue;
        }
        const float heading = std::atan2(flock.away.x, flock.away.y) + (a - 0.5f) * 1.3f;
        const float gone = t * (3.0f + 2.2f * c) + t * t * 0.35f;
        const Vec3 at = rest + Vec3{std::sin(heading) * gone, t * (2.4f + 1.6f * b), std::cos(heading) * gone};
        addBird(at, heading, -0.35f, 0.15f + 0.85f * std::sin(time * 27.0f + a * 12.0f), 1.0f);
    }
}

void Game::addCirclingBirds() {
    if (map_.id == MapId::Atoxic || map_.id == MapId::DieTiefe || env_.sunDir.y < 0 || weather_.rain > 0.5f) return;
    const float time = float(window_.time());
    const Vec3 hero = sim_->player().anim.pos;
    for (int i = 0; i < CIRCLING_BIRDS; ++i) {
        const float a = unitHash(83, i, 0), b = unitHash(83, i, 1);
        const float round = time * (0.13f + 0.06f * b) + a * 2 * PI, radius = 26.0f + 34.0f * b;
        const Vec3 at{hero.x + std::sin(round) * radius, hero.y + 34.0f + 13.0f * a + std::sin(time * 0.4f + a * 7.0f) * 1.5f, hero.z + std::cos(round) * radius};
        const float gliding = std::sin(time * 0.5f + b * 20.0f) > 0.1f ? 0.1f : 0.8f;
        addBird(at, round + PI / 2, 0.0f, 0.12f + gliding * 0.6f * std::sin(time * 8.0f + a * 9.0f), 2.3f);
    }
}

void Game::addBirds(float dt) {
    if (sim_->run().active || activeIndoorBuilding_ >= 0) return;
    settleFlock(dt);
    flocksSettled_ = true;
    const Vec3 hero = sim_->player().anim.pos;
    for (BirdFlock& flock : flocks_) {
        if (flock.flight < 0) scareFlock(flock);
        else flock.flight += dt;
        addFlock(flock);
    }
    std::erase_if(flocks_, [&](const BirdFlock& f) { return f.flight > FLIGHT_SECONDS || length(Vec2{f.at.x - hero.x, f.at.y - hero.z}) > FLOCK_FORGOTTEN; });
    addCirclingBirds();
}

void Game::addTownLife(float dt) {
    if (arena_ || proving_ || opts_.studio) return;
    stirGround(dt);
    addBirds(dt);
    if (sim_->run().active) return;
    addChimneySmoke();
    addStackSmoke();
    addFountains();
    addAirships();
    addWindowLight();
    addSpores();
}

void Game::throwBody(const Actor& a, Vec3 blow, float damage) {
    constexpr float LARGEST_THROWN = 1.5f, STEP = 0.35f, STEP_HEIGHT = 0.45f;
    if (a.faction != Faction::Hostile || a.colossal != NOT_COLOSSAL || a.anim.scale > LARGEST_THROWN || a.enemy.lift > 0) return;
    const Vec2 way{blow.x, blow.z};
    if (length(way) < 1e-3f) return;
    const Vec2 direction = way * (1.0f / length(way));
    const float wanted = std::clamp(0.9f + damage / 38.0f, 0.9f, 2.6f) / std::max(a.anim.scale, 0.6f);
    float level = a.anim.pos.y, free = 0;
    while (free < wanted) {
        const Vec2 next = Vec2{a.anim.pos.x, a.anim.pos.z} + direction * (free + STEP);
        const float floor = sim_->ground().height(next.x, next.y, level + 0.5f);
        if (std::abs(floor - level) > STEP_HEIGHT) break;
        level = floor, free += STEP;
    }
    ActorFx& fx = actorFx_[a.id];
    fx.throwWay = direction, fx.throwMetres = std::min(free, wanted);
}

Vec3 Game::thrownOffset(const Actor& a, const ActorFx& fx) const {
    constexpr float THROW_SECONDS = 0.55f, HOP_SHARE = 0.22f;
    if (a.fx.tossTime > 0 && a.fx.tossSpan > 0) {
        const float left = a.fx.tossTime / a.fx.tossSpan;
        return {0, 4 * a.fx.tossHeight * left * (1.0f - left), 0};
    }
    if (a.alive() || fx.throwMetres <= 0) return {};
    const float t = std::clamp(a.deadTime / THROW_SECONDS, 0.0f, 1.0f);
    const float gone = fx.throwMetres * (1.0f - (1.0f - t) * (1.0f - t));
    return {fx.throwWay.x * gone, std::sin(PI * t) * HOP_SHARE * fx.throwMetres, fx.throwWay.y * gone};
}

HitMatter Game::matterOf(const Actor& a) const {
    if (a.fx.shieldTime > 0) return HitMatter::Shield;
    if (a.anim.species == Species::Automaton) return HitMatter::Metal;
    if (!a.enemy.active()) return HitMatter::Flesh;
    const EnemyDef& def = enemyCatalog().enemies[size_t(a.enemy.def)];
    if (def.barrier.active() && a.enemy.barrier > 0) return HitMatter::Shield;
    return def.species == Species::Automaton || def.armour.front > 0 || def.defense >= 20 ? HitMatter::Metal : HitMatter::Flesh;
}

void Game::splashOf(HitMatter matter, Vec3 at, Vec3 blow, bool kill) {
    const int pieces = kill ? 16 : 7;
    for (int i = 0; i < pieces; ++i) {
        const Vec3 dir = normalize(blow * 1.1f + Vec3{float(fx_.range(-0.7, 0.7)), float(fx_.range(-0.1, 0.9)), float(fx_.range(-0.7, 0.7))});
        const float speed = float(fx_.range(2.5, 7.5)), life = float(fx_.range(0.25, 0.6));
        if (matter == HitMatter::Metal) sparks_.push_back({at, dir * speed, life, 0, float(fx_.range(0.022, 0.045)), {1.0f, 0.80f, 0.42f}, true, 11.0f});
        else if (matter == HitMatter::Shield) sparks_.push_back({at, dir * (speed * 0.7f), life, 0, float(fx_.range(0.04, 0.08)), {0.32f, 0.72f, 1.0f}, true, 2.0f});
        else sparks_.push_back({at, dir * (speed * 0.7f), life, 0, float(fx_.range(0.03, 0.065)), {0.30f, 0.035f, 0.025f}, false, 9.8f});
    }
}

}  // namespace game
