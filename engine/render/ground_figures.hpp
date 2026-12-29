#pragma once
#include <string>

namespace mm {

inline const std::string GROUND_FIGURES_GLSL = R"(
const float FIG_TURN = 6.2831853;
float figNoise(vec2 p) { return scorchNoise(p) * 0.62 + scorchNoise(p * 2.7 + 9.1) * 0.38; }
float lineAt(float d, float w) { float s = max(fwidth(d), 0.004) * 1.2; return smoothstep(w + s, w, abs(d)); }
float solidAt(float d) { float s = max(fwidth(d), 0.004) * 1.2; return smoothstep(s, -s, d); }
vec2 turned2(vec2 p, float a) { float c = cos(a), s = sin(a); return vec2(c * p.x - s * p.y, s * p.x + c * p.y); }
float starShape(vec2 p, float size) {
  p = abs(p);
  if (p.y > p.x) p = p.yx;
  return dot(p - vec2(size, 0.0), vec2(0.2144, 0.9767));
}
float crescentShape(vec2 p, float size) { return max(length(p) - size, size * 0.86 - length(p - vec2(0.0, size * 0.42))); }
float gearShape(vec2 p, float size, float teeth) {
  float a = atan(p.x, p.y), r = length(p);
  float tooth = smoothstep(-0.25, 0.25, sin(a * teeth));
  return max(r - size * mix(0.78, 1.0, tooth), size * 0.36 - r);
}
float ringsAt(float r, float R) {
  return lineAt(r - R * 0.965, 0.02 * R * 0.35) + 0.8 * lineAt(r - R * 0.90, 0.004 * R) + 0.7 * lineAt(r - R * 0.62, 0.004 * R) + 0.8 * lineAt(r - R * 0.40, 0.006 * R);
}
float ticksAt(vec2 p, float r, float from, float to, float count, float width) {
  float a = atan(p.x, p.y) / FIG_TURN * count;
  float off = abs(fract(a + 0.5) - 0.5) / count * FIG_TURN * r;
  float s = max(fwidth(r), 0.01);
  return smoothstep(width + s, width, off) * smoothstep(from - s, from, r) * smoothstep(to + s, to, r);
}
float strokeAt(vec2 q, float slope, float at, float w) { return lineAt((q.x - at) - slope * q.y, w) * step(abs(q.y), 1.0); }
float romanGlyph(int kind, vec2 q, float at) {
  if (kind == 1) return strokeAt(q, 0.0, at, 0.10);
  if (kind == 5) return max(strokeAt(vec2(q.x, q.y), 0.22, at + 0.22, 0.09), strokeAt(vec2(q.x, q.y), -0.22, at - 0.22, 0.09));
  if (kind == 10) return max(strokeAt(q, 0.34, at, 0.09), strokeAt(q, -0.34, at, 0.09));
  return 0.0;
}
float romanNumeral(int hour, vec2 q) {
  const ivec4 GLYPHS[12] = ivec4[12](ivec4(10, 1, 1, 0), ivec4(1, 0, 0, 0), ivec4(1, 1, 0, 0), ivec4(1, 1, 1, 0), ivec4(1, 5, 0, 0), ivec4(5, 0, 0, 0),
                                     ivec4(5, 1, 0, 0), ivec4(5, 1, 1, 0), ivec4(5, 1, 1, 1), ivec4(1, 10, 0, 0), ivec4(10, 0, 0, 0), ivec4(10, 1, 0, 0));
  ivec4 g = GLYPHS[hour];
  float whole = 0.0;
  for (int k = 0; k < 4; ++k) whole += g[k] == 0 ? 0.0 : g[k] == 1 ? 0.42 : 0.95;
  float at = -0.5 * whole, light = 0.0;
  for (int k = 0; k < 4; ++k) {
    if (g[k] == 0) break;
    float wide = g[k] == 1 ? 0.42 : 0.95;
    light = max(light, romanGlyph(g[k], q, at + 0.5 * wide));
    at += wide;
  }
  float serif = max(lineAt(q.y - 1.0, 0.05), lineAt(q.y + 1.0, 0.05)) * step(abs(q.x), 0.5 * whole);
  return max(light, serif);
}
float clockFace(vec2 p, float r, float R) {
  float light = lineAt(r - R * 0.985, 0.010 * R) + 0.7 * lineAt(r - R * 0.93, 0.004 * R) + lineAt(r - R * 0.56, 0.007 * R) + 0.6 * lineAt(r - R * 0.53, 0.003 * R);
  light += 0.7 * ticksAt(p, r, 0.935 * R, 0.98 * R, 60.0, 0.003 * R) + ticksAt(p, r, 0.88 * R, 0.98 * R, 12.0, 0.007 * R);
  float hour = floor(atan(p.x, p.y) / FIG_TURN * 12.0 + 0.5);
  vec2 q = turned2(p, hour / 12.0 * FIG_TURN);
  vec2 cell = vec2(q.x, q.y - 0.735 * R) / (0.095 * R);
  if (abs(cell.y) < 1.2) light = max(light, 1.15 * romanNumeral(int(mod(hour + 12.0, 12.0)), cell));
  return light;
}
float runeWheel(vec2 p, float r, float R) {
  float light = ringsAt(r, R) + 0.8 * lineAt(r - R * 0.36, 0.003 * R) + 0.7 * lineAt(r - R * 0.24, 0.004 * R);
  light += 0.8 * solidAt(starShape(p, R * 0.22)) + 0.5 * solidAt(starShape(turned2(p, FIG_TURN / 8.0), R * 0.15));
  float cell = floor(atan(p.x, p.y) / FIG_TURN * 36.0);
  vec2 q = turned2(p, (cell + 0.5) / 36.0 * FIG_TURN) - vec2(0.0, 0.38 * R);
  vec2 rune = q / (0.016 * R);
  float mark = fract(sin(cell * 91.7) * 437.5);
  light += 0.7 * max(strokeAt(rune, mark - 0.5, 0.0, 0.12), lineAt(length(rune - vec2(0.0, mark - 0.5)) - 0.55, 0.10) * step(0.4, mark));
  return light;
}
float gearFloor(vec2 p, float r, float R) {
  float light = 0.0;
  for (int k = 0; k < 3; ++k) {
    float at = R * (0.38 + 0.29 * float(k));
    light += lineAt(r - at, 0.007 * R) + 0.6 * lineAt(r - at + 0.045 * R, 0.003 * R) + 0.55 * ticksAt(p, r, at - 0.045 * R, at, 48.0 + 24.0 * float(k), 0.004 * R);
  }
  float cell = floor(atan(p.x, p.y) / FIG_TURN * 8.0 + 0.5);
  vec2 q = turned2(p, cell / 8.0 * FIG_TURN) - vec2(0.0, 0.80 * R);
  return light + solidAt(gearShape(turned2(q, u_time * 0.4), 0.05 * R, 9.0));
}
float trefoilSeal(vec2 p, float r, float R) {
  float light = ringsAt(r, R) + 0.8 * ticksAt(p, r, 0.905 * R, 0.955 * R, 48.0, 0.006 * R) + 0.5 * ticksAt(p, r, 0.66 * R, 0.86 * R, 8.0, 0.012 * R);
  for (int k = 0; k < 3; ++k) {
    vec2 q = turned2(p, float(k) / 3.0 * FIG_TURN + u_time * 0.15);
    float petal = max(length(q - vec2(0.13 * R, 0.15 * R)), length(q - vec2(-0.13 * R, 0.15 * R))) - 0.21 * R;
    light += lineAt(petal, 0.011 * R);
  }
  return light + solidAt(r - 0.045 * R) + 0.7 * lineAt(r - 0.17 * R, 0.006 * R);
}
float compassFloor(vec2 p, float r, float R) {
  float light = ringsAt(r, R) + 0.6 * ticksAt(p, r, 0.905 * R, 0.955 * R, 32.0, 0.005 * R);
  light += 0.8 * solidAt(starShape(p, 0.60 * R)) + 0.45 * solidAt(starShape(turned2(p, FIG_TURN / 8.0), 0.40 * R));
  float swirl = fract(atan(p.x, p.y) / FIG_TURN * 3.0 + log(max(r, 0.1)) * 0.9 - u_time * 0.25);
  return light + 0.6 * pow(swirl, 5.0) * smoothstep(0.3, 0.7, r / R) * figNoise(p * 0.4 + 3.0) * 1.8;
}
float rootFloor(vec2 p, float r, float R) {
  float bent = atan(p.x, p.y) + 0.35 * sin(r * 0.8) + 0.5 * (figNoise(p * 0.35 + u_m0.xz) - 0.5);
  float strand = abs(fract(bent / FIG_TURN * 9.0) - 0.5) / 9.0 * FIG_TURN * r;
  float root = smoothstep(0.42, 0.10, strand / max(0.4, 1.0 - 0.6 * r / R));
  return root * (0.55 + 0.45 * figNoise(p * 2.0)) + 0.8 * lineAt(r - R * 0.96, 0.008 * R);
}
float shockFloor(vec2 p, float r, float R) {
  float rays = figNoise(vec2(atan(p.x, p.y) * 9.0, r * 0.25 - u_time * 0.6));
  return 1.1 * glowingCracks(p * 0.55 + u_m0.xz, 0.085) + 0.55 * smoothstep(0.55, 0.85, rays) + 0.35 * pow(clamp(r / R, 0.0, 1.0), 5.0);
}
float glassRose(vec2 p, float size) {
  float r = length(p), a = atan(p.x, p.y);
  float light = lineAt(r - size, 0.05 * size) + lineAt(r - 0.30 * size, 0.04 * size);
  float petal = abs(sin(a * 6.0));
  return light + lineAt(r - size * (0.42 + 0.46 * sqrt(petal)), 0.035 * size) * step(0.3 * size, r) + 0.8 * lineAt(petal * r, 0.03 * size) * step(r, size) * step(0.3 * size, r);
}
vec2 paneOf(vec2 p) {
  vec2 cell = floor(p), local = fract(p);
  float nearest = 9.0, second = 9.0, tint = 0.0;
  for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x) {
      vec2 o = vec2(x, y), h = fract(sin(vec2(dot(cell + o, vec2(127.1, 311.7)), dot(cell + o, vec2(269.5, 183.3)))) * 43758.5453);
      float d = length(o + h - local);
      if (d < nearest) { second = nearest; nearest = d; tint = h.x; } else second = min(second, d);
    }
  return vec2(second - nearest, tint);
}
float cardFigure(float a, float r, float inner, float R, float odd) {
  float mid = 0.55 * (inner + R), half_ = 0.5 * (R - inner), wide = u_m1.z * mid;
  float edgeIn = min((1.0 - abs(a)) * u_m1.z * r, min(r - inner, R - r));
  float light = lineAt(edgeIn - 0.55, 0.07) + 0.6 * lineAt(edgeIn - 0.95, 0.035);
  vec2 q = vec2(a * u_m1.z * r, r - mid);
  float size = min(wide * 0.86, half_ * 0.5);
  light += odd > 0.5 ? 1.2 * solidAt(crescentShape(q, size * 0.62)) + 0.8 * solidAt(starShape(q - vec2(0.0, size * 0.18), size * 0.32)) : 1.2 * solidAt(starShape(q, size)) + 0.8 * solidAt(starShape(turned2(q, FIG_TURN / 8.0), size * 0.55));
  vec2 corner = vec2(abs(q.x) - (u_m1.z * r - 1.3), abs(q.y) - (half_ - 1.7));
  return light + 0.7 * lineAt(length(corner) - 0.9, 0.05) + 0.5 * lineAt(length(corner) - 1.5, 0.04) * step(corner.x, 0.3);
}
float laneChevrons(float a, float along, float halfWidth) {
  float s = fract((along - abs(a) * -halfWidth * 0.9) / 9.0 - u_time * 0.7);
  float mark = smoothstep(0.05, 0.10, s) * smoothstep(0.22, 0.17, s) + smoothstep(0.30, 0.35, s) * smoothstep(0.47, 0.42, s);
  return mark * smoothstep(0.62, 0.52, abs(a));
}
float windStreaks(float across, float along) {
  float gust = figNoise(vec2(across * 1.1 + 0.6 * sin(along * 0.22 - u_time), along * 0.10 - u_time * 1.6));
  return smoothstep(0.52, 0.82, gust);
}
float gearLane(float a, float along, float halfWidth) {
  float edgeIn = (1.0 - abs(a)) * halfWidth;
  float hazard = step(0.5, fract((along + a * halfWidth) / 1.4)) * step(edgeIn, 0.55) * step(0.12, edgeIn);
  vec2 q = vec2(a * halfWidth, mod(along, 12.0) - 6.0);
  return 0.9 * hazard + 0.8 * lineAt(edgeIn - 0.75, 0.05) + 1.1 * solidAt(gearShape(turned2(q, u_time * 0.5), halfWidth * 0.52, 8.0)) + 0.6 * lineAt(length(q) - halfWidth * 0.62, 0.05) + 0.5 * lineAt(abs(q.y) - 6.0, 0.05);
}
vec4 rootLane(float a, float along, float halfWidth, float grown) {
  vec3 colour = vec3(0.0);
  float cover = 0.0;
  for (int k = 0; k < 6; ++k) {
    float seed = float(k) * 2.4;
    float at = (float(k) - 2.5) * 0.26 + 0.26 * sin(along * (0.24 + 0.05 * float(k)) + seed) + 0.10 * sin(along * 0.9 + seed * 3.0);
    float thick = 0.17 - 0.012 * float(k) + 0.03 * sin(along * 0.5 + seed);
    float off = (a - at) / thick;
    float body = smoothstep(1.0, 0.86, abs(off));
    float bark = 0.65 + 0.5 * figNoise(vec2(off * 2.2 + seed, along * 0.9));
    float round_ = sqrt(max(0.0, 1.0 - off * off));
    vec3 wood = mix(vec3(0.05, 0.035, 0.02), vec3(0.34, 0.25, 0.14), round_ * bark) * (0.8 + 0.35 * off);
    wood = mix(wood, vec3(0.10, 0.20, 0.05), 0.6 * smoothstep(0.55, 0.75, figNoise(vec2(along * 0.6, a * 3.0 + seed))));
    colour = mix(colour, wood, body);
    cover = max(cover, body);
  }
  float shown = smoothstep(0.0, 0.05, grown - along / max(u_m0.w, 1.0));
  return vec4(colour, cover) * shown;
}
float handFigure(float a, float r, float inner, float R) {
  float across = abs(a) * u_m1.z * r, share = r / R;
  float diamond = max(0.0, 1.0 - abs(share - 0.72) / 0.13), knot = max(0.0, 1.0 - abs(share - 0.38) / 0.06);
  float needle = R * (0.019 * smoothstep(1.0, 0.86, share) + 0.036 * diamond + 0.014 * knot);
  float hole = R * 0.030 * max(0.0, diamond - 0.28);
  return solidAt(across - needle) * (1.0 - solidAt(across - hole));
}
float glassFan(float a, float r, float inner, float R, out float tint) {
  float across = a * u_m1.z;
  vec2 q = vec2(across * r, r - 0.52 * (inner + R));
  float size = 0.52 * u_m1.z * 0.5 * (inner + R);
  vec2 pane = paneOf(vec2(across * 9.0, r * 0.16));
  tint = 0.35 + 0.65 * pane.y;
  float mullions = smoothstep(0.07, 0.03, pane.x);
  float lancet = lineAt(fract(across / u_m1.z * 2.5 + 0.5) - 0.5, 0.025);
  float within = solidAt(length(q) - size);
  return mix(0.75 * mullions + 0.7 * lancet, glassRose(q, size), within) + lineAt(length(q) - size * 1.08, 0.12);
}
)";

inline const std::string FIGURED_GLSL = R"(
const int FIG_ARCANE = 1, FIG_SHOCK = 2, FIG_GEAR = 3, FIG_WIND = 4, FIG_ROOTS = 5, FIG_CLOCK = 6, FIG_GLASS = 7, FIG_SEAL = 8;
float discFigure(int figure, vec2 at, float r, float R) {
  if (figure == FIG_ARCANE) return runeWheel(at, r, R);
  if (figure == FIG_SHOCK) return shockFloor(at, r, R);
  if (figure == FIG_GEAR) return gearFloor(at, r, R);
  if (figure == FIG_WIND) return compassFloor(at, r, R);
  if (figure == FIG_ROOTS) return rootFloor(at, r, R);
  if (figure == FIG_CLOCK) return clockFace(at, r, R);
  if (figure == FIG_GLASS) return ringsAt(r, R) + glassRose(at, 0.86 * R);
  return trefoilSeal(at, r, R);
}
float bandFigure(int figure, vec2 at, float r, float inner, float R) {
  float wide = max(R - inner, 0.1), t = (r - inner) / wide;
  if (figure == FIG_SHOCK) return shockFloor(at, r, R) + 0.5 * pow(clamp(t, 0.0, 1.0), 3.0);
  if (figure == FIG_ROOTS) return rootFloor(at, r, R * 3.0);
  if (figure == FIG_WIND) return 1.1 * windStreaks(t * 3.0, atan(at.x, at.y) * r);
  float light = 0.6 * lineAt(t - 0.14, 0.02) + 0.6 * lineAt(t - 0.86, 0.02);
  float count = max(6.0, floor(FIG_TURN * 0.5 * (inner + R) / (wide * 1.4)));
  float cell = floor(atan(at.x, at.y) / FIG_TURN * count + 0.5);
  vec2 q = turned2(at, cell / count * FIG_TURN) - vec2(0.0, 0.5 * (inner + R));
  float size = 0.30 * wide;
  if (figure == FIG_GEAR) return light + solidAt(gearShape(turned2(q, u_time * 0.5), size, 8.0));
  if (figure == FIG_CLOCK) return light + 0.8 * ticksAt(at, r, inner + 0.2 * wide, inner + 0.8 * wide, count * 2.0, 0.07) + 0.4 * lineAt(t - 0.5, 0.02);
  if (figure == FIG_ARCANE) return light + solidAt(mod(cell, 2.0) < 0.5 ? starShape(q, size * 1.2) : crescentShape(q, size * 0.8));
  return light + glassRose(q, size);
}
vec4 figured(int figure, int shape, vec2 at, float r, float R, float a, float along, float k, float inside, float edge, float depthIn, float backdrop) {
  float inner = u_m1.y;
  if (backdrop > 0.5) {
    float shown = smoothstep(0.0, 0.25, u_m2.w) * inside;
    if (shape == 3) return vec4(u_m2.rgb * (1.5 * edge + 0.22 * smoothstep(1.6, 0.0, depthIn)), 0.12 + 0.3 * edge) * shown;
    float face = discFigure(figure, at, r, R);
    float haze = 0.05 * figNoise(at * 0.25 + u_time * 0.1);
    return vec4(u_m2.rgb * (1.05 * face + haze), 0.38 + 0.25 * min(face, 1.0)) * shown;
  }
  float lasting = step(0.999, u_m2.w), tint = 1.0, pictured = 0.0;
  vec4 solid_ = vec4(0.0);
  if (shape == 0) pictured = discFigure(figure, at, r, R);
  else if (shape == 1) pictured = bandFigure(figure, at, r, inner, R);
  else if (shape == 2) {
    if (figure == FIG_GLASS) pictured = glassFan(a, r, inner, R, tint);
    else if (figure == FIG_CLOCK) pictured = 0.35 * windStreaks(a * 3.0, r);
    else if (figure == FIG_ARCANE) pictured = cardFigure(a, r, inner, R, step(0.5, fract(floor(u_m1.w / u_m1.z * 0.25 + 0.5) * 0.5)));
    else pictured = shockFloor(at, r, R) * 0.8;
    if (figure == FIG_CLOCK) { float hand = handFigure(a, r, inner, R); solid_ = vec4(vec3(3.0, 1.75, 0.5) * hand, hand); }
  } else {
    float halfWidth = u_m3.y;
    if (figure == FIG_WIND) pictured = laneChevrons(a, along, halfWidth) + 0.8 * windStreaks(a * halfWidth, along);
    else if (figure == FIG_ROOTS) { solid_ = rootLane(a, along, halfWidth, max(u_m2.w, lasting)); pictured = 0.4 * smoothstep(0.55, 0.8, figNoise(at * 0.7)); }
    else pictured = gearLane(a, along, halfWidth);
  }
  pictured = min(pictured, 1.6);
  float ahead = u_m2.w - k;
  float filled = max(smoothstep(0.0, 0.03, ahead), lasting) * inside;
  float front = smoothstep(0.022, 0.0, abs(ahead)) * inside * (1.0 - lasting);
  float urgent = smoothstep(0.7, 1.0, u_m2.w) * (1.0 - lasting) * (0.5 + 0.5 * sin(u_m2.w * 60.0));
  float smoulder = smoothstep(0.5, 0.85, figNoise(at * 0.8 + vec2(0.0, -u_time * 0.8))) * smoothstep(1.6, 0.0, depthIn);
  float glow = smoothstep(1.3, 0.0, depthIn) * inside;
  if (figure == FIG_SEAL) smoulder *= 0.15, tint = 0.35;
  float light = 1.35 * edge * (1.0 + 0.6 * urgent) + 0.40 * glow + 0.7 * smoulder * inside + inside * tint * (0.07 + 0.17 * filled + 0.18 * urgent) + inside * pictured * mix(0.42, 0.85, filled);
  vec3 colour = u_m2.rgb * light + vec3(2.6, 1.2, 0.35) * 0.55 * front;
  float dark = inside * (0.30 + 0.18 * filled + 0.25 * min(pictured, 1.0));
  colour = mix(colour, solid_.rgb + u_m2.rgb * 0.10 * solid_.a, solid_.a * inside * 0.92);
  return vec4(colour, max(dark, solid_.a * inside * 0.92));
}
)";

}
