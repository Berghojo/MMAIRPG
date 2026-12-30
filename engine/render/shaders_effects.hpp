#pragma once
#include <string>

#include "engine/render/glsl.hpp"

namespace mm::shaders {

constexpr int EFFECT_GRID_U = 32, EFFECT_GRID_V = 8;
constexpr int EFFECT_VERTICES = EFFECT_GRID_U * EFFECT_GRID_V * 6;

inline const std::string EFFECT_KINDS = R"(
const int RUNE = 0, CRACK = 1, WAVE = 2, DOME = 3, SLASH = 4, PILLAR = 5, ORB = 6, GEAR = 7, SPIRAL = 8, SMOKE = 9, STAR = 10, STREAK = 11, GHOST = 12, RAYS = 13, CROSS = 14, MOON = 15, BRUSH = 16, FLARE = 17, ORBIT = 18, ELEMENT = 19, MAGMA = 20, FLAME = 21, ICE_SHEET = 22, STREAM = 23, BLOOD_POOL = 24, HOLY_GROUND = 25, BOLT = 26, ECLIPSE = 27;
const int STORM = 0, FIRE = 1, NATURE = 2, SHADOW = 3, FROST = 4, STEAM = 5, QUAKE = 6, HOLY = 7, BLOOD = 8, RADIANT = 9, TECH = 10, WIND = 11, WATER = 12, CLOSED_RIBBON = 16;
const float TAKE_FRAMES = 48.0;
const float PI2 = 6.2831853;
)";

/** Layers of `assets/effects/flipbooks.dds`, TAKE_FRAMES each: r = lit from the right, g = lit from above, b = own glow, a = cover (tools/effects/takes.py). */
inline const std::string EFFECT_TAKES = R"(
const int TAKE_FIREBALL = 0, TAKE_PUFF = 1, TAKE_FLAME = 2, TAKE_ENERGY = 3, TAKE_SHOCK = 4, TAKE_SPLASH = 5, TAKE_SPARKS = 6, TAKE_BOLT = 7, TAKE_DISCHARGE = 8, TAKE_WISPS = 9;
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
  if (kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE || kind == MAGMA || kind == ICE_SHEET || kind == BLOOD_POOL || kind == HOLY_GROUND || kind == SMOKE || kind == ELEMENT) v_form.y = size;
  gl_Position = u_viewProj * vec4(world, 1.0);
  v_z = gl_Position.w;
}
)";

inline const std::string EFFECT_FS = glsl::HEADER + EFFECT_KINDS + EFFECT_TAKES + R"(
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
uniform float u_bendsAir;
layout(binding = 33) uniform sampler2DArray u_takes;
layout(location = 0) out vec4 o_color;
layout(location = 1) out vec2 o_shift;
float fxHash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float fxNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(fxHash(i), fxHash(i + vec2(1.0, 0.0)), f.x), mix(fxHash(i + vec2(0.0, 1.0)), fxHash(i + vec2(1.0)), f.x), f.y);
}
float fxCloud(vec2 p) { return fxNoise(p) * 0.55 + fxNoise(p * 2.1 + 7.3) * 0.3 + fxNoise(p * 4.3 + 1.7) * 0.15; }
vec4 frameOf(int take, vec2 uv, float frame) { return texture(u_takes, vec3(uv.x, 1.0 - uv.y, float(take) * TAKE_FRAMES + frame)); }
vec4 taken(int take, vec2 uv, float age) {
  float at = clamp(age, 0.0, 1.0) * (TAKE_FRAMES - 1.0), first = floor(at);
  return mix(frameOf(take, uv, first), frameOf(take, uv, min(first + 1.0, TAKE_FRAMES - 1.0)), at - first);
}
vec4 looped(int take, vec2 uv, float turns) {
  float at = fract(turns) * TAKE_FRAMES, first = floor(at);
  return mix(frameOf(take, uv, first), frameOf(take, uv, mod(first + 1.0, TAKE_FRAMES)), at - first);
}
vec4 strands(float metres, float y, float speed, float seed) {
  return looped(TAKE_WISPS, vec2(metres * 0.3 + u_time * speed + seed * 5.0, y * 0.5 + 0.5), u_time * 0.3 + seed);
}
vec4 stroke(float metres, float x, float seed) {
  float frame = mod(floor(u_time * 16.0 + seed * 97.0), TAKE_FRAMES);
  return frameOf(TAKE_BOLT, vec2(x * 0.5 + 0.5, metres), frame);
}
vec3 cloudLight(vec4 cloud, vec3 tone, float mirror) {
  vec3 right = vec3(u_view[0][0], u_view[1][0], u_view[2][0]), up = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  float aside = dot(u_sunDir.xyz, right) * mirror, above = max(dot(u_sunDir.xyz, up), 0.25);
  float sideways = aside > 0.0 ? cloud.r : mix(1.0 - cloud.r, cloud.g, 0.4);
  float direct = mix(cloud.g, sideways, abs(aside) / (abs(aside) + above));
  float pale = min(tone.r, min(tone.g, tone.b));
  float gain = mix(1.15, max(iceLight() * 1.95, 0.65), smoothstep(0.25, 0.75, pale));
  return tone * (vec3(0.26, 0.29, 0.34) * (0.55 + 0.6 * cloud.g) + vec3(1.0, 0.97, 0.92) * 1.05 * direct * direct) * gain;
}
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
float crescentEdge(vec2 p, float radius, vec2 shade, float shadeRadius) {
  return max(length(p) - radius, shadeRadius - length(p - shade));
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
  float window = 1.0 - y * y;
  if (element == STORM || element == TECH) {
    float light = stroke(metres * 0.42 + seed * 3.0, y, seed).b + 0.55 * stroke(metres * 0.31 + seed * 7.0, -y, seed + 0.37).b;
    return vec2(light * 1.15, light * 0.25) * window * strength;
  }
  float speed = element == WIND || element == STEAM ? 0.95 : element == FIRE || element == WATER ? 0.75 : 0.5;
  vec4 broad = strands(metres * 0.7, y * 0.45, speed, seed), fine = strands(metres * 1.3, y * 0.7 + 0.1, speed * 1.5, seed + 0.41);
  float spine = exp(-pow((y - 0.35 * (broad.g - 0.5)) * 4.5, 2.0));
  float light = (broad.b * 1.05 + fine.b * 0.6) * (0.35 + 0.9 * spine) + 0.16 * spine;
  float cover = max(broad.a, fine.a * 0.6);
  if (element == SHADOW || element == WATER || element == BLOOD) cover = min(cover * 1.5, 1.0);
  return vec2(light, cover) * strength * smoothstep(0.0, 0.35, window);
}
)"
R"(
vec3 furnace(float heat) {
  vec3 ember = mix(vec3(0.14, 0.008, 0.0), vec3(1.1, 0.2, 0.012), smoothstep(0.0, 0.45, heat));
  return mix(mix(ember, vec3(2.0, 0.66, 0.04), smoothstep(0.4, 0.8, heat)), vec3(3.0, 1.85, 0.4), smoothstep(0.82, 1.0, heat));
}
struct Lit { vec3 light; float cover; };
Lit over(Lit front, Lit back) { return Lit(front.light + back.light * (1.0 - front.cover), front.cover + back.cover * (1.0 - front.cover)); }
Lit glowing(int element, float power, float gain) { return Lit(heat(element, clamp(power, 0.0, 1.0)) * smoothstep(0.0, 0.25, power) * gain, clamp(power * 0.3, 0.0, 0.5)); }
Lit cloudy(vec4 cloud, vec3 tone, float mirror, float share) { return Lit(cloudLight(cloud, tone, mirror) * cloud.a * share, cloud.a * share); }
Lit liquid(vec4 water, int element, float mirror) {
  vec3 deep = element == BLOOD ? vec3(0.035, 0.0, 0.002) : vec3(0.008, 0.05, 0.10), clear = element == BLOOD ? vec3(0.46, 0.012, 0.02) : vec3(0.13, 0.44, 0.62);
  float bright = clamp(0.65 * water.g + 0.35 * (mirror > 0.0 ? water.r : 1.0 - water.r), 0.0, 1.0);
  vec3 light = mix(deep, clear, bright * bright) * 1.3 + water.b * (element == BLOOD ? vec3(1.2, 0.7, 0.7) : vec3(2.0, 2.3, 2.5));
  float cover = water.a * (element == BLOOD ? 0.95 : 0.78);
  return Lit(light * cover, cover);
}
Lit burstOf(int element, vec2 c, float age, float seed) {
  float mirror = fract(seed * 7.31) > 0.5 ? -1.0 : 1.0;
  vec2 upright = vec2(c.x * mirror, c.y) * 0.5 + 0.5, free = turned(c, seed * PI2) * 0.5 + 0.5;
  vec4 sparks = taken(TAKE_SPARKS, upright, age * 0.95);
  if (element == FIRE) {
    vec4 fire = taken(TAKE_FIREBALL, upright, 0.07 + 0.93 * age);
    Lit smoke = cloudy(fire, vec3(0.085, 0.072, 0.066), mirror, 1.0);
    float burning = smoothstep(0.0, 0.16, fire.b);
    smoke.light += furnace(pow(fire.b, 0.6)) * burning * 1.5;
    smoke.cover = max(smoke.cover, 0.9 * burning * smoothstep(0.0, 0.3, fire.a));
    return over(glowing(FIRE, sparks.b, 1.6), smoke);
  }
  if (element == STORM || element == TECH) {
    vec4 arcs = taken(TAKE_DISCHARGE, free, age);
    return over(glowing(element, sparks.b * 0.8, 1.2), glowing(element, arcs.b, 1.5));
  }
  if (element == WATER || element == BLOOD) return liquid(taken(TAKE_SPLASH, upright, age), element, mirror);
  vec4 puff = taken(TAKE_PUFF, upright, 0.06 + 0.94 * age), force = taken(TAKE_ENERGY, free, 0.26 + 0.74 * age);
  if (element == STEAM) return cloudy(puff, vec3(0.74, 0.77, 0.80), mirror, 0.62 * (1.0 - 0.6 * smoothstep(0.35, 1.0, age)));
  if (element == WIND) return over(glowing(WIND, force.b, 0.8), cloudy(puff, vec3(0.70, 0.80, 0.80), mirror, 0.3));
  if (element == QUAKE) return over(glowing(QUAKE, sparks.b, 1.0), cloudy(puff, vec3(0.42, 0.33, 0.24), mirror, 1.0));
  if (element == SHADOW) return over(glowing(SHADOW, force.b, 1.2), cloudy(puff, vec3(0.035, 0.022, 0.06), mirror, 0.78 * (1.0 - 0.5 * smoothstep(0.3, 0.9, age))));
  Lit light = over(glowing(element, sparks.b, 1.4), glowing(element, force.b, 1.25));
  return element == FROST ? over(light, cloudy(puff, vec3(0.70, 0.84, 0.96), mirror, 0.55)) : light;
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
vec4 flameTongue(vec2 c, float rise, float shown, float seed) {
  float mirror = fract(seed * 5.7) > 0.5 ? -1.0 : 1.0;
  vec4 fire = looped(TAKE_FLAME, vec2(c.x * mirror * 0.36 + 0.5, mix(0.10, 0.62, rise)), u_time * 0.85 + seed);
  fire.b *= mix(0.45, 1.25, smoothstep(0.0, 0.3, rise));
  float soft = mix(1.0, clamp((sceneDistance() - v_z) * 3.5, 0.0, 1.0), smoothstep(0.08, 0.35, rise));
  float lit = smoothstep(0.0, 0.2, fire.b) * (1.0 - smoothstep(0.85, 1.0, rise)) * (1.0 - smoothstep(0.8, 1.0, abs(c.x))) * shown * soft;
  return vec4(furnace(0.35 + 0.65 * pow(fire.b, 0.6)) * lit * 1.25, lit * 0.4);
}
vec3 emberGlow(float hot, vec3 ember) {
  vec3 hue = ember / max(max(ember.r, max(ember.g, ember.b)), 0.001);
  return mix(mix(hue * hue * hue * 0.6, hue * hue * 1.7, smoothstep(0.05, 0.5, hot)), mix(hue, vec3(1.0), 0.35) * 2.8, smoothstep(0.5, 1.0, hot)) * smoothstep(0.0, 0.15, hot);
}
vec4 volumetricSmoke(vec2 c, float size, float age, float alpha, float seed, vec3 tone, float burning, vec3 ember) {
  float mirror = fract(seed * 7.31) > 0.5 ? -1.0 : 1.0, lean = (fract(seed * 13.7) - 0.5) * 0.9;
  vec2 uv = turned(vec2(c.x * mirror, c.y), lean) * 0.42 + 0.5;
  vec4 cloud = burning > 0.0 ? taken(TAKE_FIREBALL, uv, 0.08 + 0.92 * age) : taken(TAKE_PUFF, uv, 0.42 + 0.58 * age);
  float soft = clamp((sceneDistance() - v_z) / max(size * 0.45, 0.18), 0.0, 1.0);
  float thick = burning > 0.0 ? cloud.a : cloud.a * cloud.a * smoothstep(1.0, 0.55, length(c));
  float a = thick * smoothstep(0.0, 0.1, age) * (1.0 - smoothstep(0.55, 1.0, age)) * soft * clamp(alpha * 1.15, 0.0, 0.95);
  if (a < 0.004) return vec4(0.0);
  vec3 fire = burning > 0.0 ? emberGlow(pow(cloud.b, 0.6) * min(burning, 1.0), ember) * 1.3 : vec3(0.0);
  return vec4((cloudLight(cloud, clamp(tone, vec3(0.0), vec3(1.5)), mirror) + fire) * a, a);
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
  float ragged = r + (fxNoise(vec2(cos(angle), sin(angle)) * 3.2 + seed * 7.0) - 0.5) * 0.14 + (fxCloud(metres * 1.1 + seed * 7.0) - 0.5) * 0.42 + (fxNoise(metres * 5.0) - 0.5) * 0.10;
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
R"(/** How far the picture is pushed by hot, shivering air. `pixels` = distance at 1080 lines. */
vec2 airShift(float pixels, vec2 c) {
  vec2 shiver = vec2(fxNoise(v_world.xz * 3.1 + vec2(v_world.y * 2.3, -u_time * 3.0)), fxNoise(v_world.zx * 2.7 + vec2(u_time * 2.6, v_world.y * 3.3))) - 0.5;
  vec2 away = normalize(c + vec2(1e-3)) * 0.5 + shiver * 1.6;
  return away * pixels * 0.5 * clamp(9.0 / v_z, 0.35, 1.2) / vec2(1920.0, 1080.0);
}
void main() {
  o_shift = vec2(0.0);
  int kind = int(v_form.x + 0.5), element = int(v_form.z + 0.5) % CLOSED_RIBBON;
  float age = v_accentAge.w, seed = v_form.w;
  vec2 c = v_uv * 2.0 - 1.0;
  float r = length(c), angle = atan(c.x, c.y);
  vec3 tone = v_color.rgb, accent = v_accentAge.rgb;
  float glow = 0.0, core = 0.0, body = 0.0, bend = 0.0;
  Lit burst = Lit(vec3(0.0), 0.0);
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
    float bent = angle + ((fxNoise(vec2(r * 4.5 + seed, floor(angle / PI2 * 9.0))) - 0.5) * 0.5 + (fxNoise(vec2(r * 19.0 + seed, floor(angle / PI2 * 9.0) + 31.0)) - 0.5) * 0.22) * r;
    float rays = 9.0, ray = floor(bent / PI2 * rays), offAxis = (fract(bent / PI2 * rays) - 0.5) / rays * PI2 * r;
    float reach = 0.45 + 0.55 * fxHash(vec2(ray, seed));
    float width = (0.020 + 0.012 * fxNoise(c * 13.0 + seed)) * (1.0 - r / reach) + 0.002;
    float shattered = smoothstep(0.62, 0.12, r + 0.35 * (fxNoise(c * 5.0 + seed * 3.0) - 0.5)) * step(r, grown);
    vec2 broken = c * 6.5 + seed * 7.0 + 0.5 * vec2(fxNoise(c * 9.0), fxNoise(c * 9.0 + 17.0));
    float plate = plateEdge(broken);
    float seams = smoothstep(0.075 * shattered + 0.001, 0.0, plate) * shattered;
    float gap = clamp(line(offAxis, width) * step(r, reach * grown) + seams, 0.0, 1.0);
    float rim = max(line(offAxis, width + 0.016) * step(r, reach * grown), smoothstep(0.16 * shattered + 0.001, 0.0, plate) * shattered);
    float cooling = 1.0 - smoothstep(0.15, 0.8, age);
    vec2 deep = sunkenPoint(c, 0.5);
    float magma = smoothstep(0.3, 0.75, fxCloud(deep * 7.0 + vec2(seed, -u_time * 0.8)));
    float crater = smoothstep(0.24, 0.0, r + 0.12 * fxNoise(c * 9.0 + seed));
    core = (gap * (0.25 + 0.75 * magma) * smoothstep(0.95, 0.15, r) + crater * magma * 0.5) * cooling * cooling;
    glow = (gap * 0.6 + (rim - gap) * 0.12 + crater * 0.3 + 0.18 * exp(-r * 4.0)) * cooling * fading;
    body = clamp(rim * 1.3 + crater * 0.7 + 0.35 * shattered, 0.0, 1.2) * fading;
  } else if (kind == WAVE) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 3.0);
    float front = mix(0.12, 0.96, spread), fading = 1.0 - smoothstep(0.45, 1.0, age);
    float edge = front, wake = smoothstep(edge - 0.42, edge, r) * step(r, edge);
    vec4 dust = taken(TAKE_SHOCK, turned(c, seed * PI2) * 0.5 + 0.5, age);
    float combed = looped(TAKE_WISPS, vec2(r * 0.8 - age * 1.1, fract(angle / PI2 * 3.0)), seed).b;
    core = (dust.b * 0.9 + 0.35 * wake * wake * combed) * fading;
    glow = (dust.a * 0.5 + 0.25 * wake * wake) * fading;
    body = dust.a * 0.55 * fading;
    bend = wake * wake * fading * 12.0;
)"
R"(  } else if (kind == DOME) {
    float formed = smoothstep(0.0, 0.12, age * 2.6 - v_uv.y), left = 1.0 - smoothstep(0.78, 1.0, age);
    float rim = 1.0 - abs(dot(normalize(v_normal), normalize(u_camPos.xyz - v_world)));
    float shown = formed * left;
    float turn = v_uv.x * 3.0;
    vec4 film = looped(TAKE_WISPS, vec2(turn + u_time * 0.10, v_uv.y * 0.85 + 0.05), u_time * 0.12 + seed);
    vec4 second = looped(TAKE_WISPS, vec2(turn * 2.0 - u_time * 0.07, 0.95 - v_uv.y * 0.8), u_time * 0.09 + seed + 0.5);
    float veil = film.b * 0.8 + second.b * 0.4, edge = rim * rim * rim;
    core = (veil * (0.06 + 0.75 * rim * rim) + edge * edge * 0.55) * shown;
    glow = (0.03 + 0.5 * edge + 0.2 * film.a * rim) * shown;
    body = (0.02 + 0.12 * rim * rim) * shown;
    float contact = exp(-max(sceneDistance() - v_z, 0.0) * 5.5) * shown;
    core += contact * contact * 0.9;
    glow += contact * 0.55;
    bend = rim * rim * shown * 2.5;
  } else if (kind == SLASH) {
    float along = v_form.z < 0.0 ? 1.0 - v_uv.x : v_uv.x;
    float head = 1.0 - pow(1.0 - clamp(age / 0.45, 0.0, 1.0), 2.0), tail = smoothstep(0.2, 1.0, age);
    float seen = smoothstep(tail - 0.02, tail + 0.25, along) * (1.0 - smoothstep(head - 0.03, head + 0.01, along));
    float behind = clamp((head - along) * 1.3, 0.0, 1.0);
    float sharp = 0.93 - 0.05 * behind * fxNoise(vec2(along * 9.0, seed * 7.0));
    float depth = sharp - v_uv.y;
    vec4 torn_ = looped(TAKE_WISPS, vec2(along * 0.9 - age * 1.3 + seed * 3.0, v_uv.y * 0.9 + 0.05), seed + age * 0.4);
    float threads = clamp(torn_.b * 1.25, 0.0, 1.0);
    float fine = looped(TAKE_WISPS, vec2(along * 1.7 - age * 2.4 + seed * 9.0, fract(seed * 3.1) * 0.4 + v_uv.y * 0.6), seed + 0.3).b;
    float worn = smoothstep(0.0, 0.22, threads * 0.9 + 0.35 * fine + 0.85 - behind * 0.5 - age * 0.85 - depth * 0.45);
    float blade = (depth > 0.0 ? exp(-depth * 26.0) : exp(depth * 160.0));
    float echo_ = exp(-pow((depth - 0.2 - 0.05 * behind) * 34.0, 2.0)) * smoothstep(0.2, 0.7, threads) * 0.55;
    float sheet = step(0.0, depth) * exp(-depth * 4.2) * (0.12 + 1.5 * threads + 0.7 * fine) * smoothstep(0.02, 0.35, v_uv.y);
    float spark = exp(-pow((along - head) * 22.0, 2.0)) * exp(-abs(depth) * 13.0) * (1.0 - smoothstep(0.35, 0.5, age));
    core = (blade * (0.75 + 0.6 * fine) + echo_ + spark * 1.4) * seen * worn;
    glow = (sheet * 0.95 + 0.5 * exp(-max(depth, 0.0) * 9.0) * step(0.0, depth)) * seen * worn;
    body = (sheet * 0.55 + blade * 0.4) * seen * worn;
    bend = sheet * seen * worn * 9.0;
  } else if (kind == BRUSH) {
    float along = v_form.z < 0.0 ? 1.0 - v_uv.x : v_uv.x;
    float head = 1.0 - pow(1.0 - clamp(age / 0.22, 0.0, 1.0), 2.0);
    float metres = along * abs(v_form.z) * 1.4, across = v_uv.y;
    vec4 torn = looped(TAKE_WISPS, vec2(metres * 0.32 - u_time * 0.5 + seed, across * 0.62 + 0.1), u_time * 0.35 + seed);
    vec4 fine = looped(TAKE_WISPS, vec2(metres * 0.7 - u_time * 0.8 + seed * 3.0, 0.9 - across * 0.55), u_time * 0.5 + seed + 0.4);
    float gone = smoothstep(0.25, 1.0, age);
    float seen = (1.0 - smoothstep(head - 0.03, head + 0.005, along)) * smoothstep(0.0, 0.3, along) * smoothstep(gone * 1.1 - 0.35, gone * 1.1, along + 0.25 * torn.b);
    float edge = exp(-pow((across - 0.93) * 24.0, 2.0)), sheet = pow(across, 2.6) * (1.0 - smoothstep(0.94, 1.0, across));
    core = (edge * (0.7 + 0.6 * fine.b) + sheet * (0.55 * torn.b + 0.35 * fine.b)) * seen;
    glow = sheet * (0.25 + 0.75 * torn.b) * seen;
    body = (sheet * 0.18 + edge * 0.25) * seen;
  } else if (kind == PILLAR) {
    float shown = smoothstep(0.0, 0.1, age - v_uv.y * 0.12) * (1.0 - smoothstep(0.55, 1.0, age));
    vec4 climbing = looped(TAKE_WISPS, vec2(v_uv.y * 0.55 - u_time * 0.55 + seed * 3.0, c.x * 0.42 + 0.5), u_time * 0.25 + seed);
    vec4 slower = looped(TAKE_WISPS, vec2(v_uv.y * 0.3 - u_time * 0.28 + seed * 7.0, 0.5 - c.x * 0.3), u_time * 0.2 + seed + 0.5);
    float falloff = pow(1.0 - v_uv.y, 1.4), side_ = pow(max(1.0 - c.x * c.x, 0.0), 1.5);
    core = (climbing.b * 0.95 + slower.b * 0.45 + exp(-v_uv.y * 20.0) * 0.5) * falloff * side_ * shown;
    glow = (0.35 * climbing.a + 0.35 * exp(-c.x * c.x * 5.0)) * falloff * side_ * shown;
    body = glow * 0.35;
  } else if (kind == ORB) {
    float shown = 1.0 - smoothstep(0.7, 1.0, age);
    vec2 q = turned(c, r * 3.4 - u_time * 5.0 + seed * PI2);
    float plasma = taken(TAKE_ENERGY, q * 0.42 + 0.5, 0.2 + 0.12 * sin(u_time * 3.1 + seed * 9.0)).b;
    float heart = exp(-r * r * 26.0), corona = pow(max(1.0 - r, 0.0), 2.2);
    core = (heart * 1.3 + plasma * smoothstep(0.75, 0.15, r) * 0.65) * shown;
    glow = (corona * (0.35 + 0.9 * plasma) + exp(-r * r * 9.0) * 0.4) * shown;
    body = smoothstep(0.55, 0.1, r) * 0.6 * shown;
  } else if (kind == GEAR) {
    float spread = 1.0 - pow(1.0 - clamp(age, 0.0, 1.0), 2.5), fading = 1.0 - smoothstep(0.35, 1.0, age);
    float scaled = r / mix(0.45, 0.92, spread);
    float turn = u_time * 4.0 + seed + age * 3.0;
    float torn = looped(TAKE_WISPS, vec2(fract(angle / PI2) * 4.0 + turn * 0.3, clamp((scaled - 0.55) * 2.2, 0.0, 1.0)), seed).b;
    float cog = abs(gearEdge(scaled, angle + turn, 14.0, 0.86, 0.09));
    core = (exp(-cog * 90.0) * (0.35 + 0.9 * torn) + 0.5 * exp(-abs(scaled - 0.68) * 120.0) * (0.3 + torn)) * fading;
    glow = (torn * smoothstep(0.55, 0.75, scaled) * smoothstep(1.0, 0.9, scaled) * 0.6 + exp(-cog * 22.0) * 0.25) * fading;
    body = core * 0.2;
  } else if (kind == SPIRAL) {
    bool funnel = v_form.z < 0.0;
    float across = 1.0 - abs(v_uv.y * 2.0 - 1.0);
    float strands = clamp(looped(TAKE_WISPS, vec2(v_uv.x * abs(v_form.z) * 1.4 - u_time * (funnel ? 1.1 : 0.7) + seed * 5.0, v_uv.y), u_time * 0.3 + seed).b * 1.3, 0.0, 1.0);
    if (funnel) {
      float seen = smoothstep(0.0, 0.14, v_uv.x) * (1.0 - smoothstep(0.72, 1.0, v_uv.x)) * smoothstep(0.0, 0.12, age) * (1.0 - smoothstep(0.82, 1.0, age));
      float whip = smoothstep(0.28, 0.85, strands + across * 0.35);
      core = smoothstep(0.0, 0.7, across) * (0.05 + 1.1 * strands) * seen;
      glow = smoothstep(0.0, 0.72, across) * (0.35 + 0.65 * whip) * seen * 0.85;
      body = glow * 0.22;
    } else {
      float head = smoothstep(0.0, 0.5, age) * 1.25, tail = smoothstep(0.35, 1.0, age) * 1.1;
      float ends = smoothstep(0.0, 0.1, v_uv.x) * (1.0 - smoothstep(0.82, 1.0, v_uv.x));
      float seen = smoothstep(tail - 0.1, tail + 0.25, v_uv.x) * (1.0 - smoothstep(head - 0.12, head, v_uv.x)) * ends;
      core = smoothstep(0.0, 0.7, across) * (0.05 + 1.1 * strands) * seen;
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
    core = (exp(-r * r * 130.0 * open) * 1.3 + flat_ * 0.3 + around * 0.35 + taken(TAKE_SPARKS, c * 0.5 + 0.5, age).b * 0.7) * fading;
    glow = (exp(-r * r * 15.0) * 0.5 + flat_ * 0.15) * smoothstep(1.0, 0.6, r) * fading;
    body = core * 0.2;
  } else if (kind == STREAK) {
    float fading = 1.0 - smoothstep(0.2, 1.0, age);
    float taper = 1.0 - abs(c.y) / max(1.0 - v_uv.x, 0.02);
    float combed = clamp(looped(TAKE_WISPS, vec2(v_uv.x * 0.8 - u_time * 1.2 + seed * 9.0, c.y * 0.4 + 0.5), seed).b * 1.3, 0.0, 1.0);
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
    float tongues = max(floor(v_length / 0.82 / max(v_form.y * 0.75, 0.2)), 3.0);
    float place = v_uv.x * tongues, rise = mix(0.12, 0.62, v_uv.y);
    float first = looped(TAKE_FLAME, vec2(place, rise), u_time * 0.8 + seed).b, second = looped(TAKE_FLAME, vec2(place + 0.5, rise), u_time * 0.8 + seed + 0.43).b;
    float fire = max(first, second) * (1.0 - smoothstep(0.75, 1.0, v_uv.y)) * mix(0.35, 1.3, smoothstep(0.0, 0.3, v_uv.y));
    core = pow(fire, 0.8) * shown;
    glow = smoothstep(0.0, 0.3, fire) * 0.7 * shown;
    body = smoothstep(0.0, 0.3, fire) * 0.4 * shown;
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
    burst = burstOf(element, c, age, seed);
    core = max(burst.cover, max(burst.light.r, max(burst.light.g, burst.light.b)));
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
    float metres = v_uv.y * v_form.y, fading = 1.0 - smoothstep(0.6, 1.0, age);
    float strokes = max(floor(v_form.y / 3.2 + 0.5), 1.0);
    float lit = stroke(v_uv.y * strokes, c.x, seed).b + 0.4 * stroke(v_uv.y * strokes, -c.x * 0.8, seed + 0.61).b;
    core = lit * 1.35 * fading;
    glow = (smoothstep(0.0, 0.4, lit) * 0.6 + 0.10 * exp(-c.x * c.x * 6.0) * smoothstep(0.0, 0.3, metres)) * (1.0 - smoothstep(0.8, 1.0, abs(c.x))) * fading;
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
    float smear = clamp(looped(TAKE_WISPS, vec2(p.y * 0.6 - u_time * 0.25 + seed * 11.0, p.x * 0.45 + 0.5), seed).b * 1.3, 0.0, 1.0);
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
    float room = kind == ELEMENT ? max(0.5 * v_form.y, 0.25) : 0.25;
    opacity *= clamp((sceneDistance() - v_z) / room, 0.0, 1.0);
  }
  const float CORE_LIGHT = 1.75, GLOW_LIGHT = 1.15;
  bool grand = kind == RUNE || kind == MOON || kind == CRACK || kind == WAVE || kind == SLASH || kind == FLARE;
  if (grand) accent = mix(accent, vec3(1.0), 0.5 * core * core) * 1.45;
  vec3 light = accent * (core + 1.6 * max(blaze - 0.85, 0.0)) * CORE_LIGHT + tone * tone * glow * (1.0 - 0.45 * glow) * GLOW_LIGHT * 0.6 + tone * glow * glow * GLOW_LIGHT;
  float cover = clamp(max(body * 0.7, core * 0.52), 0.0, 1.0);
  if (kind == ELEMENT) {
    light = burst.light, cover = burst.cover, glow = core;
  } else if (kind == ORBIT || kind == STREAM) {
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
  o_shift = airShift(bend, c);
}
)";

}  // namespace mm::shaders
