#include "engine/gfx/sprite_batch.hpp"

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
)") + GLSL_VIEW + R"(
out vec2 v_uv;
out vec4 v_color;
void main() {
  vec2 local = (a_corner - 0.5) * i_posSize.zw;
  float c = cos(i_rot), s = sin(i_rot);
  local = vec2(local.x * c - local.y * s, local.x * s + local.y * c);
  gl_Position = worldToClip(i_posSize.xy + local);
  v_uv = mix(i_uv.xy, i_uv.zw, a_corner);
  v_color = i_color;
})";

const char* FS = R"(#version 330 core
uniform sampler2D u_tex;
in vec2 v_uv;
in vec4 v_color;
out vec4 o_color;
void main() {
  vec4 c = texture(u_tex, v_uv) * v_color;
  if (c.a < 0.004) discard;
  o_color = c;
})";

}  // namespace

SpriteBatch::SpriteBatch(gl::GLuint quad, int capacity)
    : shader_(VS, FS, "sprite"), data_(size_t(capacity) * FLOATS), capacity_(capacity) {
    gl::GenVertexArrays(1, &vao_);
    gl::BindVertexArray(vao_);
    bindUnitQuad(quad);
    gl::GenBuffers(1, &buffer_);
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(data_.size() * sizeof(float)), nullptr, gl::DYNAMIC_DRAW);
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

void SpriteBatch::draw(const Texture& tex, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, float rotation) {
    if (&tex != texture_) {
        flush();
        texture_ = &tex;
    }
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
    ++count_;
}

void SpriteBatch::flush() {
    if (count_ == 0 || !texture_ || !camera_) {
        count_ = 0;
        return;
    }
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    gl::BufferSubData(gl::ARRAY_BUFFER, 0, gl::GLsizeiptr(size_t(count_) * FLOATS * sizeof(float)), data_.data());
    shader_.use()
        .setVec2("u_cam", camera_->relX(), camera_->relY())
        .setVec2("u_viewport", float(camera_->viewportWidth()), float(camera_->viewportHeight()))
        .setFloat("u_zoom", float(camera_->zoom))
        .setInt("u_tex", 0);
    texture_->bind(0);
    setBlend(blend_);
    gl::BindVertexArray(vao_);
    gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, count_);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.triangles += count_ * 2;
    count_ = 0;
}

}  // namespace mm
