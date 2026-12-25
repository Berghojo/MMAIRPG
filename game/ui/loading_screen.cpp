#include "game/ui/loading_screen.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>

#include "engine/gfx/image.hpp"
#include "game/content/asset_paths.hpp"
#include "game/ui/hud_kit.hpp"

namespace game {
using namespace mm;

namespace {

constexpr auto REPAINT_EVERY = std::chrono::milliseconds(50);
constexpr float DESIGN_HEIGHT = 1080.0f;
constexpr uint32_t BACKDROP = packColor(9, 8, 10);
constexpr uint32_t VEIL = packColor(6, 6, 10, 150);
constexpr uint32_t STRIP = packColor(8, 7, 9, 235);
constexpr uint32_t TRACK = packColor(255, 255, 255, 30);

struct Panel {
    MapId map;
    float x, y;
};
constexpr float PANEL_WIDTH = 0.327f, PANEL_HEIGHT = 0.268f;
constexpr Panel PANELS[] = {
    {MapId::Innenstadt, 0.007f, 0.417f}, {MapId::Industriebezirk, 0.337f, 0.417f},     {MapId::Hafenviertel, 0.666f, 0.417f},
    {MapId::DieTiefe, 0.007f, 0.692f},   {MapId::Wissenschaftsbezirk, 0.337f, 0.692f}, {MapId::Aussenbezirk, 0.666f, 0.692f},
};

std::optional<DecodedImage> readPicture(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    DecodedImage image;
    if (bytes.empty() || !decodePng(bytes.data(), bytes.size(), image)) return std::nullopt;
    return image;
}

}  // namespace

LoadingScreen::LoadingScreen(Window& window, Font& font, MapId destination, std::string pictureFile)
    : window_(window), font_(font), destination_(destination), pictureFile_(std::move(pictureFile)), quad_(createUnitQuad()),
      batch_(std::make_unique<SpriteBatch>(quad_)) {
    const char* name = destination == MapId::Atoxic ? "ui/loading_atoxic.png" : "ui/loading_aetherhaven.png";
    if (const auto image = readPicture(resolveAssetPath(name))) {
        art_ = std::make_unique<Texture>(image->width, image->height, TexFormat::RGBA8, TexFilter::Linear, image->rgba.data());
        artAspect_ = float(image->width) / float(image->height);
    }
}

LoadingScreen::~LoadingScreen() {
    batch_.reset();
    gl::DeleteBuffers(1, &quad_);
}

void LoadingScreen::step(const char* what, float until) {
    timings_.push_back({what, Clock::now()});
    what_ = what;
    from_ = until_, until_ = until;
    paint(from_);
}

void LoadingScreen::advance(float share) {
    if (Clock::now() - painted_ < REPAINT_EVERY) return;
    paint(from_ + (until_ - from_) * std::clamp(share, 0.0f, 1.0f));
}

std::string LoadingScreen::report() const {
    std::string out = "Ladezeiten:";
    for (size_t i = 0; i < timings_.size(); ++i) {
        const Clock::time_point end = i + 1 < timings_.size() ? timings_[i + 1].since : Clock::now();
        out += (i ? ", " : " ") + timings_[i].what + " " + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(end - timings_[i].since).count()) + " ms";
    }
    return out;
}

void LoadingScreen::highlightDestination(float width, float height) {
    const float left = float(camera_.x) - width * 0.5f, top = float(camera_.y) - height * 0.5f;
    for (const Panel& p : PANELS) {
        const float x = left + p.x * width, y = top + p.y * height, w = PANEL_WIDTH * width, h = PANEL_HEIGHT * height;
        if (p.map != destination_) batch_->rect(x, y, w, h, VEIL);
        else batch_->shape(x, y, w, h, ShapeStyle{0, hud::GOLD, 0.014f * h, 0.012f * h});
    }
}

void LoadingScreen::paint(float progress) {
    window_.pollEvents();
    const int w = window_.framebufferWidth(), h = window_.framebufferHeight();
    if (w <= 0 || h <= 0) return;
    painted_ = Clock::now();
    shown_ = std::max(shown_, progress);
    const float width = float(w), height = float(h), u = height / DESIGN_HEIGHT;
    camera_.zoom = 1, camera_.x = width * 0.5, camera_.y = height * 0.5;
    camera_.prepare(w, h);
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::Viewport(0, 0, w, h);
    gl::Disable(gl::DEPTH_TEST);
    batch_->begin(camera_);
    batch_->setBlend(BlendMode::Alpha);
    batch_->rect(0, 0, width, height, BACKDROP);
    if (art_) {
        const float artHeight = std::min(height, width / artAspect_), artWidth = artHeight * artAspect_;
        batch_->draw(*art_, camera_.x, camera_.y, artWidth, artHeight, {0, 0, 1, 1});
        if (destination_ != MapId::Atoxic) highlightDestination(artWidth, artHeight);
    }
    const float strip = 92.0f * u, margin = 60.0f * u, bar = 8.0f * u;
    batch_->rect(0, height - strip, width, strip, STRIP);
    batch_->rect(0, height - strip, width, std::max(1.0f, 1.5f * u), hud::withAlpha(hud::GOLD, 0.55f));
    const TextStyle place{FontFace::Display, 30.0f * u, hud::GOLD, Align::Left, VAlign::Middle}, detail{FontFace::Body, 21.0f * u, hud::TEXT, Align::Left, VAlign::Middle};
    const float line = height - strip + 34.0f * u;
    const float after = font_.draw(*batch_, mapInfo(destination_).name, margin, line, place);
    font_.draw(*batch_, mapInfo(destination_).motto, margin + after + 22.0f * u, line, TextStyle{FontFace::Body, 21.0f * u, hud::DIM, Align::Left, VAlign::Middle});
    const std::string state = what_ + "  " + std::to_string(int(shown_ * 100.0f)) + " %";
    font_.draw(*batch_, state, width - margin - font_.measure(state, detail), line, detail);
    const float track = width - 2.0f * margin, y = height - strip + 60.0f * u;
    batch_->shape(margin, y, track, bar, ShapeStyle{TRACK, 0, bar * 0.5f});
    batch_->shape(margin, y, std::max(bar, track * shown_), bar, ShapeStyle{hud::GOLD, 0, bar * 0.5f, 0, 1, 0.7f});
    batch_->end();
    if (!pictureFile_.empty() && shown_ >= 0.5f) {
        int pw = 0, ph = 0;
        const std::vector<uint8_t> pixels = window_.readPixels(pw, ph);
        writePng(pictureFile_, pw, ph, pixels);
        pictureFile_.clear();
    }
    window_.swap();
}

}  // namespace game
