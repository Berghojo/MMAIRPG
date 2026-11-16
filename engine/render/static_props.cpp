#include "engine/render/static_props.hpp"

#include <algorithm>
#include <cstdio>

namespace mm {
namespace {

struct DrawCmd {
    uint32_t count, instanceCount, firstIndex;
    int32_t baseVertex;
    uint32_t baseInstance;
};

// Bindings 0-3 are transient compute bindings (instances, visible list, commands, type table).
const char* CULL_CS = R"(#version 450 core
layout(local_size_x = 64) in;
struct Inst { vec4 r0; vec4 r1; vec4 r2; vec4 params; };
struct Cmd { uint count; uint instanceCount; uint firstIndex; int baseVertex; uint baseInstance; };
layout(std430, binding = 0) readonly buffer InBuf { Inst inst[]; };
layout(std430, binding = 1) writeonly buffer VisBuf { uint vis[]; };
layout(std430, binding = 2) buffer CmdBuf { Cmd cmds[]; };
layout(std430, binding = 3) readonly buffer TypeBuf { vec4 typeInfo[]; };  // sphere; lod1, lod2, maxDist, shadow
uniform vec4 u_planes[30];
uniform int u_planeCount[5];
uniform float u_viewMax[5];
uniform int u_viewCount;
uniform int u_typeCount;
uniform int u_total;
uniform vec3 u_cam;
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
    if (d > u_viewMax[v]) continue;
    bool visible = true;
    for (int p = 0; p < u_planeCount[v]; p++) {
      vec4 pl = u_planes[v * 6 + p];
      if (dot(pl.xyz, c) + pl.w < -r) { visible = false; break; }
    }
    if (!visible) continue;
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
    constexpr gl::GLenum MAX_TEXTURE_IMAGE_UNITS = 0x8872;  // fragment shader units (not in gl.hpp)
    gl::GetIntegerv(MAX_TEXTURE_IMAGE_UNITS, &units);
    std::printf("Stadt: %zu Instanzen, %zu Typen (GL_MAX_TEXTURE_IMAGE_UNITS = %d, benoetigt 19)\n", count_, types_.size(), units);
    if (units < 19) std::fprintf(stderr, "Warnung: zu wenige Textureinheiten fuer die Stadtmaterialien (16-18)\n");

    const size_t T = types_.size(), N = std::max<size_t>(count_, 1);
    // first instance of every type (instances are sorted by type)
    std::vector<uint32_t> offset(T + 1, 0);
    for (const StaticInstance& s : instances) offset[size_t(s.params[0]) + 1]++;
    for (size_t t = 0; t < T; ++t) offset[t + 1] += offset[t];

    instances_ = Buffer(N * sizeof(StaticInstance), instances.empty() ? nullptr : instances.data(), 0);
    visible_ = Buffer(size_t(MAX_VIEWS) * LODS * N * sizeof(uint32_t), nullptr, 0);

    std::vector<DrawCmd> cmds;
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
    commandTemplate_ = Buffer(cmds.size() * sizeof(DrawCmd), cmds.data(), 0);
    commands_ = Buffer(cmds.size() * sizeof(DrawCmd), cmds.data(), 0);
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

void StaticProps::cull(const Frustum* views, const float* viewMax, int viewCount, Vec3 cam) {
    if (count_ == 0) return;
    commands_.copyFrom(commandTemplate_, 0, 0, commands_.size());
    float planes[MAX_VIEWS * 6 * 4] = {};
    int counts[MAX_VIEWS] = {};
    float maxd[MAX_VIEWS] = {};
    for (int v = 0; v < viewCount; ++v) {
        counts[v] = views[v].count;
        maxd[v] = viewMax[v];
        for (int p = 0; p < views[v].count; ++p) {
            const Vec4& pl = views[v].planes[size_t(p)];
            float* d = &planes[(v * 6 + p) * 4];
            d[0] = pl.x, d[1] = pl.y, d[2] = pl.z, d[3] = pl.w;
        }
    }
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, 0);
    visible_.bindBase(gl::SHADER_STORAGE_BUFFER, 1);
    commands_.bindBase(gl::SHADER_STORAGE_BUFFER, 2);
    typeInfo_.bindBase(gl::SHADER_STORAGE_BUFFER, 3);
    cull_->use().setVec4Array("u_planes", planes, MAX_VIEWS * 6);
    gl::GLint loc = gl::GetUniformLocation(cull_->program(), "u_planeCount");
    for (int v = 0; v < MAX_VIEWS; ++v) gl::Uniform1i(loc + v, counts[v]);
    loc = gl::GetUniformLocation(cull_->program(), "u_viewMax");
    for (int v = 0; v < MAX_VIEWS; ++v) gl::Uniform1f(loc + v, maxd[v]);
    cull_->setInt("u_viewCount", viewCount).setInt("u_typeCount", int(types_.size())).setVec3("u_cam", cam.x, cam.y, cam.z);
    cull_->setInt("u_total", int(count_)).setFloat("u_lodScale", lodScale);
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    cull_->dispatch(unsigned((count_ + 63) / 64));
    gl::MemoryBarrier(gl::COMMAND_BARRIER_BIT | gl::VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
}

void StaticProps::draw(int view) {
    if (count_ == 0) return;
    const int n = int(types_.size()) * LODS;
    instances_.bindBase(gl::SHADER_STORAGE_BUFFER, INSTANCE_SSBO);
    typeInfo_.bindBase(gl::SHADER_STORAGE_BUFFER, TYPE_SSBO);
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, commands_.id());
    gl::MultiDrawElementsIndirect(gl::TRIANGLES, gl::UNSIGNED_INT, reinterpret_cast<const void*>(size_t(view * n) * sizeof(DrawCmd)), n,
                                  sizeof(DrawCmd));
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, 0);
    gpuStats.drawCalls++;
}

}  // namespace mm
