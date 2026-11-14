#include "game/ui/hud.hpp"

#include <algorithm>

#include "engine/core/math.hpp"

namespace game {
using namespace mm;

Hud::Hud() : mapPixels_(size_t(MAP) * MAP, packColor(11, 13, 18)) {
    map_ = std::make_unique<Texture>(MAP, MAP, TexFormat::RGBA8, TexFilter::Nearest, mapPixels_.data());
}

void Hud::addLog(std::string text, uint32_t color) {
    log_.push_back({std::move(text), color});
    if (log_.size() > 8) log_.erase(log_.begin());
}

void Hud::updateMinimap(World& world, const FieldOfView& fov, int cx, int cy, const std::array<uint32_t, 256>& colors,
                        const std::vector<MapDot>& dots) {
    const uint32_t bg = packColor(11, 13, 18);
    const int x0 = cx - MAP / 2, y0 = cy - MAP / 2;
    for (int y = 0; y < MAP; ++y) {
        const int wy = y0 + y;
        const Chunk* chunk = nullptr;
        int chunkCx = INT32_MIN;
        for (int x = 0; x < MAP; ++x) {
            const int wx = x0 + x;
            if (chunkOf(wx) != chunkCx) {
                chunkCx = chunkOf(wx);
                chunk = world.peekChunk(chunkCx, chunkOf(wy));
            }
            uint32_t& out = mapPixels_[size_t(y * MAP + x)];
            const int i = localIndex(wx, wy);
            if (!chunk || !(*chunk->explored)[i]) {
                out = bg;
                continue;
            }
            const uint32_t c = colors[chunk->tiles[i]];
            out = fov.isVisible(wx, wy) ? c : (((c >> 1) & 0x007f7f7fu) | 0xff000000u);
        }
    }
    for (const MapDot& d : dots)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = d.x - x0 + dx, y = d.y - y0 + dy;
                if (x >= 0 && y >= 0 && x < MAP && y < MAP) mapPixels_[size_t(y * MAP + x)] = d.color;
            }
    map_->upload(mapPixels_.data());
}

void Hud::draw(SpriteBatch& batch, const PixelFont& font, const Texture& tex, const UvRect& white, int w, int h, int s) {
    if (!visible) return;
    const float fs = float(s);
    const float line = PixelFont::LINE * fs;
    const float pad = 6 * fs;
    auto rect = [&](double x, double y, double rw, double rh, uint32_t color) {
        batch.draw(tex, x + rw / 2, y + rh / 2, float(rw), float(rh), white, color);
    };

    // stats panel (top left)
    if (showStats && !stats_.empty()) {
        float wmax = 0;
        for (const auto& l : stats_) wmax = std::max(wmax, font.measure(l, fs));
        rect(pad, pad, wmax + 2 * pad, float(stats_.size()) * line + 2 * pad - 2 * fs, packColor(8, 9, 14, 190));
        for (size_t i = 0; i < stats_.size(); ++i) font.draw(batch, stats_[i], 2 * pad, 2 * pad + float(i) * line, fs, packColor(232, 228, 216));
    }

    // minimap (top right)
    const float mapSize = float(MAP) * std::max(1.f, fs / 2);
    const double mx = w - pad - mapSize, my = pad;
    rect(mx - fs, my - fs, mapSize + 2 * fs, mapSize + 2 * fs, packColor(255, 255, 255, 50));
    batch.draw(*map_, mx + mapSize / 2, my + mapSize / 2, mapSize, mapSize, UvRect{0, 0, 1, 1});

    // help line (bottom)
    static const std::string help =
        "WASD LAUFEN · IN MONSTER LAUFEN = ANGRIFF · LEERTASTE GRABEN · T FACKEL · Q/E DREHEN · RAD ZOOM · L SCHATTEN · B BLOOM · F NEBEL · N ZEITRAFFER · H STATS · ENTER CHAT";
    float hs = fs;  // shrink the help line until it fits
    while (hs > 1 && font.measure(help, hs) > float(w) - 2 * pad) hs -= 1;
    const float helpY = float(h) - pad - 7 * hs;
    font.draw(batch, help, pad, helpY, hs, packColor(232, 228, 216, 170));

    // chat input + log (bottom left)
    double y = helpY - line - 2 * fs;
    if (chatActive) {
        rect(pad, y - 3 * fs, std::min<double>(w - 2 * pad, 120 * 6 * fs), line + 4 * fs, packColor(8, 9, 14, 200));
        font.draw(batch, "> " + chatInput + "_", pad + 3 * fs, y, fs, packColor(255, 220, 140));
        y -= line + 4 * fs;
    }
    for (size_t i = log_.size(); i-- > 0;) {
        font.draw(batch, log_[i].text, pad, y, fs, log_[i].color);
        y -= line;
    }
}

}  // namespace game
