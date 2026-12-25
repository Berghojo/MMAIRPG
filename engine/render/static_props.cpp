#include "engine/render/static_props.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "engine/render/gpu_cull.hpp"

namespace mm {
namespace {

// Bindings 0-3 are transient compute bindings (instances, visible list, commands, type table).
const std::string CULL_CS = std::string("#version 450 core\n") + glsl::CULL_VIEWS + R"(
layout(local_size_x = 64) in;
struct Inst { vec4 r0; vec4 r1; vec4 r2; vec4 params; };
struct Cmd { uint count; uint instanceCount; uint firstIndex; int baseVertex; uint baseInstance; };
layout(std430, binding = 0) readonly buffer InBuf { Inst inst[]; };
layout(std430, binding = 1) writeonly buffer VisBuf { uint vis[]; };
layout(std430, binding = 2) buffer CmdBuf { Cmd cmds[]; };
layout(std430, binding = 3) readonly buffer TypeBuf { vec4 typeInfo[]; };  // sphere; lod1, lod2, maxDist, shadow
uniform int u_typeCount;
uniform int u_total;
uniform float u_lodScale;
void main() {
  uint i = gl_GlobalInvocationID.x;
  if (i >= uint(u_total)) return;
  Inst it = inst[i];
  int type = int(it.params.x + 0.5);
  vec4 sph = typeInfo[type * 2];
  vec4 ti = typeInfo[type * 2 + 1];
  vec3 cx = vec3(it.r0.x, it.r1.x, it.r2.x), cy = vec3(it.r0.y, it.r1.y, it.r2.y), cz = vec3(it.r0.z, it.r1.z, it.r2.z);
  vec3 c = cx * sph.x + cy * sph.y + cz * sph.z + vec3(it.r0.w, it.r1.w, it.r2.w);
  float r = sph.w * max(length(cx), max(length(cy), length(cz)));
  float d = max(distance(c, u_cam) - r, 0.0);
  if (d > ti.z) return;
  uint lod = d < ti.x * u_lodScale ? 0u : (d < ti.y * u_lodScale ? 1u : 2u);
  for (int v = 0; v < u_viewCount; v++) {
    if (v > 0 && ti.w == 0.0) break;
    if (!viewActive(v) || d > u_viewMax[v] || !cullSphere(v, c, r)) continue;
    uint cmd = (uint(v) * 3u + lod) * uint(u_typeCount) + uint(type);
    if (cmds[cmd].count == 0u) continue;
    uint slot = atomicAdd(cmds[cmd].instanceCount, 1u);
    vis[cmds[cmd].baseInstance + slot] = i;
  }
}
)";

}  // namespace

StaticProps::StaticProps(const MeshPool& pool, std::vector<StaticPropType> types, const std::vector<StaticInstance>& instances)
    : types_(std::move(types)), count_(instances.size()) {
    gl::GLint units = 0;
    constexpr gl::GLenum MAX_TEXTURE_IMAGE_UNITS = 0x8872;
    gl::GetIntegerv(MAX_TEXTURE_IMAGE_UNITS, &units);
    std::printf("Stadt: %zu Instanzen, %zu Typen (GL_MAX_TEXTURE_IMAGE_UNITS = %d, benoetigt 19)\n", count_, types_.size(), units);
    if (units < 19) std::fprintf(stderr, "Warnung: zu wenige Textureinheiten fuer die Stadtmaterialien (16-18)\n");

    const size_t T = types_.size(), N = std::max<size_t>(count_, 1);
    std::vector<uint32_t> offset(T + 1, 0);
    for (const StaticInstance& s : instances) offset[size_t(s.params[0]) + 1]++;
    for (size_t t = 0; t < T; ++t) offset[t + 1] += offset[t];

    instances_ = Buffer(N * sizeof(StaticInstance), instances.empty() ? nullptr : instances.data(), 0);
    visible_ = Buffer(size_t(MAX_VIEWS) * LODS * N * sizeof(uint32_t), nullptr, 0);

    std::vector<DrawElementsCmd> cmds;
    for (int v = 0; v < MAX_VIEWS; ++v)
        for (int l = 0; l < LODS; ++l)
            for (size_t t = 0; t < T; ++t) {
                const MeshHandle& m = types_[t].lod[l];
                cmds.push_back({m.indexCount, 0, m.firstIndex, m.baseVertex, uint32_t((size_t(v) * LODS + size_t(l)) * N + offset[t])});
            }
    std::vector<float> info;
    for (const StaticPropType& t : types_) {
        const MeshHandle& m = t.lod[0];
        info.insert(info.end(), {m.center.x, m.center.y, m.center.z, m.radius});
        info.insert(info.end(), {t.lodDistance[0], t.lodDistance[1], t.maxDistance, t.castsShadow ? 1.0f : 0.0f});
    }
    commandTemplate_ = Buffer(cmds.size() * sizeof(DrawElementsCmd), cmds.data(), 0);
    commands_ = Buffer(cmds.size() * sizeof(DrawElementsCmd), cmds.data(), 0);
    typeInfo_ = Buffer(info.size() * 4, info.data(), 0);
    cull_ = std::make_unique<Shader>(ComputeSource{CULL_CS}, "city-cull");

    gl::CreateVertexArrays(1, &vao_);
    gl::VertexArrayVertexBuffer(vao_, 0, pool.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, pool.ibo());
    setupMeshVertexFormat(vao_);
    gl::VertexArrayVertexBuffer(vao_, 1, visible_.id(), 0, sizeof(uint32_t));
    gl::VertexArrayBindingDivisor(vao_, 1, 1);
    gl::EnableVertexArrayAttrib(vao_, 5);
    gl::VertexArrayAttribIFormat(vao_, 5, 1, gl::UNSIGNED_INT, 0);
    gl::VertexArrayAttribBinding(vao_, 5, 1);
}

StaticProps::~StaticProps() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void StaticProps::cull(const CullViews& views, Vec3 cam) {
    if (count_ == 0 || views.activeMask == 0) return;
    const size_t viewBytes = types_.size() * size_t(LODS) * sizeof(DrawElementsCmd);
    for (int v = 0; v < views.count && v < MAX_VIEWS; ++v) {
        if (((views.activeMask >> v) & 1u) == 0u) continue;
        const size_t off = size_t(v) * viewBytes;
        commands_.copyFrom(commandTemplate_, off, off, viewBytes);
    }
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, 0);
    visible_.bindBase(gl::SHADER_STORAGE_BUFFER, 1);
    commands_.bindBase(gl::SHADER_STORAGE_BUFFER, 2);
    typeInfo_.bindBase(gl::SHADER_STORAGE_BUFFER, 3);
    setCullViews(*cull_, views, cam);
    cull_->setInt("u_typeCount", int(types_.size())).setInt("u_total", int(count_)).setFloat("u_lodScale", lodScale);
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    cull_->dispatch(unsigned((count_ + 63) / 64));
    gl::MemoryBarrier(gl::COMMAND_BARRIER_BIT | gl::VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
}

void StaticProps::draw(int view) {
    if (count_ == 0) return;
    const int n = int(types_.size()) * LODS;
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, INSTANCE_SSBO);
    typeInfo_.bindBase(gl::SHADER_STORAGE_BUFFER, TYPE_SSBO);
    multiDrawIndirect(vao_, commands_.id(), size_t(view * n) * sizeof(DrawElementsCmd), n);
}

void StaticProps::rebindPool(const MeshPool& pool) {
    gl::VertexArrayVertexBuffer(vao_, 0, pool.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, pool.ibo());
}

}  // namespace mm
