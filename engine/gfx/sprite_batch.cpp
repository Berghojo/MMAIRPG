#include "engine/gfx/sprite_batch.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace mm {
namespace {

const std::string VS = std::string(R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec4 i_posSize;  // centre xy, size wh (world px, origin relative)
layout(location = 2) in vec4 i_uv;
layout(location = 3) in float i_rot;
layout(location = 4) in vec4 i_color;
layout(location = 5) in vec4 i_color2;
layout(location = 6) in float i_mode;
layout(location = 7) in vec4 i_params;
)") + GLSL_VIEW + R"(
out vec2 v_uv;
out vec4 v_color;
out vec2 v_local;  // px from the quad centre, before rotation (shape mode)
flat out vec4 v_color2;
flat out vec4 v_params;
flat out vec2 v_size;
flat out int v_mode;
void main() {
  vec2 local = (a_corner - 0.5) * i_posSize.zw;
  v_local = local * sign(i_posSize.zw);
  float c = cos(i_rot), s = sin(i_rot);
  local = vec2(local.x * c - local.y * s, local.x * s + local.y * c);
  gl_Position = worldToClip(i_posSize.xy + local);
  v_uv = mix(i_uv.xy, i_uv.zw, a_corner);
  v_color = i_color;
  v_color2 = i_color2;
  v_params = i_params;
  v_size = abs(i_posSize.zw);
  v_mode = int(i_mode + 0.5);
})";

const char* FS = R"(#version 330 core
uniform sampler2D u_tex;
in vec2 v_uv;
in vec4 v_color;
in vec2 v_local;
flat in vec4 v_color2;
flat in vec4 v_params;
flat in vec2 v_size;
flat in int v_mode;
out vec4 o_color;

// `top` over `bottom`, both straight alpha
vec4 over(vec4 top, vec4 bottom) {
  float a = top.a + bottom.a * (1.0 - top.a);
  return vec4(a > 0.0 ? (top.rgb * top.a + bottom.rgb * bottom.a * (1.0 - top.a)) / a : top.rgb, a);
}

void main() {
  vec4 c;
  if (v_mode == 1) {
    // signed distance glyph: params = outline width, dilate, softness (px), atlas px per distance unit
    float v = texture(u_tex, v_uv).r;
    vec2 texel = vec2(textureSize(u_tex, 0));
    float atlasPerPx = 0.5 * (length(dFdx(v_uv * texel)) + length(dFdy(v_uv * texel)));
    float d = (v - 0.5) * v_params.w / max(atlasPerPx, 1e-4) + v_params.y;  // screen px, > 0 inside
    float w = max(v_params.z, 1.0);
    float fill = smoothstep(-0.5 * w, 0.5 * w, d);
    float outer = smoothstep(-0.5 * w, 0.5 * w, d + v_params.x);
    c = over(vec4(v_color.rgb, v_color.a * fill), vec4(v_color2.rgb, v_color2.a * outer * step(0.001, v_params.x)));
  } else if (v_mode == 2) {
    // rounded box: params = corner radius, border width, softness, bottom gradient; uv.x = pie sweep (< 0: none)
    float soft = max(v_params.z, 1.0);
    vec2 halfBox = max(0.5 * v_size - vec2(max(soft - 1.0, 0.0)), vec2(0.5));
    float r = min(v_params.x, min(halfBox.x, halfBox.y));
    vec2 q = abs(v_local) - halfBox + r;
    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;  // < 0 inside
    float cover = 1.0 - smoothstep(-0.5 * soft, 0.5 * soft, d);
    float t = clamp(v_local.y / max(2.0 * halfBox.y, 1.0) + 0.5, 0.0, 1.0);
    vec4 fill = vec4(v_color.rgb * mix(1.0, v_params.w, t), v_color.a);
    float bw = v_params.y;
    float band = bw > 0.0 ? smoothstep(-bw - 0.5, -bw + 0.5, d) : 0.0;
    c = mix(fill, v_color2, band);
    c.a *= cover;
    if (v_uv.x >= 0.0) {
      // clockwise from 12 o'clock; anti-aliased over about one pixel at the sweep's radius
      float ang = atan(v_local.x, -v_local.y) / 6.2831853 + (v_local.x < 0.0 ? 1.0 : 0.0);
      float px = (v_uv.x - ang) * 6.2831853 * max(length(v_local), 1.0);
      c.a *= v_uv.x >= 1.0 ? 1.0 : clamp(px + 0.5, 0.0, 1.0);
    }
  } else {
    c = texture(u_tex, v_uv) * v_color;
  }
  if (c.a < 0.004) discard;
  o_color = c;
})";

/** 1x1 opaque white: untextured shapes and rects sample it. */
std::unique_ptr<Texture> whiteTexture() {
    const uint32_t w = 0xffffffffu;
    return std::make_unique<Texture>(1, 1, TexFormat::RGBA8, TexFilter::Nearest, &w);
}

}  // namespace

SpriteBatch::SpriteBatch(gl::GLuint quad, int capacity)
    : shader_(VS, FS, "sprite"), white_(whiteTexture()), data_(size_t(capacity) * FLOATS), capacity_(capacity) {
    gl::GenVertexArrays(1, &vao_);
    gl::BindVertexArray(vao_);
    bindUnitQuad(quad);
    gl::GenBuffers(1, &buffer_);
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(data_.size() * sizeof(float)), nullptr, gl::STREAM_DRAW);
    const gl::GLsizei stride = FLOATS * 4;
    auto attr = [&](gl::GLuint loc, int size, gl::GLenum type, bool norm, size_t off) {
        gl::EnableVertexAttribArray(loc);
        gl::VertexAttribPointer(loc, size, type, norm ? gl::TRUE_ : gl::FALSE_, stride, reinterpret_cast<const void*>(off));
        gl::VertexAttribDivisor(loc, 1);
    };
    attr(1, 4, gl::FLOAT, false, 0);
    attr(2, 4, gl::FLOAT, false, 16);
    attr(3, 1, gl::FLOAT, false, 32);
    attr(4, 4, gl::UNSIGNED_BYTE, true, 36);
    attr(5, 4, gl::UNSIGNED_BYTE, true, 40);
    attr(6, 1, gl::FLOAT, false, 44);
    attr(7, 4, gl::FLOAT, false, 48);
    gl::BindVertexArray(0);
}

SpriteBatch::~SpriteBatch() {
    gl::DeleteBuffers(1, &buffer_);
    gl::DeleteVertexArrays(1, &vao_);
}

void SpriteBatch::begin(const Camera2D& camera) {
    camera_ = &camera;
    count_ = 0;
    texture_ = nullptr;
    blend_ = BlendMode::Alpha;
}

void SpriteBatch::setBlend(BlendMode mode) {
    if (mode != blend_) {
        flush();
        blend_ = mode;
    }
}

void SpriteBatch::push(const Texture* tex, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, float rotation,
                       uint32_t color2, int mode, const std::array<float, 4>& params) {
    if (tex && tex != texture_) {  // shapes (tex == nullptr) ride along with whatever texture is bound
        flush();
        texture_ = tex;
    }
    if (!texture_) texture_ = white_.get();
    if (count_ >= capacity_) flush();
    double x = cx - camera_->originX();
    double y = cy - camera_->originY();
    if (pixelSnap && rotation == 0) {
        const double z = camera_->zoom;
        x = std::round(x * z) / z;
        y = std::round(y * z) / z;
    }
    float* f = &data_[size_t(count_) * FLOATS];
    f[0] = float(x);
    f[1] = float(y);
    f[2] = w;
    f[3] = h;
    f[4] = uv[0];
    f[5] = uv[1];
    f[6] = uv[2];
    f[7] = uv[3];
    f[8] = rotation;
    std::memcpy(&f[9], &color, 4);
    std::memcpy(&f[10], &color2, 4);
    f[11] = float(mode);
    std::copy(params.begin(), params.end(), &f[12]);
    ++count_;
}

void SpriteBatch::draw(const Texture& tex, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, float rotation) {
    push(&tex, cx, cy, w, h, uv, color, rotation, 0, Textured, {0, 0, 0, 0});
}

void SpriteBatch::glyph(const Texture& atlas, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, const SdfStyle& s) {
    push(&atlas, cx, cy, w, h, uv, color, 0, s.outline, Sdf, {s.outlineWidth, s.dilate, s.softness, s.unitsPerValue});
}

void SpriteBatch::shape(float x, float y, float w, float h, const ShapeStyle& s, float rotation) {
    if (w <= 0 || h <= 0) return;
    const float grow = std::max(s.softness - 1.0f, 0.0f);  // a blurred edge needs room outside the box
    const bool snap = pixelSnap;
    pixelSnap = false;  // shapes are anti-aliased: keep sub-pixel positions (bars fill smoothly)
    push(nullptr, double(x + w / 2), double(y + h / 2), w + 2 * grow, h + 2 * grow, {s.sweep, 0, s.sweep, 0}, s.fill, rotation, s.border, Shape,
         {s.radius, s.borderWidth, s.softness, s.gradient});
    pixelSnap = snap;
}

void SpriteBatch::clip(float x, float y, float w, float h) {
    flush();
    const float left = std::floor(x), top = std::floor(y), right = std::ceil(x + w), bottom = std::ceil(y + h);
    gl::Enable(gl::SCISSOR_TEST);
    gl::Scissor(gl::GLint(left), gl::GLint(float(camera_->viewportHeight()) - bottom), gl::GLsizei(right - left), gl::GLsizei(bottom - top));
}

void SpriteBatch::unclip() {
    flush();
    gl::Disable(gl::SCISSOR_TEST);
}

void SpriteBatch::flush() {
    if (count_ == 0 || !texture_ || !camera_) {
        count_ = 0;
        return;
    }
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(data_.size() * sizeof(float)), nullptr, gl::STREAM_DRAW);
    gl::BufferSubData(gl::ARRAY_BUFFER, 0, gl::GLsizeiptr(size_t(count_) * FLOATS * sizeof(float)), data_.data());
    shader_.use()
        .setVec2("u_cam", camera_->relX(), camera_->relY())
        .setVec2("u_viewport", float(camera_->viewportWidth()), float(camera_->viewportHeight()))
        .setFloat("u_zoom", float(camera_->zoom))
        .setInt("u_tex", 0);
    texture_->bind(0);
    mm::setBlend(blend_);
    gl::BindVertexArray(vao_);
    gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, count_);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.triangles += count_ * 2;
    count_ = 0;
}

}  // namespace mm
