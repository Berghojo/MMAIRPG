#include "engine/render/grass.hpp"

#include <cmath>
#include <cstdio>

#include "engine/render/glsl.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm {
namespace {

const std::string GEN_CS = glsl::HEADER + Heightfield::glsl() + R"(
layout(local_size_x = 8, local_size_y = 8) in;
struct Clump { vec4 posRot; vec4 params; };   // xyz, rotation | height, width scale, colour seed, blade seed
layout(std430, binding = 0) writeonly buffer Out { Clump clumps[]; };
struct DrawCmd { uint count; uint instanceCount; uint first; uint baseInstance; };
layout(std430, binding = 1) buffer Cmd { DrawCmd cmds[2]; };   // [0] near LOD, [1] far LOD
uniform vec2 u_origin;
uniform float u_nearRadius;
uniform int u_nearCap;
uniform float u_cell;
uniform int u_n;
uniform float u_radius;
uniform vec4 u_planes[6];
uniform int u_cap;
uint hashu(uvec2 p) {
  uint h = p.x * 1597334677u ^ p.y * 3812015801u;
  h ^= h >> 16u; h *= 0x7feb352du; h ^= h >> 15u; h *= 0x846ca68bu; h ^= h >> 16u;
  return h;
}
void main() {
  ivec2 id = ivec2(gl_GlobalInvocationID.xy);
  if (id.x >= u_n || id.y >= u_n) return;
  ivec2 g = ivec2(floor(u_origin / u_cell)) + id;
  uint h = hashu(uvec2(g));
  vec2 xz = (vec2(g) + vec2(float(h & 1023u), float((h >> 10) & 1023u)) / 1023.0) * u_cell;
  float dist = distance(xz, u_camPos.xz);
  if (dist > u_radius) return;
  // Everything below depends only on the world cell g (never on thread or atomic order), so a clump looks the same
  // every frame. LOD switch: each clump flips at its own distance inside a band around u_nearRadius (dithered, no
  // ring that pops); the density thins continuously across the band (blades get wider instead).
  float band = 0.25 * u_nearRadius;
  float edge = u_nearRadius + (float(hashu(uvec2(g) + 191u) & 1023u) / 1023.0 - 0.5) * band;
  int lod = dist < edge ? 0 : 1;
  float keep = mix(1.0, 0.3, smoothstep(u_nearRadius - 0.5 * band, u_nearRadius + 0.5 * band, dist)) -
               smoothstep(u_nearRadius + 0.5 * band, u_radius, dist) * 0.2;
  if (float((h >> 20) & 1023u) / 1023.0 > keep) return;
  float y = terrainHeight(xz);
  vec3 c = vec3(xz.x, y + 0.35, xz.y);
  for (int i = 0; i < 6; i++)
    if (dot(u_planes[i].xyz, c) + u_planes[i].w < -0.9) return;
  if (y < 2.6 || y > 150.0) return;
  if (plateauMask(xz) > 0.35) return;  // no grass on the paved district
  vec3 n = terrainNormal(xz, 0.6, 6);
  if (n.y < 0.8) return;
  float forest = forestDensity(xz);
  float patchN = th_noised(xz * 0.05).x * 0.5 + 0.5;
  float dens = (0.55 + 0.45 * smoothstep(0.25, 0.6, patchN)) * (1.0 - forest * 0.7) * smoothstep(0.8, 0.9, n.y);
  if (float(hashu(uvec2(g) + 77u) & 1023u) / 1023.0 > dens) return;
  uint cap = uint(lod == 0 ? u_nearCap : u_cap);
  uint slot = atomicAdd(cmds[lod].instanceCount, 1u);
  if (slot >= cap) {
    atomicAdd(cmds[lod].instanceCount, 0xFFFFFFFFu);  // undo: the final count never exceeds the capacity
    return;
  }
  slot += lod == 0 ? 0u : uint(u_nearCap);
  float rot = float(hashu(uvec2(g) + 13u) & 4095u) / 4095.0 * 6.2831853;
  clumps[slot].posRot = vec4(xz.x, y - 0.03, xz.y, rot);
  // far blades widen with distance; the outermost ones shrink away instead of popping at u_radius
  float width = lod == 0 ? 1.0 : mix(2.2, 3.5, smoothstep(u_nearRadius, u_radius, dist));
  float fade = 1.0 - smoothstep(0.85 * u_radius, u_radius, dist);
  clumps[slot].params = vec4((0.22 + 0.3 * dens * patchN) * fade, width * fade, float(h & 255u) / 255.0,
                             float(hashu(uvec2(g) + 29u) & 65535u) / 65535.0);
}
)";

const std::string RENDER_VS = glsl::HEADER + R"(
struct Clump { vec4 posRot; vec4 params; };
layout(std430, binding = 0) readonly buffer In { Clump clumps[]; };
uniform int u_base;      // first clump of this LOD
uniform int u_segments;  // 5 near, 2 far
out vec3 v_world;
out vec3 v_normal;
out float v_t;
out float v_seed;
float h1(float n) { return fract(sin(n) * 43758.5453); }
void main() {
  Clump c = clumps[gl_InstanceID + u_base];
  int perBlade = (u_segments - 1) * 6 + 3;
  int blade = gl_VertexID / perBlade;
  int v = gl_VertexID % perBlade;
  // (segments-1) quads + a tip triangle
  int seg, side;
  if (v < (u_segments - 1) * 6) {
    int q = v / 6, k = v % 6;
    int corner = (k == 0 || k == 3) ? 0 : (k == 1) ? 1 : (k == 2 || k == 4) ? 3 : 2;
    seg = q + (corner >= 2 ? 1 : 0);
    side = (corner == 1 || corner == 3) ? 1 : -1;
  } else {
    int k = v - (u_segments - 1) * 6;
    seg = k == 2 ? u_segments : u_segments - 1;
    side = k == 0 ? -1 : k == 1 ? 1 : 0;
  }
  float t = float(seg) / float(u_segments);
  // per clump from its world cell (params.w), never gl_InstanceID: the slot order changes every frame
  float seed = c.params.z * 91.7 + float(blade) * 13.1 + c.params.w * 113.0;
  float ang = c.posRot.w + float(blade) * 2.1 + h1(seed) * 0.8;
  vec2 dir = vec2(cos(ang), sin(ang));
  vec2 offs = vec2(h1(seed + 1.0) - 0.5, h1(seed + 2.0) - 0.5) * 0.22;
  float height = c.params.x * (0.55 + 0.7 * h1(seed + 3.0));
  float width = 0.011 * c.params.y * (1.0 - t * 0.9);
  float wPhase = dot(c.posRot.xz, u_wind.xy) * 0.19 - u_time * (1.85 + 0.65 * u_wind.z);
  float gustWave = pow(sin(wPhase) * 0.5 + 0.5, 2.2) * 0.85 + (sin(wPhase * 2.3 + c.posRot.x * 0.13 - c.posRot.z * 0.11) * 0.5 + 0.5) * 0.35;
  float flutter = sin(u_time * 4.8 + seed) * 0.16;
  vec2 lean = dir * (0.05 + 0.1 * h1(seed + 4.0)) * height * 2.0 + u_wind.xy * u_wind.z * height * (0.55 * gustWave + flutter * 0.22);
  vec3 base = vec3(c.posRot.x + offs.x, c.posRot.y, c.posRot.z + offs.y);
  vec2 fromFocus = base.xz - u_focus.xz;
  float focusDist = length(fromFocus);
  float focusDy = abs(base.y - u_focus.y);
  float trample = (1.0 - smoothstep(0.18, 1.25, focusDist)) * (1.0 - smoothstep(1.2, 2.6, focusDy));
  if (trample > 0.001) {
    vec2 pushDir = focusDist > 1e-4 ? fromFocus / focusDist : dir;
    lean += pushDir * (height * 1.45 * trample);
    height *= 1.0 - 0.38 * trample;
  }
  vec3 across = vec3(-dir.y, 0.0, dir.x);
  vec3 p = base + vec3(lean.x * t * t, height * t * (1.0 - 0.25 * t * t * length(lean)), lean.y * t * t) + across * width * float(side);
  vec3 tangent = normalize(vec3(lean.x * 2.0 * t, height, lean.y * 2.0 * t));
  vec3 n = normalize(cross(across, tangent));
  n = normalize(n + across * float(side) * 0.45);
  v_world = p;
  v_normal = n;
  v_t = t;
  v_seed = c.params.z;
  gl_Position = u_viewProj * vec4(p, 1.0);
}
)";

const std::string RENDER_FS = glsl::HEADER + glsl::LIGHTING + R"(
in vec3 v_world;
in vec3 v_normal;
in float v_t;
in float v_seed;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;
void main() {
  vec3 N = normalize(gl_FrontFacing ? v_normal : -v_normal);
  float dry = smoothstep(0.75, 1.0, v_seed);
  vec3 baseC = mix(vec3(0.02, 0.04, 0.01), vec3(0.045, 0.07, 0.015), v_seed);
  vec3 tipC = mix(mix(vec3(0.075, 0.13, 0.025), vec3(0.11, 0.15, 0.03), v_seed), vec3(0.2, 0.17, 0.08), dry);
  Surface s;
  s.albedo = mix(baseC, tipC, v_t);
  s.rough = 0.55;
  s.metal = 0.0;
  s.ao = mix(0.35, 1.0, v_t);
  s.N = N;
  s.emissive = vec3(0.0);
  s.translucency = 0.85 * v_t;
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  vec3 V = normalize(u_camPos.xyz - v_world);
  if (!playtestLighting() && u_sunDir.w > 0.5) {
    float backSun = pow(clamp(dot(V, -u_sunDir.xyz), 0.0, 1.0), 3.2) * v_t;
    direct += s.albedo * vec3(1.15, 1.32, 0.45) * u_sunColor.rgb * (backSun * 0.28);
  }
  direct += pointLights(v_world, s.N, V, s.albedo, s.rough, s.metal);  // GASLIGHT
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
  o_gbuf = vec4(s.N, 0.85);
  o_vel = vec2(0.0);
}
)";

}  // namespace

GrassSystem::GrassSystem() {
    instances_ = Buffer(size_t(NEAR_CAPACITY + FAR_CAPACITY) * 32, nullptr, 0);
    const uint32_t tmpl[8] = {uint32_t(NEAR_VERTS), 0, 0, 0, uint32_t(FAR_VERTS), 0, 0, 0};
    command_ = Buffer(32, tmpl, 0);
    commandTemplate_ = Buffer(32, tmpl, 0);
    compute_ = std::make_unique<Shader>(ComputeSource{GEN_CS}, "grass-generate");
    render_ = std::make_unique<Shader>(RENDER_VS, RENDER_FS, "grass");
    gl::CreateVertexArrays(1, &vao_);
}

GrassSystem::~GrassSystem() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void GrassSystem::generate(const Camera& cam) {
    command_.copyFrom(commandTemplate_, 0, 0, 32);
    // The capacities must hold every clump that can qualify: past them the survivors would depend on the GPU's
    // atomic order (a different subset every frame). Upper bounds from the generator's keep() (dens <= 1):
    // near = every cell out to the dithered LOD band, far = at most 30 % of the cells in the disc.
    const float nearMax = PI * std::pow(nearRadius * 1.125f, 2.0f) / (cell * cell), farMax = 0.3f * PI * radius * radius / (cell * cell);
    static bool warned = false;
    if (!warned && (nearMax > float(NEAR_CAPACITY) || farMax > float(FAR_CAPACITY))) {
        warned = true;
        std::fprintf(stderr, "Warnung: Gras-Kapazitaet zu klein (nah %.0f/%u, fern %.0f/%u) - Halme flackern\n", double(nearMax),
                     unsigned(NEAR_CAPACITY), double(farMax), unsigned(FAR_CAPACITY));
    }
    const int n = int(std::ceil(radius * 2 / cell));
    float planes[24] = {};
    for (int p = 0; p < cam.frustum.count && p < 6; ++p) {
        const Vec4& pl = cam.frustum.planes[size_t(p)];
        planes[p * 4] = pl.x;
        planes[p * 4 + 1] = pl.y;
        planes[p * 4 + 2] = pl.z;
        planes[p * 4 + 3] = pl.w;
    }
    for (int p = cam.frustum.count; p < 6; ++p) planes[p * 4 + 3] = 1e9f;  // unused planes always pass
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, 0);
    command_.bindBase(gl::SHADER_STORAGE_BUFFER, 1);
    compute_->use()
        .setVec2("u_origin", cam.eye.x - radius, cam.eye.z - radius)
        .setFloat("u_cell", cell)
        .setInt("u_n", n)
        .setFloat("u_radius", radius)
        .setVec4Array("u_planes", planes, 6)
        .setFloat("u_nearRadius", nearRadius)
        .setInt("u_nearCap", int(NEAR_CAPACITY))
        .setInt("u_cap", int(FAR_CAPACITY));
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    compute_->dispatch(unsigned((n + 7) / 8), unsigned((n + 7) / 8));
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT | gl::COMMAND_BARRIER_BIT);
}

void GrassSystem::draw() {
    render_->use();
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, 0);
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, command_.id());
    render_->setInt("u_base", 0).setInt("u_segments", 5);
    gl::DrawArraysIndirect(gl::TRIANGLES, nullptr);
    render_->setInt("u_base", int(NEAR_CAPACITY)).setInt("u_segments", 2);
    gl::DrawArraysIndirect(gl::TRIANGLES, reinterpret_cast<const void*>(size_t(16)));
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, 0);
    gpuStats.drawCalls += 2;
}

}  // namespace mm
