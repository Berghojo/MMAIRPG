#pragma once
// Reusable GLSL material helpers (append after glsl::LIGHTING): stochastic hex tiling with a contrast-preserving
// blend, height-based layer blending, parallax occlusion mapping, detail normals, specular anti-aliasing and the
// skin BRDF. Everything takes explicit uv derivatives where it may run in non-uniform control flow.
#include <string>

namespace mm::glsl {

inline const std::string MATERIAL = R"(
// ---------------------------------------------------------------------------------------------------------------
// Hex tiling (after Mikkelsen 2022, "Practical Real-Time Hex-Tiling"): the uv plane is covered with hexagons; each
// carries a random offset and rotation. Every lookup becomes three lookups (the triangle's vertices), blended with
// sharp, height-modulated weights, so the texture's repeat vanishes without visible cross-fades.
struct HexTile {
  vec2 uv[3];
  vec2 dx[3], dy[3];  // rotated uv derivatives (textureGrad keeps mips and anisotropy correct)
  vec2 rc[3];         // cos/sin of each vertex rotation: rotates tangent-space normals back into uv space
  vec3 w;             // barycentric weights
  vec3 use;           // 1 where the sharpened weight matters; most pixels need one or two of the three samples
};

vec2 mat_hash22(vec2 p) {
  vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.xx + p3.yz) * p3.zy);
}

// cells: hexagons per texture tile (~1-2), rotation: 0..1 of a full turn (0 for textures with a direction)
HexTile hexTile(vec2 uv, vec2 duvdx, vec2 duvdy, float cells, float rotation) {
  HexTile h;
  float k = cells * 3.4641016;  // 2 sqrt(3)
  vec2 skew = mat2(1.0, -0.57735027, 0.0, 1.15470054) * (uv * k);
  vec2 base = floor(skew);
  vec3 t = vec3(fract(skew), 0.0);
  t.z = 1.0 - t.x - t.y;
  float s = step(0.0, -t.z), s2 = 2.0 * s - 1.0;
  h.w = vec3(-t.z * s2, s - t.y * s2, s - t.x * s2);
  vec2 v[3] = vec2[](base + vec2(s, s), base + vec2(s, 1.0 - s), base + vec2(1.0 - s, s));
  for (int i = 0; i < 3; i++) {
    vec2 r = mat_hash22(v[i]);
    float a = (r.x - 0.5) * 6.2831853 * rotation;
    vec2 rc = vec2(cos(a), sin(a));
    mat2 R = mat2(rc.x, rc.y, -rc.y, rc.x);
    vec2 centre = mat2(1.0, 0.5, 0.0, 0.8660254) * v[i] / k;
    h.uv[i] = R * (uv - centre) + centre + mat_hash22(v[i] + 71.3);
    h.dx[i] = R * duvdx;
    h.dy[i] = R * duvdy;
    h.rc[i] = rc;
  }
  vec3 w2 = h.w * h.w, b = w2 * w2 * w2 * h.w;
  h.use = step(vec3(0.003), b / (b.x + b.y + b.z));
  return h;
}

// Final blend weights: barycentrics sharpened (w^7) and modulated by each sample's height, so taller detail
// (stones, clumps) wins the seams instead of cross-fading.
vec3 hexWeights(HexTile h, vec3 heights) {
  vec3 w2 = h.w * h.w, w = w2 * w2 * w2 * h.w;
  w *= mix(vec3(1.0), heights * 2.0 + 0.05, 0.6) * h.use;
  return w / (w.x + w.y + w.z + 1e-6);
}

// Rotate a tangent-space normal xy from a hex sample back into the uv frame.
vec2 hexUnrotate(vec2 t, vec2 rc) { return vec2(rc.x * t.x + rc.y * t.y, -rc.y * t.x + rc.x * t.y); }

// Contrast-preserving blend (Heitz & Neyret 2018, variance-preserving form): a weighted average of uncorrelated
// samples loses contrast by sqrt(sum w^2); restore it around the texture's mean colour (its 1x1 mip).
vec3 hexPreserve(vec3 blended, vec3 mean, vec3 w) {
  return max(mean + (blended - mean) * inversesqrt(dot(w, w)), vec3(0.0));
}

struct MatSample {
  vec3 albedo;
  float rough;
  vec2 n;  // tangent xy in the uv frame
  float ao;
  float height;
};

// One layer of an albedo/normal/aux array set through hex tiling: 9 lookups + 1 (cached 1x1 mip).
MatSample sampleHex(sampler2DArray A, sampler2DArray N, sampler2DArray X, HexTile h, float layer) {
  vec2 x0 = vec2(1.0, 0.0), x1 = x0, x2 = x0;
  if (h.use.x > 0.0) x0 = textureGrad(X, vec3(h.uv[0], layer), h.dx[0], h.dy[0]).xy;
  if (h.use.y > 0.0) x1 = textureGrad(X, vec3(h.uv[1], layer), h.dx[1], h.dy[1]).xy;
  if (h.use.z > 0.0) x2 = textureGrad(X, vec3(h.uv[2], layer), h.dx[2], h.dy[2]).xy;
  vec3 w = hexWeights(h, vec3(x0.y, x1.y, x2.y));
  vec4 a = vec4(0.0);
  vec2 n = vec2(0.0);
  if (w.x > 0.0) {
    a += textureGrad(A, vec3(h.uv[0], layer), h.dx[0], h.dy[0]) * w.x;
    n += hexUnrotate(textureGrad(N, vec3(h.uv[0], layer), h.dx[0], h.dy[0]).xy * 2.0 - 1.0, h.rc[0]) * w.x;
  }
  if (w.y > 0.0) {
    a += textureGrad(A, vec3(h.uv[1], layer), h.dx[1], h.dy[1]) * w.y;
    n += hexUnrotate(textureGrad(N, vec3(h.uv[1], layer), h.dx[1], h.dy[1]).xy * 2.0 - 1.0, h.rc[1]) * w.y;
  }
  if (w.z > 0.0) {
    a += textureGrad(A, vec3(h.uv[2], layer), h.dx[2], h.dy[2]) * w.z;
    n += hexUnrotate(textureGrad(N, vec3(h.uv[2], layer), h.dx[2], h.dy[2]).xy * 2.0 - 1.0, h.rc[2]) * w.z;
  }
  MatSample m;
  m.albedo = a.rgb;
  if (max(w.x, max(w.y, w.z)) < 0.98)  // contrast restore only where samples actually mix
    m.albedo = hexPreserve(a.rgb, textureLod(A, vec3(0.5, 0.5, layer), float(textureQueryLevels(A) - 1)).rgb, w);
  m.rough = a.a;
  m.n = n;
  m.ao = dot(vec3(x0.x, x1.x, x2.x), w);
  m.height = dot(vec3(x0.y, x1.y, x2.y), w);
  return m;
}

// Height of one layer at a small uv shift `d` from the point `h` was built for (3 lookups). The shift is a few
// centimetres while a hexagon spans metres, so the hexagon assignment and weights of `h` are reused: no ALU.
float hexHeightAt(sampler2DArray X, HexTile h, vec2 d, float layer) {
  vec3 hs = vec3(0.0);
  for (int i = 0; i < 3; i++) {
    if (h.use[i] == 0.0) continue;
    mat2 R = mat2(h.rc[i].x, h.rc[i].y, -h.rc[i].y, h.rc[i].x);
    hs[i] = textureGrad(X, vec3(h.uv[i] + R * d, layer), h.dx[i], h.dy[i]).y;
  }
  return dot(hexWeights(h, hs), hs);
}

// Parallax occlusion mapping on a hex-tiled height layer: linear search + one secant step. `rayUV` is the uv
// shift for a full height unit along the view ray (into the surface); returns the uv shift (steps 0: none).
vec2 parallaxHex(sampler2DArray X, HexTile h, vec2 rayUV, int steps, float layer) {
  if (steps <= 0) return vec2(0.0);
  float stepD = 1.0 / float(steps), d = 0.0;
  float hPrev = 1.0 - hexHeightAt(X, h, vec2(0.0), layer), dPrev = 0.0;
  if (hPrev <= 0.0) return vec2(0.0);
  for (int i = 0; i < steps; i++) {
    d += stepD;
    float depth = 1.0 - hexHeightAt(X, h, rayUV * d, layer);
    if (depth <= d) {
      float t = (hPrev - dPrev) / max((hPrev - dPrev) - (depth - d), 1e-4);
      return rayUV * mix(dPrev, d, t);
    }
    hPrev = depth;
    dPrev = d;
  }
  return rayUV;
}

// Height-based blend of up to four layers: weights w (sum ~1), heights h in [0, 1]. Only the top `band` of the
// combined height survives, so stones poke through sand instead of fading into it.
vec4 heightBlend(vec4 w, vec4 h, float band) {
  vec4 hw = w * (h + 0.25);
  float m = max(max(hw.x, hw.y), max(hw.z, hw.w));
  hw = max(hw - m * (1.0 - band), 0.0);
  return hw / (hw.x + hw.y + hw.z + hw.w + 1e-5);
}

// Specular anti-aliasing (Tokuyoshi & Kaplanyan 2019): widen GGX alpha by the screen-space normal variance so
// sub-pixel normal detail (detail normals, distant relief) turns into roughness instead of sparkle.
float specularAA(vec3 N, float rough) {
  vec3 du = dFdx(N), dv = dFdy(N);
  float variance = 0.25 * (dot(du, du) + dot(dv, dv));
  float a = rough * rough;
  float a2 = clamp(a * a + min(2.0 * variance, 0.18), 0.0, 1.0);
  return sqrt(sqrt(a2));
}

const float SKIN_SCATTER_SHARE = 0.62;
const vec3 SKIN_WRAP = vec3(0.36, 0.23, 0.18);
const vec3 SKIN_SHADOW_TRANSMISSION = vec3(0.50, 0.38, 0.33);
const float SKIN_BACK_SCATTER = 0.20;
const float SKIN_SHARP_LOBE_SHARE = 0.10;
const float SKIN_SHARP_ROUGHNESS = 0.72;
const float SKIN_BROAD_ROUGHNESS = 1.25;
const float SKIN_RELIEF_SHADE_POWER = 1.35;
const vec3 SKIN_RELIEF_SHADE_TINT = vec3(0.84, 0.75, 0.71);

vec3 skinReliefShade(vec3 reliefNormal, vec3 smoothNormal) {
  float facing = clamp(dot(reliefNormal, smoothNormal), 0.0, 1.0);
  return mix(SKIN_RELIEF_SHADE_TINT, vec3(1.0), pow(facing, SKIN_RELIEF_SHADE_POWER));
}

const float SKIN_BRIGHTEST = 0.46;

float skinShoulderScale(vec3 light) {
  return SKIN_BRIGHTEST / (SKIN_BRIGHTEST + dot(light, vec3(0.2126, 0.7152, 0.0722)));
}

void shadeSkin(Surface s, vec3 Nb, vec3 wp, out vec3 direct, out vec3 ambient) {
  vec3 gloss = vec3(0.0);
  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
    return;
  }
  vec3 V = normalize(u_camPos.xyz - wp);
  vec3 L = u_sunDir.xyz;
  vec3 N = s.N;
  float NoV = max(dot(N, V), 1e-4);
  float NoL = dot(N, L), NoLb = dot(Nb, L);
  float viewDepth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float sh = shadowFactor(wp, Nb, viewDepth);
  vec3 diffColor = s.albedo;
  vec3 scatter = clamp((vec3(NoLb) + SKIN_WRAP) / (1.0 + SKIN_WRAP), 0.0, 1.0);
  vec3 diffuse = diffColor / PI * mix(vec3(max(NoL, 0.0)), scatter, SKIN_SCATTER_SHARE);
  vec3 shC = mix(SKIN_SHADOW_TRANSMISSION, vec3(1.0), sh) + vec3(0.12, 0.045, 0.018) * (sh * (1.0 - sh) * 4.0);
  float sssBand = exp(-NoLb * NoLb * 5.0) * smoothstep(-0.48, 0.28, NoLb);
  vec3 sssTint = diffColor * vec3(0.92, 0.44, 0.26) * (sssBand * 0.11);
  direct = (diffuse * shC + sssTint * (0.50 + 0.50 * sh)) * u_sunColor.rgb;
  if (NoL > 0.0) {
    vec3 H = normalize(V + L);
    float NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
    float r0 = clamp(s.rough * SKIN_SHARP_ROUGHNESS, 0.22, 1.0), r1 = clamp(s.rough * SKIN_BROAD_ROUGHNESS, 0.40, 1.0);
    float a0 = r0 * r0, a1 = r1 * r1;
    float sharpLobe = D_GGX(NoH, a0) * V_SmithGGX(NoV, NoL, a0);
    float broadLobe = D_GGX(NoH, a1) * V_SmithGGX(NoV, NoL, a1);
    float lobes = mix(broadLobe, sharpLobe, SKIN_SHARP_LOBE_SHARE);
    vec3 F = F_Schlick(vec3(0.025), VoH);
    gloss = lobes * F * u_sunColor.rgb * NoL * sh;
  }
  if (s.translucency > 0.0) {
    float back = pow(clamp(dot(V, -L), 0.0, 1.0), 3.6) * 0.55 + SKIN_BACK_SCATTER * clamp(-NoLb, 0.0, 1.0);
    direct += diffColor * vec3(0.95, 0.52, 0.36) * u_sunColor.rgb * back * s.translucency * sh / PI;
  }
  direct += s.emissive;

  vec3 irradiance = mix(vec3(0.16, 0.13, 0.12), skyRadiance(Nb, 5.0) * u_fog.w * mix(vec3(0.98, 0.96, 0.99), vec3(1.08, 1.00, 0.94), clamp(Nb.y * 0.5 + 0.5, 0.0, 1.0)), 0.84);
  vec3 R = reflect(-V, N);
  float rAmb = clamp(s.rough * 1.08, 0.0, 1.0);
  vec3 prefiltered = skyRadiance(R, rAmb * 6.0) * u_fog.w;
  prefiltered *= clamp(1.0 + dot(R, vec3(0.0, 1.0, 0.0)), 0.0, 1.0);
  vec2 brdf = envBRDF(NoV, rAmb);
  float peachFuzz = pow(1.0 - NoV, 3.6) * 0.048;
  vec3 fuzzCol = (diffColor * 0.62 + vec3(0.30, 0.24, 0.20)) * irradiance * peachFuzz;
  vec3 aoTint = mix(vec3(0.92, 0.78, 0.72), vec3(1.0), s.ao) * s.ao;
  ambient = (diffColor * irradiance + prefiltered * (0.028 * brdf.x + brdf.y * 0.65) + fuzzCol) * aoTint + gloss;
}

const float HAIR_WRAP = 0.54;
const float HAIR_PRIMARY_SHIFT = -0.095;
const float HAIR_SECONDARY_SHIFT = 0.14;
const float HAIR_PRIMARY_STRENGTH = 0.075;
const float HAIR_PRIMARY_TINT = 0.72;
const float HAIR_SECONDARY_STRENGTH = 0.36;
const float HAIR_SECONDARY_SPREAD = 0.44;
const float HAIR_LEAST_EXPONENT = 16.0;
const float HAIR_GLOSSIEST_EXPONENT = 48.0;
const float HAIR_AMBIENT_SHEEN = 0.11;
const float HAIR_SMOOTH_LOBE_SHARE = 0.88;
const float HAIR_SHADOW_CLEARANCE = 0.012;
const float HAIR_SHADOW_TRANSMISSION = 0.28;

float strandHighlight(vec3 T, vec3 H, float exponent) {
  float TdotH = dot(T, H);
  float sinTH = sqrt(max(1.0 - TdotH * TdotH, 0.0));
  return smoothstep(-1.0, 0.0, TdotH) * pow(sinTH, exponent);
}

float softStrandHighlight(vec3 T, vec3 N, vec3 H, float exponent) {
  float smoothLobe = pow(clamp(dot(N, H), 0.0, 1.0), exponent);
  return mix(strandHighlight(T, H, exponent), smoothLobe, HAIR_SMOOTH_LOBE_SHARE);
}

vec3 strandTangent(vec3 N, vec3 p, vec2 uv) {
  vec3 dp1 = dFdx(p), dp2 = dFdy(p);
  vec2 duv1 = dFdx(uv), duv2 = dFdy(uv);
  vec3 alongStrand = cross(dp2, N) * duv1.y + cross(N, dp1) * duv2.y;
  alongStrand -= N * dot(alongStrand, N);
  return alongStrand * inversesqrt(max(dot(alongStrand, alongStrand), 1e-12));
}

void shadeHair(Surface s, vec3 T, float shiftJitter, vec3 wp, out vec3 direct, out vec3 ambient) {
  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
    return;
  }
  vec3 V = normalize(u_camPos.xyz - wp);
  vec3 L = u_sunDir.xyz;
  vec3 N = s.N;
  float NoL = dot(N, L);
  float viewDepth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float sh = mix(HAIR_SHADOW_TRANSMISSION, 1.0, shadowFactor(wp + (L + N) * HAIR_SHADOW_CLEARANCE, N, viewDepth));
  float wrapped = clamp((NoL + HAIR_WRAP) / (1.0 + HAIR_WRAP), 0.0, 1.0);
  vec3 H = normalize(V + L);
  float gloss = 1.0 - clamp(s.rough, 0.0, 1.0);
  float exponent = mix(HAIR_LEAST_EXPONENT, HAIR_GLOSSIEST_EXPONENT, gloss);
  vec3 primaryT = normalize(T + N * (HAIR_PRIMARY_SHIFT + shiftJitter));
  vec3 secondaryT = normalize(T + N * (HAIR_SECONDARY_SHIFT + shiftJitter));
  float facing = smoothstep(-0.1, 0.3, NoL);
  vec3 hue = s.albedo / max(max(s.albedo.r, max(s.albedo.g, s.albedo.b)), 1e-3);
  vec3 primaryColour = mix(vec3(1.0), hue, HAIR_PRIMARY_TINT);
  vec3 highlight = primaryColour * HAIR_PRIMARY_STRENGTH * softStrandHighlight(primaryT, N, H, exponent)
                 + s.albedo * HAIR_SECONDARY_STRENGTH * softStrandHighlight(secondaryT, N, H, exponent * HAIR_SECONDARY_SPREAD);
  direct = (s.albedo / PI * wrapped + highlight * facing) * u_sunColor.rgb * sh;
  if (s.translucency > 0.0) {
    float back = pow(clamp(dot(V, -L), 0.0, 1.0), 3.2) * 0.72 + 0.28 * clamp(-NoL, 0.0, 1.0);
    direct += (s.albedo * 1.15 + vec3(0.04, 0.025, 0.015)) * u_sunColor.rgb * back * s.translucency * sh / PI;
  }
  direct += s.emissive;

  vec3 irradiance = skyRadiance(N, 5.0) * u_fog.w;
  vec3 skyAlongStrand = skyRadiance(normalize(N + vec3(0.0, 0.6, 0.0)), 4.0) * u_fog.w;
  float sheen = softStrandHighlight(primaryT, N, normalize(V + vec3(0.0, 1.0, 0.0)), exponent * 0.55);
  float rimSheen = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.6) * 0.14;
  ambient = (s.albedo * irradiance + skyAlongStrand * (HAIR_AMBIENT_SHEEN * sheen + rimSheen)) * s.ao;
}
)";

}  // namespace mm::glsl
