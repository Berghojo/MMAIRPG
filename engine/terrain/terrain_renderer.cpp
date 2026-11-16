#include "engine/terrain/terrain_renderer.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/glsl.hpp"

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

const std::string MAIN_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + R"(
layout(binding = 1) uniform sampler2DArray u_albedo;  // grass, forest, rock, sand, snow
layout(binding = 2) uniform sampler2DArray u_normal;  // tangent-space normal.xy
layout(binding = 8) uniform sampler2DArray u_aux;     // ambient occlusion, height
uniform float u_detail;                               // 0: one texture scale only (low presets)
in vec3 v_world;
in vec3 v_normal;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;

// whiteout-blended normal for a projection onto the plane orthogonal to `axis`
vec3 sampleN(vec2 uv, float layer) {
  vec2 t = texture(u_normal, vec3(uv, layer)).xy * 2.0 - 1.0;
  return vec3(t, sqrt(max(1.0 - dot(t, t), 0.0)));
}

void main() {
  vec3 N = normalize(v_normal);
  vec2 xz = v_world.xz;
  float var = th_noised(xz * 0.021).x;                 // macro variation, breaks repetition
  float var2 = th_noised(xz * 0.0043 + 17.0).x;
  float slope = N.y;
  float h = v_world.y;

  float wSand = smoothstep(3.2, 1.0, h + var * 1.5);
  float wSnow = smoothstep(150.0, 185.0, h + var * 25.0) * smoothstep(0.62, 0.8, slope);
  float wRock = smoothstep(0.83, 0.68, slope + var * 0.04);
  float wForest = forestDensity(xz) * 0.9;
  float wGrass = 1.0;
  // priority blending
  wForest *= (1.0 - wSand);
  wGrass = (1.0 - wForest) * (1.0 - wSand);
  vec4 w = vec4(wGrass, wForest, 0.0, wSand) * (1.0 - wRock) * (1.0 - wSnow);
  float wR = wRock * (1.0 - wSnow);
  float wS = wSnow;

  // two scales, rotated against each other, hide tiling
  vec2 uvA = xz / 3.7;
  vec2 uvB = vec2(xz.x * 0.8 - xz.y * 0.6, xz.x * 0.6 + xz.y * 0.8) / 11.3;
  float mixAB = u_detail > 0.5 ? 0.5 + 0.3 * var2 : 0.0;

  vec3 albedo = vec3(0.0);
  float rough = 0.0, ao = 0.0, hsum = 0.0;
  vec3 nTan = vec3(0.0);
  float layers[4] = float[](0.0, 1.0, 2.0, 3.0);
  // height-aware blending of the planar layers (sharper, more natural transitions)
  vec4 hw = vec4(0.0), aoL = vec4(1.0);
  for (int i = 0; i < 4; i++) {
    if (w[i] < 0.01) continue;
    vec2 ah = texture(u_aux, vec3(uvA, layers[i])).xy;
    if (mixAB > 0.0) ah = mix(ah, texture(u_aux, vec3(uvB, layers[i])).xy, mixAB);
    aoL[i] = ah.x;
    hw[i] = w[i] * (ah.y + 0.25);
  }
  float hmax = max(max(hw.x, hw.y), max(hw.z, hw.w));
  hw = max(hw - hmax * 0.55, 0.0);
  float hsumw = hw.x + hw.y + hw.z + hw.w + 1e-5;
  for (int i = 0; i < 4; i++) {
    if (hw[i] <= 0.0) continue;
    float k = hw[i] / hsumw;
    vec4 a = texture(u_albedo, vec3(uvA, layers[i]));
    vec2 nm = texture(u_normal, vec3(uvA, layers[i])).xy;
    if (mixAB > 0.0) {
      a = mix(a, texture(u_albedo, vec3(uvB, layers[i])), mixAB);
      nm = mix(nm, texture(u_normal, vec3(uvB, layers[i])).xy, mixAB);
    }
    albedo += a.rgb * k;
    rough += a.a * k;
    ao += aoL[i] * k;
    vec2 t = nm.xy * 2.0 - 1.0;
    nTan += vec3(t, sqrt(max(1.0 - dot(t, t), 0.0))) * k;
  }
  vec3 Nplanar = normalize(vec3(nTan.x + N.x, nTan.z * N.y, nTan.y + N.z));

  vec3 Nfinal = Nplanar;
  float planarW = 1.0 - wR - wS;
  if (wR > 0.01) {
    // triplanar rock on steep slopes
    vec3 bw = pow(abs(N), vec3(4.0));
    bw /= (bw.x + bw.y + bw.z);
    vec3 p = v_world / 6.0;
    vec4 ax = texture(u_albedo, vec3(p.zy, 2.0)), ay = texture(u_albedo, vec3(p.xz, 2.0)), az = texture(u_albedo, vec3(p.xy, 2.0));
    vec4 nx = texture(u_normal, vec3(p.zy, 2.0)), ny = texture(u_normal, vec3(p.xz, 2.0)), nz = texture(u_normal, vec3(p.xy, 2.0));
    vec4 ra = ax * bw.x + ay * bw.y + az * bw.z;
    vec3 tx = vec3(nx.xy * 2.0 - 1.0, 1.0), ty = vec3(ny.xy * 2.0 - 1.0, 1.0), tz = vec3(nz.xy * 2.0 - 1.0, 1.0);
    vec3 nr = normalize(vec3(0.0, tx.y, tx.x) * bw.x + vec3(ty.x, 0.0, ty.y) * bw.y + vec3(tz.x, tz.y, 0.0) * bw.z + N);
    float rockAo = texture(u_aux, vec3(p.zy, 2.0)).x * bw.x + texture(u_aux, vec3(p.xz, 2.0)).x * bw.y + texture(u_aux, vec3(p.xy, 2.0)).x * bw.z;
    albedo = albedo * planarW + ra.rgb * wR;
    rough = rough * planarW + ra.a * wR;
    ao = ao * planarW + rockAo * wR;
    Nfinal = normalize(Nfinal * planarW + nr * wR);
  }
  if (wS > 0.01) {
    vec4 s = texture(u_albedo, vec3(uvB, 4.0));
    vec4 sn = texture(u_normal, vec3(uvB, 4.0));
    albedo = albedo * (1.0 - wS) + s.rgb * wS;
    rough = rough * (1.0 - wS) + s.a * wS;
    ao = ao * (1.0 - wS) + texture(u_aux, vec3(uvB, 4.0)).x * wS;
    vec2 t = sn.xy * 2.0 - 1.0;
    Nfinal = normalize(mix(Nfinal, vec3(t.x + N.x, N.y, t.y + N.z), wS));
  }
  albedo *= 0.88 + 0.24 * var;

  Surface s;
  s.albedo = albedo;
  s.rough = clamp(rough, 0.05, 1.0);
  s.metal = 0.0;
  // canopy occlusion: under dense forest most of the sky is hidden by the crowns
  s.ao = ao * mix(1.0, 0.45, forestDensity(xz));
  s.N = Nfinal;
  s.emissive = vec3(0.0);
  s.translucency = 0.0;
  vec3 direct, ambient;
  applyWetness(s, v_world, 1.0, true);  // GASLIGHT
  shade(s, v_world, direct, ambient);
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal);  // GASLIGHT
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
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
    main_->use().setFloat("u_detail", detail ? 1.0f : 0.0f);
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
