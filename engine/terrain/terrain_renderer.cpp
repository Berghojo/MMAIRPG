#include "engine/terrain/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/glsl.hpp"
#include "engine/render/glsl_material.hpp"

namespace mm {
namespace {

constexpr float MIN_H = -140, MAX_H = 440;  // conservative height bounds of the whole world

const std::string VS_COMMON = R"(
layout(location = 0) in vec2 a_grid;
layout(location = 5) in vec4 i_node;  // x, z, size, lod
uniform vec4 u_morph[10];             // start, 1/(end-start)
uniform float u_camAltitude;
const float GRID = 32.0;
vec3 terrainVertex(out vec3 normal) {
  vec2 wxz = i_node.xy + a_grid * i_node.z;
  float d = length(vec2(length(wxz - u_camPos.xz), u_camAltitude));
  int lod = int(i_node.w + 0.5);
  float k = clamp((d - u_morph[lod].x) * u_morph[lod].y, 0.0, 1.0);
  vec2 g = a_grid - fract(a_grid * GRID * 0.5) * 2.0 / GRID * k;
  wxz = i_node.xy + g * i_node.z;
  float h = terrainHeight(wxz);
  float eps = i_node.z / GRID;
  float hx = terrainHeight(wxz + vec2(eps, 0.0));
  float hz = terrainHeight(wxz + vec2(0.0, eps));
  normal = normalize(vec3(h - hx, eps, h - hz));
  return vec3(wxz.x, h, wxz.y);
}
)";

const std::string MAIN_VS = glsl::HEADER + Heightfield::glsl() + VS_COMMON + R"(
out vec3 v_world;
out vec3 v_normal;
void main() {
  vec3 n;
  vec3 p = terrainVertex(n);
  v_world = p;
  v_normal = n;
  gl_Position = u_viewProj * vec4(p, 1.0);
}
)";

const std::string SHADOW_VS = glsl::HEADER + Heightfield::glsl() + VS_COMMON + R"(
uniform mat4 u_lightViewProj;
void main() {
  vec3 n;
  gl_Position = u_lightViewProj * vec4(terrainVertex(n), 1.0);
}
)";

const std::string SHADOW_FS = "#version 450 core\nvoid main() {}\n";

const std::string MAIN_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + glsl::MATERIAL + R"(
layout(binding = 1) uniform sampler2DArray u_albedo;  // grass, forest, rock, sand, snow
layout(binding = 2) uniform sampler2DArray u_normal;  // tangent-space normal.xy
layout(binding = 8) uniform sampler2DArray u_aux;     // ambient occlusion, height
uniform float u_detail;                               // 0: no detail normals (low presets)
uniform vec4 u_tiles[2];                              // metres per texture tile: layers 0-3, 4
uniform vec3 u_pom;                                   // parallax: range in metres (0 = off), steps, depth in metres
in vec3 v_world;
in vec3 v_normal;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;

const float HEX_CELLS = 1.3, HEX_ROT = 1.0;  // ground scans have no direction: rotate freely

void main() {
  vec3 N = normalize(v_normal);
  styleBegin(N, v_world);
  vec2 xz = v_world.xz;
  vec3 toCam = u_camPos.xyz - v_world;
  float dist = length(toCam);
  vec3 V = toCam / max(dist, 1e-4);
  float var = th_noised(xz * 0.021).x;                 // macro variation, breaks repetition
  float var2 = th_noised(xz * 0.0043 + 17.0).x;
  float slope = N.y;
  float h = v_world.y;
  vec2 dxz = dFdx(xz), dyz = dFdy(xz);                 // before any branch: derivatives need uniform control flow

  float wSand = smoothstep(3.2, 1.0, h + var * 1.5);
  float wSnow = smoothstep(150.0, 185.0, h + var * 25.0) * smoothstep(0.62, 0.8, slope);
  float wRock = smoothstep(0.83, 0.68, slope + var * 0.04);
  float wForest = forestDensity(xz) * 0.9;
  // priority blending; planar layers: grass, forest, sand, snow (array layers 0, 1, 3, 4); rock is triplanar
  wForest *= (1.0 - wSand);
  float wGrass = (1.0 - wForest) * (1.0 - wSand);
  float wR = wRock * (1.0 - wSnow);
  vec4 w = vec4(vec3(wGrass, wForest, wSand) * (1.0 - wRock) * (1.0 - wSnow), wSnow);
  const float layerOf[4] = float[](0.0, 1.0, 3.0, 4.0);
  float tileOf[4] = float[](u_tiles[0].x, u_tiles[0].y, u_tiles[0].w, u_tiles[1].x);

  // parallax occlusion on the dominant planar layer near the camera; the shift applies to all planar layers
  int dom = w.x >= max(w.y, max(w.z, w.w)) ? 0 : w.y >= max(w.z, w.w) ? 1 : w.z >= w.w ? 2 : 3;
  vec2 p = xz;
  float pomFade = u_pom.x > 0.0 ? 1.0 - smoothstep(u_pom.x * 0.6, u_pom.x, dist) : 0.0;
  if (pomFade > 0.01 && w[dom] > 0.3 && wR < 0.5) {
    float t = tileOf[dom];
    vec2 uv = xz / t;
    vec2 rayUV = -V.xz / max(dot(V, N), 0.25) * (u_pom.z * pomFade / t);
    int steps = int(mix(4.0, u_pom.y, pomFade) + 0.5);
    p += parallaxHex(u_aux, hexTile(uv, dxz / t, dyz / t, HEX_CELLS, HEX_ROT), rayUV, steps, layerOf[dom]) * t;
  }

  // planar layers: hex tiled, then blended by height
  MatSample L[4];
  vec4 hts = vec4(0.0);
  for (int i = 0; i < 4; i++) {
    L[i] = MatSample(vec3(0.0), 0.0, vec2(0.0), 1.0, 0.0);
    if (w[i] < 0.01) continue;
    float t = tileOf[i];
    HexTile ht = hexTile(p / t, dxz / t, dyz / t, HEX_CELLS, HEX_ROT);
    L[i] = sampleHex(u_albedo, u_normal, u_aux, ht, layerOf[i]);
    hts[i] = L[i].height;
  }
  vec4 k = heightBlend(w, hts, 0.45);
  vec3 albedo = vec3(0.0);
  float rough = 0.0, ao = 0.0;
  vec2 nt = vec2(0.0);
  for (int i = 0; i < 4; i++) {
    albedo += L[i].albedo * k[i];
    rough += L[i].rough * k[i];
    ao += L[i].ao * k[i];
    nt += L[i].n * k[i];
  }
  // detail normal: the dominant layer again at ~1/5 of the tile, fading out before it could shimmer
  float detailFade = u_detail > 0.5 ? 1.0 - smoothstep(3.0, 8.0, dist) : 0.0;
  if (detailFade > 0.01) {
    vec2 q = mat2(0.8, 0.6, -0.6, 0.8) * p * (5.3 / tileOf[dom]);
    vec2 dn = textureGrad(u_normal, vec3(q, layerOf[dom]), mat2(0.8, 0.6, -0.6, 0.8) * dxz * (5.3 / tileOf[dom]),
                          mat2(0.8, 0.6, -0.6, 0.8) * dyz * (5.3 / tileOf[dom])).xy * 2.0 - 1.0;
    nt += (mat2(0.8, -0.6, 0.6, 0.8) * dn) * 0.4 * detailFade;
  }
  float ntz = sqrt(max(1.0 - dot(nt, nt), 0.04));
  vec3 Nfinal = normalize(vec3(nt.x + N.x, ntz * N.y, nt.y + N.z));
  float planarW = 1.0 - wR;

  if (wR > 0.01) {
    // triplanar rock on steep slopes, every projection hex tiled (skipped where its weight vanishes)
    vec3 bw = pow(abs(N), vec3(4.0));
    bw /= (bw.x + bw.y + bw.z);
    float t = u_tiles[0].z;
    vec3 pr = v_world / t, dpx = dFdx(v_world) / t, dpy = dFdy(v_world) / t;
    vec3 ra = vec3(0.0);
    float rr = 0.0, rao = 0.0;
    vec3 nr = vec3(0.0);
    if (bw.x > 0.02) {
      MatSample m = sampleHex(u_albedo, u_normal, u_aux, hexTile(pr.zy, dpx.zy, dpy.zy, HEX_CELLS, 0.15), 2.0);
      ra += m.albedo * bw.x, rr += m.rough * bw.x, rao += m.ao * bw.x, nr += vec3(0.0, m.n.y, m.n.x) * bw.x;
    }
    if (bw.y > 0.02) {
      MatSample m = sampleHex(u_albedo, u_normal, u_aux, hexTile(pr.xz, dpx.xz, dpy.xz, HEX_CELLS, 1.0), 2.0);
      ra += m.albedo * bw.y, rr += m.rough * bw.y, rao += m.ao * bw.y, nr += vec3(m.n.x, 0.0, m.n.y) * bw.y;
    }
    if (bw.z > 0.02) {
      MatSample m = sampleHex(u_albedo, u_normal, u_aux, hexTile(pr.xy, dpx.xy, dpy.xy, HEX_CELLS, 0.15), 2.0);
      ra += m.albedo * bw.z, rr += m.rough * bw.z, rao += m.ao * bw.z, nr += vec3(m.n.x, m.n.y, 0.0) * bw.z;
    }
    float bs = (bw.x > 0.02 ? bw.x : 0.0) + (bw.y > 0.02 ? bw.y : 0.0) + (bw.z > 0.02 ? bw.z : 0.0);
    ra /= bs, rr /= bs, rao /= bs, nr /= bs;
    albedo = albedo * planarW + ra * wR;
    rough = rough * planarW + rr * wR;
    ao = ao * planarW + rao * wR;
    Nfinal = normalize(Nfinal * planarW + normalize(nr + N) * wR);
  }
  albedo *= 0.88 + 0.24 * var;

  Surface s;
  s.albedo = albedo;
  s.rough = specularAA(Nfinal, clamp(rough, 0.05, 1.0));
  s.metal = 0.0;
  // canopy occlusion: under dense forest most of the sky is hidden by the crowns
  s.ao = ao * mix(1.0, 0.45, forestDensity(xz));
  s.N = styleNormal(Nfinal);
  s.emissive = vec3(0.0);
  s.translucency = 0.0;
  vec3 direct, ambient;
  applyWetness(s, v_world, 1.0, true);  // GASLIGHT
  shade(s, v_world, direct, ambient);
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal);  // GASLIGHT
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
  o_gbuf = vec4(s.N, max(s.rough, 0.02));
  o_vel = vec2(0.0);
}
)";

}  // namespace

TerrainRenderer::TerrainRenderer(const Heightfield&, MaterialArrays materials) : materials_(std::move(materials)) {
    for (int i = 0; i < LODS; ++i) ranges_.push_back(28.0f * float(1 << i));

    std::vector<float> grid;
    for (int z = 0; z <= GRID; ++z)
        for (int x = 0; x <= GRID; ++x) grid.insert(grid.end(), {float(x) / GRID, float(z) / GRID});
    std::vector<uint32_t> idx;
    for (int z = 0; z < GRID; ++z)
        for (int x = 0; x < GRID; ++x) {
            const uint32_t a = uint32_t(z * (GRID + 1) + x), b = a + 1, c = a + GRID + 1, d = c + 1;
            // alternate the diagonal for a more isotropic mesh
            if ((x + z) & 1) idx.insert(idx.end(), {a, c, b, b, c, d});
            else idx.insert(idx.end(), {a, c, d, a, d, b});
        }
    indexCount_ = gl::GLsizei(idx.size());
    gridVbo_ = Buffer(grid.size() * 4, grid.data(), 0);
    gridIbo_ = Buffer(idx.size() * 4, idx.data(), 0);
    gl::CreateVertexArrays(1, &vao_);
    gl::VertexArrayVertexBuffer(vao_, 0, gridVbo_.id(), 0, 8);
    gl::VertexArrayElementBuffer(vao_, gridIbo_.id());
    gl::EnableVertexArrayAttrib(vao_, 0);
    gl::VertexArrayAttribFormat(vao_, 0, 2, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(vao_, 0, 0);
    gl::EnableVertexArrayAttrib(vao_, 5);
    gl::VertexArrayAttribFormat(vao_, 5, 4, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(vao_, 5, 1);
    gl::VertexArrayBindingDivisor(vao_, 1, 1);

    main_ = std::make_unique<Shader>(MAIN_VS, MAIN_FS, "terrain");
    shadow_ = std::make_unique<Shader>(SHADOW_VS, SHADOW_FS, "terrain-shadow");
}

TerrainRenderer::~TerrainRenderer() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void TerrainRenderer::selectNode(float x, float z, int lod, const Camera& cam, float alt, bool shadow) {
    const float size = LEAF_SIZE * float(1 << lod);
    // distance from the camera to the node rectangle (xz) combined with the camera altitude
    const float dx = std::max({x - cam.eye.x, 0.0f, cam.eye.x - (x + size)});
    const float dz = std::max({z - cam.eye.z, 0.0f, cam.eye.z - (z + size)});
    const float dist = std::sqrt(dx * dx + dz * dz + alt * alt);
    if (lod > 0 && dist < ranges_[size_t(lod - 1)]) {
        const float h = size / 2;
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i) selectNode(x + h * float(i), z + h * float(j), lod - 1, cam, alt, shadow);
        return;
    }
    if (shadow) {
        if (std::sqrt(dx * dx + dz * dz) < shadowRange) shadowNodes_.push_back({x, z, size, float(lod)});
        return;
    }
    if (!cam.frustum.aabbVisible({x, MIN_H, z}, {x + size, MAX_H, z + size})) return;
    nodes_.push_back({x, z, size, float(lod)});
}

void TerrainRenderer::select(const Camera& cam, float alt) {
    nodes_.clear();
    shadowNodes_.clear();
    const float root = LEAF_SIZE * float(1 << (LODS - 1));
    const float rx = std::floor(cam.eye.x / root) * root, rz = std::floor(cam.eye.z / root) * root;
    for (int shadow = 0; shadow < 2; ++shadow)
        for (int j = -1; j <= 1; ++j)
            for (int i = -1; i <= 1; ++i) selectNode(rx + root * float(i), rz + root * float(j), LODS - 1, cam, alt, shadow == 1);
}

void TerrainRenderer::draw(RingBuffer& ring, const std::vector<Node>& nodes, Shader& s, float alt) {
    if (nodes.empty()) return;
    const size_t off = ring.push(nodes.data(), nodes.size() * sizeof(Node));
    gl::VertexArrayVertexBuffer(vao_, 1, ring.id(), gl::GLintptr(off), sizeof(Node));
    float morph[LODS * 4];
    for (int i = 0; i < LODS; ++i) {
        const float end = ranges_[size_t(i)], start = end * 0.66f;
        morph[i * 4] = start;
        morph[i * 4 + 1] = 1.0f / (end - start);
        morph[i * 4 + 2] = morph[i * 4 + 3] = 0;
    }
    s.setVec4Array("u_morph", morph, LODS).setFloat("u_camAltitude", alt);
    gl::BindVertexArray(vao_);
    gl::DrawElementsInstancedBaseVertexBaseInstance(gl::TRIANGLES, indexCount_, gl::UNSIGNED_INT, nullptr, gl::GLsizei(nodes.size()), 0, 0);
    gpuStats.drawCalls++;
    gpuStats.triangles += int64_t(indexCount_ / 3) * int64_t(nodes.size());
}

void TerrainRenderer::drawMain(RingBuffer& ring, float alt) {
    // procedural bakes were drawn for these tile sizes; scans bring their real size (scan_terrain_tiles.txt)
    constexpr float defaults[5] = {3.7f, 3.7f, 6.0f, 3.7f, 11.3f};
    float tiles[8] = {};
    for (int i = 0; i < 5; ++i) tiles[i] = materials_.tileMetres[i] > 0.0f ? materials_.tileMetres[i] : defaults[i];
    main_->use()
        .setFloat("u_detail", detail ? 1.0f : 0.0f)
        .setVec4Array("u_tiles", tiles, 2)
        .setVec3("u_pom", parallaxRange, float(parallaxSteps), parallaxDepth);
    materials_.albedo.bind(1);
    materials_.normal.bind(2);
    materials_.aux.bind(8);
    draw(ring, nodes_, *main_, alt);
}

void TerrainRenderer::drawShadow(RingBuffer& ring, const Frustum& cascade, const Mat4& lightViewProj, float alt) {
    scratch_.clear();
    for (const Node& n : shadowNodes_)
        if (cascade.aabbVisible({n.x, MIN_H, n.z}, {n.x + n.size, MAX_H, n.z + n.size})) scratch_.push_back(n);
    shadow_->use().setMat4("u_lightViewProj", lightViewProj.data());
    draw(ring, scratch_, *shadow_, alt);
}

}  // namespace mm
