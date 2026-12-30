#pragma once
#include <string>

#include "engine/render/glsl.hpp"

namespace mm::shaders {

constexpr int EFFECT_GRID_U = 32, EFFECT_GRID_V = 8;
constexpr int EFFECT_VERTICES = EFFECT_GRID_U * EFFECT_GRID_V * 6;

inline const std::string EFFECT_KINDS = R"(
const int RUNE = 0, CRACK = 1, WAVE = 2, DOME = 3, SLASH = 4, PILLAR = 5, ORB = 6, GEAR = 7, SPIRAL = 8, SMOKE = 9, STAR = 10, STREAK = 11, GHOST = 12, RAYS = 13, CROSS = 14, MOON = 15, BRUSH = 16, FLARE = 17, ORBIT = 18, ELEMENT = 19, MAGMA = 20, FLAME = 21, ICE_SHEET = 22, STREAM = 23, BLOOD_POOL = 24, HOLY_GROUND = 25, BOLT = 26, ECLIPSE = 27;
const int STORM = 0, FIRE = 1, NATURE = 2, SHADOW = 3, FROST = 4, STEAM = 5, QUAKE = 6, HOLY = 7, BLOOD = 8, RADIANT = 9, TECH = 10, WIND = 11, WATER = 12, CLOSED_RIBBON = 16;
const float PI2 = 6.2831853;
)";

inline const std::string EFFECT_VS = glsl::HEADER + EFFECT_KINDS + R"(
layout(location = 0) in vec4 i_posSize;
layout(location = 1) in vec4 i_upYaw;
layout(location = 2) in vec4 i_color;
layout(location = 3) in vec4 i_accentAge;
layout(location = 4) in vec4 i_form;
out vec2 v_uv;
out vec3 v_normal;
out vec3 v_world;
out float v_z;
flat out vec4 v_color;
flat out vec4 v_accentAge;
flat out vec4 v_form;
flat out vec3 v_side;
flat out vec3 v_forward;
flat out float v_length;
const ivec2 GRID = ivec2(32, 8);
const ivec2 CORNERS[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 0), ivec2(1, 1), ivec2(0, 1));
const float GROUND_LIFT = 0.05;
float swayOf(int element) { return element == TECH || element == RADIANT ? 0.0 : 0.14; }
void main() {
  int quad = gl_VertexID / 6;
  ivec2 cell = ivec2(quad % GRID.x, quad / GRID.x);
  vec2 corner = vec2(CORNERS[gl_VertexID % 6]);
  vec2 uv = (vec2(cell) + corner) / vec2(GRID);
  int kind = int(i_form.x + 0.5);
  float height = i_form.y, span = i_form.z, size = i_posSize.w;
  vec3 up = normalize(i_upYaw.xyz);
  vec3 heading = vec3(sin(i_upYaw.w), 0.0, cos(i_upYaw.w));
  vec3 forward = normalize(heading - up * dot(heading, up));
  vec3 side = cross(up, forward);
  vec3 toCamera = normalize(u_camPos.xyz - i_posSize.xyz);
  vec3 cameraRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 cameraUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec2 c = uv * 2.0 - 1.0;
  vec3 offset = (cameraRight * c.x + cameraUp * c.y) * size;
  vec3 normal = toCamera;
  if (kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE || kind == MAGMA || kind == ICE_SHEET || kind == BLOOD_POOL || kind == HOLY_GROUND) {
    offset = (side * c.x + forward * c.y) * size + up * GROUND_LIFT;
    normal = up;
  } else if (kind == DOME) {
    float around = uv.x * PI2, rise = uv.y * PI2 * 0.25;
    normal = (side * sin(around) + forward * cos(around)) * cos(rise) + up * sin(rise);
    offset = (normal - up * sin(rise)) * size + up * sin(rise) * height;
  } else if (kind == SLASH) {
    float angle = (uv.x - 0.5) * span;
    vec3 across = side * cos(height) + up * sin(height);
    float taper = sin(uv.x * PI2 * 0.5);
    offset = (forward * cos(angle) + across * sin(angle)) * size * mix(1.0 - 0.42 * taper, 1.0, uv.y);
    normal = normalize(cross(forward, across));
  } else if (kind == BRUSH) {
    float angle = height + (uv.x - 0.5) * span;
    float along = span < 0.0 ? 1.0 - uv.x : uv.x;
    float belly = pow(max(sin(PI2 * 0.5 * pow(along, 1.35)), 0.0), 0.7);
    offset = (forward * cos(angle) + side * sin(angle)) * size * mix(1.0 - 0.3 * belly, 1.0 + 0.04 * belly, uv.y);
    normal = up;
  } else if (kind == PILLAR || kind == GHOST || kind == FLAME || kind == BOLT) {
    vec3 flatRight = normalize(cross(up, toCamera));
    offset = flatRight * c.x * size + up * uv.y * height;
  } else if (kind == FLARE) {
    float around = uv.x * PI2;
    normal = side * sin(around) + forward * cos(around);
    offset = normal * size * (1.0 + 0.1 * uv.y) + up * (uv.y * height + 0.02);
  } else if (kind == ORBIT) {
    bool closed = int(span + 0.5) >= CLOSED_RIBBON;
    float around = -uv.x * PI2 * (closed ? 1.0 : 0.82);
    float taper = closed ? 1.0 : smoothstep(0.0, 0.1, uv.x) * pow(1.0 - uv.x, 0.55);
    float drift = closed ? 0.0 : sin(uv.x * 5.0 + i_form.w * 9.0 + u_time * 2.0) * 0.1 * uv.x;
    normal = side * sin(around) + forward * cos(around);
    offset = normal * size * (1.0 + drift) + up * (c.y * height * taper + drift * size);
  } else if (kind == STREAM) {
    float bow = sin(uv.y * PI2 * 0.5);
    float sway = swayOf(int(span + 0.5)) * bow * height * sin(i_form.w * 17.0);
    offset = up * uv.y * height + normalize(cross(up, toCamera)) * (c.x * size + sway) + vec3(0.0, abs(sway), 0.0);
  } else if (kind == GEAR || kind == ECLIPSE) {
    offset = (side * c.x + up * c.y) * size;
    normal = forward;
  } else if (kind == RAYS) {
    float around = uv.x * PI2;
    normal = side * sin(around) + forward * cos(around);
    offset = normal * size + up * uv.y * height;
  } else if (kind == SPIRAL) {
    int strand = cell.y / 4;
    float v = (float(cell.y % 4) + corner.y) / 4.0;
    bool funnel = span < 0.0;
    float turns = abs(span);
    float swirl = funnel ? -u_time * 8.5 + i_form.w * PI2 : u_time * 5.0;
    float angle = uv.x * turns * PI2 + float(strand) * PI2 * 0.5 + swirl;
    vec3 outward = side * sin(angle) + forward * cos(angle);
    float rScale = funnel ? mix(0.24, 1.35, pow(uv.x, 0.85)) : (1.0 - 0.25 * uv.x);
    float sway = funnel ? sin(uv.x * 6.0 - u_time * 4.5 + i_form.w * 5.0) * 0.07 * size : 0.0;
    float ribbonH = funnel ? mix(0.14, 0.44, sin(uv.x * PI2 * 0.5)) * (0.65 + 0.35 * clamp(size * 0.4, 0.0, 2.0)) : 0.14;
    offset = outward * (size * rScale + sway) + up * (uv.x * height + (v - 0.5) * ribbonH);
    normal = outward;
    uv.y = v;
  } else if (kind == STREAK) {
    vec3 thin = normalize(cross(forward, toCamera));
    offset = -forward * uv.x * height + thin * c.y * size;
  }
  vec3 world = i_posSize.xyz + offset;
  v_uv = uv;
  v_normal = normal;
  v_world = world;
  v_color = i_color;
  v_accentAge = i_accentAge;
  v_form = i_form;
  v_side = side;
  v_forward = forward;
  v_length = size * PI2 * (int(span + 0.5) >= CLOSED_RIBBON ? 0.5 : 0.82);
  if (kind == STREAM) v_length = height;
  if (kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE || kind == MAGMA || kind == ICE_SHEET || kind == BLOOD_POOL || kind == HOLY_GROUND || kind == SMOKE) v_form.y = size;
  gl_Position = u_viewProj * vec4(world, 1.0);
  v_z = gl_Position.w;
}
)";

inline const std::string EFFECT_FS = glsl::HEADER + EFFECT_KINDS + R"(
layout(binding = 3) uniform sampler2D u_depth;
in vec2 v_uv;
in vec3 v_normal;
in vec3 v_world;
in float v_z;
flat in vec4 v_color;
flat in vec4 v_accentAge;
flat in vec4 v_form;
flat in vec3 v_side;
flat in vec3 v_forward;
flat in float v_length;
layout(binding = 4) uniform sampler2D u_behind;
uniform float u_bendsAir;
out vec4 o_color;
float fxHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float fxNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(fxHash(i), fxHash(i + vec2(1.0, 0.0)), f.x), mix(fxHash(i + vec2(0.0, 1.0)), fxHash(i + vec2(1.0)), f.x), f.y);
}
float fxCloud(vec2 p) { return fxNoise(p) * 0.55 + fxNoise(p * 2.1 + 7.3) * 0.3 + fxNoise(p * 4.3 + 1.7) * 0.15; }
const mat2 OCTAVE = mat2(1.6, 1.2, -1.2, 1.6);
float ridged(vec2 p) {
  float sum = 0.0, share = 0.5, last = 1.0;
  for (int k = 0; k < 4; k++) {
    float crest = 1.0 - abs(2.0 * fxNoise(p) - 1.0);
    crest *= crest * last;
    sum += crest * share;
    last = clamp(crest * 1.6, 0.0, 1.0);
    share *= 0.55;
    p = OCTAVE * p + 5.7;
  }
  return sum;
}
vec4 blackSun(vec2 c, float seed) {
  const float LIMB = 0.27;
  float r = length(c), beyond = r - LIMB, soft = max(fwidth(r), 0.002);
  vec2 dir = c / max(r, 1e-4);
  float slow = u_time * 0.07;
  float reach = 0.16 + 0.75 * pow(fxNoise(dir * 1.7 + seed + slow), 2.0) + 0.12 * fxNoise(dir * 5.0 - slow * 2.0);
  float fine = ridged(dir * 7.0 + r * 0.9 - slow * 1.4 + seed), hair = ridged(dir * 23.0 + r * 1.6 + slow * 2.2);
  float ray = pow(clamp(0.35 * fine + 0.95 * fine * hair, 0.0, 1.0), 1.5);
  float outside = smoothstep(-soft, soft, beyond), away = max(beyond, 0.0), rim = smoothstep(1.0, 0.72, r);
  float falling = exp(-away / max(reach * 0.42, 0.02));
  float corona = ray * falling * 3.4 + exp(-away * 24.0) * 0.45;
  float limb = exp(-pow(beyond / (0.008 + soft), 2.0));
  float bead = pow(max(dot(dir, vec2(sin(slow * 3.0 + 0.7), cos(slow * 3.0 + 0.7))), 0.0), 90.0);
  vec3 cool = vec3(0.42, 0.012, 0.018), warm = vec3(1.0, 0.13, 0.035), white = vec3(1.0, 0.66, 0.36);
  vec3 hue = mix(cool, warm, smoothstep(0.0, 0.55, corona * falling));
  hue = mix(hue, white, smoothstep(0.7, 1.7, corona * falling + limb * 0.8));
  vec3 light = hue * corona * outside * 2.1 + white * limb * (0.9 + 3.2 * bead) + warm * bead * exp(-abs(beyond) * 20.0) * 1.1;
  float cover = max((1.0 - outside) * 0.97, 0.48 * falling * outside);
  return vec4(light * rim, cover * rim);
}
float sceneDistance() { return u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7); }
float line(float d, float width) {
  float soft = max(fwidth(d), 1e-4);
  return 1.0 - smoothstep(width - soft, width + soft, abs(d));
}
float inside(float d) {
  float soft = max(fwidth(d), 1e-4);
  return 1.0 - smoothstep(-soft, soft, d);
}
float gearEdge(float r, float angle, float teeth, float radius, float depth) {
  return r - radius - depth * smoothstep(-0.35, 0.35, sin(angle * teeth));
}
vec2 hexCell(vec2 p, out vec2 id) {
  const vec2 s = vec2(1.0, 1.7320508);
  vec4 hc = floor(vec4(p, p - vec2(0.5, 1.0)) / s.xyxy) + 0.5;
  vec4 h = vec4(p - hc.xy * s, p - (hc.zw + 0.5) * s);
  bool first = dot(h.xy, h.xy) < dot(h.zw, h.zw);
  id = first ? hc.xy : hc.zw + 0.5;
  return first ? h.xy : h.zw;
}
float crescentEdge(vec2 p, float radius, vec2 shade, float shadeRadius) {
  return max(length(p) - radius, shadeRadius - length(p - shade));
}
float hexEdge(vec2 p) {
  p = abs(p);
  return 0.5 - max(dot(p, vec2(0.5, 0.8660254)), p.x);
}
vec2 turned(vec2 p, float by) { return mat2(cos(by), -sin(by), sin(by), cos(by)) * p; }
vec2 sunkenPoint(vec2 c, float metres) {
  const float STEEPEST = 0.35, FARTHEST = 0.35;
  vec3 up = normalize(v_normal), view = normalize(v_world - u_camPos.xyz);
  vec2 shift = vec2(dot(view, v_side), dot(view, v_forward)) / max(-dot(view, up), STEEPEST) * metres / max(v_form.y, 0.1);
  float far = length(shift);
  return c + shift * min(1.0, FARTHEST / max(far, 1e-5));
}
float drawnIn(float angle, float age) {
  const float STROKE = 0.16;
  return 1.0 - smoothstep(-0.02, 0.02, (angle / PI2 + 0.5) - age / STROKE * 1.05);
}
float tornAway(vec2 c, float age, float seed) { return smoothstep(-0.05, 0.05, fxCloud(c * 6.0 + seed) - smoothstep(0.6, 1.0, age) * 1.1 + 0.05); }
float glyphBand(float r, float angle, float radius, float height, float count, float seed) {
  float place = fract(angle / PI2) * count, which = floor(place);
  vec2 g = vec2((fract(place) - 0.5) * PI2 * radius / count, r - radius) / height;
  float a = fxHash(vec2(which, seed)), b = fxHash(vec2(seed + 3.1, which)), width = 0.055;
  float d = abs(g.x + (a < 0.5 ? 0.18 : -0.18)) - width;
  d = max(d, abs(g.y) - 0.36);
  float across = max(abs(g.y - (b - 0.5) * 0.55) - width, abs(g.x) - 0.3);
  float slant = max(abs(g.x * (a < 0.35 ? 0.8 : -0.8) + g.y * 0.6) - width, length(g) - 0.38);
  float dot_ = length(g - vec2(a - 0.5, 0.5 - b) * 0.6) - 0.09;
  return inside(min(min(d, across), b > 0.45 ? slant : dot_));
}
float segment(vec2 p, vec2 a, vec2 b) {
  vec2 pa = p - a, ba = b - a;
  return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0));
}
float starFigure(vec2 p, int points, int skip, float radius) {
  float d = 1e3;
  for (int i = 0; i < points; i++) {
    float from = float(i) / float(points) * PI2, to = float(i + skip) / float(points) * PI2;
    d = min(d, segment(p, vec2(sin(from), cos(from)) * radius, vec2(sin(to), cos(to)) * radius));
  }
  return d;
}
float sealFigure(vec2 p, int motif) {
  const int GEARS = 0, PETALS = 1, BLADES = 2, RETICLE = 3;
  float r = length(p), angle = atan(p.x, p.y), hub = line(r - 0.2, 0.012);
  if (motif == GEARS) return line(starFigure(p, 6, 2, 0.8), 0.009) + line(starFigure(p, 6, 1, 0.5), 0.011) + line(gearEdge(r, angle, 12.0, 0.27, 0.045), 0.012) + hub * 0.6;
  if (motif == PETALS) {
    float petals = line(r - 0.78 * sqrt(abs(cos(angle * 3.0))), 0.012) + 0.6 * line(r - 0.52 * sqrt(abs(sin(angle * 3.0))), 0.009);
    float plus = min(max(abs(p.x) - 0.15, abs(p.y) - 0.05), max(abs(p.y) - 0.15, abs(p.x) - 0.05));
    return petals * step(0.12, r) + inside(plus) + hub;
  }
  if (motif == BLADES) {
    float sector = PI2 / 7.0, off = (fract(angle / sector) - 0.5) * sector;
    float blade = abs(sin(off + 0.35 * (r - 0.5)) * r) - 0.055 * smoothstep(0.78, 0.45, r) * smoothstep(0.22, 0.4, r);
    return line(starFigure(p, 7, 3, 0.8), 0.008) + 0.8 * inside(blade) * step(0.24, r) * step(r, 0.76) + hub;
  }
  if (motif == RETICLE) {
    float hair = line(min(abs(p.x), abs(p.y)), 0.009) * step(0.27, r) * step(r, 0.8);
    float ticks = line(sin(angle * 24.0) * r / 24.0, 0.006) * step(0.68, r) * step(r, 0.8);
    float brackets = line(r - 0.55, 0.018) * step(0.35, abs(fract(angle / PI2 * 4.0) - 0.5));
    return hair + ticks + brackets + line(r - 0.4, 0.007) + inside(r - 0.045) + hub;
  }
  return hub;
}
float zigzag(float along, float tick) {
  float cell = floor(along);
  return mix(fxHash(vec2(cell, tick)), fxHash(vec2(cell + 1.0, tick)), fract(along)) - 0.5;
}
float warped(vec2 p, float by) {
  vec2 q = vec2(fxCloud(p + 3.1), fxCloud(p + 11.7)) - 0.5;
  return fxCloud(p + q * by);
}
float filament(float d, float width) { return width / (abs(d) + width * 0.5); }
vec3 heat(int element, float t) {
  vec3 deep = vec3(0.26, 0.012, 0.0), mid = vec3(1.9, 0.27, 0.008), hot = vec3(3.7, 1.7, 0.3);
  if (element == STORM) deep = vec3(0.015, 0.05, 0.42), mid = vec3(0.1, 0.85, 2.3), hot = vec3(2.4, 3.1, 4.0);
  if (element == NATURE) deep = vec3(0.0, 0.16, 0.06), mid = vec3(0.16, 1.38, 0.34), hot = vec3(2.0, 3.1, 1.15);
  if (element == SHADOW) deep = vec3(0.02, 0.0, 0.05), mid = vec3(0.62, 0.05, 1.7), hot = vec3(2.6, 1.3, 3.8);
  if (element == FROST) deep = vec3(0.03, 0.16, 0.42), mid = vec3(0.28, 0.95, 2.0), hot = vec3(2.6, 3.2, 3.7);
  if (element == STEAM) deep = vec3(0.24, 0.30, 0.36), mid = vec3(0.92, 0.96, 1.0), hot = vec3(2.3, 2.55, 2.8);
  if (element == BLOOD) deep = vec3(0.14, 0.002, 0.006), mid = vec3(1.18, 0.03, 0.05), hot = vec3(2.8, 0.52, 0.45);
  if (element == RADIANT) deep = vec3(0.32, 0.16, 0.03), mid = vec3(1.38, 1.0, 0.36), hot = vec3(2.45, 2.1, 1.35);
  if (element == TECH) deep = vec3(0.0, 0.1, 0.22), mid = vec3(0.08, 1.18, 1.65), hot = vec3(2.0, 3.0, 3.4);
  if (element == QUAKE) deep = vec3(0.14, 0.08, 0.035), mid = vec3(0.78, 0.44, 0.18), hot = vec3(2.15, 1.38, 0.65);
  if (element == WIND) deep = vec3(0.10, 0.26, 0.26), mid = vec3(0.55, 1.12, 1.05), hot = vec3(1.9, 2.8, 2.7);
  if (element == WATER) deep = vec3(0.0, 0.07, 0.24), mid = vec3(0.04, 0.52, 1.25), hot = vec3(1.2, 2.5, 3.0);
  if (element == HOLY) deep = vec3(0.28, 0.16, 0.04), mid = vec3(1.45, 1.12, 0.48), hot = vec3(2.55, 2.25, 1.55);
  return t < 0.5 ? mix(deep, mid, t * 2.0) : mix(mid, hot, t * 2.0 - 1.0);
}
vec2 ribbonEnergy(int element, float metres, float y, float strength, float seed) {
  if (element == WIND) element = STEAM;
  if (element == WATER) element = BLOOD;
  float window = 1.0 - y * y;
  window *= window;
  float flow = metres * 1.3 + u_time * 5.0 + seed * 19.0;
  float strands = fxNoise(vec2(flow * 0.7, y * 5.0 + seed * 7.0)) * 0.6 + fxNoise(vec2(flow * 1.6, y * 12.0)) * 0.4;
  if (element == STORM) {
    float tick = floor(u_time * 20.0 + seed * 11.0);
    float main_ = filament(y - zigzag(metres * 3.0, tick) * 0.9 - zigzag(metres * 9.0, tick + 4.0) * 0.35, 0.035);
    float side_ = filament(y - zigzag(metres * 2.0, tick + 7.0) * 1.3 - zigzag(metres * 7.0, tick + 2.0) * 0.4, 0.016);
    float energy = (min(main_, 1.6) * 0.62 + min(side_, 1.5) * 0.4) * window * strength;
    return vec2(energy, energy * 0.35);
  }
  if (element == NATURE) {
    float silk = 0.0;
    float drift = fxNoise(vec2(metres * 0.7 - u_time * 0.6, seed * 13.0)) - 0.5;
    for (int k = 0; k < 4; k++) {
      float own = float(k), waver = fxNoise(vec2(metres * 1.3 - u_time * 0.9, own * 7.3 + seed * 5.0));
      float glow = smoothstep(0.2, 0.75, fxNoise(vec2(metres * 0.9 - u_time * 1.7, own * 3.1 + seed * 9.0)));
      silk += filament(y - drift * 0.7 - (0.2 + 0.5 * waver) * sin(metres * (0.8 + 0.27 * own) + u_time * 1.6 + own * 1.9 + seed * 6.0), 0.014 + 0.02 * waver) * (0.15 + 1.1 * glow);
    }
    float fume = smoothstep(0.32, 0.82, warped(vec2(flow * 0.7, y * 2.0 + seed * 5.0), 1.35)) * 0.36;
    float energy = (min(silk, 1.8) * 0.48 + fume) * window * strength;
    return vec2(energy, (min(silk, 1.4) * 0.16 + fume * 0.6) * window * strength);
  }
  if (element == FROST) {
    float mist = smoothstep(0.25, 0.8, strands) * 0.42;
    float spine = min(filament(y + 0.12 * sin(metres * 2.0 + seed * 9.0), 0.04), 1.6) * 0.5;
    float glitter = smoothstep(0.86, 0.97, fxHash(floor(vec2(metres * 26.0 + u_time * 8.0, y * 9.0)))) * 0.55 * step(0.45, strands);
    return vec2((mist + spine + glitter) * window, (mist + spine) * window * 0.6) * strength;
  }
  if (element == STEAM) {
    float shear = fxNoise(vec2(flow * 1.15, y * 4.2 + seed * 7.0)) * 0.6 + fxNoise(vec2(flow * 2.6, y * 10.5)) * 0.4;
    float vapor = warped(vec2(flow * 0.65, y * 1.9 + seed * 5.0), 1.25);
    float whip = min(filament(y - 0.24 * sin(metres * 1.8 - u_time * 5.0 + seed * 9.0), 0.055), 1.5) * 0.52;
    float secondary = min(filament(y + 0.38 * sin(metres * 2.7 - u_time * 6.5 + seed * 4.0), 0.028), 1.3) * 0.32;
    float mist = smoothstep(0.28, 0.82, vapor * 0.75 + shear * 0.35) * 0.48;
    float energy = (mist + whip + secondary) * window * strength;
    return vec2(energy, (mist * 0.85 + whip * 0.35) * window * strength);
  }
  if (element == BLOOD) {
    float vein = min(filament(y - 0.3 * sin(metres * 1.7 - u_time * 4.0 + seed * 9.0), 0.068), 1.7) * 0.46;
    float side_ = min(filament(y + 0.45 * sin(metres * 2.6 - u_time * 5.2 + seed * 5.0), 0.03), 1.5) * 0.3;
    float drops = smoothstep(0.62, 0.8, fxNoise(vec2(metres * 5.0 + u_time * 9.0, y * 4.0 + seed * 7.0)));
    float energy = (vein + side_ + drops * 0.52 + 0.12 * strands) * window * strength;
    return vec2(energy, min(energy * 1.35, 0.95));
  }
  if (element == RADIANT) {
    float veil = pow(0.5 + 0.5 * sin(y * 15.0 + 1.8 * fxNoise(vec2(metres * 0.85 - u_time * 1.3, seed * 7.0)) * PI2), 3.5) * 0.3;
    float spine = min(filament(y, 0.034), 1.35) * 0.34;
    float dust = smoothstep(0.9, 0.98, fxHash(floor(vec2(metres * 18.0 - u_time * 4.5, y * 8.0)))) * 0.55;
    float energy = (veil + spine + dust) * window * strength;
    return vec2(energy, energy * 0.16);
  }
  if (element == TECH) {
    float tick = floor(u_time * 22.0 + seed * 11.0);
    float arc = min(filament(y - zigzag(metres * 2.6, tick) * 1.0 - zigzag(metres * 8.0, tick + 4.0) * 0.4, 0.038), 1.65) * 0.62;
    float rails = (line(abs(y) - 0.8, 0.032) + 0.6 * line(abs(y) - 0.62, 0.018)) * step(0.35, fract(metres * 1.6 - u_time * 2.6)) * 0.38;
    float energy = (arc * window + rails) * strength;
    return vec2(energy, energy * 0.25);
  }
  if (element == QUAKE) {
    float dust = warped(vec2(flow * 0.55, y * 1.6 + seed * 5.0), 1.55);
    float vein = min(filament(y - zigzag(metres * 2.4, floor(seed * 17.0)) * 0.52, 0.026), 1.5) * 0.55;
    float grit = smoothstep(0.78, 0.95, fxHash(floor(vec2(metres * 10.0 + u_time * 4.5, y * 5.5 + seed * 9.0))));
    float cloud = smoothstep(0.3, 0.82, dust) * 0.5;
    return vec2(cloud + vein + grit * 0.55, (cloud * 0.9 + grit * 0.55)) * window * strength;
  }
  if (element == HOLY) {
    float threads = 0.0;
    for (int k = 0; k < 3; k++) threads += filament(y - 0.56 * sin(metres * 2.2 + u_time * 3.0 + float(k) * 2.09 + seed * 6.0), 0.026);
    float beads = pow(0.5 + 0.5 * sin(metres * 14.0 - u_time * 9.0), 10.0) * exp(-y * y * 34.0);
    float energy = (min(threads, 1.5) * 0.46 + beads * 0.65) * window * strength;
    return vec2(energy, energy * 0.24);
  }
  if (element == FIRE) {
    vec2 p = vec2(metres * 0.9 + u_time * 3.4 + seed * 19.0, y * 1.5 + seed * 5.0);
    p.y += (fxCloud(p * vec2(0.9, 1.3)) - 0.5) * 1.5;
    float lick = ridged(p * vec2(0.8, 1.7)), torn = fxCloud(p * vec2(1.5, 2.6) + 4.1);
    float hold = window * (0.55 + 0.75 * strength) + lick * 0.75 + torn * 0.5 - 1.02;
    float flame = smoothstep(0.0, 0.55, hold);
    return vec2(flame * (0.22 + 0.75 * lick + 0.35 * window * strength), smoothstep(-0.12, 0.3, hold) * 0.9) * smoothstep(0.0, 0.2, strength);
  }
  float smoke = warped(vec2(flow * 0.75, y * 1.7 + seed * 5.0), 1.6);
  float density = smoothstep(0.0, 0.5, smoke * 1.25 + window * 0.75 + strength * 0.75 - 1.4);
  if (element == SHADOW) {
    float edge = density * (1.0 - density) * 4.0;
    float veins = ridged(vec2(metres * 1.1 + u_time * 2.2 + seed * 9.0, y * 2.1));
    return vec2(edge * (0.16 + 0.95 * veins) * strength + 0.3 * min(filament(y + 0.3 * (veins - 0.4), 0.025), 1.6) * window * strength, density * 0.95);
  }
  return vec2(density * (0.3 + 0.75 * window * smoothstep(0.3, 0.75, smoke)), density * 0.7);
}
)"
R"(
float flungSparks(vec2 c, float age, float seed) {
  float r = length(c), lit = 0.0;
  for (int ring = 0; ring < 2; ring++) {
    float count = ring == 0 ? 17.0 : 29.0, place = (atan(c.x, c.y) / PI2 + 0.5) * count + seed * 11.0 + float(ring) * 0.37;
    float cell = mod(floor(place), count), pick = fxHash(vec2(cell, seed + float(ring))), lean = fxHash(vec2(cell, seed + 3.7)) - 0.5;
    float out_ = (0.3 + 0.7 * pick) * (1.0 - pow(1.0 - age, 2.6)), trail = 0.03 + 0.2 * (1.0 - age) * pick;
    float across = (fract(place) - 0.5 - lean * 0.6) / count * PI2 * r;
    float along = (out_ - r) / trail;
    lit += exp(-pow(across * (ring == 0 ? 150.0 : 230.0), 2.0)) * step(0.0, along) * smoothstep(1.0, 0.0, along) * (1.0 - smoothstep(0.35 + 0.5 * pick, 1.0, age));
  }
  return lit;
}
vec2 fireBurst(vec2 c, float age, float seed) {
  float r = length(c), spread = 1.0 - pow(1.0 - age, 3.2);
  vec2 way = c / max(r, 0.04), p = c * (2.5 - 0.9 * spread) - way * age * 1.1 + seed * 13.0;
  p += (vec2(fxCloud(p * 1.4 + 3.1), fxCloud(p * 1.4 + 11.7)) - 0.5) * 1.35;
  float lick = ridged(p * 1.15), mass = fxCloud(p * 1.7);
  float density = smoothstep(0.0, 0.34, mass * 1.05 + lick * 0.45 + 0.24 - r / max(spread, 0.06) * 0.86 - smoothstep(0.3, 1.0, age) * 0.75);
  float burning = 1.0 - smoothstep(0.08, 0.72, age);
  float heart = exp(-r * r * 9.0) * (1.0 - smoothstep(0.0, 0.3, age));
  float flame = density * (0.1 + 1.05 * lick * burning + 0.32 * mass * burning) + heart * 1.2;
  return vec2(flame * mix(0.5, 1.0, burning), density * 0.95);
}
vec2 burstEnergy(int element, vec2 c, float age, float seed) {
  if (element == WIND) element = STEAM;
  float r = length(c), angle = atan(c.x, c.y), spread = 1.0 - pow(1.0 - age, 3.0), left = 1.0 - smoothstep(0.35, 1.0, age);
  float flash = exp(-r * r * 26.0) * (1.0 - smoothstep(0.0, 0.35, age)) * 1.3, rim = 1.0 - smoothstep(0.75, 1.0, r);
  if (element == STORM) {
    const float ARMS = 7.0;
    float tick = floor(age * 7.0) + floor(seed * 90.0), energy = 0.0;
    for (int k = 0; k < 7; k++) {
      float pick = fxHash(vec2(float(k), tick)), aim = (float(k) + pick * 0.8) / ARMS * PI2;
      vec2 way = vec2(sin(aim), cos(aim));
      float out_ = dot(c, way), across = dot(c, vec2(way.y, -way.x));
      float bent = (zigzag(out_ * 7.0, tick + float(k)) * 0.34 + zigzag(out_ * 19.0, tick + float(k) + 5.0) * 0.12) * smoothstep(0.0, 0.25, out_);
      energy += min(filament(across - bent, 0.011), 1.5) * step(0.0, out_) * smoothstep(0.5 + 0.5 * pick, 0.1, out_);
    }
    return vec2(min(energy * 0.6, 1.0) * left + flash, energy * 0.2 * left) * rim;
  }
  if (element == FROST) {
    const float NEEDLES = 23.0;
    float place = (angle / PI2 + 0.5) * NEEDLES + seed * 7.0, cell = mod(floor(place), NEEDLES), pick = fxHash(vec2(cell, seed));
    float reach = spread * (0.35 + 0.62 * pick), slim = max(1.0 - r / max(reach, 0.01), 0.0);
    float needle = smoothstep(0.03 * slim + 0.004, 0.0, abs(fract(place) - 0.5) / NEEDLES * PI2 * r) * step(r, reach) * smoothstep(0.05, 0.25, r);
    float mist = smoothstep(0.3, 0.8, warped(c * 2.2 + seed * 9.0, 1.2) + 0.45 - r) * 0.3;
    return vec2((needle * 0.85 + mist) * left + flash, (needle * 0.4 + mist * 0.7) * left) * rim;
  }
  if (element == STEAM) {
    float warp = warped(c * 2.5 * (1.2 - 0.35 * spread) + vec2(seed * 9.0, -age * 1.6), 1.8);
    float ring = exp(-pow((r - spread * (0.68 + 0.16 * warp)) * 10.0, 2.0)) * (0.42 + 0.58 * warp);
    float wisps = smoothstep(0.32, 0.84, warped(c * 3.8 + vec2(seed * 13.0, age * 2.2), 1.4)) * smoothstep(0.08, 0.45, r) * smoothstep(spread, spread * 0.2, r);
    float billow = smoothstep(0.28, 0.82, warp + 0.35 - r * 0.92) * 0.52;
    return vec2((ring * 0.72 + wisps * 0.42 + billow) * left + flash * 0.55, (billow * 0.65 + ring * 0.2) * left) * rim;
  }
  if (element == WATER) {
    float swell = warped(c * 2.1 + vec2(seed * 9.0, -age * 0.8), 1.5) - 0.5;
    float front = spread * (0.76 + 0.34 * swell), behind = front - r;
    float wave = exp(-pow(behind * (behind < 0.0 ? 22.0 : 5.5), 2.0));
    float second = exp(-pow((r - front * 0.55) * 9.0, 2.0)) * 0.45;
    float froth = fxNoise(vec2(angle * 9.0 + seed * 7.0, r * 16.0 - age * 6.0)) * 0.6 + fxNoise(c * 24.0 + seed * 5.0) * 0.4;
    float crest = exp(-pow(behind * 15.0, 2.0)) * smoothstep(0.35, 0.7, froth);
    float web = pow(1.0 - abs(2.0 * warped(c * 4.2 + vec2(age * 0.9, seed * 11.0), 1.1) - 1.0), 7.0) * smoothstep(0.0, 0.18, behind);
    return vec2((wave * 0.42 + second * 0.4 + crest * 0.85 + web * 0.3) * left + flash * 0.35, (wave * 0.6 + crest * 0.6 + web * 0.2) * left) * rim;
  }
  if (element == QUAKE) {
    const float CHUNKS = 19.0;
    float place = (angle / PI2 + 0.5) * CHUNKS + seed * 7.0, cell = mod(floor(place), CHUNKS), pick = fxHash(vec2(cell, seed));
    float flown = spread * (0.32 + 0.62 * pick), chunk = smoothstep(0.065 + 0.035 * pick, 0.022, length(vec2((fract(place) - 0.5) / CHUNKS * PI2 * r, r - flown)));
    float cloud = smoothstep(0.28, 0.82, warped(c * 2.3 + seed * 9.0, 1.55) + 0.38 - r) * 0.55;
    float ring = exp(-pow((r - spread * 0.8) * 11.0, 2.0)) * 0.55;
    return vec2((chunk * 0.85 + cloud * 0.6 + ring) * left + flash * 0.55, (chunk * 0.75 + cloud * 0.7 + ring * 0.3) * left) * rim;
  }
  if (element == HOLY) {
    float halo = min(filament(r - spread * 0.64, 0.013), 1.25);
    float rays = (pow(abs(cos(angle * 4.0)), 64.0) + 0.45 * pow(abs(cos(angle * 8.0 + 0.4)), 44.0)) * smoothstep(spread, 0.12, r) * smoothstep(0.06, 0.2, r);
    float haze = exp(-r * r * 9.0) * 0.2;
    return vec2((halo * 0.42 + rays * 0.72 + haze) * left + flash * 0.55, haze * 0.5 * left) * rim;
  }
  if (element == NATURE) {
    float swirl = angle * 3.0 + log(r + 0.08) * 4.5 - age * 5.0 + seed * 6.0;
    float arms = pow(0.5 + 0.5 * sin(swirl), 8.0) + 0.5 * pow(0.5 + 0.5 * sin(swirl * 2.0 + 1.7), 14.0);
    float mist = smoothstep(0.3, 0.8, warped(c * 2.4 + vec2(seed * 7.0, -age * 1.8), 1.5) + 0.36 - r * 0.9) * 0.46;
    float ring = smoothstep(0.36, 0.0, abs(r - spread * 0.7));
    return vec2((arms * ring * 0.85 + mist) * left + flash * 0.75, (arms * ring * 0.25 + mist * 0.55) * left) * rim;
  }
  if (element == BLOOD) {
    const float SPURTS = 13.0;
    float place = (angle / PI2 + 0.5) * SPURTS + seed * 7.0, pick = fxHash(vec2(mod(floor(place), SPURTS), seed));
    float reach = spread * (0.3 + 0.62 * pick), wide = 0.16 * (1.0 - 0.75 * r / max(reach, 0.05));
    float spurt = smoothstep(wide, wide * 0.3, abs(fract(place) - 0.5)) * step(r, reach) * step(0.02, wide);
    float drop = smoothstep(0.07, 0.03, length(vec2(r - reach, (fract(place) - 0.5) * PI2 / SPURTS * r)));
    float mist = smoothstep(0.35, 0.8, warped(c * 2.6 + seed * 9.0, 1.4) + 0.35 - r) * 0.35;
    return vec2((spurt * 0.55 + drop * 0.7 + mist) * left + flash * 0.4, (spurt + drop + mist) * left) * rim;
  }
  if (element == RADIANT) {
    float energy = 0.0;
    for (int layer = 0; layer < 2; layer++) {
      float count = layer == 0 ? 17.0 : 11.0, place = (angle / PI2 + 0.5) * count + seed * 13.0 + age * (layer == 0 ? 0.6 : -0.5);
      float pick = fxHash(vec2(mod(floor(place), count), seed + float(layer))), reach = spread * (0.35 + 0.65 * pick);
      float ray = exp(-pow((fract(place) - 0.5) * r * PI2 / count * 28.0, 2.0)) * smoothstep(0.5, 0.2, abs(fract(place) - 0.5));
      energy += ray * smoothstep(reach, reach * 0.2, r) * (0.4 + 0.6 * pick);
    }
    float halo = exp(-r * r * 11.0) * 0.26;
    return vec2((energy * 0.65 + halo) * left + flash * 0.62, (energy + halo) * 0.12 * left) * rim;
  }
  if (element == TECH) {
    float tick = floor(age * 9.0) + floor(seed * 90.0), energy = 0.0;
    for (int k = 0; k < 6; k++) {
      float aim = (float(k) + 0.5 * fxHash(vec2(float(k), tick))) / 6.0 * PI2;
      vec2 way = vec2(sin(aim), cos(aim));
      float out_ = dot(c, way), across = dot(c, vec2(way.y, -way.x));
      energy += min(filament(across - zigzag(out_ * 8.0, tick + float(k)) * 0.26, 0.011), 1.4) * step(0.0, out_) * smoothstep(0.85, 0.1, out_);
    }
    float cogs = line(gearEdge(r, angle + age * 1.5, 14.0, spread * 0.8, 0.055), 0.012);
    return vec2(min(energy * 0.48 + cogs * 0.68, 1.0) * left + flash * 0.72, energy * 0.16 * left) * rim;
  }
  if (element == FIRE) return fireBurst(c, age, seed) * rim;
  float cloud = warped(c * 2.4 * (1.25 - 0.5 * spread) + vec2(seed * 13.0, seed * 5.0 - age * 1.2), 2.2);
  float density = smoothstep(0.0, 0.32, cloud * 1.3 + 0.28 - r / max(spread, 0.05) * 0.72 - smoothstep(0.2, 1.0, age) * 0.75);
  if (element == SHADOW) return vec2(density * (1.0 - density) * 4.0 * (0.14 + 1.05 * ridged(c * 3.1 - c / max(r, 0.05) * age + seed * 7.0)) + flash * 0.9, density * 0.8) * rim;
  return vec2(density * (1.0 - 0.75 * age) * smoothstep(0.25, 0.7, cloud) * 1.1 + flash, density * 0.65) * rim;
}
)"
R"(
float plateEdge(vec2 p) {
  vec2 cell = floor(p), f = fract(p), nearest = vec2(0.0), home = vec2(0.0);
  float best = 8.0;
  for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x) {
      vec2 g = vec2(x, y), q = g + 0.15 + 0.7 * vec2(fxHash(cell + g), fxHash(cell + g + 41.7)) - f;
      if (dot(q, q) < best) best = dot(q, q), nearest = q, home = g;
    }
  float edge = 8.0;
  for (int y = -2; y <= 2; ++y)
    for (int x = -2; x <= 2; ++x) {
      vec2 g = home + vec2(x, y), q = g + 0.15 + 0.7 * vec2(fxHash(cell + g), fxHash(cell + g + 41.7)) - f;
      if (dot(q - nearest, q - nearest) > 1e-4) edge = min(edge, dot(0.5 * (q + nearest), normalize(q - nearest)));
    }
  return edge;
}
vec3 furnace(float heat) {
  vec3 ember = mix(vec3(0.14, 0.008, 0.0), vec3(1.1, 0.2, 0.012), smoothstep(0.0, 0.45, heat));
  return mix(mix(ember, vec3(2.0, 0.66, 0.04), smoothstep(0.4, 0.8, heat)), vec3(3.0, 1.85, 0.4), smoothstep(0.82, 1.0, heat));
}
vec4 flameTongue(vec2 c, float rise, float shown, float seed) {
  float climb = rise * 2.2 - u_time * 2.6;
  float sway = (fxNoise(vec2(climb * 0.8, seed * 13.0)) - 0.5) * 0.9 * rise;
  float wide = 0.72 * pow(1.0 - rise, 0.75) * smoothstep(-0.12, 0.16, rise);
  float inner = 1.0 - abs(c.x + sway) / max(wide, 0.02) - (0.25 + 1.5 * rise) * (0.6 * fxNoise(vec2(c.x * 3.4 + seed * 7.0, climb * 1.5)) + 0.4 * fxNoise(vec2(c.x * 9.0 + seed * 3.0, climb * 3.4)));
  float heat = clamp(inner * 1.25 * (1.0 - 0.55 * rise), 0.0, 1.0);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  float soft = mix(1.0, clamp((sceneZ - v_z) * 3.5, 0.0, 1.0), smoothstep(0.08, 0.35, rise));
  float cover = smoothstep(0.02, 0.22, inner) * shown * soft;
  return vec4(furnace(0.45 + 0.55 * heat) * cover, cover * 0.62);
}
vec3 smokeFire(float heat, float age, float wisp, float r2, vec3 ember) {
  float burning = heat * (1.0 - smoothstep(0.04, 0.62, age));
  float hot = burning * smoothstep(0.2, 0.75, wisp + 0.55 * burning - 0.5 * r2);
  vec3 hue = ember / max(max(ember.r, max(ember.g, ember.b)), 0.001);
  return mix(hue * hue * hue * 0.5, mix(hue * hue, hue, 0.35) * 1.5, smoothstep(0.3, 1.0, hot)) * hot;
}
vec4 volumetricSmoke(vec2 c, float size, float age, float alpha, float seed, vec3 tone, float heat, vec3 ember) {
  float r2 = dot(c, c);
  if (r2 >= 1.0) return vec4(0.0);
  float fadeIn = smoothstep(0.0, 0.14, age);
  float fadeOut = 1.0 - smoothstep(0.32, 1.0, age);
  float env = fadeIn * fadeOut;
  float spin = seed * PI2 + age * (fract(seed * 7.3) > 0.5 ? 1.5 : -1.5);
  vec2 rc = turned(c, spin);
  float grow = 1.0 - 0.22 * age;
  vec2 q = vec2(fxCloud(rc * 1.65 + seed * 11.3), fxCloud(rc * 1.65 + seed * 23.7 + 4.1)) - 0.5;
  float wisp = fxCloud(rc * 2.1 * grow + q * 0.85 + vec2(seed * 7.0, seed * 3.0 - age * 1.25));
  float curls = fxNoise(rc * 9.0 + q * 3.0 + seed * 17.0);
  float radial = 1.0 - r2;
  float torn = 1.0 - sqrt(r2) - 0.95 * (1.0 - wisp) + 0.24 + (curls - 0.5) * 0.16 - (1.0 - fadeOut) * 0.3;
  float dens = smoothstep(0.0, 0.5, torn) * smoothstep(0.0, 0.35, radial);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  float soft = clamp((sceneZ - v_z) / max(size * 0.45, 0.18), 0.0, 1.0);
  float a = clamp(dens * env * soft * alpha, 0.0, 0.78);
  if (a < 0.004) return vec4(0.0);
  vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 toCam = normalize(u_camPos.xyz - v_world);
  vec3 N = normalize(camRight * c.x + camUp * c.y + toCam * sqrt(max(1.0 - r2, 0.0)));
  vec3 sunDir = normalize(u_sunDir.xyz);
  float wrap = clamp(dot(N, sunDir) * 0.5 + 0.5, 0.0, 1.0);
  vec2 ls = vec2(dot(sunDir, camRight), dot(sunDir, camUp));
  vec2 lc = c + ls * 0.28;
  float lrad = max(1.0 - dot(lc, lc), 0.0);
  float dl = lrad * smoothstep(0.18, 0.78, fxCloud(turned(lc, spin) * 2.1 * grow + q * 0.7 + vec2(seed * 7.0, seed * 3.0 - age * 1.25)));
  float selfLit = exp(-1.8 * dl);
  float rim = pow(1.0 - sqrt(max(1.0 - r2, 0.0)), 2.2) * (1.0 - dens * 0.55);
  float shade = clamp(0.32 + 0.48 * wrap * mix(0.45, 1.0, selfLit) + 0.2 * max(N.y, 0.0) + 0.16 * rim, 0.25, 1.22);
  vec3 base = clamp(tone, vec3(0.0), vec3(1.5));
  float pale = min(base.r, min(base.g, base.b));
  vec3 coolShadow = mix(base * 0.48, base * vec3(0.56, 0.64, 0.74), clamp(pale * 1.2, 0.0, 1.0));
  vec3 sunlit = base * mix(vec3(1.15), vec3(1.18, 1.20, 1.24), clamp(pale * 1.2, 0.0, 1.0));
  vec3 col = mix(coolShadow, sunlit, clamp((shade - 0.25) / 0.95, 0.0, 1.0));
  float envGain = mix(1.15, max(iceLight() * 1.95, 0.65), smoothstep(0.25, 0.75, pale));
  return vec4((col * envGain + smokeFire(heat, age, wisp, r2, ember)) * a, a);
}
vec4 frozenGround(vec2 c, float size, float shown, float seed) {
  vec2 metres = v_world.xz, deep = metres + (sunkenPoint(c, 0.22) - c) * size;
  float r = length(c), angle = atan(c.x, c.y);
  vec2 warp = vec2(fxNoise(metres * 1.3 + 5.2), fxNoise(metres * 1.3 + 23.1)) - 0.5;
  float ragged = r + (fxNoise(vec2(cos(angle), sin(angle)) * 4.0 + seed * 7.0) - 0.5) * 0.2 + (fxNoise(metres * 4.0) - 0.5) * 0.09;
  float mask = smoothstep(1.0, 0.78, ragged), rim = smoothstep(0.62, 0.96, ragged) * smoothstep(1.0, 0.85, ragged);
  float crack = smoothstep(0.045, 0.0, plateEdge(metres * 0.75 + warp * 0.7)), veins = smoothstep(0.03, 0.0, plateEdge(metres * 2.1 + warp));
  float buried = smoothstep(0.09, 0.0, plateEdge(deep * 0.9 + 7.3));
  vec3 view = normalize(u_camPos.xyz - v_world), sun = normalize(u_sunDir.xyz);
  vec3 normal = normalize(vec3((fxNoise(metres * 2.4) - 0.5) * 0.22, 1.0, (fxNoise(metres * 2.4 + 9.0) - 0.5) * 0.22));
  float fresnel = pow(1.0 - clamp(dot(normal, view), 0.0, 1.0), 3.0);
  float glint = pow(max(dot(reflect(-sun, normal), view), 0.0), 90.0);
  float sparkle = step(0.985, fxHash(floor(metres * 34.0))) * step(0.5, fract(u_time * 0.35 + fxHash(floor(metres * 34.0) + 3.0)));
  float day = iceLight();
  vec3 ice = mix(vec3(0.05, 0.27, 0.46), vec3(0.26, 0.64, 0.86), fxCloud(deep * 0.9 + seed)) + vec3(0.1, 0.24, 0.3) * buried;
  float rime = clamp(crack * 0.85 + veins * 0.3 + rim * (0.28 + 0.55 * fxNoise(metres * 9.0)), 0.0, 1.0);
  ice = mix(ice, vec3(0.86, 0.96, 1.05), rime) + vec3(0.3, 0.5, 0.62) * fresnel;
  float cover = mix(0.76, 0.92, rime) * mask * shown;
  return vec4((ice * day + vec3(1.0, 0.97, 0.9) * glint * 0.6 * day + vec3(0.5, 0.8, 1.0) * sparkle * 0.6 * day) * cover, cover);
}
vec4 bloodGround(vec2 c, float size, float shown, float seed) {
  vec2 metres = v_world.xz;
  float r = length(c), angle = atan(c.x, c.y);
  float ragged = r + (fxNoise(vec2(cos(angle), sin(angle)) * 3.2 + seed * 7.0) - 0.5) * 0.36 + (fxNoise(metres * 3.0) - 0.5) * 0.14;
  float mask = smoothstep(1.0, 0.78, ragged), rim = smoothstep(0.76, 0.96, ragged);
  vec2 flow = metres * 1.6 + vec2(u_time * 0.12, -u_time * 0.09);
  float swell = fxCloud(flow + 1.8 * vec2(fxNoise(flow), fxNoise(flow + 9.0)));
  float beat = fract(u_time * 0.5 + seed), ripple = sin((r - beat) * 40.0) * exp(-pow((r - beat) * 7.0, 2.0)) * (1.0 - beat);
  vec3 view = normalize(u_camPos.xyz - v_world), sun = normalize(u_sunDir.xyz);
  vec3 normal = normalize(vec3((fxNoise(flow * 2.0) - 0.5) * 0.5 + ripple * 0.2, 1.0, (fxNoise(flow * 2.0 + 5.0) - 0.5) * 0.5 + ripple * 0.2));
  float fresnel = pow(1.0 - clamp(dot(normal, view), 0.0, 1.0), 4.0), glint = pow(max(dot(reflect(-sun, normal), view), 0.0), 60.0);
  float day = iceLight();
  vec3 blood = mix(vec3(0.12, 0.002, 0.004), vec3(0.42, 0.012, 0.016), smoothstep(0.3, 0.75, swell)) * mix(1.0, 0.45, rim);
  vec3 light = blood * (0.35 + day) + vec3(0.7, 0.25, 0.22) * (fresnel * 0.5 + glint * 0.8) * day + vec3(0.55, 0.01, 0.02) * max(ripple, 0.0) * 0.8;
  float cover = 0.88 * mask * shown;
  return vec4(light * cover, cover);
}
vec4 holyGround(vec2 c, float size, float shown, float seed) {
  vec2 metres = v_world.xz;
  float r = length(c), angle = atan(c.x, c.y);
  float mask = smoothstep(1.0, 0.78, r + (fxNoise(metres * 2.2) - 0.5) * 0.08);
  float slow = u_time * 0.25;
  float drift = fxNoise(metres * 0.7 + slow), veil = fxCloud(metres * 0.9 - slow * 0.8 + drift);
  float sparkle = smoothstep(0.93, 0.99, fxHash(floor(metres * 14.0))) * (0.5 + 0.5 * sin(u_time * 3.0 + 40.0 * fxHash(floor(metres * 14.0) + 7.0)));
  float shafts = pow(0.5 + 0.5 * sin(angle * 9.0 + drift * 2.0 + seed * 5.0 + slow), 3.0) + 0.6 * pow(0.5 + 0.5 * sin(angle * 14.0 - drift * 3.0 - slow * 1.6), 5.0);
  shafts *= smoothstep(0.02, 0.25, r) * (1.0 - 0.7 * r);
  float edge = exp(-pow((r - 0.91) * 18.0, 2.0));
  float beat = fract(u_time * 0.35 + seed), wave = exp(-pow((r - beat) * 12.0, 2.0)) * (1.0 - beat);
  float light = (0.07 + 0.24 * veil + 0.28 * shafts + 0.45 * sparkle + 0.38 * edge + 0.36 * wave) * mask * shown;
  return vec4(mix(vec3(1.25, 0.72, 0.22), vec3(1.9, 1.65, 1.1), clamp(light, 0.0, 1.0)) * light, light * 0.2);
}
/** Colour and cover of oven ground: cooled plates over a lake of lava that wells up between and over them. */
vec4 ovenGround(vec2 c, float size, float torn, float shown, float seed) {
  vec2 metres = v_world.xz, deep = metres + (sunkenPoint(c, 0.16) - c) * size;
  float slow = u_time * 0.22, angle = atan(c.x, c.y), r = length(c);
  vec2 warp = vec2(fxNoise(metres * 1.7 + 3.1), fxNoise(metres * 1.7 + 19.4)) - 0.5;
  float mask, open;
  if (torn < 0.0) {
    float ragged = r + (fxNoise(vec2(cos(angle), sin(angle)) * 3.0 + seed * 7.0) - 0.5) * 0.24 + (fxNoise(metres * 3.3) - 0.5) * 0.1;
    mask = smoothstep(1.0, 0.72, ragged);
    open = smoothstep(0.6, 0.05, r) * 0.22;
  } else {
    float ahead = c.y * size, reach = torn * size;
    float sway = (fxNoise(vec2(ahead * 0.55, seed * 5.0)) - 0.5) * 1.7 + (fxNoise(vec2(ahead * 2.1, seed * 9.0)) - 0.5) * 0.5;
    float tapered = smoothstep(-0.8, 0.6, ahead) * smoothstep(reach + 0.1, reach - 1.8, ahead);
    float off = abs(c.x * size - sway * smoothstep(0.0, 2.0, ahead));
    float gap = (0.5 + 0.45 * fxNoise(vec2(ahead * 1.3, seed))) * tapered;
    open = smoothstep(gap, gap * 0.45, off) * step(0.01, tapered);
    mask = smoothstep(gap * 4.0 + 0.7 * tapered, gap * 1.2, off + (fxNoise(metres * 2.6) - 0.5) * 0.5) * step(0.01, tapered);
  }
  float swell = fxCloud(metres * 0.8 + vec2(slow * 0.5, -slow * 0.35) + seed);
  float edge = plateEdge(metres * 1.35 + warp * 0.55);
  float fine = plateEdge(metres * 3.7 + warp);
  float width = 0.045 + 0.13 * smoothstep(0.42, 0.72, swell) + 0.5 * open;
  float lava = max(smoothstep(width, width * 0.3, edge), 0.5 * smoothstep(0.06, 0.0, fine) * smoothstep(0.45, 0.7, swell));
  lava = max(lava, max(open, smoothstep(0.66, 0.74, swell)));
  float flow = fxCloud(deep * 2.3 + vec2(slow, -slow * 1.6) + 2.0 * warp);
  float bubble = pow(fxNoise(deep * 5.0 + vec2(-slow, slow) * 2.0), 6.0);
  float heat = lava * (0.42 + 0.75 * smoothstep(0.25, 0.7, flow) + 0.5 * bubble) * (0.88 + 0.12 * sin(u_time * 2.3 + seed * 6.0 + swell * 9.0));
  float bank = smoothstep(width + 0.2, width, edge);
  vec3 crust = vec3(0.034, 0.025, 0.021) * (0.55 + 0.9 * fxNoise(metres * 11.0)) + vec3(0.5, 0.035, 0.0) * bank * 0.55;
  vec3 light = mix(crust, furnace(clamp(heat, 0.0, 1.0)), smoothstep(0.08, 0.4, lava));
  return vec4(light, 0.94) * mask * shown;
}
)"
R"(/** Lays the light over what stands behind it, seen through hot, shivering air. `pixels` = how far it is pushed at 1080 lines. */
vec4 overBentAir(vec4 lit, float pixels, vec2 c) {
  vec2 screen = vec2(textureSize(u_behind, 0));
  vec2 shiver = vec2(fxNoise(v_world.xz * 3.1 + vec2(v_world.y * 2.3, -u_time * 3.0)), fxNoise(v_world.zx * 2.7 + vec2(u_time * 2.6, v_world.y * 3.3))) - 0.5;
  vec2 away = normalize(c + vec2(1e-3)) * 0.5 + shiver * 1.6;
  vec3 seen = textureLod(u_behind, (gl_FragCoord.xy + away * pixels * screen.y / 1080.0 * clamp(9.0 / v_z, 0.35, 1.6)) / screen, 0.0).rgb;
  float through = smoothstep(0.2, 1.4, pixels) * (1.0 - lit.a);
  return vec4(lit.rgb + seen * through, lit.a + through);
}
void main() {
  int kind = int(v_form.x + 0.5), element = int(v_form.z + 0.5) % CLOSED_RIBBON;
  float age = v_accentAge.w, seed = v_form.w;
  vec2 c = v_uv * 2.0 - 1.0;
  float r = length(c), angle = atan(c.x, c.y);
  vec3 tone = v_color.rgb, accent = v_accentAge.rgb;
  float glow = 0.0, core = 0.0, body = 0.0, bend = 0.0;
  if (kind == MAGMA) {
    o_color = ovenGround(c, v_form.y, v_form.z - 1.0, v_color.a, seed);
    if (o_color.a < 0.004) discard;
    return;
  }
  if (kind == BLOOD_POOL || kind == HOLY_GROUND) {
    o_color = kind == BLOOD_POOL ? bloodGround(c, v_form.y, v_color.a, seed) : holyGround(c, v_form.y, v_color.a, seed);
    if (max(o_color.a, o_color.r) < 0.004) discard;
    return;
  }
  if (kind == ICE_SHEET) {
    o_color = frozenGround(c, v_form.y, v_color.a, seed);
    if (o_color.a < 0.004) discard;
    return;
  }
  if (kind == ECLIPSE) {
    o_color = blackSun(c, seed) * v_color.a * clamp((sceneDistance() - v_z) * 12.0, 0.0, 1.0);
    if (o_color.a + dot(o_color.rgb, vec3(1.0)) < 0.004) discard;
    return;
  }
  if (kind == FLAME) {
    o_color = flameTongue(c, v_uv.y, v_color.a * smoothstep(0.0, 0.15, age) * (1.0 - smoothstep(0.55, 1.0, age)), seed);
    if (o_color.a < 0.004) discard;
    return;
  }
  if (kind == SMOKE) {
    o_color = volumetricSmoke(c, v_form.y, age, v_color.a, seed, tone, max(-v_form.z, 0.0), v_accentAge.rgb);
    if (o_color.a < 0.004) discard;
    return;
  }
  if (kind == RUNE) {
    float shown = drawnIn(angle, age) * tornAway(c, age, seed);
    float turn = u_time * 0.35 + seed;
    vec2 deep = sunkenPoint(c, 0.3), deeper = sunkenPoint(c, 0.75);
    float rings = line(r - 0.965, 0.012) + line(r - 0.8, 0.007) + 0.8 * line(r - 0.93, 0.004);
    float glyphs = glyphBand(r, angle + turn * 0.35, 0.865, 0.09, 30.0, seed);
    float figure = sealFigure(turned(c, turn * 0.6), int(v_form.z + 0.5));
    float cogs = line(gearEdge(length(deep), atan(deep.x, deep.y) - turn, 18.0, 0.62, 0.05), 0.012);
    float abyss = line(gearEdge(length(deeper), atan(deeper.x, deeper.y) + turn * 1.7, 11.0, 0.4, 0.06), 0.016);
    float pulse = fract(u_time * 0.55 + seed);
    float ripple = exp(-pow((r - pulse) * 18.0, 2.0)) * (1.0 - pulse);
    float mist = fxCloud(turned(deeper, turn * 0.5) * 3.2 + seed);
    float within = step(r, 0.965);
    core = (rings + glyphs + figure + ripple * (glyphs + figure)) * shown;
    glow = (0.5 * cogs + 0.3 * abyss + 0.4 * ripple + 0.55 * smoothstep(0.4, 0.85, mist) * (1.0 - 0.6 * r) + 0.4 * smoothstep(0.72, 0.965, r)) * within * shown;
    body = (0.3 + 0.35 * (1.0 - r)) * within * shown;
  } else if (kind == MOON) {
    const float PHASES = 8.0, PHASE_ORBIT = 0.76, PHASE_RADIUS = 0.07;
    float shown = drawnIn(angle, age) * tornAway(c, age, seed);
    float turn = u_time * 0.22 + seed;
    vec2 q = turned(c, turn), deep = sunkenPoint(c, 0.6);
    float moon = crescentEdge(q, 0.5, vec2(0.17, 0.1), 0.43);
    float orbit = (angle - turn * 0.6) / PI2 * PHASES;
    float phase = mod(floor(orbit), PHASES);
    vec2 cell = vec2(r - PHASE_ORBIT, (fract(orbit) - 0.5) * PI2 / PHASES * r);
    float waxing = (phase / PHASES - 0.5) * 4.0 * PHASE_RADIUS;
    float lit = inside(crescentEdge(cell, PHASE_RADIUS, vec2(0.0, waxing), PHASE_RADIUS));
    float glyphs = glyphBand(r, angle - turn, 0.91, 0.07, 36.0, seed);
    float rings = line(r - 0.965, 0.012) + 0.8 * line(r - 0.855, 0.006) + 0.7 * line(r - 0.64, 0.008) + line(length(cell) - PHASE_RADIUS, 0.007);
    float swell = abs(sin(length(deep) * 34.0 - u_time * 1.4 + 1.5 * sin(atan(deep.x, deep.y) * 5.0)));
    float waves = smoothstep(0.86, 0.97, swell) * smoothstep(0.62, 0.3, r);
    float stars = smoothstep(0.93, 1.0, fxNoise(deep * 26.0 + seed)) * (0.5 + 0.5 * sin(u_time * 5.0 + deep.x * 40.0));
    float pulse = fract(u_time * 0.45 + seed);
    float ripple = exp(-pow((r - pulse) * 18.0, 2.0)) * (1.0 - pulse);
    float crescent = inside(moon), within = step(r, 0.965);
    core = (rings + glyphs + line(moon, 0.014) + 0.75 * lit + stars * within) * shown;
    glow = (0.65 * crescent * (0.75 + 0.25 * fxCloud(q * 5.0)) + 0.4 * lit + 0.35 * waves + 0.4 * ripple + 0.35 * smoothstep(0.7, 0.965, r)) * shown * within;
    body = (0.42 + 0.2 * crescent) * shown * within;
  } else if (kind == CRACK) {
    float grown = smoothstep(0.0, 0.1, age), fading = 1.0 - smoothstep(0.55, 1.0, age);
    float bent = angle + (fxNoise(vec2(r * 4.5 + seed, floor(angle / PI2 * 11.0))) - 0.5) * 0.38 * r;
    float rays = 11.0, ray = floor(bent / PI2 * rays), offAxis = (fract(bent / PI2 * rays) - 0.5) / rays * PI2 * r;
    float reach = 0.55 + 0.45 * fxHash(vec2(ray, seed));
    float width = 0.05 * (1.0 - r / reach) + 0.004;
    float fork = (fract(bent / PI2 * rays * 2.0 + r * 2.2) - 0.5) / rays * PI2 * r * 0.5;
    float gap = line(offAxis, width) * step(r, reach * grown) + line(fork, width * 0.45) * step(0.3, r) * step(r, reach * grown * 0.8) * 0.7;
    float rim = line(offAxis, width + 0.02) * step(r, reach * grown);
    float cooling = 1.0 - smoothstep(0.15, 0.8, age);
    vec2 deep = sunkenPoint(c, 0.5);
    float magma = smoothstep(0.3, 0.75, fxCloud(deep * 7.0 + vec2(seed, -u_time * 0.8)));
    float crater = smoothstep(0.32, 0.0, r + 0.12 * fxNoise(c * 9.0 + seed));
    core = (gap * (0.45 + 0.55 * magma) + crater * magma * 0.8) * cooling;
    glow = (gap * 0.7 + (rim - gap) * 0.25 + crater * 0.6 + 0.25 * exp(-r * 4.0) * cooling) * fading;
    body = clamp(rim * 1.3 + crater, 0.0, 1.2) * fading;
  } else if (kind == WAVE) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 3.0);
    float front = mix(0.12, 0.96, spread), fading = 1.0 - smoothstep(0.45, 1.0, age);
    float thin = 1.0 / max(v_form.y, 1.0);
    float torn = fxNoise(c / max(r, 0.05) * 9.0 + seed * 9.0) - 0.5;
    float edge = front + torn * 0.022 * fading;
    float wisps = fxNoise(vec2(angle * 9.0 + seed * 9.0, r * 7.0 - age * 9.0));
    float wake = smoothstep(edge - 0.42, edge, r) * step(r, edge);
    float combed = fxNoise(c / max(r, 0.05) * 26.0 + seed * 5.0) * 0.6 + fxNoise(c / max(r, 0.05) * 61.0 + r * 2.0) * 0.4;
    float blown = wake * wake * smoothstep(0.42, 0.85, combed);
    core = (line(r - edge, (0.075 * fading + 0.008) * thin) + 0.7 * line(r - edge * 0.86, 0.03 * thin * fading) * smoothstep(0.35, 0.6, wisps) + 0.22 * blown) * fading;
    glow = (wake * smoothstep(0.3, 0.8, wisps + wake * 0.45) * 0.8 / max(1.0, v_form.y * 0.3) + 0.4 * blown) * fading;
    body = (glow * 0.4 + 0.8 * line(r - edge, 0.16 * thin) * step(edge, r)) * fading;
    bend = wake * wake * fading * 12.0;
)"
R"(  } else if (kind == DOME) {
    vec2 id;
    vec2 cell = hexCell(vec2(v_uv.x * 20.0, v_uv.y * 5.2 * 1.7320508), id);
    float edge = hexEdge(cell), pick = fxHash(id + seed);
    float formed = smoothstep(0.0, 0.05, age * 2.6 - v_uv.y - pick * 0.2);
    float left = 1.0 - smoothstep(0.0, 0.12, (age - 0.78) * 5.0 - pick);
    float rim = 1.0 - abs(dot(normalize(v_normal), normalize(u_camPos.xyz - v_world)));
    float web = 1.0 - smoothstep(0.03, 0.07, edge);
    float shown = formed * left;
    core = (web * (0.08 + 0.92 * rim * rim) + smoothstep(0.04, 0.0, v_uv.y) * 0.85) * shown;
    glow = (0.02 + 0.56 * rim * rim * rim + 0.14 * step(0.82, pick) * rim * (1.0 - web)) * shown;
    body = (0.03 + 0.14 * rim * rim) * shown;
    float contact = exp(-max(sceneDistance() - v_z, 0.0) * 5.5) * shown;
    core += contact * contact * 0.9;
    glow += contact * 0.55;
    bend = rim * rim * shown * 5.0;
  } else if (kind == SLASH) {
    float along = v_form.z < 0.0 ? 1.0 - v_uv.x : v_uv.x;
    float head = 1.0 - pow(1.0 - clamp(age / 0.45, 0.0, 1.0), 2.0), tail = smoothstep(0.2, 1.0, age);
    float seen = smoothstep(tail - 0.02, tail + 0.25, along) * (1.0 - smoothstep(head - 0.03, head + 0.01, along));
    float behind = clamp((head - along) * 1.3, 0.0, 1.0);
    float sharp = 0.93 - 0.05 * behind * fxNoise(vec2(along * 9.0, seed * 7.0));
    float depth = sharp - v_uv.y;
    float threads = ridged(vec2(v_uv.y * 9.0 + seed * 5.0, along * 1.5 - age * 1.8));
    float fine = fxNoise(vec2(v_uv.y * 64.0 + seed, along * 3.5 - age * 5.0));
    float worn = smoothstep(0.0, 0.22, threads * 0.9 + 0.35 * fine + 0.62 - behind * 0.55 - age * 0.95 - depth * 0.55);
    float blade = (depth > 0.0 ? exp(-depth * 26.0) : exp(depth * 160.0));
    float echo_ = exp(-pow((depth - 0.2 - 0.05 * behind) * 34.0, 2.0)) * smoothstep(0.2, 0.7, threads) * 0.55;
    float sheet = step(0.0, depth) * exp(-depth * 4.2) * smoothstep(0.1, 0.62, threads + 0.2 * fine) * smoothstep(0.02, 0.35, v_uv.y);
    float spark = exp(-pow((along - head) * 22.0, 2.0)) * exp(-abs(depth) * 13.0) * (1.0 - smoothstep(0.35, 0.5, age));
    core = (blade * (0.75 + 0.6 * fine) + echo_ + spark * 1.4) * seen * worn;
    glow = (sheet * 0.95 + 0.5 * exp(-max(depth, 0.0) * 9.0) * step(0.0, depth)) * seen * worn;
    body = (sheet * 0.55 + blade * 0.4) * seen * worn;
    bend = sheet * seen * worn * 9.0;
  } else if (kind == BRUSH) {
    float along = v_form.z < 0.0 ? 1.0 - v_uv.x : v_uv.x;
    float head = 1.0 - pow(1.0 - clamp(age / 0.22, 0.0, 1.0), 2.0);
    float drying = smoothstep(0.3, 1.0, age);
    float bristle = fxNoise(vec2(v_uv.y * 26.0 + seed * 5.0, along * 2.2 + seed)) * 0.6 + fxNoise(vec2(v_uv.y * 61.0 + seed, along * 5.0)) * 0.4;
    float wet = 1.0 - along * 0.35 - 0.5 * abs(v_uv.y * 1.5 - 1.0);
    float laid = smoothstep(-0.03, 0.05, bristle * 0.55 + wet - 0.42 - drying * 1.35);
    float seen = laid * (1.0 - smoothstep(head - 0.02, head + 0.005, along));
    float rim = smoothstep(0.8, 0.86, v_uv.y) * (1.0 - smoothstep(0.93, 0.96, v_uv.y));
    float paint = smoothstep(0.16, 0.24, v_uv.y) * (1.0 - smoothstep(0.96, 0.985, v_uv.y));
    float blaze = paint * smoothstep(0.2, 0.8, bristle + 0.35 * v_uv.y) * pow(v_uv.y, 1.5);
    core = (rim * 0.8 + 0.3 * blaze * step(0.72, bristle)) * seen;
    glow = blaze * seen;
    body = (blaze * 0.3 + rim * 0.3) * seen;
  } else if (kind == PILLAR) {
    float shown = smoothstep(0.0, 0.1, age - v_uv.y * 0.12) * (1.0 - smoothstep(0.55, 1.0, age));
    float shafts = 0.0;
    for (int k = 0; k < 4; k++) {
      float pick = fxHash(vec2(float(k), seed)), at = (float(k) + 0.5) / 2.0 - 1.0 + (pick - 0.5) * 0.35 + 0.05 * sin(u_time * 1.3 + pick * 20.0);
      shafts += exp(-pow((c.x - at) * (7.0 + 9.0 * pick), 2.0)) * (0.45 + 0.55 * pick);
    }
    float grain = fxNoise(vec2(c.x * 13.0 + seed * 7.0, v_uv.y * 2.2 - u_time * 1.1));
    float falloff = pow(1.0 - v_uv.y, 1.6), side_ = smoothstep(1.0, 0.55, abs(c.x));
    float motes = smoothstep(0.93, 0.99, fxHash(floor(vec2(c.x * 11.0 + seed * 5.0, v_uv.y * 30.0 - u_time * 5.0)))) * smoothstep(0.35, 0.6, grain);
    core = (shafts * (0.35 + 0.65 * grain) * falloff * 0.6 + motes * falloff * 0.5 + exp(-v_uv.y * 26.0) * 0.6) * side_ * shown;
    glow = (shafts * 0.55 + 0.25) * falloff * side_ * shown;
    body = glow * 0.3;
  } else if (kind == ORB) {
    float shown = 1.0 - smoothstep(0.7, 1.0, age);
    vec2 q = turned(c, r * 3.4 - u_time * 5.0 + seed * PI2);
    float plasma = ridged(q * 2.6 + vec2(seed * 7.0, -u_time * 1.6));
    float heart = exp(-r * r * 26.0), corona = pow(max(1.0 - r, 0.0), 2.2);
    core = (heart * 1.3 + plasma * smoothstep(0.75, 0.15, r) * 0.65) * shown;
    glow = (corona * (0.35 + 0.9 * plasma) + exp(-r * r * 9.0) * 0.4) * shown;
    body = smoothstep(0.55, 0.1, r) * 0.6 * shown;
  } else if (kind == GEAR) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 2.5), fading = 1.0 - smoothstep(0.35, 1.0, age);
    float scaled = r / mix(0.45, 0.92, spread);
    float turn = u_time * 4.0 + seed + age * 3.0;
    core = (line(gearEdge(scaled, angle + turn, 14.0, 0.86, 0.09), 0.035) + line(scaled - 0.68, 0.025)) * fading;
    glow = (line(scaled - 0.77, 0.06) * step(0.5, fract(angle / PI2 * 20.0 - turn)) * 0.6 + smoothstep(0.7, 0.0, scaled) * 0.35) * fading;
    body = core * 0.4;
  } else if (kind == SPIRAL) {
    bool funnel = v_form.z < 0.0;
    float across = 1.0 - abs(v_uv.y * 2.0 - 1.0);
    float strands = fxNoise(vec2(v_uv.x * 14.0 - u_time * (funnel ? 8.0 : 5.0) + seed * 5.0, v_uv.y * 4.0)) * 0.65 +
                    fxNoise(vec2(v_uv.x * 31.0 - u_time * 11.0 + seed, v_uv.y * 9.0)) * 0.35;
    if (funnel) {
      float seen = smoothstep(0.0, 0.14, v_uv.x) * (1.0 - smoothstep(0.72, 1.0, v_uv.x)) * smoothstep(0.0, 0.12, age) * (1.0 - smoothstep(0.82, 1.0, age));
      float whip = smoothstep(0.28, 0.85, strands + across * 0.35);
      core = smoothstep(0.55, 0.9, across) * (0.45 + 0.75 * whip) * seen;
      glow = smoothstep(0.0, 0.72, across) * (0.35 + 0.65 * whip) * seen * 0.85;
      body = glow * 0.22;
    } else {
      float head = smoothstep(0.0, 0.5, age) * 1.25, tail = smoothstep(0.35, 1.0, age) * 1.1;
      float ends = smoothstep(0.0, 0.1, v_uv.x) * (1.0 - smoothstep(0.82, 1.0, v_uv.x));
      float seen = smoothstep(tail - 0.1, tail + 0.25, v_uv.x) * (1.0 - smoothstep(head - 0.12, head, v_uv.x)) * ends;
      core = smoothstep(0.55, 0.85, across) * (0.55 + 0.55 * strands) * seen;
      glow = smoothstep(0.0, 0.6, across) * (0.5 + 0.5 * strands) * seen * 0.7;
      body = glow * 0.35;
    }
  } else if (kind == STAR) {
    float fading = 1.0 - smoothstep(0.2, 1.0, age);
    float open = 1.0 + age * 1.4;
    float flat_ = exp(-abs(c.y) * 70.0 * open) * pow(max(1.0 - abs(c.x), 0.0), 3.0);
    float around = 0.0;
    for (int k = 0; k < 3; k++) {
      float aim = seed * 9.0 + float(k) * 1.13;
      vec2 way = vec2(cos(aim), sin(aim));
      around += exp(-abs(dot(c, vec2(way.y, -way.x))) * 90.0) * pow(max(1.0 - r * (1.5 + 0.5 * float(k)), 0.0), 2.5);
    }
    core = (exp(-r * r * 130.0 * open) * 1.3 + flat_ * 0.7 + around * 0.35) * fading;
    glow = (exp(-r * r * 15.0) * 0.5 + flat_ * 0.4) * smoothstep(1.0, 0.6, r) * fading;
    body = core * 0.2;
  } else if (kind == STREAK) {
    float fading = 1.0 - smoothstep(0.2, 1.0, age);
    float taper = 1.0 - abs(c.y) / max(1.0 - v_uv.x, 0.02);
    float combed = ridged(vec2(c.y * 2.6 + seed * 9.0, v_uv.x * 2.4 - u_time * 2.0));
    float left = (1.0 - v_uv.x) * smoothstep(0.0, 0.3, combed + 0.75 - v_uv.x);
    core = smoothstep(0.72, 1.0, taper) * left * 1.2 * fading;
    glow = smoothstep(0.0, 0.85, taper) * left * (0.35 + 0.75 * combed) * fading;
    body = glow * 0.3;
  } else if (kind == RAYS) {
    float shown = smoothstep(0.0, 0.12, age) * (1.0 - smoothstep(0.6, 1.0, age));
    float columns = 44.0, column = floor(v_uv.x * columns);
    float pick = fxHash(vec2(column, seed)), offAxis = abs(fract(v_uv.x * columns) - 0.5);
    float reach = (0.25 + 0.75 * pick) * (0.75 + 0.25 * sin(u_time * 5.0 + pick * 40.0));
    float along = 1.0 - smoothstep(0.0, reach, v_uv.y);
    float ray = smoothstep(0.32, 0.0, offAxis) * step(0.35, pick) * along;
    core = ray * ray * 0.8 * shown;
    glow = (ray * 0.7 + 0.14 * pow(1.0 - v_uv.y, 3.0)) * shown;
    body = glow * 0.2;
  } else if (kind == FLARE) {
    float shown = smoothstep(0.0, 0.12, age) * (1.0 - smoothstep(0.5, 1.0, age));
    float seam = smoothstep(0.92, 1.0, v_uv.x);
    float climb = v_uv.y * 1.7 - u_time * 1.8;
    float flames = mix(fxNoise(vec2(v_uv.x * 30.0 + seed * 7.0, climb)), fxNoise(vec2((v_uv.x - 1.0) * 30.0 + seed * 7.0, climb)), seam) * 0.65 +
                   mix(fxNoise(vec2(v_uv.x * 71.0 + seed, climb * 2.0)), fxNoise(vec2((v_uv.x - 1.0) * 71.0 + seed, climb * 2.0)), seam) * 0.35;
    float tongue = flames * 1.25 - v_uv.y;
    float fill = smoothstep(0.02, 0.1, tongue);
    core = (smoothstep(0.14, 0.04, abs(tongue - 0.08)) * 0.45 * (1.0 - v_uv.y) + smoothstep(0.1, 0.0, v_uv.y) * 0.7) * shown;
    glow = fill * (1.0 - v_uv.y) * 0.75 * shown;
    body = fill * 0.3 * (1.0 - v_uv.y) * shown;
  } else if (kind == ORBIT) {
    bool closed = int(v_form.z + 0.5) >= CLOSED_RIBBON;
    float along = closed ? abs(v_uv.x * 2.0 - 1.0) : v_uv.x;
    float strength = smoothstep(0.0, 0.08, age) * (1.0 - smoothstep(0.55, 1.0, age)) * (closed ? 0.85 : pow(1.0 - along, 0.7));
    vec2 energy = ribbonEnergy(element, along * v_length, c.y, strength, seed);
    energy.x += (closed ? 0.04 : 0.08) * pow(1.0 - c.y * c.y, 2.0) * strength;
    if (!closed) energy.x += exp(-pow((along - 0.06) * 18.0, 2.0)) * 0.4 * exp(-c.y * c.y * 9.0) * strength;
    float facing = abs(dot(normalize(v_normal), normalize(u_camPos.xyz - v_world)));
    energy *= smoothstep(0.04, 0.72, facing);
    core = energy.x, body = energy.y;
    bend = closed ? pow(1.0 - c.y * c.y, 2.0) * strength * smoothstep(0.04, 0.72, facing) * 12.0 : 0.0;
  } else if (kind == STREAM) {
    float ends = smoothstep(0.0, 0.12, v_uv.y) * smoothstep(1.0, 0.84, v_uv.y);
    vec2 energy = ribbonEnergy(element, -v_uv.y * v_length, c.x, ends * smoothstep(0.0, 0.08, age) * (1.0 - smoothstep(0.55, 1.0, age)), seed);
    core = energy.x, body = energy.y;
  } else if (kind == ELEMENT) {
    vec2 energy = burstEnergy(element, c, age, seed);
    if (element != WATER && element != BLOOD && element != STEAM && element != NATURE && element != WIND) energy.x += flungSparks(c, age, seed) * 1.1;
    core = energy.x, body = energy.y;
    float front = 1.0 - pow(1.0 - age, 3.0);
    bend = exp(-pow((r - front * 0.92) * 9.0, 2.0)) * (1.0 - age) * smoothstep(1.0, 0.88, r) * 16.0;
  } else if (kind == BOLT && v_form.z < 0.5) {
    float metres = v_uv.y * v_form.y, ends = smoothstep(0.0, 0.5, metres) * smoothstep(0.0, 0.3, v_form.y - metres);
    float rush = 0.5 + 0.5 * sin(metres * 2.6 - u_time * 34.0 + seed * 9.0), ripple = 0.5 + 0.5 * sin(metres * 7.3 - u_time * 61.0);
    float off = c.x * (1.0 + 0.16 * sin(metres * 1.9 - u_time * 23.0)), edge = 1.0 - smoothstep(0.7, 1.0, abs(c.x));
    core = exp(-off * off * mix(34.0, 20.0, rush)) * (1.5 + 0.4 * ripple) * ends;
    glow = (exp(-off * off * 5.0) * (0.9 + 0.5 * rush) + 0.12) * edge * ends;
    body = 0.9 * exp(-off * off * 14.0) * ends;
  } else if (kind == BOLT) {
    float metres = v_uv.y * v_form.y, tick = floor(u_time * 20.0 + seed * 23.0);
    float held = smoothstep(0.0, 0.7, metres) * smoothstep(0.0, 0.7, v_form.y - metres), window = pow(1.0 - c.x * c.x, 2.0);
    float main_ = filament(c.x - (zigzag(metres * 1.7 + 3.0, tick) * 1.15 + zigzag(metres * 5.5, tick + 4.0) * 0.4) * held, 0.035);
    float side_ = filament(c.x - (zigzag(metres * 1.2 + 9.0, tick + 7.0) * 1.6 + zigzag(metres * 4.1, tick + 2.0) * 0.5) * held, 0.014);
    float fading = 1.0 - smoothstep(0.6, 1.0, age);
    core = (min(main_, 1.8) * 0.75 + min(side_, 1.6) * 0.35) * window * fading;
    glow = (min(main_, 1.0) * 0.6 + 0.16) * window * fading;
    body = core * 0.25;
  } else if (kind == CROSS) {
    float fading = smoothstep(0.0, 0.15, age) * (1.0 - smoothstep(0.55, 1.0, age));
    float glimmer = 0.75 + 0.25 * sin(u_time * 7.0 + seed * 40.0);
    core = exp(-r * r * 60.0) * fading * glimmer;
    glow = exp(-r * r * 9.0) * smoothstep(1.0, 0.6, r) * 0.8 * fading * glimmer;
    body = core * 0.2;
  } else {
    float fading = 1.0 - smoothstep(0.1, 1.0, age);
    vec2 p = vec2(c.x - (v_uv.y - 0.5) * 0.3 * v_form.z, v_uv.y);
    float wide = 0.62 * smoothstep(0.0, 0.3, p.y) * smoothstep(1.0, 0.72, p.y);
    float smear = ridged(vec2(p.x * 1.3 + seed * 11.0, p.y * 2.6 - u_time * 0.7));
    float torn = 1.0 - abs(p.x) / max(wide, 0.03) + smear * 0.8 - 0.35 - age * 1.1;
    float filled = smoothstep(0.0, 0.5, torn);
    core = filled * (1.0 - filled) * 4.0 * smear * 0.75 * fading;
    glow = filled * (0.15 + 0.5 * smear) * fading;
    body = filled * 0.6 * fading;
  }
  const float HOTTEST = 1.6;
  float blaze = clamp(core, 0.0, HOTTEST);
  core = clamp(core, 0.0, 1.0);
  glow = clamp(glow, 0.0, 1.0);
  float opacity = v_color.a;
  if (kind != RUNE && kind != MOON && kind != CRACK && kind != WAVE && kind != DOME) {
    opacity *= clamp((sceneDistance() - v_z) * 4.0, 0.0, 1.0);
  }
  const float CORE_LIGHT = 1.75, GLOW_LIGHT = 1.15;
  bool grand = kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE || kind == SLASH || kind == FLARE;
  if (grand) accent = mix(accent, vec3(1.0), 0.5 * core * core) * 1.45;
  vec3 light = accent * (core + 1.6 * max(blaze - 0.85, 0.0)) * CORE_LIGHT + tone * tone * glow * (1.0 - 0.45 * glow) * GLOW_LIGHT * 0.6 + tone * glow * glow * GLOW_LIGHT;
  float cover = clamp(max(body * 0.7, core * 0.52), 0.0, 1.0);
  if (kind == ORBIT || kind == ELEMENT || kind == STREAM) {
    const float ELEMENT_LIGHT = 1.3;
    float vis = element == STEAM ? smoothstep(0.0, 0.18, core) : smoothstep(0.0, 0.3, core);
    float warmth = pow(core, 1.35);
    light = heat(element, warmth) * vis * (ELEMENT_LIGHT + 2.4 * max(blaze - 0.8, 0.0));
    cover = element == SHADOW ? clamp(body * 0.7, 0.0, 0.8) : element == BLOOD ? clamp(body * (0.25 + 0.75 * vis) * 0.65, 0.0, 0.72) : element == FIRE ? clamp(body * 0.62, 0.0, 0.7) : clamp(body * vis * 0.5, 0.0, 0.55);
    glow = core;
  }
  bend *= u_bendsAir * opacity;
  if (max(max(cover, glow) * opacity, bend * 0.05) < 0.004) discard;
  o_color = vec4(light * opacity, cover * opacity);
  if (bend > 0.2) o_color = overBentAir(o_color, bend, c);
}
)";

}  // namespace mm::shaders
