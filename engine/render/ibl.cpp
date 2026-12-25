#include "engine/render/ibl.hpp"

#include <algorithm>
#include <cmath>

namespace mm {
namespace {

constexpr int BRDF_SIZE = 256;
constexpr int IRRADIANCE_SIZE = 32;
constexpr int PREFILTER_SIZE = 128;
constexpr int PREFILTER_MIPS = 6;

const char* FULLSCREEN_VS = R"(#version 450 core
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

const char* CUBE_HELPER = R"(
const float PI = 3.14159265359;
vec3 cubeDir(int face, vec2 uv) {
  vec2 p = uv * 2.0 - 1.0;
  if (face == 0) return normalize(vec3( 1.0, -p.y, -p.x));
  if (face == 1) return normalize(vec3(-1.0, -p.y,  p.x));
  if (face == 2) return normalize(vec3( p.x,  1.0,  p.y));
  if (face == 3) return normalize(vec3( p.x, -1.0, -p.y));
  if (face == 4) return normalize(vec3( p.x, -p.y,  1.0));
  return normalize(vec3(-p.x, -p.y, -1.0));
}
vec2 dirToEquirect(vec3 d) {
  return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, asin(clamp(d.y, -1.0, 1.0)) / PI + 0.5);
}
float radicalInverseVdC(uint bits) {
  bits = (bits << 16u) | (bits >> 16u);
  bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
  bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
  bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
  bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
  return float(bits) * 2.3283064365386963e-10;
}
vec2 hammersley(uint i, uint N) {
  return vec2(float(i) / float(N), radicalInverseVdC(i));
}
vec3 importanceSampleGGX(vec2 Xi, vec3 N, float roughness) {
  float a = roughness * roughness;
  float phi = 2.0 * PI * Xi.x;
  float cosTheta = sqrt((1.0 - Xi.y) / (1.0 + (a * a - 1.0) * Xi.y));
  float sinTheta = sqrt(max(1.0 - cosTheta * cosTheta, 0.0));
  vec3 H = vec3(cos(phi) * sinTheta, sin(phi) * sinTheta, cosTheta);
  vec3 up = abs(N.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 tangent = normalize(cross(up, N));
  vec3 bitangent = cross(N, tangent);
  return normalize(tangent * H.x + bitangent * H.y + N * H.z);
}
)";

const std::string BRDF_LUT_FS = std::string("#version 450 core\n") + CUBE_HELPER + R"(
in vec2 v_uv;
out vec2 o_brdf;
float G_SchlickGGX(float NoV, float roughness) {
  float k = (roughness * roughness) * 0.5;
  return NoV / max(NoV * (1.0 - k) + k, 1e-5);
}
float G_Smith(vec3 N, vec3 V, vec3 L, float roughness) {
  return G_SchlickGGX(max(dot(N, V), 0.0), roughness) * G_SchlickGGX(max(dot(N, L), 0.0), roughness);
}
void main() {
  float NoV = max(v_uv.x, 1e-4);
  float roughness = max(v_uv.y, 0.02);
  vec3 V = vec3(sqrt(max(1.0 - NoV * NoV, 0.0)), 0.0, NoV);
  vec3 N = vec3(0.0, 0.0, 1.0);
  float A = 0.0, B = 0.0;
  const uint SAMPLES = 128u;
  for (uint i = 0u; i < SAMPLES; ++i) {
    vec2 Xi = hammersley(i, SAMPLES);
    vec3 H = importanceSampleGGX(Xi, N, roughness);
    vec3 L = normalize(2.0 * dot(V, H) * H - V);
    float NoL = max(L.z, 0.0);
    float NoH = max(H.z, 0.0);
    float VoH = max(dot(V, H), 0.0);
    if (NoL > 0.0) {
      float G = G_Smith(N, V, L, roughness);
      float G_Vis = (G * VoH) / max(NoH * NoV, 1e-5);
      float Fc = pow(1.0 - VoH, 5.0);
      A += (1.0 - Fc) * G_Vis;
      B += Fc * G_Vis;
    }
  }
  o_brdf = vec2(A, B) / float(SAMPLES);
})";

const std::string IRRADIANCE_FS = std::string("#version 450 core\n") + CUBE_HELPER + R"(
layout(binding = 0) uniform sampler2D u_envEquirect;
uniform int u_face;
uniform vec3 u_groundBounce;
uniform float u_intensity;
in vec2 v_uv;
out vec4 o_color;
vec3 sampleEnv(vec3 d) {
  vec3 c = textureLod(u_envEquirect, dirToEquirect(d), 1.5).rgb * u_intensity;
  float g = smoothstep(0.05, -0.35, d.y);
  return mix(c, u_groundBounce * u_intensity, g);
}
void main() {
  vec3 N = cubeDir(u_face, v_uv);
  vec3 up = abs(N.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 right = normalize(cross(up, N));
  up = normalize(cross(N, right));
  vec3 irradiance = vec3(0.0);
  float nrSamples = 0.0;
  for (float phi = 0.0; phi < 2.0 * PI; phi += 0.35) {
    for (float theta = 0.02; theta < 0.5 * PI; theta += 0.25) {
      vec3 ts = vec3(sin(theta) * cos(phi), sin(theta) * sin(phi), cos(theta));
      vec3 ws = ts.x * right + ts.y * up + ts.z * N;
      irradiance += sampleEnv(ws) * cos(theta) * sin(theta);
      nrSamples += 1.0;
    }
  }
  o_color = vec4(PI * irradiance / max(nrSamples, 1.0), 1.0);
})";

const std::string PREFILTER_FS = std::string("#version 450 core\n") + CUBE_HELPER + R"(
layout(binding = 0) uniform sampler2D u_envEquirect;
uniform int u_face;
uniform float u_roughness;
uniform vec3 u_groundBounce;
uniform float u_intensity;
in vec2 v_uv;
out vec4 o_color;
float distributionGGX(float NoH, float roughness) {
  float a = roughness * roughness;
  float a2 = a * a;
  float denom = NoH * NoH * (a2 - 1.0) + 1.0;
  return a2 / max(PI * denom * denom, 1e-5);
}
vec3 sampleEnv(vec3 d, float lod) {
  vec3 c = textureLod(u_envEquirect, dirToEquirect(d), lod).rgb * u_intensity;
  float g = smoothstep(0.04, -0.30, d.y);
  return mix(c, u_groundBounce * u_intensity, g);
}
void main() {
  vec3 N = cubeDir(u_face, v_uv);
  vec3 V = N;
  vec3 sum = vec3(0.0);
  float totalWeight = 0.0;
  const uint SAMPLES = 64u;
  float rough = max(u_roughness, 0.02);
  ivec2 envSize = textureSize(u_envEquirect, 0);
  float saTexel = 4.0 * PI / max(float(envSize.x) * float(envSize.y), 1.0);
  for (uint i = 0u; i < SAMPLES; ++i) {
    vec2 Xi = hammersley(i, SAMPLES);
    vec3 H = importanceSampleGGX(Xi, N, rough);
    vec3 L = normalize(2.0 * dot(V, H) * H - V);
    float NoL = max(dot(N, L), 0.0);
    if (NoL > 0.0) {
      float NoH = max(dot(N, H), 0.0);
      float HoV = max(dot(H, V), 0.0);
      float pdf = distributionGGX(NoH, rough) * NoH / max(4.0 * HoV, 1e-4) + 1e-4;
      float saSample = 1.0 / (float(SAMPLES) * pdf + 1e-4);
      float mipLevel = u_roughness <= 0.0 ? 0.0 : clamp(0.5 * log2(saSample / saTexel), 0.0, 6.0);
      sum += min(sampleEnv(L, mipLevel), vec3(16.0)) * NoL;
      totalWeight += NoL;
    }
  }
  o_color = vec4(sum / max(totalWeight, 1e-4), 1.0);
})";

TextureDesc iblBrdfDesc() {
    TextureDesc bd;
    bd.width = BRDF_SIZE;
    bd.height = BRDF_SIZE;
    bd.levels = 1;
    bd.format = gl::RG16F;
    bd.minFilter = gl::LINEAR;
    bd.magFilter = gl::LINEAR;
    bd.wrap = gl::CLAMP_TO_EDGE;
    return bd;
}

TextureDesc iblIrradianceDesc() {
    TextureDesc id;
    id.width = IRRADIANCE_SIZE;
    id.height = IRRADIANCE_SIZE;
    id.levels = 1;
    id.format = gl::RGBA16F;
    id.minFilter = gl::LINEAR;
    id.magFilter = gl::LINEAR;
    id.wrap = gl::CLAMP_TO_EDGE;
    id.cubemap = true;
    return id;
}

TextureDesc iblPrefilterDesc() {
    TextureDesc pd;
    pd.width = PREFILTER_SIZE;
    pd.height = PREFILTER_SIZE;
    pd.levels = PREFILTER_MIPS;
    pd.format = gl::RGBA16F;
    pd.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    pd.magFilter = gl::LINEAR;
    pd.wrap = gl::CLAMP_TO_EDGE;
    pd.cubemap = true;
    return pd;
}

}  // namespace

IblEnvironment::IblEnvironment()
    : irradiance_(iblIrradianceDesc()),
      prefilter_(iblPrefilterDesc()),
      brdfLut_(iblBrdfDesc()),
      irradianceShader_(std::make_unique<Shader>(FULLSCREEN_VS, IRRADIANCE_FS, "ibl-irradiance")),
      prefilterShader_(std::make_unique<Shader>(FULLSCREEN_VS, PREFILTER_FS, "ibl-prefilter")),
      brdfShader_(std::make_unique<Shader>(FULLSCREEN_VS, BRDF_LUT_FS, "ibl-brdf")) {
    gl::CreateVertexArrays(1, &vao_);
    bakeBrdfLut();
}

IblEnvironment::~IblEnvironment() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void IblEnvironment::bakeBrdfLut() {
    gl::Disable(gl::DEPTH_TEST);
    gl::Disable(gl::CULL_FACE);
    setBlend(BlendMode::None);
    target_.attachColor(0, brdfLut_, 0, -1);
    target_.setDrawBuffer(true);
    target_.bind(BRDF_SIZE, BRDF_SIZE);
    brdfShader_->use();
    gl::BindVertexArray(vao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
}

void IblEnvironment::setGroundBounce(Vec3 bounce, float intensity) {
    lastBounce_ = bounce;
    lastIntensity_ = intensity;
}

void IblEnvironment::updateFromEquirect(const GpuTexture& equirect, Vec3 groundBounce, float intensity, bool force) {
    const float db = std::abs(groundBounce.x - lastBounce_.x) + std::abs(groundBounce.y - lastBounce_.y) +
                     std::abs(groundBounce.z - lastBounce_.z);
    const float di = std::abs(intensity - lastIntensity_);
    if (!force && equirect.id() == lastSourceId_ && db < 0.01f && di < 0.01f) return;
    lastSourceId_ = equirect.id();
    lastBounce_ = groundBounce;
    lastIntensity_ = intensity;

    gl::Disable(gl::DEPTH_TEST);
    gl::Disable(gl::CULL_FACE);
    setBlend(BlendMode::None);
    equirect.bind(0);
    gl::BindVertexArray(vao_);

    irradianceShader_->use()
        .setVec3("u_groundBounce", groundBounce.x, groundBounce.y, groundBounce.z)
        .setFloat("u_intensity", intensity);
    for (int f = 0; f < 6; ++f) {
        target_.attachColor(0, irradiance_, 0, f);
        target_.setDrawBuffer(true);
        target_.bind(IRRADIANCE_SIZE, IRRADIANCE_SIZE);
        irradianceShader_->setInt("u_face", f);
        gl::DrawArrays(gl::TRIANGLES, 0, 3);
        gpuStats.drawCalls++;
    }

    prefilterShader_->use()
        .setVec3("u_groundBounce", groundBounce.x, groundBounce.y, groundBounce.z)
        .setFloat("u_intensity", intensity);
    for (int mip = 0; mip < PREFILTER_MIPS; ++mip) {
        const int sz = std::max(1, PREFILTER_SIZE >> mip);
        const float rough = float(mip) / float(PREFILTER_MIPS - 1);
        prefilterShader_->setFloat("u_roughness", rough);
        for (int f = 0; f < 6; ++f) {
            target_.attachColor(0, prefilter_, mip, f);
            target_.setDrawBuffer(true);
            target_.bind(sz, sz);
            prefilterShader_->setInt("u_face", f);
            gl::DrawArrays(gl::TRIANGLES, 0, 3);
            gpuStats.drawCalls++;
        }
    }
}

}  // namespace mm
