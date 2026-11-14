#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "engine/core/math.hpp"
#include "game/characters.hpp"
#include "game/content/art.hpp"
#include "game/content/models.hpp"
#include "game/content/worldgen.hpp"

namespace game {
using namespace mm;

namespace {
constexpr double DAY_LENGTH = 300;  // seconds per full day
constexpr double MOVE_TIME = 0.15;
constexpr float PI = 3.14159265f;

std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}

uint32_t withAlpha(uint32_t packed, double a) { return (packed & 0x00ffffffu) | (uint32_t(clamp(a, 0.0, 1.0) * 255) << 24); }

/** Shortest-path angle interpolation. */
float dampAngle(float a, float b, float lambda, double dt) {
    float d = std::fmod(b - a + 3 * PI, 2 * PI) - PI;
    return a + d * float(1 - std::exp(-lambda * dt));
}

Vec3 mix3(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
}  // namespace

Game::Game(Window& window, GameOptions opts)
    : window_(window), opts_(std::move(opts)), atlas_(buildAtlas(opts_.seed)), server_(opts_.seed), conn_(server_.connect()) {
    T = registerTiles(registry_);
    world_ = std::make_unique<World>(registry_, std::make_unique<OverworldGenerator>(opts_.seed, T));
    mesher_ = std::make_unique<ChunkMesher>(*world_, atlas_);
    registerWorldModels(*mesher_);
    renderer_ = std::make_unique<Renderer3D>(*world_, atlas_, *mesher_);
    renderer_->fov = &fov_;
    uiAtlas_ = std::make_unique<Texture>(atlas_.size(), atlas_.size(), TexFormat::RGBA8, TexFilter::Nearest, atlas_.pixels().data());
    batch_ = std::make_unique<SpriteBatch>(renderer_->quad());
    for (const TileDef& d : registry_.defs()) mapColors_[d.id] = hexToPacked(d.mapColor);
    for (int i = 0; i < ADVENTURER_VARIANTS; ++i) adventurers_[size_t(i)] = adventurerPalette(opts_.seed, i);
    dayOffset_ = DAY_LENGTH * 0.42;
    camera_.distance = distanceTarget_;

    player_.name = opts_.name;
    conn_.send(msg::Hello{opts_.name});
    for (int i = 0; i < 40 && playerId_ < 0; ++i) {
        server_.update(0.02);
        processMessages();
    }
    hud_.addLog(fmt("Willkommen in der Welt #%u!", opts_.seed), packColor(255, 217, 138));
}

// ------------------------------------------------------------------ network

void Game::processMessages() {
    for (ServerMessage& m : conn_.poll()) onMessage(m);
}

void Game::onMessage(ServerMessage& m) {
    std::visit(overloaded{
                   [&](msg::Welcome& w) {
                       playerId_ = w.playerId;
                       for (const TileDiff& t : w.tiles) world_->setTile(t.x, t.y, t.tile);
                       teleport(w.spawnX, w.spawnY);
                   },
                   [&](msg::SnapshotMsg& s) {
                       for (const EntityState& e : s.snapshot.entities)
                           if (e.id == playerId_) {
                               player_.hp = e.hp;
                               player_.maxHp = e.maxHp;
                           }
                       interp_.push(std::move(s.snapshot), clock_);
                   },
                   [&](msg::Tiles& t) {
                       for (const TileDiff& d : t.tiles) world_->setTile(d.x, d.y, d.tile);
                       recomputeFov();
                   },
                   [&](msg::Hit& h) {
                       const bool mine = h.targetId == playerId_;
                       double x, y, z;
                       std::string name = "Monster";
                       if (mine) {
                           playerPos(x, y, z);
                       } else if (auto it = remote_.find(h.targetId); it != remote_.end()) {
                           x = it->second.x + 0.5;
                           z = it->second.y + 0.5;
                           y = views_[h.targetId].y;
                           name = it->second.name;
                       } else {
                           return;
                       }
                       flash_[h.targetId] = 0.2;
                       texts_.push_back({x, y + 1.9, z, fmt("-%d", h.amount), mine ? 0xff5050u : 0xffe080u});
                       if (mine) burst(x, y + 1, z, 220, 40, 40, 10);
                       else burst(x, y + 0.6, z, 255, 220, 120, h.killed ? 30 : 10);
                       if (h.killed && !mine) hud_.addLog(name + " besiegt!", packColor(255, 217, 138));
                   },
                   [&](msg::Chat& c) {
                       hud_.addLog(c.name + ": " + c.text);
                       bubbles_[c.fromId] = {c.text, 0};
                   },
                   [&](msg::Respawn& r) {
                       hud_.addLog("Du wurdest besiegt und bist am Startpunkt erwacht.", packColor(255, 128, 128));
                       teleport(r.x, r.y);
                   },
               },
               m);
}

void Game::teleport(int x, int z) {
    player_.x = player_.fromX = x;
    player_.z = player_.fromZ = z;
    player_.t = 1;
    double px, py, pz;
    playerPos(px, py, pz);
    camera_.tx = px;
    camera_.ty = py;
    camera_.tz = pz;
    recomputeFov();
}

void Game::setTimeOfDay(double t) { dayOffset_ = t * DAY_LENGTH - clock_; }

void Game::setCamera(float yawDegrees, float distance) {
    yawTarget_ = camera_.yaw = yawDegrees * PI / 180;
    distanceTarget_ = camera_.distance = distance;
}

void Game::recomputeFov() {
    fov_.compute(
        player_.x, player_.z, [this](int x, int z) { return world_->isOpaque(x, z); },
        [this](int x, int z) { world_->markExplored(x, z); });
}

void Game::playerPos(double& x, double& y, double& z) const {
    const double k = std::min(1.0, player_.t / MOVE_TIME);
    x = lerp(player_.fromX, player_.x, k) + 0.5;
    z = lerp(player_.fromZ, player_.z, k) + 0.5;
    const double h0 = mesher_->standHeight(player_.fromX, player_.fromZ), h1 = mesher_->standHeight(player_.x, player_.z);
    y = lerp(h0, h1, k) + std::sin(k * PI) * (player_.t < MOVE_TIME ? 0.12 : 0);
}

// ------------------------------------------------------------------ update

void Game::update(double dt) {
    Input& in = window_.input();
    clock_ += dt;
    dayOffset_ += dt * (timeScale_ - 1);
    server_.update(dt);
    processMessages();
    interp_.sample(clock_, remote_);
    remote_.erase(playerId_);

    updateChat();
    if (!hud_.chatActive) {
        if (in.wasPressed(GLFW_KEY_L)) renderer_->settings.shadows = !renderer_->settings.shadows;
        if (in.wasPressed(GLFW_KEY_B)) renderer_->settings.bloom = !renderer_->settings.bloom;
        if (in.wasPressed(GLFW_KEY_F)) {
            renderer_->settings.fogOfWar = !renderer_->settings.fogOfWar;
            renderer_->invalidateTileInfo();
        }
        if (in.wasPressed(GLFW_KEY_N)) timeScale_ = timeScale_ == 1 ? 30 : 1;
        if (in.wasPressed(GLFW_KEY_H)) hud_.showStats = !hud_.showStats;
        if (in.wasPressed(GLFW_KEY_F1)) hud_.visible = !hud_.visible;
        if (in.wasPressed(GLFW_KEY_Q)) yawTarget_ -= PI / 2;
        if (in.wasPressed(GLFW_KEY_E)) yawTarget_ += PI / 2;
        if (in.anyPressed(GLFW_KEY_EQUAL, GLFW_KEY_KP_ADD)) distanceTarget_ -= 3;
        if (in.anyPressed(GLFW_KEY_MINUS, GLFW_KEY_KP_SUBTRACT)) distanceTarget_ += 3;
        if (const double w = in.consumeWheel(); w != 0) distanceTarget_ -= float(w) * 2;
        distanceTarget_ = clamp(distanceTarget_, 6.f, 34.f);
        if (in.wasPressed(GLFW_KEY_ESCAPE)) window_.close();
        updatePlayer(dt);
    }

    for (auto it = flash_.begin(); it != flash_.end();) it = (it->second -= dt) <= 0 ? flash_.erase(it) : std::next(it);
    for (auto it = bubbles_.begin(); it != bubbles_.end();) it = (it->second.age += dt) > 5 ? bubbles_.erase(it) : std::next(it);
    for (auto& t : texts_) {
        t.age += dt;
        t.y += dt * 0.9;
    }
    std::erase_if(texts_, [](const FloatingText& t) { return t.age > 1.1; });
    particles_.update(float(dt));
    updateRemoteViews(dt);

    // camera follows the player smoothly
    double px, py, pz;
    playerPos(px, py, pz);
    camera_.tx = damp(camera_.tx, px, 10, dt);
    camera_.ty = damp(camera_.ty, py + 0.8, 6, dt);
    camera_.tz = damp(camera_.tz, pz, 10, dt);
    camera_.yaw = float(damp(camera_.yaw, yawTarget_, 9, dt));
    camera_.distance = float(damp(camera_.distance, distanceTarget_, 8, dt));
    // closer = flatter view; steeper when terrain would hide the player (canyons, cliffs)
    const float basePitch = 0.62f + (camera_.distance - 6) / 28 * 0.42f;
    float pitch = basePitch;
    while (pitch < 1.45f && cameraOccluded(pitch)) pitch += 0.06f;
    camera_.pitch = float(damp(camera_.pitch, std::min(pitch, 1.45f), pitch > camera_.pitch ? 10 : 3, dt));

    if ((unloadTimer_ += dt) > 3) {
        unloadTimer_ = 0;
        world_->unloadFar(chunkOf(player_.x), chunkOf(player_.z), 8);
    }
    in.endFrame();
}

void Game::updateChat() {
    Input& in = window_.input();
    if (!hud_.chatActive) {
        if (in.wasPressed(GLFW_KEY_ENTER)) {
            hud_.chatActive = true;
            hud_.chatInput.clear();
            in.enabled = false;
        }
        in.consumeText();
        return;
    }
    hud_.chatInput += in.consumeText();
    if (in.wasPressed(GLFW_KEY_BACKSPACE) && !hud_.chatInput.empty()) {
        size_t n = hud_.chatInput.size() - 1;  // strip one UTF-8 code point
        while (n > 0 && (uint8_t(hud_.chatInput[n]) & 0xc0) == 0x80) --n;
        hud_.chatInput.resize(n);
    }
    if (hud_.chatInput.size() > 120) hud_.chatInput.resize(120);
    const bool send = in.wasPressed(GLFW_KEY_ENTER);
    if (send || in.wasPressed(GLFW_KEY_ESCAPE)) {
        if (send && !hud_.chatInput.empty()) conn_.send(msg::Say{hud_.chatInput});
        hud_.chatActive = false;
        in.enabled = true;
    }
}

void Game::updateRemoteViews(double dt) {
    for (const auto& [id, e] : remote_) {
        RemoteView& v = views_[id];
        const double h = mesher_->standHeight(int(std::lround(e.x)), int(std::lround(e.y)));
        if (!v.init) {
            v = {h, e.x, e.y, 0, 0, 0, true};
        }
        const double mx = e.x - v.lastX, mz = e.y - v.lastZ;
        const bool moving = std::abs(mx) + std::abs(mz) > 1e-4;
        if (moving) v.facing = std::atan2(float(mx), float(mz));
        v.move = float(damp(v.move, moving ? 1.0 : 0.0, 12, dt));
        v.walkPhase += float(dt) * 11 * v.move;
        v.y = damp(v.y, h, 12, dt);
        v.lastX = e.x;
        v.lastZ = e.y;
    }
    std::erase_if(views_, [&](const auto& kv) { return !remote_.count(kv.first); });
}

bool Game::cameraOccluded(float pitch) {
    const double tx = camera_.tx, ty = camera_.ty, tz = camera_.tz;
    const double cp = std::cos(pitch), d = camera_.distance;
    const double ex = tx + std::sin(camera_.yaw) * cp * d, ey = ty + std::sin(pitch) * d, ez = tz + std::cos(camera_.yaw) * cp * d;
    for (double s = 0.08; s < 0.9; s += 0.04) {
        const double x = lerp(tx, ex, s), y = lerp(ty, ey, s), z = lerp(tz, ez, s);
        if (std::abs(x - tx) < 1.2 && std::abs(z - tz) < 1.2) continue;  // the player's own surroundings
        if (mesher_->columnTop(int(std::floor(x)), int(std::floor(z))) > y - 0.2) return true;
    }
    return false;
}

const InterpolatedEntity* Game::monsterAt(int x, int z) const {
    for (const auto& [id, e] : remote_)
        if (e.kind == EntityKind::Monster && std::lround(e.x) == x && std::lround(e.y) == z) return &e;
    return nullptr;
}

void Game::updatePlayer(double dt) {
    Input& in = window_.input();
    Player& p = player_;
    p.t += dt;
    p.attackCd -= dt;
    p.lunge = std::max(0.0, p.lunge - dt * 4);
    const bool walking = p.t < MOVE_TIME;
    p.move = float(damp(p.move, walking ? 1.0 : 0.0, 14, dt));
    p.walkPhase += float(dt) * 12 * p.move;
    p.facing = dampAngle(p.facing, std::atan2(float(p.dx), float(p.dz)), 16, dt);

    if (p.t >= MOVE_TIME) {
        p.fromX = p.x;
        p.fromZ = p.z;
        // screen-relative input, mapped through the camera yaw (snapped to 90 degrees)
        int sx = 0, sy = 0;
        if (in.anyDown(GLFW_KEY_W, GLFW_KEY_UP)) sy = 1;
        else if (in.anyDown(GLFW_KEY_S, GLFW_KEY_DOWN)) sy = -1;
        else if (in.anyDown(GLFW_KEY_A, GLFW_KEY_LEFT)) sx = -1;
        else if (in.anyDown(GLFW_KEY_D, GLFW_KEY_RIGHT)) sx = 1;
        if (sx || sy) {
            const float snapped = std::round(yawTarget_ / (PI / 2)) * (PI / 2);
            const float fx = -std::sin(snapped), fz = -std::cos(snapped);  // camera forward on the ground
            const int dx = int(std::lround(fx * float(sy) - fz * float(sx)));
            const int dz = int(std::lround(fz * float(sy) + fx * float(sx)));
            p.dx = dx;
            p.dz = dz;
            const int tx = p.x + dx, tz = p.z + dz;
            if (const InterpolatedEntity* target = monsterAt(tx, tz)) {
                if (p.attackCd <= 0) {  // roguelike bump attack
                    p.attackCd = 0.35;
                    p.lunge = 1;
                    conn_.send(msg::Attack{target->id});
                }
            } else if (!world_->isSolid(tx, tz) &&
                       std::abs(mesher_->standHeight(tx, tz) - mesher_->standHeight(p.x, p.z)) <= 1.01f) {
                p.x = tx;
                p.z = tz;
                p.t = 0;
                conn_.send(msg::Move{tx, tz, dx != 0 ? dx : 1});  // client-side prediction
                recomputeFov();
                if (fx_.chance(0.6)) {
                    for (int i = 0; i < 3; ++i) {
                        Particle3DSpec s;
                        s.x = p.fromX + 0.5 + (fx_.next() - 0.5) * 0.3;
                        s.z = p.fromZ + 0.5 + (fx_.next() - 0.5) * 0.3;
                        s.y = mesher_->standHeight(p.fromX, p.fromZ) + 0.05;
                        s.vx = float(fx_.next() - 0.5) * 0.6f;
                        s.vz = float(fx_.next() - 0.5) * 0.6f;
                        s.vy = 0.5f;
                        s.life = 0.5f;
                        s.size = 0.16f;
                        s.grow = 2;
                        s.drag = 2;
                        s.r = 190;
                        s.g = 175;
                        s.b = 150;
                        particles_.emit(s);
                    }
                }
            }
        }
    }
    if (in.wasPressed(GLFW_KEY_SPACE)) dig();
    if (in.wasPressed(GLFW_KEY_T)) placeTorch();
}

void Game::changeTile(int x, int z, uint8_t tile) {
    world_->setTile(x, z, tile);  // predicted; the server echoes the authoritative change
    conn_.send(msg::SetTile{x, z, tile});
    recomputeFov();
}

void Game::dig() {
    const int x = player_.x + player_.dx, z = player_.z + player_.dz;
    const uint8_t t = world_->getTile(x, z);
    uint8_t next;
    if (t == T.ROCK_WALL || t == T.CRYSTAL || t == T.BONES) next = T.ROCK_FLOOR;
    else if (t == T.STONE_WALL || t == T.WALL_TORCH) next = T.STONE_FLOOR;
    else if (t == T.TREE || t == T.PINE || t == T.TALL_GRASS || t == T.FLOWERS) next = T.GRASS;
    else if (t == T.TORCH) next = T.DIRT;
    else return;
    const double top = mesher_->columnTop(x, z);
    changeTile(x, z, next);
    player_.lunge = 1;
    if (t == T.TREE || t == T.PINE) burst(x + 0.5, top + 1.2, z + 0.5, 70, 140, 60, 20);
    else if (t == T.CRYSTAL) burst(x + 0.5, top + 0.5, z + 0.5, 90, 216, 255, 20);
    else burst(x + 0.5, top - 0.5, z + 0.5, 140, 130, 120, 20);
}

void Game::placeTorch() {
    const int x = player_.x + player_.dx, z = player_.z + player_.dz;
    const uint8_t t = world_->getTile(x, z);
    if (registry_.solid[t] || registry_.get(t).liquid) return;
    changeTile(x, z, T.TORCH);
}

void Game::burst(double x, double y, double z, uint8_t r, uint8_t g, uint8_t b, int n) {
    for (int i = 0; i < n; ++i) {
        const double a = fx_.next() * 2 * PI, s = 1 + fx_.next() * 2.5;
        Particle3DSpec p;
        p.x = x;
        p.y = y;
        p.z = z;
        p.vx = float(std::cos(a) * s);
        p.vz = float(std::sin(a) * s);
        p.vy = float(1.5 + fx_.next() * 2.5);
        p.gravity = 9;
        p.drag = 1.5f;
        p.life = float(0.5 + fx_.next() * 0.4);
        p.size = float(0.08 + fx_.next() * 0.08);
        p.r = r;
        p.g = g;
        p.b = b;
        particles_.emit(p);
    }
}

// ------------------------------------------------------------------ render

bool Game::visibleEntity(const InterpolatedEntity& e) const { return fov_.isVisible(int(std::lround(e.x)), int(std::lround(e.y))); }

double Game::timeOfDay() const { return std::fmod(std::fmod((clock_ + dayOffset_) / DAY_LENGTH, 1.0) + 1.0, 1.0); }

Environment Game::environment(double& daylightOut) const {
    const double t = timeOfDay();  // 0 midnight, 0.25 sunrise, 0.5 noon, 0.75 sunset
    const float theta = float((t - 0.25) * 2 * PI);
    const float elev = std::sin(theta);
    const float daylight = float(smoothstep(-0.12, 0.25, elev));
    const float dusk = std::max(0.f, 1 - std::abs(elev) * 4.5f);
    daylightOut = daylight;
    Environment env;
    if (elev > -0.02f) {
        env.sunDir = normalize({std::cos(theta) * 0.75f, std::max(elev, 0.06f), 0.45f});
        const Vec3 low{1.9f, 0.95f, 0.45f}, high{1.95f, 1.85f, 1.65f};
        env.sunColor = mix3(low, high, float(smoothstep(0.0, 0.45, elev))) * float(smoothstep(-0.02, 0.1, elev));
    } else {
        env.isMoon = true;
        env.sunDir = normalize({-std::cos(theta) * 0.75f, std::max(-elev, 0.15f), 0.3f});
        env.sunColor = Vec3{0.15f, 0.2f, 0.34f} * float(smoothstep(0.0, 0.25, -elev));
    }
    env.ambientSky = mix3({0.03f, 0.04f, 0.09f}, {0.3f, 0.36f, 0.5f}, daylight);
    env.ambientGround = mix3({0.01f, 0.012f, 0.02f}, {0.16f, 0.14f, 0.11f}, daylight);
    env.zenith = mix3({0.008f, 0.012f, 0.035f}, {0.16f, 0.36f, 0.82f}, daylight);
    env.horizon = mix3({0.025f, 0.035f, 0.07f}, {0.6f, 0.74f, 0.94f}, daylight) + Vec3{0.75f, 0.32f, 0.08f} * dusk;
    env.stars = 1 - daylight;
    env.fogDensity = 0.012f;
    env.exposure = 0.85f + (1 - daylight) * 0.25f;
    return env;
}

int Game::uiScale() const { return std::max(2, int(std::lround(2 * window_.pixelRatio()))); }

void Game::render(double frameDt) {
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    double daylight;
    const Environment env = environment(daylight);
    const float night = float(1 - daylight);
    double px, py, pz;
    playerPos(px, py, pz);
    const float time = float(std::fmod(clock_, 3600.0));

    // ---- entities as voxel boxes + their lights
    boxes_.clear();
    lights_.clear();
    const bool underground = world_->roofAt(player_.x, player_.z) > 64;
    const float lantern = std::max(night, underground ? 1.f : 0.f);
    if (lantern > 0.05f) {
        Light3D l;
        l.x = px;
        l.y = py + 1.6;
        l.z = pz;
        l.color = 0xffd8a8;
        l.radius = 5 + lantern * 3;
        l.intensity = 0.9f * lantern;
        l.flicker = 0.3f;
        l.shadows = false;
        lights_.push_back(l);
    }
    Pose me{px, py, pz, player_.facing, player_.walkPhase, player_.move, float(player_.lunge), time, flash_.count(playerId_) > 0, false};
    addHumanoid(boxes_, heroPalette(), me);
    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e)) continue;
        const RemoteView& v = views_[id];
        Pose pose{e.x + 0.5, v.y, e.y + 0.5, v.facing, v.walkPhase, v.move, 0, time + float(id), flash_.count(id) > 0, false};
        if (e.kind == EntityKind::Player) {
            pose.torch = night > 0.3f;
            int variant = 0;
            std::sscanf(e.sprite.c_str(), "adventurer%d", &variant);
            addHumanoid(boxes_, adventurers_[size_t(std::clamp(variant, 0, ADVENTURER_VARIANTS - 1))], pose);
            if (pose.torch) {
                Light3D l;
                l.x = pose.x;
                l.y = pose.y + 1.5;
                l.z = pose.z;
                l.color = 0xffb070;
                l.radius = 6;
                l.intensity = 1.2f * night;
                l.flicker = 1;
                lights_.push_back(l);
            }
        } else if (e.sprite == "slime") {
            const uint32_t c = ((e.tint & 255) << 16) | (((e.tint >> 8) & 255) << 8) | ((e.tint >> 16) & 255);
            addSlime(boxes_, c, pose);
            Light3D l;
            l.x = pose.x;
            l.y = pose.y + 0.5;
            l.z = pose.z;
            l.color = c;
            l.radius = 2.5f;
            l.intensity = 0.7f;
            l.shadows = false;
            lights_.push_back(l);
        } else if (e.sprite == "bat") {
            addBat(boxes_, pose);
        } else {
            addHumanoid(boxes_, skeletonPalette(), pose);
        }
    }
    const int fx = player_.x + player_.dx, fz = player_.z + player_.dz;
    addTileCursor(boxes_, fx, fz, mesher_->standHeight(fx, fz), 0.4f + 0.3f * std::sin(time * 6));

    // embers rising from visible torches
    tileLights_.clear();
    renderer_->collectTileLights(px, pz, 24, tileLights_);
    for (const Light3D& l : tileLights_) {
        if (l.flicker < 0.99f || fx_.next() > frameDt * 5) continue;
        if (!fov_.isVisible(int(std::floor(l.x)), int(std::floor(l.z)))) continue;
        Particle3DSpec s;
        s.x = l.x + (fx_.next() - 0.5) * 0.15;
        s.y = l.y - 0.1;
        s.z = l.z + (fx_.next() - 0.5) * 0.15;
        s.vx = float(fx_.next() - 0.5) * 0.3f;
        s.vz = float(fx_.next() - 0.5) * 0.3f;
        s.vy = float(0.6 + fx_.next() * 0.6);
        s.life = float(1 + fx_.next());
        s.size = 0.06f;
        s.r = 255;
        s.g = 160;
        s.b = 60;
        s.additive = true;
        particles_.emit(s);
    }
    particleInstances_.clear();
    particles_.collect(particleInstances_);

    renderer_->render(camera_, w, h, time, env, lights_, boxes_, particleInstances_, px, py, pz);

    // ---- screen-space UI
    uiCamera_.zoom = 1;
    uiCamera_.x = w / 2.0;
    uiCamera_.y = h / 2.0;
    uiCamera_.prepare(w, h);
    batch_->begin(uiCamera_);
    drawScreenUi(*batch_, px, py, pz);
    if ((mapTimer_ -= frameDt) <= 0) {
        mapTimer_ = 0.3;
        std::vector<MapDot> dots = {{player_.x, player_.z, 0xffffffffu}};
        for (const auto& [id, e] : remote_)
            if (visibleEntity(e))
                dots.push_back({int(std::lround(e.x)), int(std::lround(e.y)), e.kind == EntityKind::Monster ? packColor(255, 80, 80) : packColor(90, 216, 255)});
        hud_.updateMinimap(*world_, fov_, player_.x, player_.z, mapColors_, dots);
        const double hours = timeOfDay() * 24;
        const int hh = int(hours), mm = int((hours - hh) * 60);
        const Render3DStats& st = renderer_->stats();
        hud_.setStats({
            fmt("%d DRAW CALLS · %zuK DREIECKE", gpuStats.drawCalls, st.triangles / 1000),
            fmt("CHUNKS %d/%zu · NEU %d · LICHTER %d", st.chunksDrawn, st.meshes, st.chunksBuilt, st.lights),
            fmt("ENTITIES %zu · BOXEN %zu · PARTIKEL %zu", remote_.size() + 1, boxes_.size(), particles_.count()),
            fmt("POS %d,%d · SEED %u", player_.x, player_.z, opts_.seed),
            fmt("ZEIT %02d:%02d%s · PING ~%d MS", hh, mm, timeScale_ > 1 ? " (ZEITRAFFER)" : "", conn_.pingMs()),
            fmt("HP %d/%d", player_.hp, player_.maxHp),
        });
    }
    hud_.draw(*batch_, font_, *uiAtlas_, atlas_.uvOf("white"), w, h, uiScale());
    batch_->end();
}

void Game::drawScreenUi(SpriteBatch& batch, double px, double py, double pz) {
    const float s = std::max(1.f, std::round(float(uiScale()) * 0.75f));
    const UvRect white = atlas_.uvOf("white");
    auto toScreen = [&](double x, double y, double z, double& sx, double& sy) { return camera_.worldToScreen(x, y, z, sx, sy); };
    auto label = [&](const std::string& text, double sx, double sy, uint32_t color) {
        font_.draw(batch, text, std::round(sx), std::round(sy), s, color, Align::Center);
    };
    auto bar = [&](double sx, double sy, int hp, int maxHp) {
        const double k = clamp(double(hp) / maxHp, 0.0, 1.0);
        const float bw = 22 * s, bh = 3 * s;
        batch.draw(*uiAtlas_, sx, sy, bw + 2 * s, bh + 2 * s, white, 0xc0000000u);
        const uint32_t col = k > 0.5 ? packColor(90, 210, 90) : k > 0.25 ? packColor(230, 190, 60) : packColor(230, 60, 60);
        batch.draw(*uiAtlas_, sx - bw * (1 - k) / 2, sy, float(bw * k), bh, white, col);
    };
    auto bubble = [&](const std::string& text, double sx, double sy) {
        const std::string shown = text.size() > 36 ? text.substr(0, 34) + ".." : text;
        const float tw = font_.measure(shown, s), th = PixelFont::GLYPH_H * s;
        batch.draw(*uiAtlas_, sx, sy + th / 2, tw + 8 * s, th + 6 * s, white, packColor(250, 248, 235, 230));
        font_.draw(batch, shown, std::round(sx), std::round(sy), s, packColor(30, 28, 40), Align::Center, 0);
    };

    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e)) continue;
        const RemoteView& v = views_[id];
        const double headY = v.y + (e.sprite == "slime" ? 0.8 : e.sprite == "bat" ? 1.5 : 1.85);
        double sx, sy;
        if (!toScreen(e.x + 0.5, headY, e.y + 0.5, sx, sy)) continue;
        double yOff = 0;
        if (e.kind == EntityKind::Player) {
            label(e.name, sx, sy - 13 * s, packColor(150, 220, 255));
            yOff = 13 * s;
        }
        if (e.hp < e.maxHp || e.kind == EntityKind::Monster) bar(sx, sy - 2 * s, e.hp, e.maxHp);
        if (auto b = bubbles_.find(id); b != bubbles_.end()) bubble(b->second.text, sx, sy - 12 * s - yOff);
    }
    double sx, sy;
    if (toScreen(px, py + 1.85, pz, sx, sy)) {
        label(player_.name, sx, sy - 13 * s, packColor(255, 240, 180));
        if (player_.hp < player_.maxHp) bar(sx, sy - 2 * s, player_.hp, player_.maxHp);
        if (auto b = bubbles_.find(playerId_); b != bubbles_.end()) bubble(b->second.text, sx, sy - 25 * s);
    }
    for (const FloatingText& t : texts_) {
        if (!toScreen(t.x, t.y, t.z, sx, sy)) continue;
        const double a = clamp(1.4 - t.age * 1.3, 0.0, 1.0);
        font_.draw(batch, t.text, std::round(sx), std::round(sy), s + 1, withAlpha(hexToPacked(t.color), a), Align::Center,
                   withAlpha(0xff000000u, a));
    }
}

}  // namespace game
