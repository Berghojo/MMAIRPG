#include "game/game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "engine/core/math.hpp"
#include "game/content/art.hpp"
#include "game/content/worldgen.hpp"

namespace game {
using namespace mm;

namespace {
constexpr double DAY_LENGTH = 300;  // seconds per full day
constexpr double MOVE_TIME = 0.13;

uint32_t withAlpha(uint32_t packed, double a) { return (packed & 0x00ffffffu) | (uint32_t(clamp(a, 0.0, 1.0) * 255) << 24); }

std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), f, args...);
    return buf;
}
}  // namespace

Game::Game(Window& window, GameOptions opts)
    : window_(window), opts_(std::move(opts)), atlas_(buildAtlas(opts_.seed)), server_(opts_.seed), conn_(server_.connect()) {
    T = registerTiles(registry_);
    world_ = std::make_unique<World>(registry_, std::make_unique<OverworldGenerator>(opts_.seed, T));
    renderer_ = std::make_unique<WorldRenderer>(*world_, atlas_);
    renderer_->fov = &fov_;
    for (const TileDef& d : registry_.defs()) mapColors_[d.id] = hexToPacked(d.mapColor);
    dayOffset_ = DAY_LENGTH * 0.42;
    setZoom(opts_.cssZoom);

    // "connect" and wait for the welcome message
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
                       double x, y;
                       std::string name = "Monster";
                       if (mine) {
                           x = player_.x;
                           y = player_.y;
                       } else if (auto it = remote_.find(h.targetId); it != remote_.end()) {
                           x = it->second.x;
                           y = it->second.y;
                           name = it->second.name;
                       } else {
                           return;
                       }
                       flash_[h.targetId] = 0.18;
                       texts_.push_back({(x + 0.5) * TILE_SIZE, y * TILE_SIZE, fmt("-%d", h.amount), mine ? 0xff5050u : 0xffe080u});
                       if (mine) burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, 220, 40, 40, 8);
                       else burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, 255, 220, 120, h.killed ? 26 : 8);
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

void Game::teleport(int x, int y) {
    player_.x = player_.fromX = x;
    player_.y = player_.fromY = y;
    player_.t = 1;
    camera_.x = (x + 0.5) * TILE_SIZE;
    camera_.y = (y + 0.5) * TILE_SIZE;
    recomputeFov();
}

void Game::setTimeOfDay(double t) { dayOffset_ = t * DAY_LENGTH - clock_; }

void Game::setZoom(int cssZoom) {
    opts_.cssZoom = clamp(cssZoom, 1, 8);
    const int fbMax = std::max(window_.framebufferWidth(), window_.framebufferHeight());
    // keep the visible area inside the renderer's tile-info window
    camera_.minZoom = std::max(1, int(std::ceil(fbMax / (16.0 * 140))));
    camera_.setZoom(int(std::lround(opts_.cssZoom * window_.pixelRatio())));
}

void Game::recomputeFov() {
    fov_.compute(
        player_.x, player_.y, [this](int x, int y) { return world_->isOpaque(x, y); },
        [this](int x, int y) { world_->markExplored(x, y); });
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
        if (in.wasPressed(GLFW_KEY_L)) renderer_->settings.lighting = !renderer_->settings.lighting;
        if (in.wasPressed(GLFW_KEY_F)) {
            renderer_->settings.fog = !renderer_->settings.fog;
            renderer_->invalidateTileInfo();
        }
        if (in.wasPressed(GLFW_KEY_N)) timeScale_ = timeScale_ == 1 ? 30 : 1;
        if (in.wasPressed(GLFW_KEY_H)) hud_.showStats = !hud_.showStats;
        if (in.wasPressed(GLFW_KEY_F1)) hud_.visible = !hud_.visible;
        if (in.anyPressed(GLFW_KEY_EQUAL, GLFW_KEY_KP_ADD)) setZoom(opts_.cssZoom + 1);
        if (in.anyPressed(GLFW_KEY_MINUS, GLFW_KEY_KP_SUBTRACT)) setZoom(opts_.cssZoom - 1);
        if (const double w = in.consumeWheel(); w != 0) setZoom(opts_.cssZoom + (w > 0 ? 1 : -1));
        if (in.wasPressed(GLFW_KEY_ESCAPE)) window_.close();
        updatePlayer(dt);
    }

    for (auto it = flash_.begin(); it != flash_.end();) it = (it->second -= dt) <= 0 ? flash_.erase(it) : std::next(it);
    for (auto it = bubbles_.begin(); it != bubbles_.end();) it = (it->second.age += dt) > 5 ? bubbles_.erase(it) : std::next(it);
    for (auto& t : texts_) {
        t.age += dt;
        t.y -= dt * 14;
    }
    std::erase_if(texts_, [](const FloatingText& t) { return t.age > 1.1; });
    particles_.update(float(dt));

    const double k = std::min(1.0, player_.t / MOVE_TIME);
    camera_.x = damp(camera_.x, (lerp(player_.fromX, player_.x, k) + 0.5) * TILE_SIZE, 10, dt);
    camera_.y = damp(camera_.y, (lerp(player_.fromY, player_.y, k) + 0.5) * TILE_SIZE, 10, dt);

    if ((unloadTimer_ += dt) > 3) {
        unloadTimer_ = 0;
        world_->unloadFar(chunkOf(player_.x), chunkOf(player_.y), 10);
    }
    in.endFrame();
}

void Game::updateChat() {
    Input& in = window_.input();
    if (!hud_.chatActive) {
        if (in.wasPressed(GLFW_KEY_ENTER)) {
            hud_.chatActive = true;
            hud_.chatInput.clear();
            in.consumeText();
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

const InterpolatedEntity* Game::monsterAt(int x, int y) const {
    for (const auto& [id, e] : remote_)
        if (e.kind == EntityKind::Monster && std::lround(e.x) == x && std::lround(e.y) == y) return &e;
    return nullptr;
}

void Game::updatePlayer(double dt) {
    Input& in = window_.input();
    Player& p = player_;
    p.t += dt;
    p.attackCd -= dt;
    p.lunge = std::max(0.0, p.lunge - dt * 5);
    if (p.t < MOVE_TIME) p.anim += dt;

    if (p.t >= MOVE_TIME) {
        p.fromX = p.x;
        p.fromY = p.y;
        int dx = 0, dy = 0;
        if (in.anyDown(GLFW_KEY_W, GLFW_KEY_UP)) dy = -1;
        else if (in.anyDown(GLFW_KEY_S, GLFW_KEY_DOWN)) dy = 1;
        else if (in.anyDown(GLFW_KEY_A, GLFW_KEY_LEFT)) dx = -1;
        else if (in.anyDown(GLFW_KEY_D, GLFW_KEY_RIGHT)) dx = 1;
        if (dx || dy) {
            p.fx = dx;
            p.fy = dy;
            if (dx) p.facing = dx;
            const int tx = p.x + dx, ty = p.y + dy;
            if (const InterpolatedEntity* target = monsterAt(tx, ty)) {
                if (p.attackCd <= 0) {  // roguelike bump attack
                    p.attackCd = 0.35;
                    p.lunge = 1;
                    conn_.send(msg::Attack{target->id});
                }
            } else if (!world_->isSolid(tx, ty)) {
                p.x = tx;
                p.y = ty;
                p.t = 0;
                conn_.send(msg::Move{tx, ty, p.facing});  // client-side prediction
                recomputeFov();
                if (fx_.chance(0.5)) dust((p.fromX + 0.5) * TILE_SIZE, (p.fromY + 0.9) * TILE_SIZE);
            }
        }
    }
    if (in.anyPressed(GLFW_KEY_SPACE, GLFW_KEY_E)) dig();
    if (in.wasPressed(GLFW_KEY_T)) placeTorch();
}

void Game::changeTile(int x, int y, uint8_t tile) {
    world_->setTile(x, y, tile);  // predicted; the server echoes the authoritative change
    conn_.send(msg::SetTile{x, y, tile});
    recomputeFov();
}

void Game::dig() {
    const int x = player_.x + player_.fx, y = player_.y + player_.fy;
    const uint8_t t = world_->getTile(x, y);
    uint8_t next;
    if (t == T.ROCK_WALL || t == T.CRYSTAL || t == T.BONES) next = T.ROCK_FLOOR;
    else if (t == T.STONE_WALL || t == T.WALL_TORCH) next = T.STONE_FLOOR;
    else if (t == T.TREE || t == T.PINE || t == T.TALL_GRASS || t == T.FLOWERS) next = T.GRASS;
    else if (t == T.TORCH) next = T.DIRT;
    else return;
    changeTile(x, y, next);
    if (t == T.TREE || t == T.PINE) burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, 70, 140, 60, 14);
    else if (t == T.CRYSTAL) burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, 90, 216, 255, 14);
    else burst((x + 0.5) * TILE_SIZE, (y + 0.5) * TILE_SIZE, 140, 130, 120, 14);
}

void Game::placeTorch() {
    const int x = player_.x + player_.fx, y = player_.y + player_.fy;
    const uint8_t t = world_->getTile(x, y);
    if (registry_.solid[t] || registry_.get(t).liquid) return;
    changeTile(x, y, T.TORCH);
}

void Game::burst(double x, double y, uint8_t r, uint8_t g, uint8_t b, int n) {
    for (int i = 0; i < n; ++i) {
        const double a = fx_.next() * 6.283185307179586, s = 20 + fx_.next() * 50;
        ParticleSpec p;
        p.x = x;
        p.y = y;
        p.vx = float(std::cos(a) * s);
        p.vy = float(std::sin(a) * s - 20);
        p.gravity = 120;
        p.drag = 3;
        p.life = float(0.4 + fx_.next() * 0.4);
        p.size = float(2 + fx_.next() * 2);
        p.r = r;
        p.g = g;
        p.b = b;
        particles_.emit(p);
    }
}

void Game::dust(double x, double y) {
    for (int i = 0; i < 3; ++i) {
        ParticleSpec p;
        p.x = x + (fx_.next() - 0.5) * 6;
        p.y = y;
        p.vx = float((fx_.next() - 0.5) * 10);
        p.vy = -8;
        p.life = 0.45f;
        p.size = 3;
        p.grow = 1.8f;
        p.drag = 2;
        p.r = 190;
        p.g = 175;
        p.b = 150;
        particles_.emit(p);
    }
}

// ------------------------------------------------------------------ render

Game::Sky Game::sky() const {
    const double t = std::fmod(std::fmod((clock_ + dayOffset_) / DAY_LENGTH, 1.0) + 1.0, 1.0);  // 0 midnight, 0.5 noon
    const double sun = -std::cos(t * 6.283185307179586);
    const double daylight = smoothstep(-0.3, 0.35, sun);
    const double dusk = std::max(0.0, 1 - std::abs(sun) * 3.5);
    const double night[3] = {0.07, 0.09, 0.2}, day[3] = {1.0, 0.98, 0.94};
    std::array<float, 3> amb{};
    for (int i = 0; i < 3; ++i) amb[size_t(i)] = float(lerp(night[i], day[i], daylight));
    amb[0] += float(dusk * 0.22);
    amb[1] += float(dusk * 0.06);
    amb[2] -= float(dusk * 0.04);
    return {daylight, amb, t * 24};
}

bool Game::visibleEntity(const InterpolatedEntity& e) const { return fov_.isVisible(int(std::lround(e.x)), int(std::lround(e.y))); }

void Game::playerPixel(double& px, double& py) const {
    const double k = std::min(1.0, player_.t / MOVE_TIME);
    px = (lerp(player_.fromX, player_.x, k) + 0.5) * TILE_SIZE;
    py = (lerp(player_.fromY, player_.y, k) + 0.5) * TILE_SIZE;
}

int Game::uiScale() const { return std::max(2, int(std::lround(2 * window_.pixelRatio()))); }

void Game::render(double frameDt) {
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    const Sky s = sky();
    renderer_->settings.ambientSky = s.ambient;
    const double night = 1 - s.daylight;
    double px, py;
    playerPixel(px, py);

    lights_.clear();
    // the hero's lantern only matters at night or underground
    const double lantern = std::max(night, world_->roofAt(player_.x, player_.y) / 255.0);
    if (lantern > 0.05) {
        PlacedLight l;
        l.x = px;
        l.y = py - 4;
        l.color = 0xffd8a8;
        l.radius = float(4 + lantern * 4);
        l.intensity = float(lantern * 1.05);
        l.flicker = 0.5f;
        lights_.push_back(l);
    }
    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e)) continue;
        PlacedLight l;
        l.x = (e.x + 0.5) * TILE_SIZE;
        l.y = (e.y + 0.5) * TILE_SIZE;
        if (e.kind == EntityKind::Player && night > 0.25) {
            l.y -= 4;
            l.color = 0xffb070;
            l.radius = 6;
            l.intensity = float(night * 0.9);
            l.flicker = 1;
            lights_.push_back(l);
        } else if (e.sprite == "slime") {
            l.color = ((e.tint & 255) << 16) | (((e.tint >> 8) & 255) << 8) | ((e.tint >> 16) & 255);
            l.radius = 2.5f;
            l.intensity = 0.6f;
            l.shadows = false;
            lights_.push_back(l);
        }
    }

    // embers rising from visible torches
    tileLights_.clear();
    renderer_->tilemap().collectLights(camera_, tileLights_);
    for (const PlacedLight& l : tileLights_) {
        if (l.flicker != 1 || fx_.next() > frameDt * 4) continue;
        if (!fov_.isVisible(int(std::floor(l.x / TILE_SIZE)), int(std::floor(l.y / TILE_SIZE)))) continue;
        ParticleSpec p;
        p.x = l.x + (fx_.next() - 0.5) * 4;
        p.y = l.y - 4;
        p.vx = float((fx_.next() - 0.5) * 8);
        p.vy = float(-14 - fx_.next() * 10);
        p.life = float(1 + fx_.next());
        p.size = 1.5f;
        p.r = 255;
        p.g = 170;
        p.b = 70;
        p.additive = true;
        particles_.emit(p);
    }

    renderer_->render(camera_, w, h, float(std::fmod(clock_, 3600.0)), lights_,
                      {[&](SpriteBatch& b) { drawEntities(b, px, py); }, [&](SpriteBatch& b) { drawWorldOverlay(b, px, py); }});

    // screen-space UI
    uiCamera_.zoom = 1;
    uiCamera_.x = w / 2.0;
    uiCamera_.y = h / 2.0;
    uiCamera_.prepare(w, h);
    SpriteBatch& batch = renderer_->batch();
    batch.begin(uiCamera_);
    drawScreenUi(batch, px, py);

    if ((mapTimer_ -= frameDt) <= 0) {
        mapTimer_ = 0.3;
        std::vector<MapDot> dots = {{player_.x, player_.y, 0xffffffffu}};
        for (const auto& [id, e] : remote_)
            if (visibleEntity(e))
                dots.push_back({int(std::lround(e.x)), int(std::lround(e.y)), e.kind == EntityKind::Monster ? packColor(255, 80, 80) : packColor(90, 216, 255)});
        hud_.updateMinimap(*world_, fov_, player_.x, player_.y, mapColors_, dots);
        const int hh = int(s.hours), mm = int((s.hours - hh) * 60);
        hud_.setStats({
            fmt("%d DRAW CALLS · %d INSTANZEN", gpuStats.drawCalls, gpuStats.instances),
            fmt("CHUNKS %zu · MESHES %zu · LICHTER %zu", world_->loadedChunks(), renderer_->tilemap().meshCount(), renderer_->lightCount()),
            fmt("ENTITIES %zu · PARTIKEL %zu", remote_.size() + 1, particles_.count()),
            fmt("POS %d,%d · ZOOM %dX · SEED %u", player_.x, player_.y, camera_.zoom, opts_.seed),
            fmt("ZEIT %02d:%02d%s · PING ~%d MS", hh, mm, timeScale_ > 1 ? " (ZEITRAFFER)" : "", conn_.pingMs()),
            fmt("HP %d/%d", player_.hp, player_.maxHp),
        });
    }
    hud_.draw(batch, font_, renderer_->atlasTexture(), atlas_.uvOf("white"), w, h, uiScale());
    batch.end();
}

void Game::drawEntities(SpriteBatch& batch, double px, double py) {
    struct D {
        double x, y;
        const std::string* sprite;
        int frame, facing;
        uint32_t tint;
        int id;
        double hover;
    };
    static const std::string hero = "hero";
    std::vector<D> list;
    const double lunge = std::sin(player_.lunge * 3.141592653589793) * 4;
    list.push_back({px + player_.fx * lunge, py + player_.fy * lunge, &hero, player_.t < MOVE_TIME ? int(player_.anim * 8) % 2 : 0,
                    player_.facing, 0xffffffffu, playerId_, 0});
    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e)) continue;
        const bool bat = e.sprite == "bat", slime = e.sprite == "slime";
        const double t = clock_ + e.id;
        const int frame = bat ? int(t * 8) % 2 : (e.moving || slime) ? int(t * (slime ? 3 : 7)) % 2 : 0;
        list.push_back({(e.x + 0.5) * TILE_SIZE, (e.y + 0.5) * TILE_SIZE, &e.sprite, frame, e.facing, e.tint, e.id,
                        bat ? 5 + std::sin(t * 5) * 2 : 0});
    }
    std::sort(list.begin(), list.end(), [](const D& a, const D& b) { return a.y < b.y; });
    const Texture& tex = renderer_->atlasTexture();
    const UvRect shadow = atlas_.uvOf("shadow");
    for (const D& d : list) batch.draw(tex, d.x, d.y, TILE_SIZE, TILE_SIZE, shadow, d.hover > 0 ? 0x80ffffffu : 0xffffffffu);
    for (const D& d : list) {
        auto f = flash_.find(d.id);
        const uint32_t tint = f != flash_.end() ? packColor(255, 90, 90) : d.tint;
        batch.draw(tex, d.x, d.y - d.hover, float(TILE_SIZE * (d.facing < 0 ? -1 : 1)), TILE_SIZE, atlas_.uvOf(*d.sprite, d.frame), tint);
    }
    particles_.draw(batch, tex, atlas_.uvOf("spark"));
}

void Game::drawWorldOverlay(SpriteBatch& batch, double px, double py) {
    const Texture& tex = renderer_->atlasTexture();
    const UvRect white = atlas_.uvOf("white");
    const int fx = player_.x + player_.fx, fy = player_.y + player_.fy;
    const double pulse = 0.35 + 0.2 * std::sin(clock_ * 6);
    batch.draw(tex, (fx + 0.5) * TILE_SIZE, (fy + 0.5) * TILE_SIZE, TILE_SIZE, TILE_SIZE, atlas_.uvOf("cursor"), withAlpha(0xffffffffu, pulse));

    auto bar = [&](double x, double y, int hp, int maxHp) {
        const double k = clamp(double(hp) / maxHp, 0.0, 1.0);
        batch.draw(tex, x, y, 16, 3, white, 0xb0000000u);
        const uint32_t col = k > 0.5 ? packColor(90, 210, 90) : k > 0.25 ? packColor(230, 190, 60) : packColor(230, 60, 60);
        batch.draw(tex, x - 14 * (1 - k) / 2, y, float(14 * k), 1.6f, white, col);
    };
    batch.pixelSnap = false;
    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e) || (e.hp >= e.maxHp && e.kind != EntityKind::Monster)) continue;
        const double top = e.y * TILE_SIZE - (e.sprite == "bat" ? 6 : 0);
        bar((e.x + 0.5) * TILE_SIZE, top - (e.kind == EntityKind::Player ? 10 : 2), e.hp, e.maxHp);
    }
    if (player_.hp < player_.maxHp) bar(px, py - TILE_SIZE / 2.0 - 10, player_.hp, player_.maxHp);
    batch.pixelSnap = true;
}

void Game::drawScreenUi(SpriteBatch& batch, double px, double py) {
    const float tagScale = std::max(1.f, std::round(float(uiScale()) * 0.75f));  // a bit smaller than HUD text
    const Texture& tex = renderer_->atlasTexture();
    const UvRect white = atlas_.uvOf("white");
    auto label = [&](const std::string& text, double wx, double wy, uint32_t color) {
        double sx, sy;
        camera_.worldToScreen(wx, wy, sx, sy);
        font_.draw(batch, text, std::round(sx), std::round(sy - PixelFont::GLYPH_H * tagScale), tagScale, color, Align::Center);
    };
    auto bubble = [&](const std::string& text, double wx, double wy) {
        const std::string shown = text.size() > 36 ? text.substr(0, 34) + ".." : text;
        double sx, sy;
        camera_.worldToScreen(wx, wy, sx, sy);
        const float tw = font_.measure(shown, tagScale), th = PixelFont::GLYPH_H * tagScale;
        const double by = std::round(sy - th * 2.6);
        batch.draw(tex, sx, by + th / 2, tw + 8 * tagScale, th + 6 * tagScale, white, packColor(250, 248, 235, 230));
        font_.draw(batch, shown, std::round(sx), by, tagScale, packColor(30, 28, 40), Align::Center, 0);
    };

    for (const auto& [id, e] : remote_) {
        if (!visibleEntity(e)) continue;
        const double x = (e.x + 0.5) * TILE_SIZE, top = e.y * TILE_SIZE - (e.sprite == "bat" ? 6 : 0);
        if (e.kind == EntityKind::Player) label(e.name, x, top - 4, packColor(150, 220, 255));
        if (auto b = bubbles_.find(id); b != bubbles_.end()) bubble(b->second.text, x, top - 4);
    }
    label(player_.name, px, py - TILE_SIZE / 2.0 - 4, packColor(255, 240, 180));
    if (auto b = bubbles_.find(playerId_); b != bubbles_.end()) bubble(b->second.text, px, py - TILE_SIZE / 2.0 - 4);
    for (const FloatingText& t : texts_) {
        const double a = clamp(1.4 - t.age * 1.3, 0.0, 1.0);
        double sx, sy;
        camera_.worldToScreen(t.x, t.y, sx, sy);
        font_.draw(batch, t.text, std::round(sx), std::round(sy), tagScale + 1, withAlpha(hexToPacked(t.color), a), Align::Center,
                   withAlpha(0xff000000u, a));
    }
}

}  // namespace game
