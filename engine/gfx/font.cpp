#include "engine/gfx/font.hpp"

#include <cmath>
#include <vector>

namespace mm {
namespace {

struct Glyph {
    char32_t cp;
    const char* rows[7];
};

// clang-format off
const Glyph GLYPHS[] = {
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
    {U' ', {"     ","     ","     ","     ","     ","     ","     "}},
};
// clang-format on

constexpr int CELL_W = 6, CELL_H = 8, COLS = 16;

char32_t normalize(char32_t c) {
    if (c >= U'a' && c <= U'z') return c - 32;
    if (c == U'ä') return U'Ä';
    if (c == U'ö') return U'Ö';
    if (c == U'ü') return U'Ü';
    return c;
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

PixelFont::PixelFont() {
    const int count = int(std::size(GLYPHS));
    const int rows = (count + COLS - 1) / COLS;
    const int w = COLS * CELL_W, h = rows * CELL_H;
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4, 0);
    for (int g = 0; g < count; ++g) {
        const int ox = (g % COLS) * CELL_W, oy = (g / COLS) * CELL_H;
        for (int y = 0; y < GLYPH_H; ++y)
            for (int x = 0; x < GLYPH_W; ++x)
                if (GLYPHS[g].rows[y][x] == '#') {
                    const size_t i = (size_t(oy + y) * size_t(w) + size_t(ox + x)) * 4;
                    px[i] = px[i + 1] = px[i + 2] = px[i + 3] = 255;
                }
        glyphs_[GLYPHS[g].cp] = {float(ox) / w, float(oy) / h, float(ox + GLYPH_W) / w, float(oy + GLYPH_H) / h};
    }
    texture_ = std::make_unique<Texture>(w, h, TexFormat::RGBA8, TexFilter::Nearest, px.data());
}

float PixelFont::measure(std::string_view s, float scale) const {
    int n = 0;
    for (size_t i = 0; i < s.size();) {
        nextCodepoint(s, i);
        ++n;
    }
    return n == 0 ? 0 : (n * ADVANCE - 1) * scale;
}

void PixelFont::draw(SpriteBatch& batch, std::string_view s, double x, double y, float scale, uint32_t color, Align align,
                     uint32_t shadow) const {
    const float width = measure(s, scale);
    double cx = align == Align::Left ? x : align == Align::Center ? x - width / 2 : x - width;
    cx = std::floor(cx / scale) * scale;  // keep glyph pixels on the grid
    const float gw = GLYPH_W * scale, gh = GLYPH_H * scale;
    const UvRect& fallback = glyphs_.at(U'?');
    const bool prevSnap = batch.pixelSnap;
    batch.pixelSnap = false;  // glyph edges are already on the grid
    for (size_t i = 0; i < s.size();) {
        const char32_t cp = normalize(nextCodepoint(s, i));
        if (cp != U' ') {
            auto it = glyphs_.find(cp);
            const UvRect& uv = it == glyphs_.end() ? fallback : it->second;
            const double gx = cx + gw / 2, gy = y + gh / 2;
            if (shadow) batch.draw(*texture_, gx + scale, gy + scale, gw, gh, uv, shadow);
            batch.draw(*texture_, gx, gy, gw, gh, uv, color);
        }
        cx += ADVANCE * scale;
    }
    batch.pixelSnap = prevSnap;
}

}  // namespace mm
