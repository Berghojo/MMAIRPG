#include "engine/render/grass.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

#include "engine/render/glsl.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm {
namespace {

const std::string GEN_COMMON = R"(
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
struct Growth { float y, height, width; int plant; };
)";

const std::string WILD_GROUND = R"(
bool growsAt(ivec2 g, vec2 xz, out Growth grown) {
  float y = terrainHeight(xz);
  if (y < 2.6 || y > 150.0) return false;
  if (plateauMask(xz) > 0.35) return false;
  vec3 n = terrainNormal(xz, 0.6, 6);
  if (n.y < 0.8) return false;
  float forest = forestDensity(xz);
  float patchN = th_noised(xz * 0.05).x * 0.5 + 0.5;
  float dens = (0.55 + 0.45 * smoothstep(0.25, 0.6, patchN)) * (1.0 - forest * 0.7) * smoothstep(0.8, 0.9, n.y);
  if (float(hashu(uvec2(g) + 77u) & 1023u) / 1023.0 > dens) return false;
  grown = Growth(y, 0.22 + 0.3 * dens * patchN, 1.0, 0);
  return true;
}
)";

const std::string AUTHORED_GROUND = R"(
layout(std430, binding = 2) readonly buffer Window { vec2 spots[]; };
uniform int u_window;
uniform float u_windowCell;
uniform vec4 u_looks[LOOK_ROWS * MOST_LOOKS];
vec2 spotAt(ivec2 at) {
  ivec2 slot = ivec2(at.x - u_window * int(floor(float(at.x) / float(u_window))), at.y - u_window * int(floor(float(at.y) / float(u_window))));
  return spots[slot.y * u_window + slot.x];
}
float cornerNoise(ivec2 at) { return float(hashu(uvec2(at)) & 1023u) / 1023.0; }
float patchNoise(vec2 at) {
  ivec2 cell = ivec2(floor(at));
  vec2 f = at - vec2(cell);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(cornerNoise(cell), cornerNoise(cell + ivec2(1, 0)), f.x), mix(cornerNoise(cell + ivec2(0, 1)), cornerNoise(cell + ivec2(1, 1)), f.x), f.y);
}
bool growsAt(ivec2 g, vec2 xz, out Growth grown) {
  vec2 at = xz / u_windowCell;
  ivec2 corner = ivec2(floor(at));
  vec2 f = at - vec2(corner);
  vec2 a = spotAt(corner), b = spotAt(corner + ivec2(1, 0)), c = spotAt(corner + ivec2(0, 1)), d = spotAt(corner + ivec2(1, 1));
  if (min(min(a.y, b.y), min(c.y, d.y)) < 0.5) return false;
  float pick = cornerNoise(g + 401);
  int plant = int((pick < f.x ? (pick * 1.7 < f.y ? d.y : b.y) : (fract(pick * 7.3) < f.y ? c.y : a.y)) + 0.5);
  vec4 growth = u_looks[plant * LOOK_ROWS];
  float rows = u_looks[plant * LOOK_ROWS + 2].w;
  float patches = patchNoise(xz * 0.11) * 0.6 + patchNoise(xz * 0.37 + 17.0) * 0.4;
  float thick = smoothstep(0.22, 0.62, patches);
  float density = growth.x * mix(1.0, 0.25 + 1.1 * thick, growth.w);
  if (rows > 0.0) density *= 1.0 - smoothstep(0.24, 0.34, abs(fract(xz.x / rows) - 0.5));
  if (cornerNoise(g + 77) > density) return false;
  float y = mix(mix(a.x, b.x, f.x), mix(c.x, d.x, f.x), f.y);
  grown = Growth(y, growth.y * mix(1.0, 0.45 + 1.1 * thick, growth.w), growth.z, plant);
  return true;
}
)";

const std::string GEN_MAIN = R"(void main() {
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
  Growth grown;
  if (!growsAt(g, xz, grown)) return;
  float y = grown.y;
  vec3 c = vec3(xz.x, y + 0.35, xz.y);
  for (int i = 0; i < 6; i++)
    if (dot(u_planes[i].xyz, c) + u_planes[i].w < -0.9) return;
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
  float fade = 1.0 - smoothstep((grown.plant > 0 ? 0.5 : 0.85) * u_radius, u_radius, dist);
  clumps[slot].params = vec4(grown.height * fade, width * grown.width * fade, float(h & 255u) / 255.0,
                             float(grown.plant) + float(hashu(uvec2(g) + 29u) & 65535u) / 65536.0);
}
)";

const std::string LOOK_CONSTANTS = "\nconst int LOOK_ROWS = " + std::to_string(PLANT_LOOK_ROWS) + ", MOST_LOOKS = " + std::to_string(MOST_PLANT_LOOKS) + ";\n";

const std::string RENDER_VS = glsl::HEADER + LOOK_CONSTANTS + R"(
struct Clump { vec4 posRot; vec4 params; };
layout(std430, binding = 0) readonly buffer In { Clump clumps[]; };
uniform int u_base;      // first clump of this LOD
uniform int u_segments;  // 5 near, 2 far
uniform vec4 u_looks[LOOK_ROWS * MOST_LOOKS];
out vec3 v_world;
out vec3 v_normal;
out float v_t;
out float v_seed;
out float v_bloom;
flat out int v_plant;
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
  int plant = int(floor(c.params.w));
  float own = fract(c.params.w);
  float seed = c.params.z * 91.7 + float(blade) * 13.1 + own * 113.0;
  float ang = c.posRot.w + float(blade) * 2.1 + h1(seed) * 0.8;
  vec2 dir = vec2(cos(ang), sin(ang));
  vec2 offs = vec2(h1(seed + 1.0) - 0.5, h1(seed + 2.0) - 0.5) * 0.22;
  float height = c.params.x * (0.55 + 0.7 * h1(seed + 3.0));
  bool flowering = blade == 0 && h1(own * 71.0 + 5.0) < u_looks[plant * LOOK_ROWS + 4].w;
  bool head = flowering && seg == u_segments - 1;
  float width = 0.011 * c.params.y * (1.0 - t * 0.9);
  if (flowering) height = c.params.x * 1.25;
  if (head) width = 0.013 + 0.004 * c.params.y;
  v_bloom = flowering && seg >= u_segments - 1 ? 1.0 : 0.0;
  v_plant = plant;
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

const std::string RENDER_FS = glsl::HEADER + glsl::LIGHTING + LOOK_CONSTANTS + R"(
in vec3 v_world;
in vec3 v_normal;
in float v_t;
in float v_seed;
in float v_bloom;
flat in int v_plant;
uniform vec4 u_looks[LOOK_ROWS * MOST_LOOKS];
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;
void main() {
  vec3 N = normalize(gl_FrontFacing ? v_normal : -v_normal);
  float dry = smoothstep(0.75, 1.0, v_seed);
  vec3 baseC = mix(vec3(0.02, 0.04, 0.01), vec3(0.045, 0.07, 0.015), v_seed);
  vec3 tipC = mix(mix(vec3(0.075, 0.13, 0.025), vec3(0.11, 0.15, 0.03), v_seed), vec3(0.2, 0.17, 0.08), dry);
  vec4 root = u_looks[v_plant * LOOK_ROWS + 1], fresh = u_looks[v_plant * LOOK_ROWS + 2], withered = u_looks[v_plant * LOOK_ROWS + 3];
  if (v_plant > 0) {
    float driest = 1.0 - withered.w;
    baseC = root.rgb * mix(0.8, 1.2, v_seed);
    tipC = mix(fresh.rgb * mix(0.85, 1.2, fract(v_seed * 7.3)), withered.rgb, smoothstep(driest, driest + 0.12, v_seed));
  }
  float bloom = smoothstep(0.45, 0.55, v_bloom);
  float merged = v_plant > 0 ? smoothstep(5.0, 26.0, distance(u_camPos.xyz, v_world)) : 0.0;
  if (v_plant > 0) N = normalize(mix(N, vec3(0.0, 1.0, 0.0), mix(0.6, 0.92, merged)));
  Surface s;
  s.albedo = mix(mix(baseC, tipC, v_t), u_looks[v_plant * LOOK_ROWS + 4].rgb, bloom);
  s.rough = 0.55;
  s.metal = 0.0;
  s.ao = mix(mix(0.35, 0.85, merged), 1.0, v_t);
  s.N = N;
  s.emissive = s.albedo * (root.w * (v_t * v_t + 2.0 * bloom));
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
    window_ = Buffer(size_t(WINDOW * WINDOW) * sizeof(PlantSpot));
    compute_ = std::make_unique<Shader>(ComputeSource{glsl::HEADER + Heightfield::glsl() + GEN_COMMON + WILD_GROUND + GEN_MAIN}, "grass-generate");
    groundCompute_ = std::make_unique<Shader>(ComputeSource{glsl::HEADER + LOOK_CONSTANTS + GEN_COMMON + AUTHORED_GROUND + GEN_MAIN}, "grass-ground");
    looks_.resize(size_t(MOST_PLANT_LOOKS));
    render_ = std::make_unique<Shader>(RENDER_VS, RENDER_FS, "grass");
    gl::CreateVertexArrays(1, &vao_);
}

GrassSystem::~GrassSystem() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void GrassSystem::setGround(PlantSampler sampler, std::vector<PlantLook> looks) {
    sampler_ = std::move(sampler);
    looks_ = std::move(looks);
    looks_.resize(size_t(MOST_PLANT_LOOKS));
    const size_t count = size_t(WINDOW * WINDOW);
    spots_.assign(count, {});
    spotX_.assign(count, std::numeric_limits<int32_t>::max());
    spotZ_ = spotX_;
    waiting_.assign(count, 0);
    windowX_ = windowZ_ = std::numeric_limits<int>::max();
    open_ = 0;
}

void GrassSystem::followGround(Vec3 eye) {
    if (!sampler_) return;
    const int firstX = int(std::floor(eye.x / WINDOW_CELL)) - WINDOW / 2, firstZ = int(std::floor(eye.z / WINDOW_CELL)) - WINDOW / 2;
    if (firstX == windowX_ && firstZ == windowZ_ && open_ == 0) return;
    windowX_ = firstX, windowZ_ = firstZ;
    const auto slotOf = [](int at) { return ((at % WINDOW) + WINDOW) % WINDOW; };
    open_ = 0;
    for (int z = firstZ; z < firstZ + WINDOW; ++z)
        for (int x = firstX; x < firstX + WINDOW; ++x) {
            const size_t slot = size_t(slotOf(z)) * size_t(WINDOW) + size_t(slotOf(x));
            if (spotX_[slot] != x || spotZ_[slot] != z) {
                spotX_[slot] = x, spotZ_[slot] = z;
                spots_[slot] = {};
                waiting_[slot] = 1;
            }
            open_ += waiting_[slot];
        }
    int budget = open_ > WINDOW * WINDOW / 3 ? open_ : REFRESHED_PER_FRAME;
    for (size_t slot = 0; slot < waiting_.size() && open_ > 0 && budget > 0; ++slot) {
        if (!waiting_[slot]) continue;
        spots_[slot] = sampler_(float(spotX_[slot]) * WINDOW_CELL, float(spotZ_[slot]) * WINDOW_CELL);
        waiting_[slot] = 0;
        --budget, --open_;
    }
    window_.update(0, spots_.size() * sizeof(PlantSpot), spots_.data());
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
    Shader& grow = onAuthoredGround() ? *groundCompute_ : *compute_;
    grow.use();
    if (onAuthoredGround()) {
        window_.bindBase(gl::SHADER_STORAGE_BUFFER, 2);
        grow.setInt("u_window", WINDOW).setFloat("u_windowCell", WINDOW_CELL).setVec4Array("u_looks", &looks_[0].density, PLANT_LOOK_ROWS * MOST_PLANT_LOOKS);
    }
    grow.setVec2("u_origin", cam.eye.x - radius, cam.eye.z - radius)
        .setFloat("u_cell", cell)
        .setInt("u_n", n)
        .setFloat("u_radius", radius)
        .setVec4Array("u_planes", planes, 6)
        .setFloat("u_nearRadius", nearRadius)
        .setInt("u_nearCap", int(NEAR_CAPACITY))
        .setInt("u_cap", int(FAR_CAPACITY));
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    grow.dispatch(unsigned((n + 7) / 8), unsigned((n + 7) / 8));
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT | gl::COMMAND_BARRIER_BIT);
}

void GrassSystem::draw() {
    render_->use().setVec4Array("u_looks", &looks_[0].density, PLANT_LOOK_ROWS * MOST_PLANT_LOOKS);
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
