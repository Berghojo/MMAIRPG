#include "engine/render/renderer.hpp"

#include <string>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <tuple>

#include "engine/render/shaders_mesh.hpp"
#include "engine/render/shaders_city.hpp"
#include "engine/render/shaders_pbr.hpp"
#include "engine/render/shaders_effects.hpp"
#include "engine/render/shaders_post.hpp"
#include "engine/gfx/image.hpp"

namespace mm {
namespace {
constexpr int BLOOM_LEVELS = 7;
constexpr int LUM_SIZE = 256;
constexpr gl::GLuint STYLE_UBO = 4;
constexpr float NOISE_SHIFT_PER_FRAME = 5.588238f;
constexpr uint64_t NOISE_CYCLE_FRAMES = 64;

Vec4 v4(Vec3 v, float w) { return {v.x, v.y, v.z, w}; }

float halton(uint32_t idx, uint32_t base) {
    float f = 1.0f, r = 0.0f;
    while (idx > 0u) {
        f /= float(base);
        r += f * float(idx % base);
        idx /= base;
    }
    return r;
}

Mat4 normalMatrixFromAffine(const Mat4& m) {
    const Vec3 c0{m(0, 0), m(1, 0), m(2, 0)};
    const Vec3 c1{m(0, 1), m(1, 1), m(2, 1)};
    const Vec3 c2{m(0, 2), m(1, 2), m(2, 2)};
    const Vec3 n0 = cross(c1, c2);
    const Vec3 n1 = cross(c2, c0);
    const Vec3 n2 = cross(c0, c1);
    const float det = dot(c0, n0);
    const float invDet = std::abs(det) > 1e-12f ? 1.0f / det : 0.0f;
    return Mat4{n0.x * invDet, n0.y * invDet, n0.z * invDet, 0.0f,
                n1.x * invDet, n1.y * invDet, n1.z * invDet, 0.0f,
                n2.x * invDet, n2.y * invDet, n2.z * invDet, 0.0f,
                0.0f,          0.0f,          0.0f,          1.0f};
}

constexpr float OVERCAST_CLOUDS = 0.55f;

Environment styledEnvironment(Environment env, const ArtStyle& style) {
    env.fogDensity *= styledFogDensity(style, env.sunDir.y);
    env.fogTint = env.fogTint * style.fogTint;
    env.haze = env.haze * style.haze + style.hazeAdd;
    if (style.cloudCoverage >= 0) env.cloudCoverage = style.cloudCoverage;
    env.cloudCoverage += (OVERCAST_CLOUDS - env.cloudCoverage) * env.overcast;
    return env;
}

GpuTexture makeTarget(int w, int h, gl::GLenum fmt, gl::GLenum filter = gl::LINEAR, int levels = 1) {
    TextureDesc d;
    d.width = std::max(1, w);
    d.height = std::max(1, h);
    d.format = fmt;
    d.levels = levels;
    d.minFilter = levels > 1 ? gl::LINEAR_MIPMAP_LINEAR : filter;
    d.magFilter = filter;
    return GpuTexture(d);
}

constexpr int MARKER_BOX_VERTICES = 14;
const std::string MARKER_REACH = R"(
float markerHalfHeight(float radius) { return 1.2 + 0.12 * radius; }
)";
const std::string MARKER_VS = glsl::HEADER + MARKER_REACH + R"(
uniform vec4 u_m0;
void main() {
  int bit = 1 << gl_VertexID;
  vec3 corner = vec3((0x287a & bit) != 0, (0x02af & bit) != 0, (0x31e3 & bit) != 0) * 2.0 - 1.0;
  gl_Position = u_viewProj * vec4(u_m0.xyz + corner * vec3(u_m0.w, markerHalfHeight(u_m0.w), u_m0.w), 1.0);
}
)";
const std::string MARKER_FS = glsl::HEADER + MARKER_REACH + R"(
layout(binding = 3) uniform sampler2D u_depth;
uniform vec4 u_m0;  // centre xyz, outer radius
uniform vec4 u_m1;  // shape, inner radius, half angle, yaw
uniform vec4 u_m2;  // colour rgb, progress
uniform float u_pattern;
layout(location = 0) out vec4 o_color;
const float LOWEST_FACING_UP = 0.45;
vec3 groundUnderPixel() {
  vec2 uv = gl_FragCoord.xy / vec2(textureSize(u_depth, 0));
  vec4 p = u_invViewProj * vec4(uv * 2.0 - 1.0, max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7), 1.0);
  return p.xyz / p.w;
}
float patternLine(vec2 at, float r, float R) {
  float angle = atan(at.x, at.y);
  if (u_pattern < 0.5) return 0.0;
  if (u_pattern < 1.5) return smoothstep(0.80, 0.95, abs(sin(angle * 8.0))) * smoothstep(0.25, 0.45, r / R);
  if (u_pattern < 2.5) return smoothstep(0.55, 0.85, sin((at.x + at.y) * 4.2));
  if (u_pattern > 3.5) return 0.0;
  return smoothstep(0.70, 0.92, sin(r * 5.2));
}
float scorchNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1, 0), vec2(127.1, 311.7)), dot(i + vec2(0, 1), vec2(127.1, 311.7)), dot(i + vec2(1, 1), vec2(127.1, 311.7)))) * 43758.5453);
  return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}
float paintNoise(vec2 p) { return scorchNoise(p) * 0.62 + scorchNoise(p * 2.7 + 9.1) * 0.38; }
float glowingCracks(vec2 p, float width) {
  vec2 bent = p + 0.45 * vec2(scorchNoise(p * 1.3 + 4.0), scorchNoise(p * 1.3 + 17.0));
  float coarse = abs(scorchNoise(bent * 1.5) - 0.5), fine = abs(scorchNoise(bent * 3.4 + 31.0) - 0.5);
  return max(smoothstep(width, 0.0, coarse), 0.6 * smoothstep(width * 0.8, 0.0, fine));
}
vec4 scorched(vec2 at, float height) {
  float angle = atan(at.x, at.y), share = length(at) / u_m0.w;
  float splash = scorchNoise(vec2(cos(angle), sin(angle)) * 5.0 + u_m0.xz) * 0.55 + scorchNoise(vec2(cos(angle), sin(angle)) * 13.0 + u_m0.zx) * 0.25;
  float ragged = paintNoise(at * 2.1 + u_m0.xz);
  float reach = 0.5 + 0.55 * splash;
  float soot = smoothstep(reach, reach * 0.35, share + (ragged - 0.5) * 0.25) * u_m2.w * smoothstep(0.30, 0.12, abs(height));
  float embers = glowingCracks(at * 1.3 + u_m0.xz, 0.07) * smoothstep(0.85, 0.2, share) * step(0.01, soot);
  return vec4(u_m2.rgb * embers * (0.8 + 0.2 * sin(u_time * 7.0 + ragged * 20.0)), soot * 0.82);
}
vec4 outlined(vec2 at, float r, float R) {
  const float QUARTERS = 4.0;
  float halfWidth = 0.028 + 0.012 * R, soft = clamp(fwidth(r), 0.01, 0.3);
  float inward = R - 2.0 * halfWidth - r;
  float turn = atan(at.x, at.y) / 6.2831853 * QUARTERS + u_time * 0.12;
  float nearGap = abs(fract(turn) - 0.5) * 2.0;
  float bracket = smoothstep(0.9, 0.86, nearGap);
  float thick = halfWidth * mix(0.55, 1.35, smoothstep(0.55, 0.85, nearGap));
  float line = smoothstep(thick + soft, thick, abs(inward)) * bracket;
  float rim = smoothstep(2.0 * thick + soft, thick, abs(inward)) * bracket;
  float fine = 0.55 * smoothstep(halfWidth * 0.35 + soft, halfWidth * 0.35, abs(inward - 4.5 * halfWidth));
  float point = smoothstep(soft, -soft, abs(fract(turn + 0.5) - 0.5) / QUARTERS * 6.2831853 * r - 0.5 * (inward + 2.0 * halfWidth)) * step(-2.0 * halfWidth, inward) * step(inward, 5.0 * halfWidth);
  float glow = 0.2 * smoothstep(0.35 * R, 0.0, max(inward, 0.0)) * step(0.0, inward);
  float bright = max(max(line, fine), max(point, glow));
  return vec4(u_m2.rgb * bright, max(max(0.6 * rim, 0.9 * line), 0.7 * point)) * u_m2.w;
}
vec4 shaded(float r, float R) {
  float share = r / R;
  return vec4(0.0, 0.0, 0.0, u_m2.w * (0.55 * smoothstep(1.0, 0.35, share) + 0.45 * smoothstep(0.62, 0.3, share)));
}
float borderTeeth(vec2 at, float depthIn, float run) {
  const float TOOTH = 0.42, LINE = 0.05, BAND = 0.24;
  float slant = fract(run / TOOTH + depthIn * 1.6 - u_time * 0.7);
  float tooth = smoothstep(0.0, 0.08, slant) * smoothstep(0.55, 0.47, slant);
  return tooth * smoothstep(LINE, LINE + 0.03, depthIn) * smoothstep(BAND, BAND - 0.03, depthIn) * 0.75 + smoothstep(0.02, 0.0, abs(depthIn - BAND - 0.03));
}
vec4 blessed(vec2 at, float r, float R, float inside, float edge, float depthIn) {
  float share = r / R, angle = atan(at.x, at.y) + u_time * 0.12;
  float soft = max(fwidth(share), 0.004) * 1.5;
  float petals = smoothstep(0.012 + soft, 0.0, abs(share - 0.88 * sqrt(abs(cos(angle * 3.0)))));
  petals += 0.6 * smoothstep(0.01 + soft, 0.0, abs(share - 0.6 * sqrt(abs(sin(angle * 3.0 + 0.5)))));
  float breath = fract(u_time * 0.35);
  float ripple = exp(-pow((share - breath) * 14.0, 2.0)) * (1.0 - breath);
  float mist = smoothstep(0.4, 0.8, paintNoise(at * 1.1 + vec2(u_time * 0.25, -u_time * 0.18)));
  float fill = step(share, u_m2.w);
  float light = 0.95 * edge + inside * (0.45 * petals + 0.3 * ripple + 0.16 * mist + 0.1 * fill + 0.35 * smoothstep(0.03, 0.0, abs(depthIn - 0.18)));
  return vec4(u_m2.rgb * light, inside * (0.12 + 0.2 * edge));
}
vec4 threatening(vec2 at, float r, float R, float k, float inside, float edge, float depthIn, float run) {
  float ragged = (paintNoise(at * 2.3) - 0.5) * 0.05;
  float ahead = u_m2.w - (k + ragged * step(k, 0.97));
  float lasting = step(0.999, u_m2.w);
  float burnt = max(smoothstep(-0.01, 0.01, ahead), lasting) * inside;
  float front = smoothstep(0.035, 0.0, abs(ahead)) * inside * (1.0 - lasting);
  float trail = exp(-max(ahead, 0.0) * 7.0) * burnt * (1.0 - lasting);
  float cracks = glowingCracks(at * 0.9 + u_m0.xz, 0.075);
  float urgent = smoothstep(0.75, 1.0, u_m2.w) * (1.0 - lasting);
  float beat = 0.5 + 0.5 * sin(u_m2.w * 60.0);
  float heat = 0.75 + 0.25 * sin(u_time * 4.0 + paintNoise(at * 1.4) * 12.0);
  float light = edge * (1.0 + 0.5 * urgent * beat) + 0.55 * borderTeeth(at, depthIn, run) * inside + 1.1 * front +
                burnt * (0.1 + 0.62 * cracks * heat) + 0.32 * trail + 0.06 * inside + 0.12 * cracks * inside * (1.0 - burnt) +
                0.26 * inside * patternLine(at, r, R) + 0.16 * urgent * beat * inside;
  float dark = inside * (0.16 + 0.24 * burnt * (1.0 - cracks) + 0.3 * smoothstep(0.34, 0.0, depthIn));
  return vec4(u_m2.rgb * light + vec3(0.5, 0.42, 0.3) * front, dark);
}
void main() {
  vec3 ground = groundUnderPixel();
  vec3 facing = cross(dFdx(ground), dFdy(ground));
  vec2 v_local = ground.xz - u_m0.xz;
  float R = u_m0.w, r = length(v_local);
  int shape = int(u_m1.x + 0.5);
  float ang = abs(mod(atan(v_local.x, v_local.y) - u_m1.w + 3.14159265, 6.2831853) - 3.14159265);
  float px = min(fwidth(r) * 1.5, 0.3);
  if (ground.y < u_m0.y - markerHalfHeight(R) || ground.y > u_m0.y + 0.5 * markerHalfHeight(R) || abs(facing.y) < LOWEST_FACING_UP * length(facing)) discard;
  if (u_pattern > 5.5 && u_pattern < 6.5) {
    o_color = outlined(v_local, r, R);
    return;
  }
  if (u_pattern > 4.5 && u_pattern < 5.5) {
    o_color = shaded(r, R);
    return;
  }
  if (u_pattern > 3.5 && u_pattern < 4.5) {
    o_color = scorched(v_local, ground.y - u_m0.y);
    return;
  }
  float d = r - R;
  if (shape == 1) d = max(d, u_m1.y - r);
  if (shape == 2) d = max(d, (ang - u_m1.z) * max(r, 0.5));
  if (d > px) discard;
  float inside = smoothstep(px, -px, d);
  float edge = smoothstep(0.18, 0.0, abs(d)) * inside + smoothstep(px, 0.0, abs(d));
  float k = shape == 1 ? (R - r) / max(R - u_m1.y, 0.01) : r / R;
  float run = shape == 2 && (ang - u_m1.z) * max(r, 0.5) > r - R ? r : atan(v_local.x, v_local.y) * R;
  o_color = u_pattern > 6.5 ? blessed(v_local, r, R, inside, edge, -d) : threatening(v_local, r, R, k, inside, edge, -d, run);
}
)";
}  // namespace

Renderer::Renderer(JobSystem& jobs, const Heightfield& hf, MeshPool& meshes, MaterialArrays terrainMaterials,
                   MaterialArrays vegetationMaterials, std::vector<VegetationType> vegTypes, std::vector<PlacementRule> rules)
    : hf_(hf), meshes_(meshes), vegMaterials_(std::move(vegetationMaterials)) {
    gl::ClipControl(gl::LOWER_LEFT, gl::ZERO_TO_ONE);
    gl::Enable(gl::TEXTURE_CUBE_MAP_SEAMLESS);
    terrain_ = std::make_unique<TerrainRenderer>(hf, std::move(terrainMaterials));
    vegetation_ = std::make_unique<VegetationSystem>(jobs, hf, meshes, std::move(vegTypes), std::move(rules));
    grass_ = std::make_unique<GrassSystem>();
    atmosphere_ = std::make_unique<Atmosphere>();
    ibl_ = std::make_unique<IblEnvironment>();
    pbrMaterials_ = std::make_unique<PbrMaterialLibrary>();
    gaslight_ = std::make_unique<Gaslight>();
    ring_ = std::make_unique<RingBuffer>(192u << 20, 3);
    setReflectionProbes({});

    createShadowMap(settings.shadowSize);

    using namespace shaders;
    resolve_ = std::make_unique<Shader>(FULLSCREEN_VS, RESOLVE_FS, "resolve");
    ssao_ = std::make_unique<Shader>(FULLSCREEN_VS, SSAO_FS, "ssao");
    aoBlur_s_ = std::make_unique<Shader>(FULLSCREEN_VS, AO_BLUR_FS, "ao-blur");
    hizCopy_ = std::make_unique<Shader>(ComputeSource{HIZ_COPY_CS}, "hiz-copy");
    hizDown_ = std::make_unique<Shader>(ComputeSource{HIZ_DOWN_CS}, "hiz-down");
    ssgi_s_ = std::make_unique<Shader>(FULLSCREEN_VS, SSGI_FS, "ssgi");
    ssgiBlur_s_ = std::make_unique<Shader>(FULLSCREEN_VS, SSGI_BLUR_FS, "ssgi-blur");
    ssr_ = std::make_unique<Shader>(FULLSCREEN_VS, SSR_FS, "ssr");
    taa_ = std::make_unique<Shader>(FULLSCREEN_VS, TAA_FS, "taa");
    dof_ = std::make_unique<Shader>(FULLSCREEN_VS, DOF_FS, "dof");
    skinScatter_ = std::make_unique<Shader>(FULLSCREEN_VS, SKIN_SCATTER_FS, "skinscatter");
    luminance_ = std::make_unique<Shader>(FULLSCREEN_VS, LUMINANCE_FS, "luminance");
    exposureCs_ = std::make_unique<Shader>(ComputeSource{EXPOSURE_CS}, "exposure");
    prefilter_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_PREFILTER_FS, "bloom-prefilter");
    down_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_DOWN_FS, "bloom-down");
    up_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_UP_FS, "bloom-up");
    tonemap_ = std::make_unique<Shader>(FULLSCREEN_VS, TONEMAP_FS, "tonemap");
    fxaa_ = std::make_unique<Shader>(FULLSCREEN_VS, FXAA_FS, "fxaa");
    water_ = std::make_unique<Shader>(WATER_VS, WATER_FS, "water");
    particle_ = std::make_unique<Shader>(PARTICLE_VS, PARTICLE_FS, "particles");
    marker_ = std::make_unique<Shader>(MARKER_VS, MARKER_FS, "ground-marker");
    effect_ = std::make_unique<Shader>(EFFECT_VS, EFFECT_FS, "ability-effect");
    vegMain_ = std::make_unique<Shader>(vegetationVS(false), VEGETATION_FS, "vegetation");
    vegShadow_ = std::make_unique<Shader>(vegetationVS(true), VEGETATION_SHADOW_FS, "vegetation-shadow");
    dynMain_ = std::make_unique<Shader>(dynamicVS(false), DYNAMIC_FS, "dynamic");
    spirit_ = std::make_unique<Shader>(dynamicVS(false), SPIRIT_FS, "spirit");
    dynShadow_ = std::make_unique<Shader>(dynamicVS(true), EMPTY_FS, "dynamic-shadow");
    pbrMain_ = std::make_unique<Shader>(pbrVS(false), PBR_FS, "pbr");
    pbrShadow_ = std::make_unique<Shader>(pbrVS(true), PBR_SHADOW_FS, "pbr-shadow");
    pbrGlass_ = std::make_unique<Shader>(pbrVS(false), PBR_GLASS_FS, "pbr-glass");

    gl::CreateVertexArrays(1, &emptyVao_);
    // dynamic meshes: pool vertices + per-instance attributes from the ring buffer (binding 1)
    gl::CreateVertexArrays(1, &dynVao_);
    gl::VertexArrayVertexBuffer(dynVao_, 0, meshes_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(dynVao_, meshes_.ibo());
    setupMeshVertexFormat(dynVao_);
    gl::VertexArrayBindingDivisor(dynVao_, 1, 1);
    for (gl::GLuint a = 5; a <= 11; ++a) {
        gl::EnableVertexArrayAttrib(dynVao_, a);
        gl::VertexArrayAttribFormat(dynVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(dynVao_, a, 1);
    }
    for (gl::GLuint a = 14; a <= 15; ++a) {  // lipstick, surface relief (after the skin influences at 12, 13)
        gl::EnableVertexArrayAttrib(dynVao_, a);
        gl::VertexArrayAttribFormat(dynVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 7) * 16);
        gl::VertexArrayAttribBinding(dynVao_, a, 1);
    }
    // skin influences: second per-vertex stream, indexed like the pool's vertex buffer
    gl::VertexArrayVertexBuffer(dynVao_, 2, meshes_.skinVbo(), 0, sizeof(SkinInfluence));
    gl::EnableVertexArrayAttrib(dynVao_, 12);
    gl::VertexArrayAttribIFormat(dynVao_, 12, 4, gl::UNSIGNED_BYTE, 0);
    gl::VertexArrayAttribBinding(dynVao_, 12, 2);
    gl::EnableVertexArrayAttrib(dynVao_, 13);
    gl::VertexArrayAttribFormat(dynVao_, 13, 4, gl::UNSIGNED_BYTE, gl::TRUE_, 4);
    gl::VertexArrayAttribBinding(dynVao_, 13, 2);
    gl::CreateVertexArrays(1, &pbrVao_);
    gl::VertexArrayVertexBuffer(pbrVao_, 0, meshes_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(pbrVao_, meshes_.ibo());
    setupPbrVertexFormat(pbrVao_);
    gl::VertexArrayVertexBuffer(pbrVao_, 2, meshes_.skinVbo(), 0, sizeof(SkinInfluence));
    gl::EnableVertexArrayAttrib(pbrVao_, 6);
    gl::VertexArrayAttribIFormat(pbrVao_, 6, 4, gl::UNSIGNED_BYTE, 0);
    gl::VertexArrayAttribBinding(pbrVao_, 6, 2);
    gl::EnableVertexArrayAttrib(pbrVao_, 7);
    gl::VertexArrayAttribFormat(pbrVao_, 7, 4, gl::UNSIGNED_BYTE, gl::TRUE_, 4);
    gl::VertexArrayAttribBinding(pbrVao_, 7, 2);

    quad_ = createUnitQuad();
    gl::CreateVertexArrays(1, &particleVao_);
    gl::VertexArrayVertexBuffer(particleVao_, 0, quad_, 0, 8);
    gl::EnableVertexArrayAttrib(particleVao_, 0);
    gl::VertexArrayAttribFormat(particleVao_, 0, 2, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(particleVao_, 0, 0);
    gl::VertexArrayBindingDivisor(particleVao_, 1, 1);
    for (gl::GLuint a = 5; a <= 7; ++a) {
        gl::EnableVertexArrayAttrib(particleVao_, a);
        gl::VertexArrayAttribFormat(particleVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(particleVao_, a, 1);
    }
    gl::CreateVertexArrays(1, &effectVao_);
    gl::VertexArrayBindingDivisor(effectVao_, 0, 1);
    for (gl::GLuint a = 0; a < EFFECT_FLOATS / 4; ++a) {
        gl::EnableVertexArrayAttrib(effectVao_, a);
        gl::VertexArrayAttribFormat(effectVao_, a, 4, gl::FLOAT, gl::FALSE_, a * 16);
        gl::VertexArrayAttribBinding(effectVao_, a, 0);
    }
    const int N = 160;
    std::vector<float> g;
    for (int z = 0; z <= N; ++z)
        for (int x = 0; x <= N; ++x) g.insert(g.end(), {float(x) / N * 2 - 1, float(z) / N * 2 - 1});
    std::vector<uint32_t> idx;
    for (int z = 0; z < N; ++z)
        for (int x = 0; x < N; ++x) {
            const uint32_t a = uint32_t(z * (N + 1) + x), b = a + 1, c = a + N + 1, d = c + 1;
            idx.insert(idx.end(), {a, c, d, a, d, b});
        }
    waterIndices_ = gl::GLsizei(idx.size());
    waterVbo_ = Buffer(g.size() * 4, g.data(), 0);
    waterIbo_ = Buffer(idx.size() * 4, idx.data(), 0);
    gl::CreateVertexArrays(1, &waterVao_);
    gl::VertexArrayVertexBuffer(waterVao_, 0, waterVbo_.id(), 0, 8);
    gl::VertexArrayElementBuffer(waterVao_, waterIbo_.id());
    gl::EnableVertexArrayAttrib(waterVao_, 0);
    gl::VertexArrayAttribFormat(waterVao_, 0, 2, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(waterVao_, 0, 0);

    // exposure lives on the GPU (1x1 float image)
    exposure_ = makeTarget(1, 1, gl::R32F, gl::NEAREST);
    const float unset = -1.0f;  // the exposure shader starts at the target on the first frame
    exposure_.upload(0, 0, gl::RED, gl::FLOAT, &unset);
}

void Renderer::setCharacterMaterials(MaterialArrays m) {
    charMaterials_ = std::move(m);
    int scannedLayers = 0;
    for (int i = 0; i < std::min(charMaterials_.layers, int(charMaterials_.tileMetres.size())); ++i)
        if (charMaterials_.tileMetres[size_t(i)] > 0.0f) scannedLayers |= 1 << i;
    dynMain_->use().setInt("u_cScanMask", scannedLayers);
}

void Renderer::setUndercityMaterials(MaterialArrays m) {
    underMaterials_ = std::move(m);
    dynMain_->use().setInt("u_uLayers", underMaterials_.layers);
    for (int i = 0; i < UNDERCITY_TILE_UNIFORMS; ++i)
        dynMain_->setFloat(("u_uTile[" + std::to_string(i) + "]").c_str(), underMaterials_.tileMetres[size_t(i)]);
}

void Renderer::setCity(std::vector<StaticPropType> types, const std::vector<StaticInstance>& instances, MaterialArrays materials) {
    cityTypes_ = std::move(types);
    city_ = std::make_unique<StaticProps>(meshes_, cityTypes_, instances);
    cityMaterials_ = std::move(materials);
    cityMain_ = std::make_unique<Shader>(shaders::cityVS(false), shaders::CITY_FS, "city");
    cityMain_->use();
    for (int i = 0; i < 8; ++i) cityMain_->setFloat(("u_cityTile[" + std::to_string(i) + "]").c_str(), cityMaterials_.tileMetres[i]);
    cityShadow_ = std::make_unique<Shader>(shaders::cityVS(true), shaders::EMPTY_FS, "city-shadow");
}

void Renderer::updateCityInstances(const std::vector<StaticInstance>& instances) {
    city_ = std::make_unique<StaticProps>(meshes_, cityTypes_, instances);
    forceCascades_ = true;
}

void Renderer::reloadWorld(JobSystem& jobs, const Heightfield& hf, std::vector<VegetationType> vegTypes, std::vector<PlacementRule> rules) {
    vegetation_ = std::make_unique<VegetationSystem>(jobs, hf, meshes_, std::move(vegTypes), std::move(rules));
    forceCascades_ = true;
}

Renderer::~Renderer() {
    const gl::GLuint vaos[] = {emptyVao_, dynVao_, pbrVao_, particleVao_, waterVao_, effectVao_};
    gl::DeleteVertexArrays(6, vaos);
    gl::DeleteBuffers(1, &quad_);
}

// cascaded shadow map: one depth array, one framebuffer per layer
void Renderer::createShadowMap(int size) {
    shadowSize_ = std::clamp(size, 256, 8192);
    TextureDesc sd;
    sd.width = sd.height = shadowSize_;
    sd.layers = CASCADES;
    sd.format = gl::DEPTH_COMPONENT32F;
    sd.shadowCompare = true;
    shadowMap_ = GpuTexture(sd);
    for (int i = 0; i < CASCADES; ++i) {
        shadowFbo_[size_t(i)] = std::make_unique<FrameTarget>();
        shadowFbo_[size_t(i)]->attachDepth(shadowMap_, i);
        shadowFbo_[size_t(i)]->setDrawBuffer(false);
    }
    forceCascades_ = true;
}

void Renderer::createTargets(int w, int h) {
    width_ = w;
    height_ = h;
    aoCleared_ = false;
    direct_ = makeTarget(w, h, gl::RGBA16F);
    ambient_ = makeTarget(w, h, gl::R11F_G11F_B10F);
    gbuf_ = makeTarget(w, h, gl::RGBA16F, gl::NEAREST);
    velocity_ = makeTarget(w, h, gl::RG16F, gl::NEAREST);
    depth_ = makeTarget(w, h, gl::DEPTH_COMPONENT32F, gl::NEAREST);
    depthCopy_ = makeTarget(w, h, gl::DEPTH_COMPONENT32F, gl::NEAREST);
    hizLevels_ = std::clamp(1 + int(std::floor(std::log2(float(std::max(w, h))))), 1, HIZ_LEVELS);
    {
        TextureDesc hd;
        hd.width = std::max(1, w);
        hd.height = std::max(1, h);
        hd.levels = hizLevels_;
        hd.format = gl::R32F;
        hd.minFilter = gl::NEAREST_MIPMAP_NEAREST;
        hd.magFilter = gl::NEAREST;
        hiz_ = GpuTexture(hd);
    }
    ao_ = makeTarget(w / 2, h / 2, gl::RGBA8);
    aoBlur_ = makeTarget(w / 2, h / 2, gl::RGBA8);
    ssgi_ = makeTarget(w / 2, h / 2, gl::R11F_G11F_B10F);
    ssgiBlur_ = makeTarget(w / 2, h / 2, gl::R11F_G11F_B10F);
    resolved_ = makeTarget(w, h, gl::RGBA16F);
    sceneCopy_ = makeTarget(w, h, gl::RGBA16F);
    for (int i = 0; i < 2; ++i) {
        taaHistory_[size_t(i)] = makeTarget(w, h, gl::RGBA16F);
        taaFbo_[size_t(i)] = std::make_unique<FrameTarget>();
        taaFbo_[size_t(i)]->attachColor(0, taaHistory_[size_t(i)]);
        taaFbo_[size_t(i)]->setDrawBuffer(true);
    }
    taaValid_ = false;
    lum_ = makeTarget(LUM_SIZE, LUM_SIZE, gl::R16F, gl::LINEAR, 9);
    ldr_ = makeTarget(w, h, gl::RGBA16F);  // quantised to 8 bit (dithered) only at output resolution
    bloom_.clear();
    bloomFbo_.clear();
    for (int i = 0; i < BLOOM_LEVELS; ++i) {
        bloom_.push_back(makeTarget(std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)), gl::R11F_G11F_B10F));
        auto f = std::make_unique<FrameTarget>();
        f->attachColor(0, bloom_.back());
        f->setDrawBuffer(true);
        bloomFbo_.push_back(std::move(f));
    }
    mainFbo_ = std::make_unique<FrameTarget>();
    mainFbo_->attachColor(0, direct_);
    mainFbo_->attachColor(1, ambient_);
    mainFbo_->attachColor(2, gbuf_);
    mainFbo_->attachColor(3, velocity_);
    mainFbo_->attachDepth(depth_);
    mainFbo_->setDrawBuffers(4);
    depthCopyFbo_ = std::make_unique<FrameTarget>();
    depthCopyFbo_->attachDepth(depthCopy_);
    depthCopyFbo_->setDrawBuffer(false);
    aoFbo_ = std::make_unique<FrameTarget>();
    aoFbo_->attachColor(0, ao_);
    aoFbo_->setDrawBuffer(true);
    aoBlurFbo_ = std::make_unique<FrameTarget>();
    aoBlurFbo_->attachColor(0, aoBlur_);
    aoBlurFbo_->setDrawBuffer(true);
    ssgiFbo_ = std::make_unique<FrameTarget>();
    ssgiFbo_->attachColor(0, ssgi_);
    ssgiFbo_->setDrawBuffer(true);
    ssgiBlurFbo_ = std::make_unique<FrameTarget>();
    ssgiBlurFbo_->attachColor(0, ssgiBlur_);
    ssgiBlurFbo_->setDrawBuffer(true);
    resolveFbo_ = std::make_unique<FrameTarget>();
    resolveFbo_->attachColor(0, resolved_);
    resolveFbo_->attachDepth(depth_);
    resolveFbo_->setDrawBuffer(true);
    sceneCopyFbo_ = std::make_unique<FrameTarget>();
    sceneCopyFbo_->attachColor(0, sceneCopy_);
    sceneCopyFbo_->setDrawBuffer(true);
    lumFbo_ = std::make_unique<FrameTarget>();
    lumFbo_->attachColor(0, lum_);
    lumFbo_->setDrawBuffer(true);
    ldrFbo_ = std::make_unique<FrameTarget>();
    ldrFbo_->attachColor(0, ldr_);
    ldrFbo_->setDrawBuffer(true);
}

void Renderer::computeCascades(const Camera& cam, Vec3 sunDir) {
    const float n = cam.zNear, f = settings.shadowDistance;
    const float tanY = std::tan(cam.fovY / 2), tanX = tanY * cam.aspect();
    const bool sunMoved = dot(sunDir, lastLightDir_) < 0.99995f;  // re-render everything after big sun steps
    if (sunMoved) lastLightDir_ = sunDir;
    stats_.cascadesUpdated = 0;
    const int active = std::clamp(settings.shadowCascades, 1, CASCADES);
    if (active != activeCascades_) forceCascades_ = true;
    activeCascades_ = active;
    float start = n;
    for (int i = 0; i < active; ++i) {
        const float k = float(i + 1) / float(active);
        const float end = 0.78f * n * std::pow(f / n, k) + 0.22f * (n + (f - n) * k);
        const bool due = forceCascades_ || sunMoved || i < 2 || (i == 2 && frame_ % 2 == 0) || (i == 3 && frame_ % 4 == 1);
        const float s0 = start;
        start = end;
        if (!due) continue;
        // bounding sphere of the slice -> rotation/translation stable shadows
        Vec3 center{0, 0, 0};
        Vec3 corners[8];
        int c = 0;
        for (float d : {s0, end})
            for (int sy = -1; sy <= 1; sy += 2)
                for (int sx = -1; sx <= 1; sx += 2) {
                    corners[c] = cam.eye + cam.forward * d + cam.right * (tanX * d * float(sx)) + cam.up * (tanY * d * float(sy));
                    center += corners[c++];
                }
        center = center / 8.0f;
        float radius = 0;
        for (const Vec3& p : corners) radius = std::max(radius, length(p - center));
        radius = std::ceil(radius * 16.0f) / 16.0f;
        const float back = radius + 260.0f;
        const Vec3 up = std::abs(sunDir.y) > 0.98f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        const Mat4 lv = Mat4::lookAt(center + sunDir * back, center, up);
        Mat4 m = Mat4::orthoZO(-radius, radius, -radius, radius, 0.0f, back + radius);
        m = m * lv;
        const Vec4 o = m * Vec4{0, 0, 0, 1};
        const float half = float(shadowSize_) / 2.0f;
        m(0, 3) += (std::round(o.x * half) - o.x * half) / half;
        m(1, 3) += (std::round(o.y * half) - o.y * half) / half;
        cascadeMat_[size_t(i)] = m;
        cascadeEnd_[size_t(i)] = end;
        cascadeTexel_[size_t(i)] = 2 * radius / float(shadowSize_);
        cascadeFrustum_[size_t(i)] = Frustum::fromMatrix(m);
        stats_.cascadesUpdated |= 1 << i;
    }
    // unused cascades collapse onto the last active one, so the shader never selects them
    for (int i = active; i < CASCADES; ++i) {
        cascadeEnd_[size_t(i)] = cascadeEnd_[size_t(active - 1)];
        cascadeMat_[size_t(i)] = cascadeMat_[size_t(active - 1)];
        cascadeTexel_[size_t(i)] = cascadeTexel_[size_t(active - 1)];
    }
    forceCascades_ = false;
}

bool Renderer::steamActive() const { return !settings.studio && gaslight_->steamActive(); }

void Renderer::drawWater() {
    water_->use().setFloat("u_extent", 1500.0f);
    gl::BindVertexArray(waterVao_);
    gl::DrawElements(gl::TRIANGLES, waterIndices_, gl::UNSIGNED_INT, nullptr);
    gpuStats.drawCalls++;
}

void Renderer::drawFullscreen() {
    gl::BindVertexArray(emptyVao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
}

int Renderer::internalExtent(int outputExtent) const {
    const float scale = std::clamp(settings.renderScale, 0.25f, 1.0f);
    return std::max(16, int(std::lround(float(outputExtent) * scale)));
}

void Renderer::render(Camera& cam, const Environment& unstyledEnv, float dt, const std::vector<DynamicInstance>& dynamic,
                      const std::vector<Particle>& particles, int outW, int outH) {
    cpu_.beginFrame();
    gpuStats.reset();
    timers_.beginFrame();
    ++frame_;
    applySettings();
    FrameState f;
    f.outW = outW, f.outH = outH, f.dt = dt;
    f.w = internalExtent(outW);
    f.h = internalExtent(outH);
    if (f.w != width_ || f.h != height_) {
        createTargets(f.w, f.h);
        forceCascades_ = true;
    }
    ring_->beginFrame();
    if (settings.taaOn()) {
        const uint32_t k = uint32_t(frame_ % 8u) + 1u;
        cam.jitter = {(halton(k, 2u) - 0.5f) * 2.0f / float(f.w), (halton(k, 3u) - 0.5f) * 2.0f / float(f.h)};
    } else {
        cam.jitter = {0.0f, 0.0f};
    }
    cam.update(f.w, f.h);
    {
        CpuScope s(cpu_, "terrain select");
        const float gy = groundHeightFn ? groundHeightFn(cam.eye.x, cam.eye.z, cam.eye.y) : hf_.height(cam.eye.x, cam.eye.z, 6);
        f.camAlt = std::max(cam.eye.y - gy, 1.0f);
        if (!settings.studio && !settings.authoredScene) terrain_->select(cam, f.camAlt);
    }
    {
        CpuScope s(cpu_, "vegetation stream");
        if (settings.vegetation && !settings.authoredScene) vegetation_->update(cam.eye, frame_ == 1 ? 0 : 6);
    }
    const Environment env = styledEnvironment(unstyledEnv, activeStyle());
    uploadFrameUniforms(cam, env, f);
    uploadStyleUniforms();
    prepareDynamic(dynamic);
    preparePbr();

    runCompute(cam, env, f);
    renderShadows(f);
    shadowMap_.bind(6);
    if (steamActive()) {
        GpuScope g(timers_, "Dampf (Compute)");
        gaslight_->simulateSteam(dt);
    }
    renderScene(cam, f);
    renderLighting(cam, f);
    renderForward(cam, particles, f);
    renderPost(cam, f);
    prevViewProj_ = cam.unjitteredViewProj;
    prevCamEye_ = cam.eye;
    prevBones_ = bones;
    gl::BindVertexArray(0);
    gl::DepthMask(gl::TRUE_);
    ring_->endFrame();

    stats_.terrainNodes = terrain_->nodeCount();
    stats_.vegetationInstances = vegetation_->instanceCount();
    stats_.vegetationCells = vegetation_->cellCount();
    cpu_.endFrame();
}

void Renderer::applySettings() {
    if (settings.shadowSize != shadowSize_) createShadowMap(settings.shadowSize);
    grass_->radius = settings.grassRadius;
    grass_->nearRadius = settings.grassNearRadius;
    grass_->cell = settings.grassCell;
    terrain_->detail = settings.terrainDetail;
    terrain_->parallaxRange = settings.terrainParallax;
    vegetation_->lodScale = settings.vegetationLod;
    vegetation_->distanceScale = settings.vegetationDistance;
    vegetation_->shadowLod1 = settings.vegetationShadowLod1;
}

void Renderer::uploadFrameUniforms(const Camera& cam, const Environment& env, FrameState& f) {
    f.lightTint = env.lightTint;
    const bool day = env.sunDir.y > -0.02f;
    Vec3 lightDir = env.sunDir;
    Vec3 lightColor = Atmosphere::sunRadiance(env.sunDir);
    if (!day) {
        lightDir = normalize(Vec3{-env.sunDir.x, std::max(-env.sunDir.y, 0.25f), -env.sunDir.z});
        f.night = std::clamp(-env.sunDir.y * 6.0f, 0.0f, 1.0f);
        lightColor = Vec3{0.085f, 0.135f, 0.255f} * f.night;
    }
    lightColor = lightColor * env.sunlight;
    computeCascades(cam, lightDir);
    // double: a float accumulator loses the frame step after hours (ULP 8 ms at 18 h) and the wind stutters
    time_ += double(f.dt);
    f.time = float(std::fmod(time_, 3600.0));

    const bool volumetricSun = settings.shadowsOn() && settings.shadowPcfTaps >= 8 && !settings.studio && !settings.playtestLighting;
    gaslight_->configure(settings.gaslight, env.haze, volumetricSun);
    f.gasLights = !settings.studio && !settings.playtestLighting && gaslight_->lightsActive(dynamicLights.size(), env.lampLevel);
    f.gasHaze = !settings.studio && !settings.playtestLighting && gaslight_->hazeActive() && (f.gasLights || volumetricSun);
    f.city = city_ && settings.city && !settings.studio && !settings.authoredScene;

    FrameUbo ubo{};
    ubo.view = cam.view;
    ubo.proj = cam.proj;
    ubo.viewProj = cam.viewProj;
    ubo.invViewProj = cam.invViewProj;
    ubo.camPos = v4(cam.eye, f.time);
    ubo.sunDir = v4(lightDir, day ? 1.f : 0.f);
    ubo.sunColor = v4(lightColor, float(std::clamp(settings.shadowPcfTaps, 4, 16)));
    const float skyScale = 1.0f;
    const float goldenHour = (day && !settings.studio && !settings.playtestLighting)
                                 ? std::clamp(1.0f - std::abs(env.sunDir.y - 0.14f) / 0.16f, 0.0f, 1.0f)
                                 : 0.0f;
    const float ambientScale = skyScale * activeStyle().ambient * (1.0f - 0.14f * goldenHour);
    ubo.fog = {0.0011f * env.fogDensity, 0.0095f, 0.35f, ambientScale};
    ubo.viewport = {float(f.w), float(f.h), 1.0f / float(f.w), 1.0f / float(f.h)};
    ubo.wind = {env.windDir.x, env.windDir.y, env.windStrength, settings.taaOn() ? NOISE_SHIFT_PER_FRAME * float(frame_ % NOISE_CYCLE_FRAMES) : 0.0f};
    const Vec2 so = hf_.seedOffset();
    ubo.seed = {so.x, so.y, Heightfield::SEA_LEVEL, env.cloudCoverage};
    for (int i = 0; i < CASCADES; ++i) ubo.shadowMat[i] = cascadeMat_[size_t(i)];
    ubo.cascadeSplits = {cascadeEnd_[0], cascadeEnd_[1], cascadeEnd_[2], settings.shadowsOn() ? cascadeEnd_[3] : -1.0f};
    ubo.cascadeTexel = {cascadeTexel_[0], cascadeTexel_[1], cascadeTexel_[2], cascadeTexel_[3]};
    ubo.misc = {skyScale, f.night, float(frame_ % 1024), cam.zNear};
    ubo.focus = v4(focus, settings.playtestLighting ? 1.0f : 0.0f);
    const ClusterGrid& cg = gaslight_->grid();
    ubo.lightGrid = {float(cg.nx), float(cg.ny), float(cg.nz), f.gasLights ? float(gaslight_->stride()) : 0.0f};
    ubo.lightDepth = {cg.near, cg.far, float(cg.nz) / std::log2(cg.far / cg.near), f.gasHaze ? float(gaslight_->hazeSub()) : 0.0f};
    ubo.weather = {std::clamp(env.wetness, 0.0f, 1.0f), env.haze, float(gaslight_->hazeTile()), settings.studio ? 1.0f : 0.0f};
    ubo.fogTint = v4(env.fogTint, settings.playtestAmbient);
    ubo.wallTint = v4(env.wallTint, settings.studio ? 0.0f : std::clamp(env.rain, 0.0f, 1.0f));
    gl::BindBufferRange(gl::UNIFORM_BUFFER, 0, ring_->id(), gl::GLintptr(ring_->push(&ubo, sizeof(ubo))), sizeof(FrameUbo));

    const Heightfield::Plateau& pl = hf_.plateau;
    const Heightfield::Basin& bs = hf_.basin;
    const float plateau[20] = {
        pl.x0, pl.z0, pl.x1, pl.z1,
        pl.height, pl.blend, pl.tierStep, pl.tierSpan,
        bs.x0, bs.z0, bs.x1, bs.z1,
        bs.depth, bs.blend, pl.crossAmp, pl.mode,
        pl.dirX, pl.dirZ, pl.focusX, pl.focusZ
    };
    gl::BindBufferRange(gl::UNIFORM_BUFFER, Heightfield::PLATEAU_UBO, ring_->id(), gl::GLintptr(ring_->push(plateau, sizeof(plateau))),
                        sizeof(plateau));
}

const ArtStyle& Renderer::activeStyle() const { return settings.studio && settings.style.flatPaint <= 0.0f ? defaultArtStyle() : settings.style; }

bool Renderer::usesCustomSky() const { return hasCustomSky_ && !settings.studio && !activeStyle().paintedSky; }

void Renderer::uploadStyleUniforms() {
    StyleUbo ubo = styleUniforms(activeStyle());
    if (!settings.bloomOn()) ubo.bloomStrength = 0;
    gl::BindBufferRange(gl::UNIFORM_BUFFER, STYLE_UBO, ring_->id(), gl::GLintptr(ring_->push(&ubo, sizeof(ubo))), sizeof(StyleUbo));
}

void Renderer::prepareDynamic(const std::vector<DynamicInstance>& dynamic) {
    dynamic_ = &dynamic;
    buildDynamicList(dynMainList_, DynamicPass::Main);
    buildDynamicList(spiritList_, DynamicPass::Spirit);
    if (settings.shadowsOn()) {
        buildDynamicList(dynShadowList_, DynamicPass::Shadow);
    } else {
        dynShadowList_.sorted.clear();
        dynShadowList_.data.clear();
        dynShadowList_.cmds.clear();
        dynShadowList_.tris = 0;
    }
    stats_.dynamicInstances = dynMainList_.data.size();
    stats_.dynamicDraws = dynMainList_.cmds.size(), stats_.dynamicShadowDraws = dynShadowList_.cmds.size();
    stats_.dynamicTriangles = dynMainList_.tris;
    stats_.dynamicShadowTriangles = dynShadowList_.tris;
    if (bones.empty()) bones.push_back(Mat4{});
    const size_t bonesBytes = bones.size() * sizeof(Mat4);
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, 4, ring_->id(), gl::GLintptr(ring_->push(bones.data(), bonesBytes)), gl::GLsizeiptr(bonesBytes));
    const std::vector<Mat4>& prevB = (taaValid_ && prevBones_.size() == bones.size()) ? prevBones_ : bones;
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, 5, ring_->id(), gl::GLintptr(ring_->push(prevB.data(), bonesBytes)), gl::GLsizeiptr(bonesBytes));
}

namespace {
constexpr int HAIR_MATERIAL = 9;
constexpr int STANDING_STRIDE = 64;
}

void Renderer::buildDynamicList(DynamicList& list, DynamicPass pass) {
    const bool shadow = pass == DynamicPass::Shadow;
    auto meshOf = [shadow](const DynamicInstance* d) -> const MeshHandle& { return shadow && d->shadowMesh.indexCount > 0 ? d->shadowMesh : d->mesh; };
    auto twoSided = [](const DynamicInstance* d) { return d->material == HAIR_MATERIAL; };
    list.sorted.clear();
    list.sorted.reserve(dynamic_->size());
    for (const DynamicInstance& d : *dynamic_)
        if ((d.material == SPIRIT_MATERIAL) == (pass == DynamicPass::Spirit) && (!shadow || d.castsShadow)) list.sorted.push_back(&d);
    auto batchKey = [&](const DynamicInstance* d) { return std::tuple(twoSided(d), meshOf(d).firstIndex, meshOf(d).indexCount); };
    std::sort(list.sorted.begin(), list.sorted.end(), [&](auto a, auto b) { return batchKey(a) < batchKey(b); });
    auto sqrt8 = [](float c) { return uint32_t(std::lround(std::sqrt(std::clamp(c, 0.0f, 1.0f)) * 255.0f)); };
    list.data.clear();
    list.data.reserve(list.sorted.size());
    for (const DynamicInstance* d : list.sorted) {
        if (shadow) {
            list.data.push_back({d->model, {}, {0.0f, 0.0f, float(d->material), 0.0f}, {float(d->boneBase), -1.0f, 0.0f, 0.0f}, {}, {-1.0f, 0.0f, 0.0f, 0.0f}});
            continue;
        }
        const bool detail = d->detailLayer >= 0 && d->detailLayer < skinLayers_;
        const uint32_t brow = sqrt8(d->browColour.x) | sqrt8(d->browColour.y) << 8 | sqrt8(d->browColour.z) << 16;
        const bool relief = d->surfaceLayer >= 0 && d->surfaceLayer < charMaterials_.layers;
        const bool bodyRelief = detail && d->detailLayer < skinNormalLayers_;
        const bool muscle = detail && d->detailLayer < skinMuscleLayers_;
        const float bodyFlags = (bodyRelief ? 1.0f : 0.0f) + (muscle ? 2.0f * std::round(std::clamp(d->muscleRelief, 0.0f, 1.0f) * 255.0f) : 0.0f) +
                                (d->hideUnderwear ? 512.0f : 0.0f);
        list.data.push_back({d->model, v4(d->albedo, d->roughness), {d->metallic, d->emissive, float(d->material + STANDING_STRIDE * int(d->standing)), d->seed},
                             {float(d->boneBase), detail ? float(d->detailLayer) : -1.0f, d->brows, float(brow)},
                             v4(d->lipColour, d->lips),
                             {relief ? float(d->surfaceLayer) : -1.0f, d->surfaceScale, d->surfaceDepth, bodyFlags}});
        if (d->pieceMask && !detail) {
            float pc[DynamicInstance::PIECES];
            for (int k = 0; k < DynamicInstance::PIECES; ++k) {
                const Vec3 c = d->pieceColours[size_t(k)];
                pc[k] = d->pieceMask >> k & 1 ? float((sqrt8(c.x) | sqrt8(c.y) << 8 | sqrt8(c.z) << 16) + 1) : 0.0f;
            }
            DynGpu& g = list.data.back();
            g.lips = {pc[0], pc[1], pc[2], pc[3]};
            g.skin.z = pc[4], g.skin.w = pc[5];
            g.surface.w = -1;
        }
    }
    // one indirect command per distinct index range: every pass draws all dynamic meshes with one call
    list.cmds.clear();
    list.firstTwoSided = 0;
    list.tris = 0;
    for (size_t i = 0; i < list.sorted.size();) {
        const MeshHandle& m = meshOf(list.sorted[i]);
        size_t j = i;
        while (j < list.sorted.size() && batchKey(list.sorted[j]) == batchKey(list.sorted[i])) ++j;
        if (!twoSided(list.sorted[i])) ++list.firstTwoSided;
        list.cmds.push_back({m.indexCount, uint32_t(j - i), m.firstIndex, m.baseVertex, uint32_t(i)});
        list.tris += int64_t(m.indexCount / 3) * int64_t(j - i);
        i = j;
    }
    if (!list.data.empty()) {
        list.dataOffset = ring_->push(list.data);
        list.cmdOffset = ring_->push(list.cmds);
    }
}

void Renderer::drawDynamic(const DynamicList& list, size_t first, size_t last, int64_t tris) {
    if (first >= last) return;
    gl::VertexArrayVertexBuffer(dynVao_, 1, ring_->id(), gl::GLintptr(list.dataOffset), sizeof(DynGpu));
    multiDrawIndirect(dynVao_, ring_->id(), list.cmdOffset + first * sizeof(DrawElementsCmd), int(last - first), tris);
}

void Renderer::setReflectionProbes(const std::vector<ReflectionProbe>& probes) {
    struct ProbeGpu {
        Vec4 centerRad;
        Vec4 boxMin;
        Vec4 boxMax;
        Vec4 tintIntensity;
    };
    const size_t n = std::min<size_t>(probes.size(), 16);
    std::vector<Vec4> buf(1 + n * 4);
    uint32_t cnt = uint32_t(n);
    std::memcpy(&buf[0].x, &cnt, sizeof(cnt));
    for (size_t i = 0; i < n; ++i) {
        const ReflectionProbe& p = probes[i];
        buf[1 + i * 4 + 0] = {p.center.x, p.center.y, p.center.z, p.fadeRadius};
        buf[1 + i * 4 + 1] = {p.boxMin.x, p.boxMin.y, p.boxMin.z, 0.0f};
        buf[1 + i * 4 + 2] = {p.boxMax.x, p.boxMax.y, p.boxMax.z, 0.0f};
        buf[1 + i * 4 + 3] = {p.tint.x, p.tint.y, p.tint.z, p.intensity};
    }
    probeSsbo_ = Buffer(buf.size() * sizeof(Vec4), buf.data(), gl::DYNAMIC_STORAGE_BIT);
}

void Renderer::setIblConfig(Vec3 groundBounce, float intensity) {
    iblBounce_ = groundBounce;
    iblIntensity_ = intensity;
}

void Renderer::setCustomSkyTexture(const std::string& pngPath) {
    DecodedImage img;
    if (pngPath.empty() || !loadPngFile(pngPath, img) || img.width <= 0 || img.height <= 0) {
        hasCustomSky_ = false;
        return;
    }
    TextureDesc d;
    d.width = img.width;
    d.height = img.height;
    d.levels = 0;
    d.format = gl::SRGB8_ALPHA8;
    d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    d.magFilter = gl::LINEAR;
    d.wrap = gl::CLAMP_TO_EDGE;
    customSky_ = GpuTexture(d);
    gl::TextureParameteri(customSky_.id(), gl::TEXTURE_WRAP_S, gl::GLint(gl::REPEAT));
    customSky_.upload(0, 0, gl::RGBA, gl::UNSIGNED_BYTE, img.rgba.data());
    customSky_.generateMips();
    hasCustomSky_ = true;
}

void Renderer::clearCustomSkyTexture() { hasCustomSky_ = false; }

void Renderer::rebindMeshPool() {
    for (gl::GLuint vao : {dynVao_, pbrVao_}) {
        gl::VertexArrayVertexBuffer(vao, 0, meshes_.vbo(), 0, sizeof(MeshVertex));
        gl::VertexArrayElementBuffer(vao, meshes_.ibo());
        gl::VertexArrayVertexBuffer(vao, 2, meshes_.skinVbo(), 0, sizeof(SkinInfluence));
    }
    if (city_) city_->rebindPool(meshes_);
    if (vegetation_) vegetation_->rebindPool();
}

void Renderer::preparePbr() {
    pbrMaterials_->uploadMaterialBuffer();
    auto shadowBounds = [](const PbrDrawItem& d, const MeshHandle& m, Vec3& center, float& radius) {
        if (d.boundsRadius > 0.0f) {
            center = d.boundsCenter;
            radius = d.boundsRadius;
            return;
        }
        if (d.boneBase >= 0 || m.radius <= 0.0f) {
            radius = -1.0f;
            return;
        }
        center = d.model.transformPoint(m.center);
        const float sx = d.model.m[0] * d.model.m[0] + d.model.m[1] * d.model.m[1] + d.model.m[2] * d.model.m[2];
        const float sy = d.model.m[4] * d.model.m[4] + d.model.m[5] * d.model.m[5] + d.model.m[6] * d.model.m[6];
        const float sz = d.model.m[8] * d.model.m[8] + d.model.m[9] * d.model.m[9] + d.model.m[10] * d.model.m[10];
        radius = m.radius * std::sqrt(std::max({sx, sy, sz}));
    };
    auto buildList = [&](PbrPass pass, const Frustum* shadowFrustum, std::vector<PbrInstanceGpu>& instOut, std::vector<PbrBatch>& batchesOut,
                         size_t& offsetOut) {
        const bool shadow = pass == PbrPass::Shadow;
        auto& sorted = pbrSortedScratch_;
        sorted.clear();
        sorted.reserve(pbrItems.size() + staticPbrScene.size());
        auto meshOf = [shadow](const PbrDrawItem* d) -> const MeshHandle& {
            return (shadow && d->shadowMesh.indexCount > 0) ? d->shadowMesh : d->mesh;
        };
        auto pushList = [&](const std::vector<PbrDrawItem>& items) {
            for (const PbrDrawItem& d : items) {
                if (d.mesh.indexCount == 0) continue;
                if (shadow) {
                    if (!d.castsShadow) continue;
                } else if (d.shadowOnly) {
                    continue;
                }
                const bool blended = pbrMaterials_->material(d.materialId).gpu.alphaMode == 2u;
                if (blended != (pass == PbrPass::Glass)) continue;
                if (shadowFrustum) {
                    Vec3 c;
                    float r = -1.0f;
                    shadowBounds(d, meshOf(&d), c, r);
                    if (r > 0.0f && !shadowFrustum->sphereVisible(c, r)) continue;
                }
                sorted.push_back(&d);
            }
        };
        if (!settings.studio) pushList(staticPbrScene);
        pushList(pbrItems);

        std::sort(sorted.begin(), sorted.end(), [&](const PbrDrawItem* a, const PbrDrawItem* b) {
            const PbrMaterialBinding& ma = pbrMaterials_->material(a->materialId);
            const PbrMaterialBinding& mb = pbrMaterials_->material(b->materialId);
            if (shadow) {
                const uint32_t ka = (ma.gpu.alphaMode << 24) | (ma.gpu.alphaMode == 1u ? (a->materialId & 0xffffffu) : 0u);
                const uint32_t kb = (mb.gpu.alphaMode << 24) | (mb.gpu.alphaMode == 1u ? (b->materialId & 0xffffffu) : 0u);
                if (ka != kb) return ka < kb;
                return meshOf(a).firstIndex < meshOf(b).firstIndex;
            }
            const uint32_t ka = (ma.gpu.alphaMode << 24) | (uint32_t(a->isCharacter) << 23) | (a->materialId & 0x7fffffu);
            const uint32_t kb = (mb.gpu.alphaMode << 24) | (uint32_t(b->isCharacter) << 23) | (b->materialId & 0x7fffffu);
            if (ka != kb) return ka < kb;
            return meshOf(a).firstIndex < meshOf(b).firstIndex;
        });

        instOut.clear();
        instOut.reserve(sorted.size());
        batchesOut.clear();
        const size_t matCount = pbrMaterials_->materialCount();
        for (size_t i = 0; i < sorted.size();) {
            const PbrDrawItem* first = sorted[i];
            const MeshHandle& mh = meshOf(first);
            const PbrMaterialBinding& matB = pbrMaterials_->material(first->materialId);
            const uint8_t alphaMode = uint8_t(matB.gpu.alphaMode);
            const bool mergeOpaqueShadow = shadow && alphaMode == 0u;
            const uint32_t firstInst = uint32_t(instOut.size());
            size_t j = i;
            while (j < sorted.size()) {
                const PbrDrawItem* cur = sorted[j];
                const MeshHandle& cm = meshOf(cur);
                if (cm.firstIndex != mh.firstIndex || cm.baseVertex != mh.baseVertex) break;
                if (mergeOpaqueShadow) {
                    if (pbrMaterials_->material(cur->materialId).gpu.alphaMode != 0u) break;
                } else if (cur->materialId != first->materialId || (!shadow && cur->isCharacter != first->isCharacter)) {
                    break;
                }
                PbrInstanceGpu gpu{};
                gpu.model = cur->model;
                if (!shadow && cur->boneBase < 0) gpu.normalMat = normalMatrixFromAffine(cur->model);
                if (!shadow) {
                    gpu.dye0 = v4(cur->dyeColors[0], 1.0f);
                    gpu.dye1 = v4(cur->dyeColors[1], 1.0f);
                    gpu.dye2 = v4(cur->dyeColors[2], 1.0f);
                    gpu.dye3 = v4(cur->dyeColors[3], 1.0f);
                    gpu.dyeMaskBits = int32_t(cur->dyeMask);
                }
                gpu.boneBase = int32_t(cur->boneBase);
                gpu.materialIdx = int32_t(cur->materialId < matCount ? cur->materialId : 0u);
                gpu.flags = int32_t(cur->flags | (uint32_t(cur->ruin) << 8));
                instOut.push_back(gpu);
                ++j;
            }
            batchesOut.push_back({mh, first->materialId, firstInst, uint32_t(j - i), matB.gpu.doubleSided != 0, first->isCharacter, alphaMode});
            i = j;
        }
        offsetOut = instOut.empty() ? 0 : ring_->push(instOut);
    };
    buildList(PbrPass::Main, nullptr, pbrMainInst_, pbrMainBatches_, pbrMainOffset_);
    buildList(PbrPass::Glass, nullptr, pbrGlassInst_, pbrGlassBatches_, pbrGlassOffset_);
    for (int c = 0; c < CASCADES; ++c) {
        const size_t ci = size_t(c);
        if (settings.shadowsOn() && (stats_.cascadesUpdated & (1 << c))) {
            buildList(PbrPass::Shadow, &cascadeFrustum_[ci], pbrShadowInst_[ci], pbrShadowBatches_[ci], pbrShadowOffset_[ci]);
        } else {
            pbrShadowInst_[ci].clear();
            pbrShadowBatches_[ci].clear();
            pbrShadowOffset_[ci] = 0;
        }
    }
}

void Renderer::applyRuins(Shader& shader) const {
    const int count = std::min(int(ruins.size()), MAX_RUINS);
    shader.setInt("u_ruinCount", count);
    if (count == 0) return;
    std::array<Vec4, MAX_RUINS> area, cut, turn;
    for (int i = 0; i < count; ++i) {
        const RuinCut& r = ruins[size_t(i)];
        area[size_t(i)] = {r.at.x, r.at.y, r.half.x, r.half.y};
        cut[size_t(i)] = {r.level, r.roughness, r.corners, r.base};
        turn[size_t(i)] = {std::sin(r.yaw), std::cos(r.yaw), r.lean.x, r.lean.y};
    }
    shader.setVec4Array("u_ruinArea", &area[0].x, count);
    shader.setVec4Array("u_ruinCut", &cut[0].x, count);
    shader.setVec4Array("u_ruinTurn", &turn[0].x, count);
}

void Renderer::drawPbrBatches(const std::vector<PbrBatch>& batches, const std::vector<PbrInstanceGpu>& instVec, size_t instanceBufferOffset,
                              PbrPass pass) {
    if (batches.empty() || instVec.empty()) return;
    const bool shadow = pass == PbrPass::Shadow;
    const bool glass = pass == PbrPass::Glass;
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, 12, ring_->id(), gl::GLintptr(instanceBufferOffset),
                        gl::GLsizeiptr(instVec.size() * sizeof(PbrInstanceGpu)));
    pbrMaterials_->gpuBuffer().bindBase(gl::SHADER_STORAGE_BUFFER, 13);
    if (pass == PbrPass::Main) probeSsbo_.bindBase(gl::SHADER_STORAGE_BUFFER, 14);
    gl::BindVertexArray(pbrVao_);

    Shader& sh = shadow ? *pbrShadow_ : glass ? *pbrGlass_ : *pbrMain_;
    applyRuins(sh);
    uint32_t boundMat = UINT32_MAX;
    uint32_t boundShadowBase = UINT32_MAX;
    std::array<uint32_t, 5> boundTex{UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
    bool curDouble = false;
    int curChar = -1;
    for (const PbrBatch& b : batches) {
        if (shadow) {
            if (b.alphaMode == 1u && b.materialId != boundMat) {
                boundMat = b.materialId;
                pbrMaterials_->bindBaseColorCached(boundMat, boundShadowBase);
            }
        } else if (b.materialId != boundMat) {
            boundMat = b.materialId;
            pbrMaterials_->bindMaterialTexturesCached(boundMat, boundTex, glass);
        }
        if (pass == PbrPass::Main && b.doubleSided != curDouble) {
            curDouble = b.doubleSided;
            if (curDouble) gl::Disable(gl::CULL_FACE);
            else gl::Enable(gl::CULL_FACE);
        }
        if (pass == PbrPass::Main && int(b.isCharacter) != curChar) {
            curChar = int(b.isCharacter);
            sh.setInt("u_isCharacterPass", curChar);
        }
        sh.setInt("u_instanceIndex", int(b.firstInstance));
        gl::DrawElementsInstancedBaseVertexBaseInstance(gl::TRIANGLES, gl::GLsizei(b.mesh.indexCount), gl::UNSIGNED_INT,
                                                        reinterpret_cast<const void*>(size_t(b.mesh.firstIndex) * sizeof(uint32_t)),
                                                        gl::GLsizei(b.instanceCount), b.mesh.baseVertex, 0);
        gpuStats.drawCalls++;
        gpuStats.triangles += int64_t(b.mesh.indexCount / 3) * int64_t(b.instanceCount);
    }
    if (pass == PbrPass::Main && curDouble) gl::Enable(gl::CULL_FACE);
}

void Renderer::drawGlass(const FrameState& f) {
    if (pbrGlassBatches_.empty()) return;
    gl::DepthMask(gl::FALSE_);
    gl::Disable(gl::CULL_FACE);
    gl::Enable(gl::BLEND);
    gl::BlendFunc(gl::ONE, gl::SRC1_COLOR);
    ibl_->irradiance().bind(5);
    ibl_->prefilter().bind(8);
    pbrGlass_->use()
        .setFloat("u_glassInterior", settings.glassInteriorDistance)
        .setFloat("u_authoredSky", usesCustomSky() ? customSkyGain_ * (1.0f - 0.78f * f.night) : 0.0f);
    drawPbrBatches(pbrGlassBatches_, pbrGlassInst_, pbrGlassOffset_, PbrPass::Glass);
    if (skinLayers_ > 0) skinDetail_.bind(5);
    terrain_->materials().aux.bind(8);
    depthCopy_.bind(3);
    sceneCopy_.bind(4);
}

void Renderer::runCompute(const Camera& cam, const Environment& env, const FrameState& f) {
    {
        GpuScope g(timers_, "Atmosphaere");
        stats_.skyUpdated = atmosphere_->update(env.sunDir);
        const GpuTexture& envTex = usesCustomSky() ? customSky_ : atmosphere_->lut();
        const float iblScale = usesCustomSky() ? iblIntensity_ * (1.0f - 0.56f * f.night) : iblIntensity_;
        const Vec3 bounce = usesCustomSky()
            ? Vec3{iblBounce_.x * (1.0f - f.night) + 0.035f * f.night,
                   iblBounce_.y * (1.0f - f.night) + 0.055f * f.night,
                   iblBounce_.z * (1.0f - f.night) + 0.105f * f.night}
            : iblBounce_;
        ibl_->updateFromEquirect(envTex, bounce, iblScale, stats_.skyUpdated);
    }
    if (usesCustomSky()) customSky_.bind(7);
    else atmosphere_->lut().bind(7);
    gaslight_->bindEmpty();
    if (f.gasLights) {
        GpuScope g(timers_, "Gaslicht (Compute)");
        gaslight_->buildClusters(*ring_, cam.frustum, dynamicLights, env.lampLevel);
    }
    stats_.gaslight = f.gasLights ? gaslight_->stats() : GaslightStats{};
    static_assert(1 + CASCADES == CullViews::MAX);
    CullViews views;
    views.count = CullViews::MAX;
    views.frustum[0] = cam.frustum;
    for (float& d : views.maxDist) d = 1e9f;
    for (int i = 0; i < CASCADES; ++i) views.frustum[i + 1] = cascadeFrustum_[size_t(i)];
    const uint32_t shadowMask = settings.shadowsOn() ? (uint32_t(stats_.cascadesUpdated) << 1u) : 0u;
    if (f.city) {
        GpuScope g(timers_, "Stadt (Compute)");
        views.activeMask = 1u | shadowMask;
        city_->cull(views, cam.eye);
    }
    if (settings.vegetation && !settings.authoredScene) {
        GpuScope g(timers_, "Culling (Compute)");
        uint32_t vegShadowMask = 0u;
        for (int i = 0; i < CASCADES; ++i) {
            views.maxDist[i + 1] = cascadeEnd_[size_t(i)] + 30.0f;
            if (i < settings.vegetationShadowCascades) vegShadowMask |= shadowMask & (1u << (i + 1));
        }
        views.activeMask = 1u | vegShadowMask;
        vegetation_->cull(views, cam.eye);
    }
    if (settings.grass && !settings.authoredScene) {
        GpuScope g(timers_, "Gras (Compute)");
        grass_->generate(cam);
    }
}

void Renderer::renderShadows(const FrameState& f) {
    gl::Enable(gl::DEPTH_TEST);
    gl::DepthMask(gl::TRUE_);
    setBlend(BlendMode::None);
    if (!settings.shadowsOn() || stats_.cascadesUpdated == 0) return;
    GpuScope g(timers_, "Schatten");
    gl::Enable(gl::DEPTH_CLAMP);
    gl::Enable(gl::POLYGON_OFFSET_FILL);
    gl::PolygonOffset(1.5f, 2.0f);
    gl::Disable(gl::CULL_FACE);
    gl::DepthFunc(gl::LESS);
    vegMaterials_.albedo.bind(3);
    for (int i = 0; i < CASCADES; ++i) {
        if (!(stats_.cascadesUpdated & (1 << i))) continue;
        shadowFbo_[size_t(i)]->bind(shadowSize_, shadowSize_);
        shadowFbo_[size_t(i)]->clearDepth(1.0f);
        const float* lm = cascadeMat_[size_t(i)].data();
        if (!settings.studio && !settings.authoredScene) terrain_->drawShadow(*ring_, cascadeFrustum_[size_t(i)], cascadeMat_[size_t(i)], f.camAlt);
        if (settings.vegetation && !settings.authoredScene && i < settings.vegetationShadowCascades) {
            vegShadow_->use().setMat4("u_lightViewProj", lm);
            vegetation_->draw(i + 1);
        }
        if (f.city) {
            cityShadow_->use().setMat4("u_lightViewProj", lm);
            city_->draw(i + 1);
        }
        const DynamicList& sh = dynShadowList_;
        if (!sh.cmds.empty()) {
            dynShadow_->use().setMat4("u_lightViewProj", lm);
            drawDynamic(sh, 0, sh.cmds.size(), sh.tris);
        }
        const size_t ci = size_t(i);
        if (!pbrShadowBatches_[ci].empty()) {
            pbrShadow_->use().setMat4("u_lightViewProj", lm);
            drawPbrBatches(pbrShadowBatches_[ci], pbrShadowInst_[ci], pbrShadowOffset_[ci], PbrPass::Shadow);
        }
    }
    gl::Disable(gl::POLYGON_OFFSET_FILL);
    gl::Disable(gl::DEPTH_CLAMP);
}

// MRT: direct light, ambient light
void Renderer::renderScene(const Camera& cam, const FrameState& f) {
    {
        GpuScope g(timers_, "Szene");
        mainFbo_->bind(f.w, f.h);
        mainFbo_->clearColor(0, 0, 0, 0, 0);
        mainFbo_->clearColor(1, 0, 0, 0, 0);
        mainFbo_->clearColor(2, 0, 0, 0, 1);
        mainFbo_->clearColor(3, 0, 0, 0, 0);
        mainFbo_->clearDepth(0.0f);
        gl::DepthFunc(gl::GREATER);
        gl::Enable(gl::CULL_FACE);
        gl::CullFace(gl::BACK);
        gl::FrontFace(gl::CCW);
        terrain_->materials().albedo.bind(1);
        terrain_->materials().normal.bind(2);
        terrain_->materials().aux.bind(8);
        vegMaterials_.albedo.bind(3);
        vegMaterials_.normal.bind(4);
        vegMaterials_.aux.bind(9);
        if (skinLayers_ > 0) skinDetail_.bind(5);
        if (skinNormalLayers_ > 0) skinNormal_.bind(11);
        if (skinMuscleLayers_ > 0) skinMuscle_.bind(10);
        exposure_.bind(27);
        if (facePaintLayers_ > 0) facePaint_.bind(24);
        if (faceReliefLayers_ > 0) faceRelief_.bind(25);
        if (headPaintLayers_ > 0) headPaint_.bind(26);
        if (skinUnderwearLayers_ > 0) {
            skinUnderwear_.bind(19);
            skinUnderwearNormal_.bind(20);
        }
        if (charMaterials_.layers > 0) {
            charMaterials_.albedo.bind(12);
            charMaterials_.normal.bind(13);
            charMaterials_.aux.bind(14);
        }
        if (underMaterials_.layers > 0) {
            underMaterials_.albedo.bind(21);
            underMaterials_.normal.bind(22);
            underMaterials_.aux.bind(23);
        }
        const int hasPrevBones = (taaValid_ && prevBones_.size() == bones.size() && !bones.empty()) ? 1 : 0;
        dynMain_->use().setInt("u_underwearLayers", skinUnderwearLayers_);
        dynMain_->setInt("u_facePaintLayers", facePaintLayers_);
        dynMain_->setInt("u_faceReliefLayers", faceReliefLayers_);
        dynMain_->setInt("u_headPaintLayers", headPaintLayers_);
        dynMain_->setMat4("u_currUnjitVP", cam.unjitteredViewProj.data());
        dynMain_->setMat4("u_prevUnjitVP", prevViewProj_.data());
        dynMain_->setInt("u_hasPrevBones", hasPrevBones);
        drawDynamic(dynMainList_, 0, dynMainList_.firstTwoSided, dynMainList_.tris);
        gl::Disable(gl::CULL_FACE);
        drawDynamic(dynMainList_, dynMainList_.firstTwoSided, dynMainList_.cmds.size(), 0);
        gl::Enable(gl::CULL_FACE);
        if (!pbrMainBatches_.empty()) {
            ibl_->irradiance().bind(5);
            ibl_->prefilter().bind(8);
            ibl_->brdfLut().bind(9);
            pbrMain_->use()
                .setVec4("u_cameraCutaway", cameraCutaway.x, cameraCutaway.y, cameraCutaway.z, cameraCutaway.w)
                .setMat4("u_currUnjitVP", cam.unjitteredViewProj.data())
                .setMat4("u_prevUnjitVP", prevViewProj_.data())
                .setInt("u_hasPrevBones", hasPrevBones);
            drawPbrBatches(pbrMainBatches_, pbrMainInst_, pbrMainOffset_, PbrPass::Main);
            if (skinLayers_ > 0) skinDetail_.bind(5);
            terrain_->materials().aux.bind(8);
            vegMaterials_.aux.bind(9);
        }
        if (f.city) {
            cityMaterials_.albedo.bind(16);
            cityMaterials_.normal.bind(17);
            cityMaterials_.aux.bind(18);
            cityMain_->use().setInt("u_districtTheme", districtTheme_);
            city_->draw(0);
        }
        if (!settings.studio && !settings.authoredScene) terrain_->drawMain(*ring_, f.camAlt);
        gl::Disable(gl::CULL_FACE);
        if (settings.vegetation && !settings.authoredScene) {
            vegMain_->use();
            vegetation_->draw(0);
        }
        if (settings.grass && !settings.authoredScene) grass_->draw();
    }
    gl::BlitNamedFramebuffer(mainFbo_->id(), depthCopyFbo_->id(), 0, 0, f.w, f.h, 0, 0, f.w, f.h, gl::DEPTH_BUFFER_BIT, gl::NEAREST);
    gl::Disable(gl::DEPTH_TEST);
    gl::DepthMask(gl::FALSE_);
    depthCopy_.bind(3);
}

void Renderer::buildHiZ(int w, int h) {
    depthCopy_.bind(0);
    hiz_.bindImage(0, gl::WRITE_ONLY, 0);
    hizCopy_->use();
    hizCopy_->dispatch((w + 7) / 8, (h + 7) / 8);
    gl::MemoryBarrier(gl::SHADER_IMAGE_ACCESS_BARRIER_BIT | gl::TEXTURE_FETCH_BARRIER_BIT);
    int srcW = w, srcH = h;
    hiz_.bind(0);
    hizDown_->use();
    for (int m = 1; m < hizLevels_; ++m) {
        const int dstW = std::max(1, srcW >> 1);
        const int dstH = std::max(1, srcH >> 1);
        hiz_.bindImage(0, gl::WRITE_ONLY, m);
        hizDown_->setInt("u_srcMip", m - 1);
        hizDown_->dispatch((dstW + 7) / 8, (dstH + 7) / 8);
        gl::MemoryBarrier(gl::SHADER_IMAGE_ACCESS_BARRIER_BIT | gl::TEXTURE_FETCH_BARRIER_BIT);
        srcW = dstW;
        srcH = dstH;
    }
}

void Renderer::renderLighting(const Camera& cam, const FrameState& f) {
    const int hw = std::max(1, f.w / 2), hh = std::max(1, f.h / 2);
    {
        GpuScope g(timers_, "SSAO");
        if (settings.ssaoOn()) {
            aoCleared_ = false;
            aoFbo_->bind(hw, hh);
            gbuf_.bind(1);
            ssao_->use();
            drawFullscreen();
            aoBlurFbo_->bind(hw, hh);
            ao_.bind(0);
            aoBlur_s_->use().setFloat("u_near", cam.zNear);
            drawFullscreen();
        } else if (!aoCleared_) {
            aoBlurFbo_->clearColor(0, 0.5f, 1.0f, 0.5f, 1.0f);
            aoCleared_ = true;
        }
    }
    if (f.gasHaze) {
        GpuScope g(timers_, "Gaslicht-Dunst");
        shadowMap_.bind(6);
        gaslight_->buildHaze();
    }
    if (settings.skinScatterOn()) {
        GpuScope g(timers_, "Hautstreuung");
        sceneCopyFbo_->bind(f.w, f.h);
        direct_.bind(0);
        skinScatter_->use().setFloat("u_pixelsPerMetreAtOne", 0.5f * float(f.h) / std::tan(0.5f * cam.fovY));
        drawFullscreen();
    }
    {
        GpuScope g(timers_, "Resolve/Himmel");
        resolveFbo_->bind(f.w, f.h);
        (settings.skinScatterOn() ? sceneCopy_ : direct_).bind(0);
        ambient_.bind(1);
        aoBlur_.bind(2);
        gbuf_.bind(4);
        const Vec3 background = settings.studioBackground * (1.0f / std::max(settings.fixedExposure, 1e-3f));
        resolve_->use()
            .setVec4("u_studio", background.x, background.y, background.z, settings.studio ? 1.0f : 0.0f)
            .setFloat("u_authoredSky", usesCustomSky() ? customSkyGain_ * (1.0f - 0.78f * f.night) : 0.0f);
        drawFullscreen();
    }
    if (settings.ssrOn()) {
        GpuScope g(timers_, "SSR");
        buildHiZ(f.w, f.h);
        gl::BlitNamedFramebuffer(resolveFbo_->id(), sceneCopyFbo_->id(), 0, 0, f.w, f.h, 0, 0, f.w, f.h, gl::COLOR_BUFFER_BIT, gl::NEAREST);
        ssgiFbo_->bind(hw, hh);
        sceneCopy_.bind(0);
        gbuf_.bind(1);
        hiz_.bind(2);
        ssgi_s_->use().setInt("u_hizMaxMip", hizLevels_ - 1);
        drawFullscreen();
        ssgiBlurFbo_->bind(hw, hh);
        ssgi_.bind(0);
        ssgiBlur_s_->use().setFloat("u_near", cam.zNear);
        drawFullscreen();
        resolveFbo_->bind(f.w, f.h);
        sceneCopy_.bind(0);
        gbuf_.bind(1);
        hiz_.bind(2);
        ssgiBlur_.bind(4);
        ssr_->use().setInt("u_hizMaxMip", hizLevels_ - 1).setFloat("u_ssgiGain", 0.42f);
        drawFullscreen();
    }
}

namespace {
int effectLayer(EffectKind kind) {
    switch (kind) {
        case EffectKind::Magma:
        case EffectKind::IceSheet:
        case EffectKind::BloodPool:
        case EffectKind::HolyGround: return 0;
        case EffectKind::GroundCrack: return 1;
        case EffectKind::GroundRune:
        case EffectKind::MoonSeal: return 2;
        case EffectKind::Shockwave: return 3;
        default: return 4;
    }
}

Vec3 effectSortCenter(const EffectShape& e) {
    if (e.kind == EffectKind::Flame || e.kind == EffectKind::Pillar || e.kind == EffectKind::Rays || e.kind == EffectKind::Flare || e.kind == EffectKind::Spiral || e.kind == EffectKind::Stream)
        return e.pos + e.up * (0.5f * e.height);
    return e.pos;
}
}  // namespace

void Renderer::drawEffects(const Camera& cam) {
    if (effects.empty()) return;
    effectOrder_.resize(effects.size());
    for (size_t i = 0; i < effects.size(); ++i) effectOrder_[i] = uint32_t(i);
    // Ground decals always go under airborne shapes; within each layer, sort back-to-front for premultiplied alpha.
    std::stable_sort(effectOrder_.begin(), effectOrder_.end(), [&](uint32_t ia, uint32_t ib) {
        const EffectShape& a = effects[ia], &b = effects[ib];
        const int la = effectLayer(a.kind), lb = effectLayer(b.kind);
        if (la != lb) return la < lb;
        const float da = dot(effectSortCenter(a) - cam.eye, cam.forward);
        const float db = dot(effectSortCenter(b) - cam.eye, cam.forward);
        return da > db;
    });
    effectData_.clear();
    effectData_.reserve(effects.size() * EFFECT_FLOATS);
    for (uint32_t idx : effectOrder_) {
        const EffectShape& e = effects[idx];
        effectData_.insert(effectData_.end(), {e.pos.x, e.pos.y, e.pos.z, e.size, e.up.x, e.up.y, e.up.z, e.yaw, e.color.x, e.color.y, e.color.z, e.alpha,
                                               e.accent.x, e.accent.y, e.accent.z, e.age, float(e.kind), e.height, e.span, e.seed});
    }
    gl::VertexArrayVertexBuffer(effectVao_, 0, ring_->id(), gl::GLintptr(ring_->push(effectData_)), EFFECT_FLOATS * 4);
    gl::DepthMask(gl::FALSE_);
    effect_->use();
    gl::BindVertexArray(effectVao_);
    gl::DrawArraysInstanced(gl::TRIANGLES, 0, shaders::EFFECT_VERTICES, gl::GLsizei(effects.size()));
    gpuStats.drawCalls++;
}

/** Only the nearest surface of the spirit glows, so its many layers of cloth and plate do not add up to a white blot. */
void Renderer::drawSpirits() {
    if (spiritList_.cmds.empty()) return;
    spirit_->use();
    exposure_.bind(2);
    gl::Enable(gl::CULL_FACE);
    gl::DepthMask(gl::TRUE_);
    gl::ColorMask(gl::FALSE_, gl::FALSE_, gl::FALSE_, gl::FALSE_);
    drawDynamic(spiritList_, 0, spiritList_.cmds.size(), spiritList_.tris);
    gl::ColorMask(gl::TRUE_, gl::TRUE_, gl::TRUE_, gl::TRUE_);
    gl::DepthMask(gl::FALSE_);
    gl::DepthFunc(gl::EQUAL);
    drawDynamic(spiritList_, 0, spiritList_.cmds.size(), spiritList_.tris);
    gl::DepthFunc(gl::GREATER);
    gl::Disable(gl::CULL_FACE);
}

void Renderer::renderForward(const Camera& cam, const std::vector<Particle>& particles, const FrameState& f) {
    const bool hasWater = !settings.studio && !settings.authoredScene;
    const bool hasGlass = !pbrGlassBatches_.empty();
    const bool anyForward = hasWater || hasGlass || !markers.empty() || !effects.empty() || !particles.empty() || !spiritList_.cmds.empty();
    if (anyForward) {
        GpuScope g(timers_, "Wasser/Partikel");
        if (hasWater) {
            gl::BlitNamedFramebuffer(resolveFbo_->id(), sceneCopyFbo_->id(), 0, 0, f.w, f.h, 0, 0, f.w, f.h, gl::COLOR_BUFFER_BIT, gl::NEAREST);
            sceneCopy_.bind(4);
        }
        resolveFbo_->bind(f.w, f.h);
        gl::Enable(gl::DEPTH_TEST);
        gl::DepthFunc(gl::GREATER);
        setBlend(BlendMode::Alpha);
        if (hasWater) drawWater();
        if (hasGlass) drawGlass(f);
        gl::Enable(gl::BLEND);
        gl::BlendFunc(gl::ONE, gl::ONE_MINUS_SRC_ALPHA);
        if (!markers.empty()) {
            gl::DepthMask(gl::FALSE_);
            gl::Disable(gl::DEPTH_TEST);
            gl::Enable(gl::CULL_FACE);
            gl::CullFace(gl::FRONT);
            depthCopy_.bind(3);
            marker_->use();
            gl::BindVertexArray(emptyVao_);
            for (const GroundMarker& m : markers) {
                marker_->setVec4("u_m0", m.center.x, m.center.y, m.center.z, m.radius)
                    .setVec4("u_m1", float(m.shape), m.inner, m.halfAngle, m.yaw)
                    .setVec4("u_m2", m.color.x, m.color.y, m.color.z, std::clamp(m.progress, 0.0f, 1.0f))
                    .setFloat("u_pattern", float(m.pattern));
                gl::DrawArrays(gl::TRIANGLE_STRIP, 0, MARKER_BOX_VERTICES);
                gpuStats.drawCalls++;
            }
            gl::CullFace(gl::BACK);
            gl::Disable(gl::CULL_FACE);
            gl::Enable(gl::DEPTH_TEST);
        }
        drawEffects(cam);
        if (!particles.empty()) {
            constexpr size_t PARTICLE_FLOATS = 12;
            particleData_.clear();
            particleData_.reserve(particles.size() * PARTICLE_FLOATS);
            for (const Particle& p : particles)
                particleData_.insert(particleData_.end(),
                                     {p.pos.x, p.pos.y, p.pos.z, p.size, p.color.x, p.color.y, p.color.z, p.additive ? -p.alpha : p.alpha, p.stretch.x, p.stretch.y, p.stretch.z, p.glint ? 1.0f : 0.0f});
            gl::VertexArrayVertexBuffer(particleVao_, 1, ring_->id(), gl::GLintptr(ring_->push(particleData_)), PARTICLE_FLOATS * sizeof(float));
            particle_->use();
            gl::BindVertexArray(particleVao_);
            gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, gl::GLsizei(particles.size()));
            gpuStats.drawCalls++;
        }
        drawSpirits();
        setBlend(BlendMode::None);
        gl::Disable(gl::DEPTH_TEST);
    }
    if (steamActive()) {
        GpuScope g(timers_, "Dampf");
        depthCopy_.bind(3);
        gaslight_->drawSteam(f.w, f.h, resolveFbo_->id(), emptyVao_);
        gl::DepthMask(gl::FALSE_);
    }
}

void Renderer::uploadDrama(const Camera& cam) const {
    const Vec4 clip = cam.viewProj * Vec4{drama.focus.x, drama.focus.y, drama.focus.z, 1};
    const bool ahead = clip.w > 0.01f;
    const float u = ahead ? std::clamp(clip.x / clip.w * 0.5f + 0.5f, 0.1f, 0.9f) : 0.5f, v = ahead ? std::clamp(clip.y / clip.w * 0.5f + 0.5f, 0.1f, 0.9f) : 0.5f;
    tonemap_->setVec4("u_drama", float(int(drama.impact)), drama.streaks, drama.blur, drama.slashAngle)
        .setVec4("u_dramaFocus", u, v, drama.drawing, std::max(clip.w, 0.0f))
        .setVec3("u_dramaAccent", drama.accent.x, drama.accent.y, drama.accent.z)
        .setFloat("u_stillness", drama.stillness);
}

void Renderer::renderPost(const Camera& cam, const FrameState& f) {
    GpuScope g(timers_, "Post (Bloom/Tonemap/FXAA)");
    const GpuTexture* hdrSrc = &resolved_;
    if (settings.taaOn()) {
        const bool valid = taaValid_ && length(cam.eye - prevCamEye_) < 6.0f;
        const int dst = taaIndex_, src = 1 - taaIndex_;
        taaFbo_[size_t(dst)]->bind(f.w, f.h);
        resolved_.bind(0);
        taaHistory_[size_t(src)].bind(1);
        velocity_.bind(2);
        depthCopy_.bind(3);
        taa_->use()
            .setMat4("u_currInvViewProj", cam.invViewProj.data())
            .setMat4("u_currUnjitVP", cam.unjitteredViewProj.data())
            .setMat4("u_prevUnjitVP", prevViewProj_.data())
            .setInt("u_valid", valid ? 1 : 0);
        drawFullscreen();
        taaIndex_ = src;
        taaValid_ = true;
        hdrSrc = &taaHistory_[size_t(dst)];
    } else {
        taaValid_ = false;
    }

    if ((settings.ssrOn() || settings.studio) && !settings.playtestLighting) {
        const float focusDist = std::max(dot(focus + Vec3{0.0f, 1.1f, 0.0f} - cam.eye, cam.forward), 0.5f);
        const float farStart = focusDist + (settings.studio ? 3.5f : 72.0f);
        const float farSpan = settings.studio ? 16.0f : 180.0f;
        const float dofStrength = settings.studio ? 2.6f : 1.45f;
        const float motionBlur = settings.taaOn() ? 0.50f : 0.0f;
        sceneCopyFbo_->bind(f.w, f.h);
        hdrSrc->bind(0);
        velocity_.bind(2);
        depthCopy_.bind(3);
        dof_->use()
            .setFloat("u_near", cam.zNear)
            .setVec4("u_dofParams", farStart, farSpan, dofStrength, motionBlur);
        drawFullscreen();
        hdrSrc = &sceneCopy_;
    }

    lumFbo_->bind(LUM_SIZE, LUM_SIZE);
    hdrSrc->bind(0);
    luminance_->use();
    drawFullscreen();
    lum_.generateMips();
    lum_.bind(0);
    exposure_.bindImage(0, gl::READ_WRITE);
    const float styleExposure = activeStyle().exposure;
    exposureCs_->use().setFloat("u_dt", std::min(f.dt, 0.1f)).setFloat("u_lod", 8.0f).setFloat("u_bias", settings.exposureBias * styleExposure)
        .setFloat("u_fixed", settings.fixedExposure * styleExposure)
        .setFloat("u_key", 0.14f * (1.0f - 0.68f * f.night));
    exposureCs_->dispatch(1);
    gl::MemoryBarrier(gl::TEXTURE_FETCH_BARRIER_BIT | gl::SHADER_IMAGE_ACCESS_BARRIER_BIT);

    if (settings.bloomOn()) {
        auto bindLevel = [&](int i) { bloomFbo_[size_t(i)]->bind(bloom_[size_t(i)].desc().width, bloom_[size_t(i)].desc().height); };
        bindLevel(0);
        hdrSrc->bind(0);
        exposure_.bind(1);
        prefilter_->use();
        drawFullscreen();
        down_->use();
        for (int i = 1; i < BLOOM_LEVELS; ++i) {
            bindLevel(i);
            bloom_[size_t(i - 1)].bind(0);
            drawFullscreen();
        }
        gl::Enable(gl::BLEND);
        gl::BlendFunc(gl::ONE, gl::ONE);
        up_->use();
        for (int i = BLOOM_LEVELS - 1; i > 0; --i) {
            bindLevel(i - 1);
            bloom_[size_t(i)].bind(0);
            drawFullscreen();
        }
        setBlend(BlendMode::None);
    }
    ldrFbo_->bind(f.w, f.h);
    hdrSrc->bind(0);
    bloom_[0].bind(1);
    exposure_.bind(2);
    depthCopy_.bind(3);
    tonemap_->use().setVec3("u_mood", f.lightTint.x, f.lightTint.y, f.lightTint.z);
    tonemap_->setFloat("u_blowDarkness", blow.darkness).setVec3("u_blowAt", blow.at.x, blow.at.y, blow.at.z);
    gbuf_.bind(4);
    uploadDrama(cam);
    drawFullscreen();

    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::Viewport(0, 0, f.outW, f.outH);
    ldr_.bind(0);
    fxaa_->use().setInt("u_enabled", (settings.fxaa && !settings.taaOn()) ? 1 : 0).setInt("u_sharpen", settings.sharpen ? 1 : 0);
    drawFullscreen();
}

const char* qualityName(Quality q) {
    switch (q) {
        case Quality::Potato: return "potato";
        case Quality::Low: return "low";
        case Quality::Medium: return "medium";
        case Quality::High: return "high";
        case Quality::Ultra: return "ultra";
    }
    return "high";
}

bool parseQuality(const std::string& s, Quality& q) {
    for (Quality c : {Quality::Potato, Quality::Low, Quality::Medium, Quality::High, Quality::Ultra})
        if (s == qualityName(c)) {
            q = c;
            return true;
        }
    return false;
}

RenderSettings RenderSettings::preset(Quality q) {
    RenderSettings s;
    switch (q) {
        case Quality::Potato:
            s.renderScale = 0.5f;
            s.shadowCascades = 2;
            s.shadowSize = 1024;
            s.shadowPcfTaps = 4;
            s.vegetationShadowCascades = 1;
            s.shadowDistance = 70.0f;
            s.skinScatter = false;
            s.ssao = false;
            s.ssr = false;
            s.taa = false;
            s.sharpen = false;
            s.bloom = false;
            s.terrainDetail = false;
            s.grassRadius = 16.0f, s.grassNearRadius = 6.0f, s.grassCell = 0.24f;
            s.vegetationLod = 0.35f, s.vegetationDistance = 0.6f, s.vegetationShadowLod1 = true;
            s.gaslight = {16, 100.0f, 64, 4, 2, 2048, true};
            break;
        case Quality::Low:
            s.renderScale = 0.67f;
            s.shadowCascades = 3;
            s.shadowSize = 1024;
            s.shadowPcfTaps = 8;
            s.vegetationShadowCascades = 2;
            s.shadowDistance = 120.0f;
            s.skinScatter = false;
            s.ssao = false;
            s.ssr = false;
            s.sharpen = false;
            s.terrainDetail = false;
            s.grassRadius = 24.0f, s.grassNearRadius = 8.0f, s.grassCell = 0.2f;
            s.vegetationLod = 0.55f, s.vegetationDistance = 0.75f, s.vegetationShadowLod1 = true;
            s.gaslight = {20, 120.0f, 96, 5, 2, 4096, true};
            break;
        case Quality::Medium:
            s.renderScale = 0.85f;
            s.shadowSize = 1536;
            s.shadowPcfTaps = 12;
            s.vegetationShadowCascades = 3;
            s.shadowDistance = 200.0f;
            s.grassRadius = 30.0f, s.grassNearRadius = 10.0f, s.grassCell = 0.17f;
            s.vegetationLod = 0.8f, s.vegetationShadowLod1 = true;
            s.gaslight = {24, 220.0f, 160, 6, 3, 10240, true};
            break;
        case Quality::High: break;
        case Quality::Ultra:
            s.shadowSize = 4096;
            s.shadowDistance = 400.0f;
            s.glassInteriorDistance = 220.0f;
            s.gaslight = {40, 480.0f, 384, 12, 4, 32768, false};
            break;
    }
    {
        constexpr int budget[] = {512, 640, 1024, 2048, 4096}, upload[] = {8, 12, 16, 32, 48};
        s.textureBudgetMB = budget[int(q)];
        s.textureUploadMB = upload[int(q)];
        constexpr float parallax[] = {0.0f, 0.0f, 12.0f, 24.0f, 32.0f};
        s.terrainParallax = parallax[int(q)];
    }
    return s;
}

}  // namespace mm
