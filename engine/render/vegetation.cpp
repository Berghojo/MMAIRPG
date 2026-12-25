#include "engine/render/vegetation.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "engine/render/gpu_cull.hpp"

namespace mm {
namespace {

const std::string CULL_CS = std::string("#version 450 core\n") + glsl::CULL_VIEWS + R"(
layout(local_size_x = 64) in;
struct Inst { vec4 posScale; vec4 rotTypeSeed; };
struct Cmd { uint count; uint instanceCount; uint firstIndex; int baseVertex; uint baseInstance; };
layout(std430, binding = 0) readonly buffer InBuf { Inst inst[]; };
layout(std430, binding = 1) writeonly buffer OutBuf { Inst outInst[]; };
layout(std430, binding = 2) buffer CmdBuf { Cmd cmds[]; };
layout(std430, binding = 3) readonly buffer TypeBuf { vec4 typeInfo[]; };  // centerY, radius, lodDist, maxDist
uniform int u_typeCount;
uniform int u_total;
uniform int u_cap;
uniform float u_lodScale;    // quality: switch to LOD1 earlier
uniform float u_distScale;   // quality: shorter view distance
uniform int u_shadowLod1;    // quality: shadow views always use LOD1
void main() {
  uint i = gl_GlobalInvocationID.x;
  if (i >= uint(u_total)) return;
  Inst it = inst[i];
  int type = int(it.rotTypeSeed.y);
  if (type < 0) return;
  vec4 ti = typeInfo[type];
  float s = it.posScale.w;
  vec3 c = it.posScale.xyz + vec3(0.0, ti.x * s, 0.0);
  float r = ti.y * s;
  float dist = distance(c, u_cam);
  if (dist - r > ti.w * u_distScale) return;
  uint camLod = dist < ti.z * u_lodScale ? 0u : 1u;
  for (int v = 0; v < u_viewCount; v++) {
    if (!viewActive(v) || dist - r > u_viewMax[v] || !cullSphere(v, c, r)) continue;
    uint lod = (v > 0 && u_shadowLod1 != 0) ? 1u : camLod;
    uint cmd = uint(v * u_typeCount * 2 + type * 2) + lod;
    uint slot = atomicAdd(cmds[cmd].instanceCount, 1u);
    if (slot < uint(u_cap)) outInst[cmds[cmd].baseInstance + slot] = it;
    else atomicAdd(cmds[cmd].instanceCount, 0xFFFFFFFFu);
  }
}
)";

int64_t cellKey(int cx, int cz) { return (int64_t(cx) << 32) | int64_t(uint32_t(cz)); }

}  // namespace

VegetationSystem::VegetationSystem(JobSystem& jobs, const Heightfield& hf, const MeshPool& pool, std::vector<VegetationType> types,
                                   std::vector<PlacementRule> rules)
    : jobs_(jobs), hf_(hf), pool_(pool), types_(std::move(types)), rules_(std::move(rules)),
      emptySlot_(SLOTS_PER_CELL, VegInstance{0, 0, 0, 0, 0, -1, 0, 0}),
      slotScratch_(SLOTS_PER_CELL, VegInstance{0, 0, 0, 0, 0, -1, 0, 0}) {
    const int side = CELL_RADIUS * 2 + 2;
    const int maxCells = side * side;
    totalSlots_ = maxCells * SLOTS_PER_CELL;
    for (int i = maxCells - 1; i >= 0; --i) freeSlots_.push_back(i);

    std::vector<VegInstance> empty(size_t(totalSlots_), VegInstance{0, 0, 0, 0, 0, -1, 0, 0});
    instances_ = Buffer(empty.size() * sizeof(VegInstance), empty.data(), gl::DYNAMIC_STORAGE_BIT);
    const int typeCount = int(types_.size());
    const int cmdCount = MAX_VIEWS * typeCount * 2;
    visible_ = Buffer(size_t(cmdCount) * CAPACITY * sizeof(VegInstance), nullptr, 0);

    std::vector<DrawElementsCmd> cmds;
    std::vector<float> info;
    for (int v = 0; v < MAX_VIEWS; ++v)
        for (int t = 0; t < typeCount; ++t)
            for (int l = 0; l < 2; ++l) {
                const MeshHandle& m = l == 0 ? types_[size_t(t)].lod0 : types_[size_t(t)].lod1;
                cmds.push_back({m.indexCount, 0, m.firstIndex, m.baseVertex, uint32_t(cmds.size()) * CAPACITY});
            }
    for (const VegetationType& t : types_) info.insert(info.end(), {t.lod0.center.y, t.lod0.radius, t.lodDistance, t.maxDistance});
    commandTemplate_ = Buffer(cmds.size() * sizeof(DrawElementsCmd), cmds.data(), 0);
    commands_ = Buffer(cmds.size() * sizeof(DrawElementsCmd), cmds.data(), 0);
    typeInfo_ = Buffer(info.size() * 4, info.data(), 0);

    cull_ = std::make_unique<Shader>(ComputeSource{CULL_CS}, "vegetation-cull");

    gl::CreateVertexArrays(1, &vao_);
    gl::VertexArrayVertexBuffer(vao_, 0, pool_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, pool_.ibo());
    setupMeshVertexFormat(vao_);
    gl::VertexArrayVertexBuffer(vao_, 1, visible_.id(), 0, sizeof(VegInstance));
    gl::VertexArrayBindingDivisor(vao_, 1, 1);
    for (gl::GLuint a : {5u, 6u}) {
        gl::EnableVertexArrayAttrib(vao_, a);
        gl::VertexArrayAttribFormat(vao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(vao_, a, 1);
    }
}

VegetationSystem::~VegetationSystem() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

void VegetationSystem::generate(Cell& c) const {
    c.instances.clear();
    const float ox = float(c.cx) * CELL, oz = float(c.cz) * CELL;
    for (size_t r = 0; r < rules_.size(); ++r) {
        const PlacementRule& rule = rules_[r];
        const int n = int(CELL / rule.spacing);
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const int gx = c.cx * n + i, gz = c.cz * n + j;
                const uint32_t h = hash2(hf_.seed * 31u + uint32_t(r) * 7919u, gx, gz);
                const float x = ox + (float(i) + 0.15f + 0.7f * float(h & 1023) / 1023.f) * rule.spacing;
                const float z = oz + (float(j) + 0.15f + 0.7f * float((h >> 10) & 1023) / 1023.f) * rule.spacing;
                const float y = hf_.height(x, z);
                const Vec3 nrm = hf_.normal(x, z, 0.8f, 6);
                const float p = rule.density(x, z, y, nrm, h);
                if (float(hashU32(h) & 0xffff) / 65535.f >= p) continue;
                if (int(c.instances.size()) >= SLOTS_PER_CELL) return;
                const float s = rule.minScale + (rule.maxScale - rule.minScale) * float((h >> 20) & 1023) / 1023.f;
                c.instances.push_back({x, y - 0.05f * s, z, s, float(hashU32(h ^ 0x55u) % 6283u) / 1000.f, float(rule.type),
                                       float(hashU32(h ^ 0x99u) % 1000u) / 1000.f, 0});
            }
    }
}

void VegetationSystem::update(Vec3 cam, int budget) {
    const int ccx = int(std::floor(cam.x / CELL)), ccz = int(std::floor(cam.z / CELL));
    for (auto it = cells_.begin(); it != cells_.end();) {
        Cell& c = *it->second;
        if (std::abs(c.cx - ccx) > CELL_RADIUS || std::abs(c.cz - ccz) > CELL_RADIUS) {
            instances_.update(size_t(c.slot) * SLOTS_PER_CELL * sizeof(VegInstance), emptySlot_.size() * sizeof(VegInstance), emptySlot_.data());
            freeSlots_.push_back(c.slot);
            liveInstances_ -= c.instances.size();
            it = cells_.erase(it);
        } else {
            ++it;
        }
    }
    std::vector<std::pair<int, std::pair<int, int>>> missing;
    for (int dz = -CELL_RADIUS; dz <= CELL_RADIUS; ++dz)
        for (int dx = -CELL_RADIUS; dx <= CELL_RADIUS; ++dx)
            if (!cells_.count(cellKey(ccx + dx, ccz + dz))) missing.push_back({dx * dx + dz * dz, {ccx + dx, ccz + dz}});
    if (missing.empty()) return;
    std::sort(missing.begin(), missing.end());
    if (budget > 0 && int(missing.size()) > budget) missing.resize(size_t(budget));

    std::vector<std::unique_ptr<Cell>> fresh;
    for (const auto& m : missing) {
        if (freeSlots_.empty()) break;
        auto c = std::make_unique<Cell>();
        c->cx = m.second.first;
        c->cz = m.second.second;
        c->slot = freeSlots_.back();
        freeSlots_.pop_back();
        fresh.push_back(std::move(c));
    }
    jobs_.parallelFor(int(fresh.size()), 1, [&](int b, int e) {
        for (int i = b; i < e; ++i) generate(*fresh[size_t(i)]);
    });
    for (auto& c : fresh) {
        std::copy(emptySlot_.begin(), emptySlot_.end(), slotScratch_.begin());
        std::copy(c->instances.begin(), c->instances.end(), slotScratch_.begin());
        instances_.update(size_t(c->slot) * SLOTS_PER_CELL * sizeof(VegInstance), slotScratch_.size() * sizeof(VegInstance), slotScratch_.data());
        liveInstances_ += c->instances.size();
        cells_[cellKey(c->cx, c->cz)] = std::move(c);
    }
}

void VegetationSystem::cull(const CullViews& views, Vec3 cam) {
    if (views.activeMask == 0) return;
    const size_t viewBytes = types_.size() * 2u * sizeof(DrawElementsCmd);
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
    cull_->setFloat("u_lodScale", lodScale).setFloat("u_distScale", distanceScale).setInt("u_shadowLod1", shadowLod1 ? 1 : 0);
    cull_->setInt("u_typeCount", int(types_.size())).setInt("u_total", totalSlots_).setInt("u_cap", int(CAPACITY));
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    cull_->dispatch(unsigned((totalSlots_ + 63) / 64));
    gl::MemoryBarrier(gl::COMMAND_BARRIER_BIT | gl::VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
}

void VegetationSystem::draw(int view) {
    const int n = int(types_.size()) * 2;
    multiDrawIndirect(vao_, commands_.id(), size_t(view * n) * sizeof(DrawElementsCmd), n);
}

void VegetationSystem::colliders(float x, float z, float radius, std::vector<Collider>& out) const {
    const int c0x = int(std::floor((x - radius) / CELL)), c1x = int(std::floor((x + radius) / CELL));
    const int c0z = int(std::floor((z - radius) / CELL)), c1z = int(std::floor((z + radius) / CELL));
    for (int cz = c0z; cz <= c1z; ++cz)
        for (int cx = c0x; cx <= c1x; ++cx) {
            auto it = cells_.find(cellKey(cx, cz));
            if (it == cells_.end()) continue;
            for (const VegInstance& v : it->second->instances) {
                const float r = types_[size_t(v.type)].collisionRadius * v.scale;
                if (r <= 0) continue;
                if (std::abs(v.x - x) < radius + r && std::abs(v.z - z) < radius + r) out.push_back({v.x, v.z, r});
            }
        }
}

void VegetationSystem::rebindPool() {
    gl::VertexArrayVertexBuffer(vao_, 0, pool_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, pool_.ibo());
}

}  // namespace mm
