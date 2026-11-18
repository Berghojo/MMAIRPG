#include "engine/gfx/font_atlas.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "engine/core/jobs.hpp"
#include "third_party/stb/stb_truetype_wrap.h"

namespace mm {
namespace {

// ---- fallback: the original 5x7 pixel glyphs (upper case, digits, punctuation, umlauts)
struct PixelGlyph {
    char32_t cp;
    const char* rows[7];
};
// clang-format off
const PixelGlyph PIXEL_GLYPHS[] = {
    {U'A', {" ### ","#   #","#   #","#####","#   #","#   #","#   #"}},
    {U'B', {"#### ","#   #","#   #","#### ","#   #","#   #","#### "}},
    {U'C', {" ### ","#   #","#    ","#    ","#    ","#   #"," ### "}},
    {U'D', {"###  ","#  # ","#   #","#   #","#   #","#  # ","###  "}},
    {U'E', {"#####","#    ","#    ","#### ","#    ","#    ","#####"}},
    {U'F', {"#####","#    ","#    ","#### ","#    ","#    ","#    "}},
    {U'G', {" ### ","#   #","#    ","# ###","#   #","#   #"," ####"}},
    {U'H', {"#   #","#   #","#   #","#####","#   #","#   #","#   #"}},
    {U'I', {" ### ","  #  ","  #  ","  #  ","  #  ","  #  "," ### "}},
    {U'J', {"  ###","   # ","   # ","   # ","   # ","#  # "," ##  "}},
    {U'K', {"#   #","#  # ","# #  ","##   ","# #  ","#  # ","#   #"}},
    {U'L', {"#    ","#    ","#    ","#    ","#    ","#    ","#####"}},
    {U'M', {"#   #","## ##","# # #","# # #","#   #","#   #","#   #"}},
    {U'N', {"#   #","#   #","##  #","# # #","#  ##","#   #","#   #"}},
    {U'O', {" ### ","#   #","#   #","#   #","#   #","#   #"," ### "}},
    {U'P', {"#### ","#   #","#   #","#### ","#    ","#    ","#    "}},
    {U'Q', {" ### ","#   #","#   #","#   #","# # #","#  # "," ## #"}},
    {U'R', {"#### ","#   #","#   #","#### ","# #  ","#  # ","#   #"}},
    {U'S', {" ####","#    ","#    "," ### ","    #","    #","#### "}},
    {U'T', {"#####","  #  ","  #  ","  #  ","  #  ","  #  ","  #  "}},
    {U'U', {"#   #","#   #","#   #","#   #","#   #","#   #"," ### "}},
    {U'V', {"#   #","#   #","#   #","#   #","#   #"," # # ","  #  "}},
    {U'W', {"#   #","#   #","#   #","# # #","# # #","# # #"," # # "}},
    {U'X', {"#   #","#   #"," # # ","  #  "," # # ","#   #","#   #"}},
    {U'Y', {"#   #","#   #"," # # ","  #  ","  #  ","  #  ","  #  "}},
    {U'Z', {"#####","    #","   # ","  #  "," #   ","#    ","#####"}},
    {U'Ä', {"#   #"," ### ","#   #","#   #","#####","#   #","#   #"}},
    {U'Ö', {"#   #"," ### ","#   #","#   #","#   #","#   #"," ### "}},
    {U'Ü', {"#   #","     ","#   #","#   #","#   #","#   #"," ### "}},
    {U'ß', {" ##  ","#  # ","#  # ","# #  ","#  # ","#  # ","# ## "}},
    {U'0', {" ### ","#   #","#  ##","# # #","##  #","#   #"," ### "}},
    {U'1', {"  #  "," ##  ","  #  ","  #  ","  #  ","  #  "," ### "}},
    {U'2', {" ### ","#   #","    #","   # ","  #  "," #   ","#####"}},
    {U'3', {"#####","   # ","  #  ","   # ","    #","#   #"," ### "}},
    {U'4', {"   # ","  ## "," # # ","#  # ","#####","   # ","   # "}},
    {U'5', {"#####","#    ","#### ","    #","    #","#   #"," ### "}},
    {U'6', {"  ## "," #   ","#    ","#### ","#   #","#   #"," ### "}},
    {U'7', {"#####","    #","   # ","  #  "," #   "," #   "," #   "}},
    {U'8', {" ### ","#   #","#   #"," ### ","#   #","#   #"," ### "}},
    {U'9', {" ### ","#   #","#   #"," ####","    #","   # "," ##  "}},
    {U'!', {"  #  ","  #  ","  #  ","  #  ","  #  ","     ","  #  "}},
    {U'?', {" ### ","#   #","    #","   # ","  #  ","     ","  #  "}},
    {U'.', {"     ","     ","     ","     ","     "," ##  "," ##  "}},
    {U',', {"     ","     ","     ","     "," ##  ","  #  "," #   "}},
    {U':', {"     "," ##  "," ##  ","     "," ##  "," ##  ","     "}},
    {U';', {"     "," ##  "," ##  ","     "," ##  ","  #  "," #   "}},
    {U'-', {"     ","     ","     ","#####","     ","     ","     "}},
    {U'+', {"     ","  #  ","  #  ","#####","  #  ","  #  ","     "}},
    {U'=', {"     ","     ","#####","     ","#####","     ","     "}},
    {U'/', {"    #","    #","   # ","  #  "," #   ","#    ","#    "}},
    {U'(', {"   # ","  #  "," #   "," #   "," #   ","  #  ","   # "}},
    {U')', {" #   ","  #  ","   # ","   # ","   # ","  #  "," #   "}},
    {U'[', {" ### "," #   "," #   "," #   "," #   "," #   "," ### "}},
    {U']', {" ### ","   # ","   # ","   # ","   # ","   # "," ### "}},
    {U'\'',{"  #  ","  #  ","     ","     ","     ","     ","     "}},
    {U'"', {" # # "," # # ","     ","     ","     ","     ","     "}},
    {U'#', {" # # ","#####"," # # "," # # "," # # ","#####"," # # "}},
    {U'%', {"##  #","##  #","   # ","  #  "," #   ","#  ##","#  ##"}},
    {U'*', {"     ","# # #"," ### ","#####"," ### ","# # #","     "}},
    {U'<', {"   # ","  #  "," #   ","#    "," #   ","  #  ","   # "}},
    {U'>', {" #   ","  #  ","   # ","    #","   # ","  #  "," #   "}},
    {U'_', {"     ","     ","     ","     ","     ","     ","#####"}},
    {U'|', {"  #  ","  #  ","  #  ","  #  ","  #  ","  #  ","  #  "}},
    {U'~', {"     ","     "," #   ","# # #","   # ","     ","     "}},
    {U'@', {" ### ","#   #","# ###","# # #","# ###","#    "," ####"}},
    {U'&', {" ##  ","#  # ","# #  "," #   ","# # #","#  # "," ## #"}},
    {U'·', {"     ","     ","     ","  #  ","     ","     ","     "}},
};
// clang-format on
constexpr int PIXEL_UP = 6;  // atlas px per glyph pixel; one glyph pixel = 0.1 em

const char* const FACE_FILES[FONT_FACES] = {"BarlowSemiCondensed-Medium.ttf", "BarlowSemiCondensed-Bold.ttf", "Cinzel.ttf"};

/** Code points baked per face (if the face has them): printable ASCII, Latin-1, typographic extras, arrows. */
std::vector<char32_t> wantedCodepoints() {
    std::vector<char32_t> cps;
    for (char32_t c = 0x20; c < 0x7f; ++c) cps.push_back(c);
    for (char32_t c = 0xa0; c <= 0xff; ++c) cps.push_back(c);
    for (char32_t c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201a, 0x201c, 0x201d, 0x201e, 0x2022, 0x2026, 0x20ac, 0x2190, 0x2191,
                       0x2192, 0x2193, 0x2212, 0x221e})
        cps.push_back(c);
    return cps;
}

struct Bitmap {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
};

struct Pending {  // one baked glyph waiting for its place in the atlas
    int face = 0;
    char32_t cp = 0;
    float advance = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // em units
    Bitmap bmp;
};

bool readFile(const std::string& path, std::vector<unsigned char>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return out.size() > 12;
}

/** Signed distance field of a pixel glyph, `pad` atlas px of reach around the 5x7 cells. */
Bitmap pixelGlyphSdf(const PixelGlyph& g) {
    const int pad = FontAtlas::SPREAD + 1;
    Bitmap b;
    b.w = 5 * PIXEL_UP + 2 * pad;
    b.h = 7 * PIXEL_UP + 2 * pad;
    b.px.resize(size_t(b.w) * size_t(b.h));
    auto filled = [&](int cx, int cy) { return cx >= 0 && cx < 5 && cy >= 0 && cy < 7 && g.rows[cy][cx] == '#'; };
    const int reach = FontAtlas::SPREAD / PIXEL_UP + 2;  // cells to search around a sample
    for (int y = 0; y < b.h; ++y)
        for (int x = 0; x < b.w; ++x) {
            const float sx = float(x - pad) + 0.5f, sy = float(y - pad) + 0.5f;  // sample in atlas px, cell grid at 0
            const int cx = int(std::floor(sx / PIXEL_UP)), cy = int(std::floor(sy / PIXEL_UP));
            const bool inside = filled(cx, cy);
            float best = float(FontAtlas::SPREAD + 1);
            for (int ny = cy - reach; ny <= cy + reach; ++ny)
                for (int nx = cx - reach; nx <= cx + reach; ++nx) {
                    if (filled(nx, ny) == inside) continue;
                    const float x0 = float(nx * PIXEL_UP), y0 = float(ny * PIXEL_UP);
                    const float dx = std::max({x0 - sx, 0.0f, sx - x0 - PIXEL_UP}), dy = std::max({y0 - sy, 0.0f, sy - y0 - PIXEL_UP});
                    best = std::min(best, std::sqrt(dx * dx + dy * dy));
                }
            const float d = inside ? best : -best;
            b.px[size_t(y) * size_t(b.w) + size_t(x)] = uint8_t(std::clamp(128.0f + d * FontAtlas::distanceScale(), 0.0f, 255.0f));
        }
    return b;
}

}  // namespace

char32_t nextCodepoint(std::string_view s, size_t& i) {
    const auto b = uint8_t(s[i]);
    int len = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
    if (len == 0 || i + size_t(len) > s.size()) {
        ++i;
        return U'?';
    }
    char32_t cp = len == 1 ? b : len == 2 ? (b & 0x1f) : len == 3 ? (b & 0x0f) : (b & 0x07);
    for (int k = 1; k < len; ++k) cp = (cp << 6) | (uint8_t(s[i + size_t(k)]) & 0x3f);
    i += size_t(len);
    return cp;
}

FontAtlas::FontAtlas(const std::string& dir, JobSystem* jobs) {
    const std::vector<char32_t> wanted = wantedCodepoints();
    std::vector<Pending> glyphs;
    std::vector<std::vector<unsigned char>> files(FONT_FACES);
    std::vector<stbtt_fontinfo> infos(FONT_FACES);

    for (int f = 0; f < FONT_FACES; ++f) {
        Face& F = faces_[size_t(f)];
        const std::string path = dir + "/" + FACE_FILES[f];
        stbtt_fontinfo& info = infos[size_t(f)];
        F.fromFile = readFile(path, files[size_t(f)]) &&
                     stbtt_InitFont(&info, files[size_t(f)].data(), stbtt_GetFontOffsetForIndex(files[size_t(f)].data(), 0)) != 0;
        if (!F.fromFile) {
            std::fprintf(stderr, "Schrift %s fehlt - Pixelschrift als Ersatz\n", path.c_str());
            F.ascent = 0.85f, F.descent = 0.25f, F.lineGap = 0.1f, F.capHeight = 0.7f;
            for (const PixelGlyph& g : PIXEL_GLYPHS) {
                Pending p;
                p.face = f, p.cp = g.cp;
                const float pad = float(SPREAD + 1) / (10.0f * PIXEL_UP);  // em
                p.advance = 0.6f;
                p.x0 = -pad, p.y0 = -0.7f - pad, p.x1 = 0.5f + pad, p.y1 = pad;
                p.bmp = pixelGlyphSdf(g);
                glyphs.push_back(std::move(p));
            }
            Pending space;
            space.face = f, space.cp = U' ', space.advance = 0.6f;
            glyphs.push_back(std::move(space));
            continue;
        }
        const float em = stbtt_ScaleForMappingEmToPixels(&info, 1.0f);
        int asc = 0, desc = 0, gap = 0;
        stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
        F.ascent = float(asc) * em, F.descent = -float(desc) * em, F.lineGap = float(gap) * em;
        int bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;
        if (stbtt_GetCodepointBox(&info, 'H', &bx0, &by0, &bx1, &by1)) F.capHeight = float(by1) * em;
        for (const char32_t cp : wanted) {
            const int gi = stbtt_FindGlyphIndex(&info, int(cp));
            if (gi == 0 && cp != U' ') continue;
            Pending p;
            p.face = f, p.cp = cp;
            int adv = 0, lsb = 0;
            stbtt_GetGlyphHMetrics(&info, gi, &adv, &lsb);
            p.advance = float(adv) * em;
            glyphs.push_back(std::move(p));
        }
        for (char32_t a = 0x20; a < 0x7f; ++a)  // kerning of printable ASCII pairs (GPOS or kern table)
            for (char32_t b = 0x20; b < 0x7f; ++b)
                if (const int k = stbtt_GetCodepointKernAdvance(&info, int(a), int(b)); k != 0) F.kern[(uint32_t(a) << 16) | uint32_t(b)] = float(k) * em;
    }

    // ---- distance fields of the TrueType glyphs (the slow part: parallel when a job system is given)
    auto bake = [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            Pending& p = glyphs[size_t(i)];
            if (!faces_[size_t(p.face)].fromFile) continue;
            const stbtt_fontinfo& info = infos[size_t(p.face)];
            const float scale = stbtt_ScaleForMappingEmToPixels(&info, float(BAKE_PX));
            int w = 0, h = 0, xo = 0, yo = 0;
            unsigned char* sdf = stbtt_GetCodepointSDF(&info, scale, int(p.cp), SPREAD, 128, distanceScale(), &w, &h, &xo, &yo);
            if (!sdf) continue;  // blank glyph (space)
            p.bmp.w = w, p.bmp.h = h;
            p.bmp.px.assign(sdf, sdf + size_t(w) * size_t(h));
            stbtt_FreeSDF(sdf, nullptr);
            p.x0 = float(xo) / BAKE_PX, p.y0 = float(yo) / BAKE_PX;
            p.x1 = float(xo + w) / BAKE_PX, p.y1 = float(yo + h) / BAKE_PX;
        }
    };
    if (jobs) jobs->parallelFor(int(glyphs.size()), 16, bake);
    else bake(0, int(glyphs.size()));

    // ---- shelf packing, tallest first
    std::vector<size_t> order(glyphs.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return glyphs[a].bmp.h > glyphs[b].bmp.h; });
    width_ = 1024;
    std::vector<std::array<int, 2>> pos(glyphs.size(), {0, 0});
    int x = 1, y = 1, shelf = 0;
    for (const size_t i : order) {
        const Bitmap& b = glyphs[i].bmp;
        if (b.w == 0) continue;
        if (x + b.w + 1 > width_) x = 1, y += shelf + 1, shelf = 0;
        pos[i] = {x, y};
        x += b.w + 1;
        shelf = std::max(shelf, b.h);
    }
    height_ = 64;
    while (height_ < y + shelf + 1) height_ *= 2;
    pixels_.assign(size_t(width_) * size_t(height_), 0);

    for (size_t i = 0; i < glyphs.size(); ++i) {
        const Pending& p = glyphs[i];
        Glyph g;
        g.advance = p.advance;
        if (p.bmp.w > 0) {
            for (int r = 0; r < p.bmp.h; ++r)
                std::copy_n(&p.bmp.px[size_t(r) * size_t(p.bmp.w)], p.bmp.w, &pixels_[size_t(pos[i][1] + r) * size_t(width_) + size_t(pos[i][0])]);
            g.visible = true;
            g.x0 = p.x0, g.y0 = p.y0, g.x1 = p.x1, g.y1 = p.y1;
            g.u0 = float(pos[i][0]) / float(width_), g.v0 = float(pos[i][1]) / float(height_);
            g.u1 = float(pos[i][0] + p.bmp.w) / float(width_), g.v1 = float(pos[i][1] + p.bmp.h) / float(height_);
        }
        Face& F = faces_[size_t(p.face)];
        if (p.cp < 256) F.latin[p.cp] = g, F.hasLatin[p.cp] = true;
        else F.other[p.cp] = g;
    }
    // the pixel fallback has upper case only: lower case letters (and umlauts) reuse those glyphs
    for (Face& F : faces_) {
        if (F.fromFile) continue;
        for (char32_t c = U'a'; c <= U'z'; ++c) F.latin[c] = F.latin[c - 32], F.hasLatin[c] = true;
        for (const auto& [lo, up] : {std::pair{U'ä', U'Ä'}, {U'ö', U'Ö'}, {U'ü', U'Ü'}}) F.latin[lo] = F.latin[up], F.hasLatin[lo] = true;
    }
}

const FontAtlas::Glyph* FontAtlas::findGlyph(FontFace f, char32_t cp) const {
    const Face& F = faces_[size_t(f)];
    if (cp < 256) return F.hasLatin[cp] ? &F.latin[cp] : nullptr;
    const auto it = F.other.find(cp);
    return it == F.other.end() ? nullptr : &it->second;
}

const FontAtlas::Glyph& FontAtlas::glyphOrFallback(FontFace f, char32_t cp) const {
    if (const Glyph* g = findGlyph(f, cp)) return *g;
    if (const Glyph* g = findGlyph(f, U'?')) return *g;
    return faces_[size_t(f)].latin[U' '];
}

float FontAtlas::kerning(FontFace f, char32_t a, char32_t b) const {
    if (a >= 0x7f || b >= 0x7f) return 0;
    const Face& F = faces_[size_t(f)];
    const auto it = F.kern.find((uint32_t(a) << 16) | uint32_t(b));
    return it == F.kern.end() ? 0 : it->second;
}

float FontAtlas::measure(FontFace f, std::string_view s, float px, float tracking) const {
    float w = 0;
    char32_t prev = 0;
    int n = 0;
    for (size_t i = 0; i < s.size();) {
        const char32_t cp = nextCodepoint(s, i);
        if (prev) w += kerning(f, prev, cp);
        w += glyphOrFallback(f, cp).advance + tracking;
        prev = cp;
        ++n;
    }
    return n == 0 ? 0 : (w - tracking) * px;
}

std::vector<std::string> FontAtlas::wrap(FontFace f, std::string_view s, float px, float maxWidth, float tracking) const {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i < s.size()) {
        const size_t sp = s.find(' ', i);
        const std::string_view word = s.substr(i, sp == std::string_view::npos ? std::string_view::npos : sp - i);
        std::string candidate = line.empty() ? std::string(word) : line + " " + std::string(word);
        if (!line.empty() && measure(f, candidate, px, tracking) > maxWidth) {
            lines.push_back(std::move(line));
            line = std::string(word);
        } else {
            line = std::move(candidate);
        }
        if (sp == std::string_view::npos) break;
        i = sp + 1;
    }
    if (!line.empty()) lines.push_back(std::move(line));
    return lines;
}

}  // namespace mm
