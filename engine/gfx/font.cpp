#include "engine/gfx/font.hpp"

#include <algorithm>
#include <cmath>

namespace mm {

Font::Font(const std::string& dir, JobSystem* jobs) : atlas_(dir, jobs) {
    texture_ = std::make_unique<Texture>(atlas_.width(), atlas_.height(), TexFormat::R8, TexFilter::Linear, atlas_.pixels().data());
}

float Font::draw(SpriteBatch& batch, std::string_view s, float x, float y, const TextStyle& st) const {
    if (s.empty()) return 0;
    const float width = measure(s, st);
    float left = st.align == Align::Left ? x : st.align == Align::Center ? x - width / 2 : x - width;
    const float cap = capHeight(st);
    float base = st.valign == VAlign::Top ? y + cap : st.valign == VAlign::Middle ? y + cap / 2 : y;
    // whole pixels for the pen origin: stems of small text stay sharp
    left = std::round(left), base = std::round(base);
    const float units = 255.0f / FontAtlas::distanceScale();
    auto run = [&](float ox, float oy, uint32_t color, const SdfStyle& sdf) {
        atlas_.layout(st.face, s, left + ox, base + oy, st.size, st.tracking, [&](const GlyphQuad& q) {
            batch.glyph(*texture_, double(q.x0 + q.x1) / 2, double(q.y0 + q.y1) / 2, q.x1 - q.x0, q.y1 - q.y0, {q.u0, q.v0, q.u1, q.v1}, color, sdf);
        });
    };
    const bool snap = batch.pixelSnap;
    batch.pixelSnap = false;  // glyph quads are placed exactly; the distance field anti-aliases
    if (st.shadow) {
        SdfStyle sh;
        sh.dilate = st.weight + st.outlineWidth * 0.7f;
        sh.softness = std::max(1.0f, st.shadowBlur);
        sh.unitsPerValue = units;
        run(st.shadowX, st.shadowY, st.shadow, sh);
    }
    SdfStyle main;
    main.outline = st.outline;
    main.outlineWidth = st.outline ? st.outlineWidth : 0;
    main.dilate = st.weight;
    main.unitsPerValue = units;
    run(0, 0, st.color, main);
    batch.pixelSnap = snap;
    return width;
}

TextStyle Font::fit(std::string_view s, TextStyle st, float maxWidth, float minSize) const {
    const float w = measure(s, st);
    if (w > maxWidth && w > 0) st.size = std::max(minSize, st.size * maxWidth / w);
    return st;
}

float Font::drawWrapped(SpriteBatch& batch, std::string_view s, float x, float y, float maxWidth, const TextStyle& st, float lineSpacing) const {
    const std::vector<std::string> lines = atlas_.wrap(st.face, s, st.size, maxWidth, st.tracking);
    const float step = st.size * lineSpacing;
    TextStyle top = st;
    top.valign = VAlign::Top;
    for (size_t i = 0; i < lines.size(); ++i) draw(batch, lines[i], x, y + float(i) * step, top);
    return lines.empty() ? 0 : float(lines.size() - 1) * step + capHeight(st);
}

float Font::wrappedHeight(std::string_view s, float maxWidth, const TextStyle& st, float lineSpacing) const {
    const size_t lines = atlas_.wrap(st.face, s, st.size, maxWidth, st.tracking).size();
    return lines == 0 ? 0 : float(lines - 1) * st.size * lineSpacing + capHeight(st);
}

}  // namespace mm
