#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/platform/window.hpp"
#include "game/content/maps.hpp"

namespace game {

/** Shown while the game starts; every step keeps the window alive and repaints the bar. */
class LoadingScreen {
public:
    LoadingScreen(mm::Window& window, mm::Font& font, MapId destination, std::string pictureFile);
    ~LoadingScreen();
    LoadingScreen(const LoadingScreen&) = delete;
    LoadingScreen& operator=(const LoadingScreen&) = delete;

    /** Begins a step that ends when the bar stands at `until` (0..1). */
    void step(const char* what, float until);
    /** Progress inside the running step (0..1); cheap enough for every loaded file. */
    void advance(float share);
    std::function<void(float)> listener() { return [this](float share) { advance(share); }; }
    std::string report() const;

private:
    using Clock = std::chrono::steady_clock;
    struct Timing {
        std::string what;
        Clock::time_point since;
    };
    void paint(float progress);
    void highlightDestination(float width, float height);

    mm::Window& window_;
    mm::Font& font_;
    MapId destination_;
    std::string pictureFile_, what_;
    mm::gl::GLuint quad_ = 0;
    std::unique_ptr<mm::SpriteBatch> batch_;
    std::unique_ptr<mm::Texture> art_;
    mm::Camera2D camera_;
    float from_ = 0, until_ = 0, shown_ = 0;
    float artAspect_ = 16.0f / 9.0f;
    Clock::time_point painted_{};
    std::vector<Timing> timings_;
};

}  // namespace game
