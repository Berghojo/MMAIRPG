#include "engine/render/atmosphere.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/glsl.hpp"

namespace mm {
namespace {

constexpr double R_PLANET = 6360e3, R_ATMO = 6460e3, H_R = 7994, H_M = 1200;
const Vec3 BETA_R{5.8e-6f, 13.5e-6f, 33.1e-6f};
constexpr float BETA_M = 21e-6f;

const char* FULLSCREEN = R"(#version 450 core
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

const char* LUT_FS = R"(#version 450 core
uniform vec3 u_sun;
uniform float u_sunIntensity;
in vec2 v_uv;
out vec4 o_color;
const float PI = 3.14159265359;
const float RP = 6360e3, RA = 6460e3, HR = 7994.0, HM = 1200.0, G = 0.76;
const vec3 BR = vec3(5.8e-6, 13.5e-6, 33.1e-6);
const vec3 BO = vec3(0.650e-6, 1.881e-6, 0.085e-6);
const float BM = 21e-6;
float ozoneDensity(float h) { return max(0.0, 1.0 - abs(h - 25000.0) / 15000.0); }
bool raySphere(vec3 o, vec3 d, float r, out float t0, out float t1) {
  float b = dot(o, d), c = dot(o, o) - r * r, disc = b * b - c;
  if (disc < 0.0) return false;
  float s = sqrt(disc);
  t0 = -b - s; t1 = -b + s;
  return true;
}
void main() {
  float az = (v_uv.x - 0.5) * 2.0 * PI;
  float el = (v_uv.y - 0.5) * PI;
  vec3 dir = vec3(cos(el) * cos(az), sin(el), cos(el) * sin(az));
  vec3 orig = vec3(0.0, RP + 200.0, 0.0);
  float t0, t1;
  raySphere(orig, dir, RA, t0, t1);
  float tMax = t1;
  float g0, g1;
  if (raySphere(orig, dir, RP, g0, g1) && g0 > 0.0) tMax = g0;
  const int N = 18, NL = 6;
  float seg = tMax / float(N);
  vec3 sumR = vec3(0.0), sumM = vec3(0.0);
  float odR = 0.0, odM = 0.0, odO = 0.0;
  for (int i = 0; i < N; i++) {
    vec3 p = orig + dir * (seg * (float(i) + 0.5));
    float h = length(p) - RP;
    float hr = exp(-h / HR) * seg, hm = exp(-h / HM) * seg, ho = ozoneDensity(h) * seg;
    odR += hr; odM += hm; odO += ho;
    float l0, l1;
    raySphere(p, u_sun, RA, l0, l1);
    float pg0, pg1;
    if (raySphere(p, u_sun, RP, pg0, pg1) && pg0 > 0.0) continue;
    float segL = l1 / float(NL), lR = 0.0, lM = 0.0, lO = 0.0;
    for (int j = 0; j < NL; j++) {
      vec3 q = p + u_sun * (segL * (float(j) + 0.5));
      float hq = length(q) - RP;
      lR += exp(-hq / HR) * segL;
      lM += exp(-hq / HM) * segL;
      lO += ozoneDensity(hq) * segL;
    }
    vec3 tau = BR * (odR + lR) + BM * 1.1 * (odM + lM) + BO * (odO + lO);
    vec3 att = exp(-tau);
    sumR += att * hr;
    sumM += att * hm;
  }
  float mu = dot(dir, u_sun);
  float pR = 3.0 / (16.0 * PI) * (1.0 + mu * mu);
  float pM = 3.0 / (8.0 * PI) * ((1.0 - G * G) * (1.0 + mu * mu)) / ((2.0 + G * G) * pow(max(1.0 + G * G - 2.0 * G * mu, 1e-4), 1.5));
  vec3 L = u_sunIntensity * (sumR * BR * pR + sumM * BM * pM);
  float twilight = smoothstep(0.18, -0.10, u_sun.y) * smoothstep(-0.26, -0.02, u_sun.y);
  L += vec3(0.018, 0.014, 0.042) * twilight * (0.35 + 0.65 * pow(1.0 - abs(dir.y), 2.5));
  if (tMax < t1) L = L * 0.55 + vec3(0.02, 0.022, 0.018) * max(u_sun.y + 0.1, 0.0) * u_sunIntensity * 0.04;
  o_color = vec4(L, 1.0);
})";

TextureDesc atmosphereLutDesc() {
    TextureDesc d;
    d.width = 256;
    d.height = 128;
    d.levels = 0;
    d.format = gl::RGBA16F;
    d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    d.wrap = gl::CLAMP_TO_EDGE;
    return d;
}

}  // namespace

Atmosphere::Atmosphere() : lut_(atmosphereLutDesc()) {
    gl::TextureParameteri(lut_.id(), gl::TEXTURE_WRAP_S, gl::GLint(gl::REPEAT));
    target_.attachColor(0, lut_);
    target_.setDrawBuffer(true);
    shader_ = std::make_unique<Shader>(FULLSCREEN, LUT_FS, "atmosphere-lut");
    gl::CreateVertexArrays(1, &vao_);
}

Atmosphere::~Atmosphere() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

bool Atmosphere::update(Vec3 sunDir, bool force) {
    if (!force && dot(sunDir, lastSun_) > 0.99998f) return false;
    lastSun_ = sunDir;
    target_.bind(256, 128);
    gl::Disable(gl::DEPTH_TEST);
    setBlend(BlendMode::None);
    shader_->use().setVec3("u_sun", sunDir.x, sunDir.y, sunDir.z).setFloat("u_sunIntensity", SUN_INTENSITY);
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
    lut_.generateMips();
    return true;
}

Vec3 Atmosphere::sunRadiance(Vec3 sun) {
    // optical depth from the ground towards the sun
    const double ox = 0, oy = R_PLANET + 200, oz = 0;
    const double b = oy * sun.y, c = oy * oy - R_ATMO * R_ATMO;
    const double t1 = -b + std::sqrt(b * b - c);
    double odR = 0, odM = 0;
    const int N = 32;
    for (int i = 0; i < N; ++i) {
        const double t = t1 * (i + 0.5) / N;
        const double px = ox + sun.x * t, py = oy + sun.y * t, pz = oz + sun.z * t;
        const double h = std::sqrt(px * px + py * py + pz * pz) - R_PLANET;
        if (h < 0) return {0, 0, 0};
        odR += std::exp(-h / H_R) * t1 / N;
        odM += std::exp(-h / H_M) * t1 / N;
    }
    const float horizon = float(std::clamp((sun.y + 0.02) / 0.06, 0.0, 1.0));  // sun disk sinking below the horizon
    auto ch = [&](float br) { return float(std::exp(-(br * odR + BETA_M * 1.1 * odM))) * SUN_INTENSITY * horizon; };
    return {ch(BETA_R.x), ch(BETA_R.y), ch(BETA_R.z)};
}

}  // namespace mm
