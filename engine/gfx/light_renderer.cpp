#include "engine/gfx/light_renderer.hpp"

#include <cmath>
#include <string>

namespace mm {
namespace {

const std::string VS = std::string(R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec4 i_light;  // x, y, radius(px), flicker seed
layout(location = 2) in vec4 i_color;  // rgb, intensity
layout(location = 3) in vec2 i_extra;  // flicker amount, shadows
)") + GLSL_VIEW + R"(
uniform float u_time;
out vec2 v_world;
flat out vec3 v_light;
flat out vec3 v_color;
flat out float v_shadows;
void main() {
  vec2 world = i_light.xy + (a_corner * 2.0 - 1.0) * i_light.z;
  gl_Position = worldToClip(world);
  float seed = i_light.w;
  float f = sin(u_time * 11.0 + seed) * 0.5 + sin(u_time * 17.3 + seed * 2.1) * 0.3 + sin(u_time * 4.1 + seed * 0.7) * 0.2;
  v_world = world;
  v_light = vec3(i_light.xy, i_light.z * (1.0 + i_extra.x * 0.03 * f));
  v_color = i_color.rgb * i_color.a * (1.0 + i_extra.x * 0.13 * f);
  v_shadows = i_extra.y;
})";

const char* FS = R"(#version 330 core
uniform sampler2D u_tileInfo;  // r = casts shadow
uniform vec2 u_infoOrigin;     // world px (origin relative) of texel (0,0)
uniform float u_infoSize;
uniform float u_tileSize;
in vec2 v_world;
flat in vec3 v_light;
flat in vec3 v_color;
flat in float v_shadows;
out vec4 o_color;

float occluder(ivec2 t) {
  int n = int(u_infoSize);
  if (t.x < 0 || t.y < 0 || t.x >= n || t.y >= n) return 0.0;
  return texelFetch(u_tileInfo, t, 0).r;
}

void main() {
  float dist = length(v_light.xy - v_world);
  float r = v_light.z;
  if (dist >= r) discard;
  float a = 1.0 - dist / r;
  float att = a * a * (0.35 + 0.65 * a) + 0.12 * smoothstep(0.75, 1.0, a);

  float vis = 1.0;
  if (v_shadows > 0.5) {
    vec2 fragT = (v_world - u_infoOrigin) / u_tileSize;
    vec2 lightT = (v_light.xy - u_infoOrigin) / u_tileSize;
    ivec2 fragTile = ivec2(floor(fragT));
    ivec2 lightTile = ivec2(floor(lightT));
    int steps = int(ceil(length(lightT - fragT) * 3.0));
    for (int i = 1; i < 96; i++) {
      if (i >= steps) break;
      ivec2 t = ivec2(floor(mix(fragT, lightT, float(i) / float(steps))));
      if (t == fragTile || t == lightTile) continue;
      vis *= 1.0 - occluder(t);
      if (vis < 0.02) discard;
    }
  }
  // half scale so the 8-bit buffer can hold 2x over-bright light
  o_color = vec4(v_color * att * vis * 0.5, 1.0);
})";

}  // namespace

LightRenderer::LightRenderer(gl::GLuint quad) : shader_(VS, FS, "light") {
    gl::GenVertexArrays(1, &vao_);
    gl::BindVertexArray(vao_);
    bindUnitQuad(quad);
    gl::GenBuffers(1, &buffer_);
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    auto attr = [](gl::GLuint loc, int size, size_t off) {
        gl::EnableVertexAttribArray(loc);
        gl::VertexAttribPointer(loc, size, gl::FLOAT, gl::FALSE_, FLOATS * 4, reinterpret_cast<const void*>(off));
        gl::VertexAttribDivisor(loc, 1);
    };
    attr(1, 4, 0);
    attr(2, 4, 16);
    attr(3, 2, 32);
    gl::BindVertexArray(0);
}

LightRenderer::~LightRenderer() {
    gl::DeleteBuffers(1, &buffer_);
    gl::DeleteVertexArrays(1, &vao_);
}

void LightRenderer::render(const std::vector<PlacedLight>& lights, const Camera2D& cam, const Texture& tileInfo,
                           float infoOriginX, float infoOriginY, float time) {
    const Bounds b = cam.bounds();
    data_.clear();
    int n = 0;
    for (const PlacedLight& l : lights) {
        const double r = l.radius * TILE_SIZE;
        if (l.x + r < b.x0 || l.x - r > b.x1 || l.y + r < b.y0 || l.y - r > b.y1) continue;
        data_.insert(data_.end(), {
            float(l.x - cam.originX()), float(l.y - cam.originY()), float(r), float(std::fmod(l.x * 0.37 + l.y * 0.71, 100.0)),
            float((l.color >> 16) & 255) / 255.f, float((l.color >> 8) & 255) / 255.f, float(l.color & 255) / 255.f, l.intensity,
            l.flicker, l.shadows ? 1.f : 0.f,
        });
        ++n;
    }
    if (n == 0) return;
    gl::BindBuffer(gl::ARRAY_BUFFER, buffer_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(data_.size() * sizeof(float)), data_.data(), gl::STREAM_DRAW);
    shader_.use()
        .setVec2("u_cam", cam.relX(), cam.relY())
        .setVec2("u_viewport", float(cam.viewportWidth()), float(cam.viewportHeight()))
        .setFloat("u_zoom", float(cam.zoom))
        .setFloat("u_time", time)
        .setVec2("u_infoOrigin", infoOriginX, infoOriginY)
        .setFloat("u_infoSize", float(tileInfo.width()))
        .setFloat("u_tileSize", float(TILE_SIZE))
        .setInt("u_tileInfo", 0);
    tileInfo.bind(0);
    gl::Enable(gl::BLEND);
    gl::BlendFunc(gl::ONE, gl::ONE);
    gl::BindVertexArray(vao_);
    gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, n);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.instances += n;
}

}  // namespace mm
