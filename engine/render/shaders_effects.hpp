#pragma once
#include <string>

#include "engine/render/glsl.hpp"

namespace mm::shaders {

constexpr int EFFECT_GRID_U = 32, EFFECT_GRID_V = 8;
constexpr int EFFECT_VERTICES = EFFECT_GRID_U * EFFECT_GRID_V * 6;

inline const std::string EFFECT_KINDS = R"(
const int RUNE = 0, CRACK = 1, WAVE = 2, DOME = 3, SLASH = 4, PILLAR = 5, ORB = 6, GEAR = 7, SPIRAL = 8, SMOKE = 9, STAR = 10, STREAK = 11, GHOST = 12, RAYS = 13, CROSS = 14, MOON = 15;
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
const ivec2 GRID = ivec2(32, 8);
const ivec2 CORNERS[6] = ivec2[](ivec2(0, 0), ivec2(1, 0), ivec2(1, 1), ivec2(0, 0), ivec2(1, 1), ivec2(0, 1));
const float GROUND_LIFT = 0.05;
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
  if (kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE) {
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
  } else if (kind == PILLAR || kind == GHOST) {
    vec3 flatRight = normalize(cross(up, toCamera));
    offset = flatRight * c.x * size + up * uv.y * height;
  } else if (kind == GEAR) {
    offset = (side * c.x + up * c.y) * size;
    normal = forward;
  } else if (kind == RAYS) {
    float around = uv.x * PI2;
    normal = side * sin(around) + forward * cos(around);
    offset = normal * size + up * uv.y * height;
  } else if (kind == SPIRAL) {
    int strand = cell.y / 4;
    float v = (float(cell.y % 4) + corner.y) / 4.0;
    float angle = uv.x * span * PI2 + float(strand) * PI2 * 0.5 + u_time * 5.0;
    vec3 outward = side * sin(angle) + forward * cos(angle);
    offset = outward * size * (1.0 - 0.25 * uv.x) + up * (uv.x * height + (v - 0.5) * 0.14);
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
  if (kind == WAVE) v_form.y = size;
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
out vec4 o_color;
float fxHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float fxNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(fxHash(i), fxHash(i + vec2(1.0, 0.0)), f.x), mix(fxHash(i + vec2(0.0, 1.0)), fxHash(i + vec2(1.0)), f.x), f.y);
}
float fxCloud(vec2 p) { return fxNoise(p) * 0.55 + fxNoise(p * 2.1 + 7.3) * 0.3 + fxNoise(p * 4.3 + 1.7) * 0.15; }
float line(float d, float width) {
  float soft = max(fwidth(d), 1e-4);
  return 1.0 - smoothstep(width - soft, width + soft, abs(d));
}
float inside(float d) {
  float soft = max(fwidth(d), 1e-4);
  return 1.0 - smoothstep(-soft, soft, d);
}
float capsule(vec2 p, vec2 a, vec2 b, float r) {
  vec2 pa = p - a, ba = b - a;
  return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0)) - r;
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
void main() {
  int kind = int(v_form.x + 0.5);
  float age = v_accentAge.w, seed = v_form.w;
  vec2 c = v_uv * 2.0 - 1.0;
  float r = length(c), angle = atan(c.x, c.y);
  vec3 tone = v_color.rgb, accent = v_accentAge.rgb;
  float glow = 0.0, core = 0.0, body = 0.0;
  if (kind == RUNE) {
    float shown = smoothstep(0.0, 0.08, age) * (1.0 - smoothstep(0.8, 1.0, age));
    float turn = u_time * 0.5 + seed;
    float outer = line(r - 0.95, 0.014);
    float cog = line(gearEdge(r, angle + turn, 20.0, 0.76, 0.05), 0.012);
    float inner = line(gearEdge(r, angle - turn * 1.6, 12.0, 0.44, 0.045), 0.012) + line(r - 0.36, 0.01);
    float ticks = line(r - 0.88, 0.028) * step(0.35, fract((angle / PI2) * 48.0 - turn * 0.6));
    float spokes = line(sin((angle - turn * 1.6) * 3.0) * r, 0.014) * step(r, 0.36) * step(0.1, r);
    float shardPhase = fract((angle / PI2) * 9.0 + seed);
    float shards = inside(abs(shardPhase - 0.5) * 2.2 - (1.0 - r) * 1.4) * step(0.6, r) * step(r, 0.93);
    core = (outer + cog + inner + spokes) * shown;
    glow = (ticks * 0.8 + shards * 0.22 + 0.08 * (1.0 - r) + 0.14 * smoothstep(0.55, 0.95, r)) * shown * step(r, 0.97);
    body = 0.14 * shown * step(r, 0.97);
  } else if (kind == MOON) {
    const float PHASES = 8.0, PHASE_ORBIT = 0.8, PHASE_RADIUS = 0.075;
    float shown = smoothstep(0.0, 0.08, age) * (1.0 - smoothstep(0.8, 1.0, age));
    float turn = u_time * 0.22 + seed;
    vec2 q = mat2(cos(turn), -sin(turn), sin(turn), cos(turn)) * c;
    float moon = crescentEdge(q, 0.54, vec2(0.17, 0.1), 0.46);
    float orbit = (angle - turn * 0.6) / PI2 * PHASES;
    float phase = mod(floor(orbit), PHASES);
    vec2 cell = vec2(r - PHASE_ORBIT, (fract(orbit) - 0.5) * PI2 / PHASES * r);
    float waxing = (phase / PHASES - 0.5) * 4.0 * PHASE_RADIUS;
    float lit = inside(crescentEdge(cell, PHASE_RADIUS, vec2(0.0, waxing), PHASE_RADIUS));
    float rings = line(r - 0.95, 0.014) + 0.7 * line(r - 0.65, 0.008) + line(length(cell) - PHASE_RADIUS, 0.007);
    float crescent = inside(moon);
    core = (rings + line(moon, 0.012) + 0.55 * lit) * shown;
    glow = (0.34 * crescent + 0.4 * lit + 0.07 * (1.0 - r) + 0.14 * smoothstep(0.6, 0.95, r)) * shown * step(r, 0.97);
    body = (0.1 + 0.16 * crescent) * shown * step(r, 0.97);
  } else if (kind == CRACK) {
    float grown = smoothstep(0.0, 0.1, age), fading = 1.0 - smoothstep(0.55, 1.0, age);
    float bent = angle + (fxNoise(vec2(r * 4.5 + seed, floor(angle / PI2 * 11.0))) - 0.5) * 0.38 * r;
    float rays = 11.0, ray = floor(bent / PI2 * rays), offAxis = (fract(bent / PI2 * rays) - 0.5) / rays * PI2 * r;
    float reach = 0.55 + 0.45 * fxHash(vec2(ray, seed));
    float width = 0.035 * (1.0 - r / reach) + 0.004;
    float fork = (fract(bent / PI2 * rays * 2.0 + r * 2.2) - 0.5) / rays * PI2 * r * 0.5;
    float gap = line(offAxis, width) * step(r, reach * grown) + line(fork, width * 0.45) * step(0.3, r) * step(r, reach * grown * 0.8) * 0.7;
    float slabs = smoothstep(0.35, 0.0, r) * 0.5;
    core = gap * (1.0 - smoothstep(0.15, 0.75, age));
    glow = gap * 0.6 * fading + slabs * (1.0 - smoothstep(0.0, 0.3, age));
    body = clamp(gap * 1.4 + slabs, 0.0, 0.9) * fading;
  } else if (kind == WAVE) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 3.0);
    float front = mix(0.12, 0.96, spread), fading = 1.0 - smoothstep(0.45, 1.0, age);
    float wisps = fxNoise(vec2(angle * 5.0 + seed * 9.0, r * 5.0 - age * 6.0));
    core = line(r - front, (0.05 * fading + 0.006) / max(v_form.y, 1.0)) * fading;
    float wake = smoothstep(front - 0.42, front, r) * step(r, front);
    glow = wake * smoothstep(0.35, 0.8, wisps + wake * 0.35) * 0.55 / max(1.0, v_form.y * 0.45) * fading;
    body = glow * 0.25;
  } else if (kind == DOME) {
    vec2 id;
    vec2 cell = hexCell(vec2(v_uv.x * 20.0, v_uv.y * 5.2 * 1.7320508), id);
    float edge = hexEdge(cell), pick = fxHash(id + seed);
    float formed = smoothstep(0.0, 0.05, age * 2.6 - v_uv.y - pick * 0.2);
    float left = 1.0 - smoothstep(0.0, 0.12, (age - 0.78) * 5.0 - pick);
    float rim = 1.0 - abs(dot(normalize(v_normal), normalize(u_camPos.xyz - v_world)));
    float web = 1.0 - smoothstep(0.03, 0.07, edge);
    float shown = formed * left;
    core = (web * (0.25 + 0.75 * rim * rim) + smoothstep(0.035, 0.0, v_uv.y) * 0.8) * shown;
    glow = (0.04 + 0.45 * rim * rim * rim + 0.14 * step(0.8, pick) * (1.0 - web)) * shown;
    body = 0.11 * shown;
  } else if (kind == SLASH) {
    float along = v_form.z < 0.0 ? 1.0 - v_uv.x : v_uv.x;
    float head = 1.0 - pow(1.0 - clamp(age / 0.45, 0.0, 1.0), 2.0), tail = smoothstep(0.2, 1.0, age);
    float seen = smoothstep(tail - 0.02, tail + 0.25, along) * (1.0 - smoothstep(head - 0.03, head + 0.01, along));
    float strands = fxNoise(vec2(v_uv.y * 16.0 + seed * 5.0, along * 3.0 - age * 4.0));
    float edge = smoothstep(0.72, 0.94, v_uv.y) * (1.0 - smoothstep(0.985, 1.0, v_uv.y));
    float sheet = smoothstep(0.0, 0.7, v_uv.y) * smoothstep(0.25, 0.75, strands + v_uv.y * 0.35);
    core = edge * seen;
    glow = sheet * seen * 0.9;
    body = (sheet * 0.5 + edge * 0.6) * seen;
  } else if (kind == PILLAR) {
    float shown = smoothstep(0.0, 0.1, age - v_uv.y * 0.12) * (1.0 - smoothstep(0.55, 1.0, age));
    float frame = max(line(abs(c.x) - 0.8, 0.045), line(abs(c.x) - 0.55, 0.02)) * step(v_uv.y, 0.72);
    float bars = line(fract(v_uv.y * 4.0 - u_time * 0.35) - 0.5, 0.05) * step(abs(c.x), 0.55) * step(v_uv.y, 0.72);
    float beam = exp(-c.x * c.x * 5.0) * (1.0 - v_uv.y);
    float falloff = 1.0 - smoothstep(0.35, 1.0, v_uv.y);
    core = (frame + bars * 0.5) * shown * falloff;
    glow = (beam * 0.75 + 0.4 * step(abs(c.x), 0.8)) * shown * falloff;
    body = glow * 0.4;
  } else if (kind == ORB) {
    float swirl = angle + r * 5.0 - u_time * 14.0;
    float shown = 1.0 - smoothstep(0.7, 1.0, age);
    core = inside(r - 0.32) * shown;
    glow = (smoothstep(1.0, 0.25, r) * 0.7 + line(sin(swirl * 1.5), 0.25) * smoothstep(0.75, 0.4, r) * step(0.32, r) * 0.8) * shown;
    body = inside(r - 0.42) * 0.8 * shown;
  } else if (kind == GEAR) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 2.5), fading = 1.0 - smoothstep(0.35, 1.0, age);
    float scaled = r / mix(0.45, 0.92, spread);
    float turn = u_time * 4.0 + seed + age * 3.0;
    core = (line(gearEdge(scaled, angle + turn, 14.0, 0.86, 0.09), 0.035) + line(scaled - 0.68, 0.025)) * fading;
    glow = (line(scaled - 0.77, 0.06) * step(0.5, fract(angle / PI2 * 20.0 - turn)) * 0.6 + smoothstep(0.7, 0.0, scaled) * 0.35) * fading;
    body = core * 0.4;
  } else if (kind == SPIRAL) {
    float head = smoothstep(0.0, 0.5, age) * 1.25, tail = smoothstep(0.35, 1.0, age) * 1.1;
    float seen = smoothstep(tail - 0.1, tail + 0.25, v_uv.x) * (1.0 - smoothstep(head - 0.12, head, v_uv.x));
    float across = 1.0 - abs(v_uv.y * 2.0 - 1.0);
    core = smoothstep(0.55, 0.85, across) * seen;
    glow = smoothstep(0.0, 0.6, across) * seen * 0.7;
    body = glow * 0.5;
  } else if (kind == SMOKE) {
    float fading = 1.0 - smoothstep(0.25, 1.0, age);
    float puff = fxCloud(c * 1.9 + vec2(seed * 7.0, seed * 3.0 - age * 1.6));
    float shape = puff + (1.0 - r * (1.25 - 0.35 * age)) * 0.9 - 0.55 - (1.0 - fading) * 0.5;
    float filled = smoothstep(0.0, 0.05, shape);
    glow = filled * (0.28 + 0.4 * smoothstep(0.3, 0.05, shape)) * fading;
    body = filled * 0.8 * fading;
  } else if (kind == STAR) {
    float fading = 1.0 - smoothstep(0.2, 1.0, age);
    vec2 p = abs(c) * (1.0 + age * 0.6);
    float rays = exp(-min(p.x, p.y) * 26.0) * smoothstep(1.0, 0.1, max(p.x, p.y));
    core = (rays + inside(r - 0.13)) * fading;
    glow = smoothstep(0.7, 0.0, r) * 0.6 * fading;
    body = core * 0.5;
  } else if (kind == STREAK) {
    float fading = 1.0 - smoothstep(0.2, 1.0, age);
    float taper = 1.0 - abs(c.y) / max(1.0 - v_uv.x, 0.02);
    core = smoothstep(0.45, 0.8, taper) * (1.0 - v_uv.x) * fading;
    glow = smoothstep(0.0, 0.5, taper) * (1.0 - v_uv.x) * 0.8 * fading;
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
  } else if (kind == CROSS) {
    float fading = smoothstep(0.0, 0.15, age) * (1.0 - smoothstep(0.55, 1.0, age));
    float plus = min(max(abs(c.x) - 0.62, abs(c.y) - 0.2), max(abs(c.y) - 0.62, abs(c.x) - 0.2));
    core = inside(plus) * fading;
    glow = smoothstep(0.38, 0.0, plus) * 0.5 * fading;
    body = core * 0.7;
  } else {
    float fading = 1.0 - smoothstep(0.1, 1.0, age);
    vec2 p = vec2(c.x * 0.62, v_uv.y);
    p.x -= (v_uv.y - 0.5) * 0.24 * v_form.z;
    float figure = capsule(p, vec2(0.0, 0.93), vec2(0.0, 0.945), 0.055);
    figure = min(figure, capsule(p, vec2(0.0, 0.56), vec2(0.0, 0.78), 0.105));
    figure = min(figure, capsule(p, vec2(0.06, 0.52), vec2(0.2, 0.27), 0.055));
    figure = min(figure, capsule(p, vec2(0.2, 0.27), vec2(0.13, 0.04), 0.04));
    figure = min(figure, capsule(p, vec2(-0.05, 0.52), vec2(-0.13, 0.28), 0.055));
    figure = min(figure, capsule(p, vec2(-0.13, 0.28), vec2(-0.3, 0.13), 0.04));
    figure = min(figure, capsule(p, vec2(0.1, 0.79), vec2(0.21, 0.6), 0.036));
    figure = min(figure, capsule(p, vec2(-0.1, 0.79), vec2(-0.25, 0.63), 0.036));
    float torn = fxCloud(p * 9.0 + seed * 11.0) - age * 0.9 - 0.12;
    float filled = inside(figure) * smoothstep(0.0, 0.12, torn);
    core = line(figure, 0.008) * smoothstep(0.0, 0.12, torn) * fading * 0.8;
    glow = (filled * 0.55 + smoothstep(0.09, 0.0, figure) * 0.18) * fading;
    body = filled * 0.55 * fading;
  }
  core = clamp(core, 0.0, 1.0);
  glow = clamp(glow, 0.0, 1.0);
  float opacity = v_color.a;
  if (kind != RUNE && kind != CRACK && kind != WAVE) {
    float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
    opacity *= clamp((sceneZ - v_z) * 4.0, 0.0, 1.0);
  }
  const float CORE_LIGHT = 1.75, GLOW_LIGHT = 1.15;
  vec3 light = accent * core * CORE_LIGHT + tone * glow * GLOW_LIGHT;
  float cover = clamp(max(body * 0.7, core * 0.52), 0.0, 1.0);
  if (max(cover, glow) * opacity < 0.004) discard;
  o_color = vec4(light * opacity, cover * opacity);
}
)";

}  // namespace mm::shaders
