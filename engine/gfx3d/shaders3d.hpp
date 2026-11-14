#pragma once
// GLSL 330 sources of the 3D renderer.
#include <string>

namespace mm::shaders3d {

constexpr int MAX_LIGHTS = 24;

/** Lighting model shared by terrain, entities and water. */
inline const std::string LIGHTING = R"(
uniform sampler2DArray u_tex;
uniform sampler2DShadow u_shadow;
uniform sampler2D u_tileInfo;     // r wall, g visible, b roof, a explored
uniform vec2 u_infoOrigin;        // origin-relative world xz of texel (0,0)
uniform float u_infoSize;
uniform vec3 u_sunDir;            // towards the sun/moon
uniform vec3 u_sunColor;
uniform vec3 u_ambientSky;
uniform vec3 u_ambientGround;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform vec3 u_camPos;
uniform int u_fogOfWar;
uniform float u_memoryLight;
uniform vec4 u_lightPos[24];      // xyz, radius
uniform vec4 u_lightColor[24];    // rgb * intensity, shadows flag
uniform int u_lightCount;

vec4 tileInfo(vec3 wp, vec3 n) {
  return texture(u_tileInfo, (wp.xz - n.xz * 0.45 - u_infoOrigin) / u_infoSize);
}

float shadowPCF(vec4 sp, float ndl) {
  vec3 p = sp.xyz / sp.w * 0.5 + 0.5;
  if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
  float bias = 0.0008 + 0.0015 * (1.0 - ndl);
  vec2 ts = 1.0 / vec2(textureSize(u_shadow, 0));
  float s = 0.0;
  for (int x = -1; x <= 1; x++)
    for (int y = -1; y <= 1; y++) s += texture(u_shadow, vec3(p.xy + vec2(x, y) * ts, p.z - bias));
  return s / 9.0;
}

// walls block torch light: march through the 2D wall grid from fragment to light
float lightOcclusion(vec3 wp, vec3 n, vec3 lp) {
  vec2 a = wp.xz - n.xz * 0.45 - u_infoOrigin;
  vec2 b = lp.xz - u_infoOrigin;
  ivec2 ta = ivec2(floor(a)), tb = ivec2(floor(b));
  int steps = int(ceil(length(b - a) * 2.0));
  int size = int(u_infoSize);
  float vis = 1.0;
  for (int i = 1; i < 32; i++) {
    if (i >= steps) break;
    ivec2 t = ivec2(floor(mix(a, b, float(i) / float(steps))));
    if (t == ta || t == tb || t.x < 0 || t.y < 0 || t.x >= size || t.y >= size) continue;
    vis *= 1.0 - texelFetch(u_tileInfo, t, 0).r;
    if (vis < 0.02) return 0.0;
  }
  return vis;
}

vec3 shade(vec3 albedo, vec3 n, vec3 wp, float ao, vec4 sp, float roof) {
  float hemi = n.y * 0.5 + 0.5;
  vec3 col = mix(u_ambientGround, u_ambientSky, hemi) * mix(1.0, 0.16, roof) * ao;
  float ndl = max(dot(n, u_sunDir), 0.0);
  if (ndl > 0.0) col += u_sunColor * ndl * shadowPCF(sp, ndl) * (1.0 - roof * 0.85);
  for (int i = 0; i < 24; i++) {
    if (i >= u_lightCount) break;
    vec3 L = u_lightPos[i].xyz - wp;
    float d = length(L);
    float r = u_lightPos[i].w;
    if (d >= r) continue;
    float att = 1.0 - d / r;
    att *= att;
    float nl = max(dot(n, L / max(d, 1e-3)), 0.0) * 0.75 + 0.25;
    float occ = u_lightColor[i].w > 0.5 ? lightOcclusion(wp, n, u_lightPos[i].xyz) : 1.0;
    col += u_lightColor[i].rgb * att * nl * occ * mix(1.0, ao, 0.6);
  }
  return albedo * col;
}

vec3 fogOfWar(vec3 col, vec3 albedo, vec4 info) {
  if (u_fogOfWar == 0) return col;
  float visible = smoothstep(0.15, 0.85, info.g);
  float remembered = clamp(info.a - visible, 0.0, 1.0);
  float lum = dot(albedo, vec3(0.3, 0.59, 0.11));
  return col * visible + vec3(lum) * vec3(0.42, 0.47, 0.62) * u_memoryLight * (1.0 - 0.6 * info.b) * remembered;
}

vec3 distanceFog(vec3 col, vec3 wp) {
  float d = length(wp - u_camPos);
  return mix(col, u_fogColor, 1.0 - exp(-max(d - 12.0, 0.0) * u_fogDensity));
}
)";

inline const std::string TERRAIN_VS = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_uvl;
layout(location = 2) in vec4 a_normal;
layout(location = 3) in vec4 a_color;
layout(location = 4) in vec4 a_misc;  // ao, frames, flags, wind
uniform mat4 u_viewProj;
uniform mat4 u_lightViewProj;
uniform vec3 u_offset;
uniform float u_time;
out vec3 v_world;
out vec3 v_uvl;
out vec3 v_normal;
out vec4 v_color;
out float v_ao;
flat out int v_flags;
out vec4 v_shadowPos;
void main() {
  vec3 p = a_pos + u_offset;
  int flags = int(a_misc.z + 0.5);
  float wind = a_misc.w / 255.0;
  if ((flags & 4) != 0) {
    p.x += sin(u_time * 1.7 + p.x * 0.7 + p.z * 0.3) * 0.08 * wind;
    p.z += cos(u_time * 1.3 + p.z * 0.6) * 0.06 * wind;
  }
  if ((flags & 8) != 0) p.y += sin(u_time * 1.2 + p.x * 0.9) * 0.03 + cos(u_time * 0.9 + p.z * 1.1) * 0.03;
  float frames = max(a_misc.y, 1.0);
  v_uvl = vec3(a_uvl.xy, a_uvl.z + mod(floor(u_time * 3.0), frames));
  v_world = p;
  v_normal = a_normal.xyz;
  v_color = a_color;
  v_ao = a_misc.x / 255.0;
  v_flags = flags;
  v_shadowPos = u_lightViewProj * vec4(p + a_normal.xyz * 0.04, 1.0);
  gl_Position = u_viewProj * vec4(p, 1.0);
}
)";

inline const std::string TERRAIN_FS = "#version 330 core\n" + LIGHTING + R"(
uniform vec3 u_focus;   // player position (cut-away of occluding geometry)
in vec3 v_world;
in vec3 v_uvl;
in vec3 v_normal;
in vec4 v_color;
in float v_ao;
flat in int v_flags;
in vec4 v_shadowPos;
out vec4 o_color;
void main() {
  vec4 tex = texture(u_tex, v_uvl);
  if ((v_flags & 2) != 0 && tex.a < 0.5) discard;

  // dithered cut-away of geometry between camera and player
  vec3 toF = u_focus + vec3(0.0, 0.8, 0.0) - u_camPos;
  float lenF = length(toF);
  vec3 dir = toF / lenF;
  float t = dot(v_world - u_camPos, dir);
  float dLine = length(v_world - u_camPos - dir * t);
  if ((v_flags & 16) != 0 && t < lenF - 0.6 && v_world.y > u_focus.y + 0.6 && dLine < 1.8) {
    ivec2 c = ivec2(gl_FragCoord.xy) & 1;
    if (dLine < 1.2 || c.x == c.y) discard;
  }

  vec3 albedo = pow(tex.rgb, vec3(2.2)) * v_color.rgb;
  vec3 n = normalize(v_normal);
  vec4 info = tileInfo(v_world, n);
  vec3 col = shade(albedo, n, v_world, v_ao, v_shadowPos, info.b);
  if ((v_flags & 1) != 0) col += albedo * v_color.a * 4.0;
  col = fogOfWar(col, albedo, info);
  o_color = vec4(distanceFog(col, v_world), 1.0);
}
)";

inline const std::string WATER_FS = "#version 330 core\n" + LIGHTING + R"(
uniform float u_time;
uniform vec3 u_skyReflect;
in vec3 v_world;
in vec3 v_uvl;
in vec3 v_normal;
in vec4 v_color;
in float v_ao;
flat in int v_flags;
in vec4 v_shadowPos;
out vec4 o_color;
void main() {
  vec3 albedo = pow(texture(u_tex, v_uvl).rgb, vec3(2.2)) * v_color.rgb;
  vec3 n = normalize(vec3(sin(u_time * 1.3 + v_world.x * 2.1) * 0.06, 1.0, cos(u_time * 1.1 + v_world.z * 1.7) * 0.06));
  vec4 info = tileInfo(v_world, vec3(0.0, 1.0, 0.0));
  vec3 col = shade(albedo, n, v_world, 1.0, v_shadowPos, info.b);
  vec3 V = normalize(u_camPos - v_world);
  float fres = 0.08 + 0.6 * pow(1.0 - max(dot(n, V), 0.0), 4.0);
  vec3 R = reflect(-V, n);
  float spec = pow(max(dot(R, u_sunDir), 0.0), 80.0) * shadowPCF(v_shadowPos, 1.0);
  col = mix(col, u_skyReflect, fres) + u_sunColor * spec * 1.5;
  col = fogOfWar(col, albedo, info);
  o_color = vec4(distanceFog(col, v_world), mix(0.72, 0.92, fres));
}
)";

inline const std::string BOX_VS = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec4 i_m0;
layout(location = 3) in vec4 i_m1;
layout(location = 4) in vec4 i_m2;
layout(location = 5) in vec4 i_m3;
layout(location = 6) in vec4 i_color;  // rgb, emissive / 8
uniform mat4 u_viewProj;
uniform mat4 u_lightViewProj;
out vec3 v_world;
out vec3 v_normal;
out vec4 v_color;
out vec4 v_shadowPos;
void main() {
  mat4 m = mat4(i_m0, i_m1, i_m2, i_m3);
  vec4 p = m * vec4(a_pos, 1.0);
  v_world = p.xyz;
  v_normal = normalize(mat3(m) * a_normal);
  v_color = i_color;
  v_shadowPos = u_lightViewProj * vec4(p.xyz + v_normal * 0.03, 1.0);
  gl_Position = u_viewProj * p;
}
)";

inline const std::string BOX_FS = "#version 330 core\n" + LIGHTING + R"(
in vec3 v_world;
in vec3 v_normal;
in vec4 v_color;
in vec4 v_shadowPos;
out vec4 o_color;
void main() {
  vec3 albedo = pow(v_color.rgb, vec3(2.2));
  vec3 n = normalize(v_normal);
  vec4 info = tileInfo(v_world, vec3(0.0));
  vec3 col = shade(albedo, n, v_world, 1.0, v_shadowPos, info.b) + albedo * v_color.a * 8.0;
  o_color = vec4(distanceFog(col, v_world), 1.0);
}
)";

inline const std::string SHADOW_TERRAIN_VS = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_uvl;
layout(location = 4) in vec4 a_misc;
uniform mat4 u_lightViewProj;
uniform vec3 u_offset;
out vec3 v_uvl;
flat out int v_flags;
void main() {
  v_uvl = a_uvl;
  v_flags = int(a_misc.z + 0.5);
  gl_Position = u_lightViewProj * vec4(a_pos + u_offset, 1.0);
}
)";

inline const std::string SHADOW_TERRAIN_FS = R"(#version 330 core
uniform sampler2DArray u_tex;
in vec3 v_uvl;
flat in int v_flags;
void main() {
  if ((v_flags & 2) != 0 && texture(u_tex, v_uvl).a < 0.5) discard;
}
)";

inline const std::string SHADOW_BOX_VS = R"(#version 330 core
layout(location = 0) in vec3 a_pos;
layout(location = 2) in vec4 i_m0;
layout(location = 3) in vec4 i_m1;
layout(location = 4) in vec4 i_m2;
layout(location = 5) in vec4 i_m3;
uniform mat4 u_lightViewProj;
void main() { gl_Position = u_lightViewProj * (mat4(i_m0, i_m1, i_m2, i_m3) * vec4(a_pos, 1.0)); }
)";

inline const std::string EMPTY_FS = "#version 330 core\nvoid main() {}\n";

inline const std::string PARTICLE_VS = R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec4 i_posSize;
layout(location = 2) in vec4 i_color;
uniform mat4 u_viewProj;
uniform vec3 u_camRight;
uniform vec3 u_camUp;
out vec2 v_uv;
out vec4 v_color;
void main() {
  vec3 p = i_posSize.xyz + (u_camRight * (a_corner.x - 0.5) + u_camUp * (a_corner.y - 0.5)) * i_posSize.w;
  v_uv = a_corner;
  v_color = i_color;
  gl_Position = u_viewProj * vec4(p, 1.0);
}
)";

inline const std::string PARTICLE_FS = R"(#version 330 core
uniform sampler2DArray u_tex;
uniform float u_layer;
uniform float u_boost;
in vec2 v_uv;
in vec4 v_color;
out vec4 o_color;
void main() {
  float a = texture(u_tex, vec3(v_uv, u_layer)).a * v_color.a;
  if (a < 0.01) discard;
  o_color = vec4(pow(v_color.rgb, vec3(2.2)) * u_boost, a);
}
)";

inline const std::string FULLSCREEN_VS = R"(#version 330 core
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

inline const std::string SKY_FS = R"(#version 330 core
uniform vec3 u_camForward, u_camRight, u_camUp;
uniform float u_tanHalfFov, u_aspect;
uniform vec3 u_zenith, u_horizon, u_sunDir, u_sunColor;
uniform float u_stars;
uniform float u_isMoon;
in vec2 v_uv;
out vec4 o_color;
float hash(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }
void main() {
  vec2 s = v_uv * 2.0 - 1.0;
  vec3 dir = normalize(u_camForward + u_camRight * s.x * u_tanHalfFov * u_aspect + u_camUp * s.y * u_tanHalfFov);
  float h = max(dir.y, 0.0);
  vec3 col = mix(u_horizon, u_zenith, pow(h, 0.45));
  if (dir.y < 0.0) col = u_horizon * (1.0 - min(-dir.y * 2.0, 0.6));
  float sd = max(dot(dir, u_sunDir), 0.0);
  float disk = smoothstep(u_isMoon > 0.5 ? 0.9994 : 0.9990, 1.0, sd);
  col += u_sunColor * (disk * (u_isMoon > 0.5 ? 6.0 : 30.0) + pow(sd, 12.0) * 0.25);
  if (u_stars > 0.0 && dir.y > 0.0) {
    vec3 g = floor(dir * 220.0);
    float st = step(0.9975, hash(g));
    col += vec3(st) * u_stars * (0.6 + 0.4 * hash(g + 1.0)) * smoothstep(0.0, 0.3, dir.y) * 2.0;
  }
  o_color = vec4(col, 1.0);
}
)";

inline const std::string BLOOM_PREFILTER_FS = R"(#version 330 core
uniform sampler2D u_src;
uniform vec2 u_texel;
uniform float u_threshold;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec3 c = (texture(u_src, v_uv + u_texel * vec2(-1, -1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, -1)).rgb +
            texture(u_src, v_uv + u_texel * vec2(-1, 1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, 1)).rgb) * 0.25;
  float br = max(c.r, max(c.g, c.b));
  float soft = clamp(br - u_threshold + 0.5, 0.0, 1.0);
  soft = soft * soft * 0.5;
  float w = max(soft, br - u_threshold) / max(br, 1e-4);
  o_color = vec4(c * w, 1.0);
}
)";

inline const std::string BLOOM_DOWN_FS = R"(#version 330 core
uniform sampler2D u_src;
uniform vec2 u_texel;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec3 c = texture(u_src, v_uv).rgb * 0.5;
  c += (texture(u_src, v_uv + u_texel * vec2(-1, -1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, -1)).rgb +
        texture(u_src, v_uv + u_texel * vec2(-1, 1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, 1)).rgb) * 0.125;
  o_color = vec4(c, 1.0);
}
)";

inline const std::string BLOOM_UP_FS = R"(#version 330 core
uniform sampler2D u_src;
uniform vec2 u_texel;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec3 c = texture(u_src, v_uv).rgb * 4.0;
  c += (texture(u_src, v_uv + u_texel * vec2(-1, 0)).rgb + texture(u_src, v_uv + u_texel * vec2(1, 0)).rgb +
        texture(u_src, v_uv + u_texel * vec2(0, -1)).rgb + texture(u_src, v_uv + u_texel * vec2(0, 1)).rgb) * 2.0;
  c += texture(u_src, v_uv + u_texel * vec2(-1, -1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, -1)).rgb +
       texture(u_src, v_uv + u_texel * vec2(-1, 1)).rgb + texture(u_src, v_uv + u_texel * vec2(1, 1)).rgb;
  o_color = vec4(c / 16.0, 1.0);
}
)";

inline const std::string COMPOSITE_FS = R"(#version 330 core
uniform sampler2D u_hdr;
uniform sampler2D u_bloom;
uniform float u_exposure;
uniform float u_bloomStrength;
uniform float u_time;
in vec2 v_uv;
out vec4 o_color;
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
void main() {
  vec3 hdr = texture(u_hdr, v_uv).rgb + texture(u_bloom, v_uv).rgb * u_bloomStrength;
  vec3 col = pow(aces(hdr * u_exposure), vec3(1.0 / 2.2));
  vec2 q = v_uv - 0.5;
  col *= 1.0 - dot(q, q) * 0.45;
  col += (hash(gl_FragCoord.xy + fract(u_time) * 61.0) - 0.5) / 255.0;
  o_color = vec4(col, 1.0);
}
)";

}  // namespace mm::shaders3d
