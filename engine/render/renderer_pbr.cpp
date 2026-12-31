#include <algorithm>
#include <array>
#include <cmath>

#include "engine/render/draw_order.hpp"
#include "engine/render/renderer.hpp"

namespace mm {
namespace {
constexpr uint32_t ALPHA_MASKED = 1, ALPHA_BLENDED = 2;
constexpr int STATE_SHIFT = 32;
constexpr uint64_t CHARACTER_BIT = 1ull << 62, MASKED_BIT = 1ull << 61, DOUBLE_SIDED_BIT = 1ull << 60;
constexpr uint64_t SHADOW_CUT_BIT = 1ull << 60, SHADOW_MASKED_BIT = 1ull << 61;
constexpr int DYE_COLOURS = 4, EXTRA_MOVED = 16, EXTRA_DRIFTS = 32, EXTRA_INDEX_SHIFT = 8;
constexpr float LARGEST_STEP_METRES = 3.0f, SMALLEST_CASTER_TEXELS = 1.0f, SMALLEST_LAMP_CASTER = 0.06f, CLOTH_MARGIN = 0.25f;
constexpr int OCCLUSION_LEVELS = 7;
constexpr size_t FEWEST_CULLED_INSTANCES = 512;
constexpr gl::GLuint INSTANCE_NUMBER_ATTRIBUTE = 8, INSTANCE_NUMBER_BINDING = 3;
constexpr gl::GLuint EXTRA_SSBO = 11, INSTANCE_SSBO = 12, MATERIAL_SSBO = 13, PROBE_SSBO = 14;

Vec4 row(const Mat4& m, int r) { return {m(r, 0), m(r, 1), m(r, 2), m(r, 3)}; }
Vec4 withAlpha(Vec3 v) { return {v.x, v.y, v.z, 1.0f}; }
Vec3 placeOf(const Mat4& m) { return {m(0, 3), m(1, 3), m(2, 3)}; }
bool sameMesh(const MeshHandle& a, const MeshHandle& b) {
    return a.firstIndex == b.firstIndex && a.baseVertex == b.baseVertex && a.indexCount == b.indexCount;
}

bool shadowBounds(const PbrDrawItem& d, const MeshHandle& m, Vec3& center, float& radius) {
    if (d.boundsRadius > 0.0f) {
        center = d.boundsCenter;
        radius = d.boundsRadius;
        return true;
    }
    if (d.boneBase >= 0 || m.radius <= 0.0f) return false;
    center = d.model.transformPoint(m.center);
    const float* c = d.model.data();
    const float sx = c[0] * c[0] + c[1] * c[1] + c[2] * c[2], sy = c[4] * c[4] + c[5] * c[5] + c[6] * c[6], sz = c[8] * c[8] + c[9] * c[9] + c[10] * c[10];
    radius = m.radius * std::sqrt(std::max({sx, sy, sz}));
    return true;
}

int alignedUp(int v, int step) { return (v + step - 1) / step * step; }
}  // namespace

void Renderer::createPbrBuffers() {
    gl::EnableVertexArrayAttrib(pbrVao_, INSTANCE_NUMBER_ATTRIBUTE);
    gl::VertexArrayAttribIFormat(pbrVao_, INSTANCE_NUMBER_ATTRIBUTE, 1, gl::UNSIGNED_INT, 0);
    gl::VertexArrayAttribBinding(pbrVao_, INSTANCE_NUMBER_ATTRIBUTE, INSTANCE_NUMBER_BINDING);
    gl::VertexArrayBindingDivisor(pbrVao_, INSTANCE_NUMBER_BINDING, 1);
}

void Renderer::createFarthestDepth(int w, int h) {
    const int step = 1 << (OCCLUSION_LEVELS - 1);
    TextureDesc d;
    d.width = alignedUp((w + 1) / 2, step);
    d.height = alignedUp((h + 1) / 2, step);
    d.levels = OCCLUSION_LEVELS;
    d.format = gl::R32F;
    d.minFilter = gl::NEAREST_MIPMAP_NEAREST;
    d.magFilter = gl::NEAREST;
    farthestDepth_ = GpuTexture(d);
    occludersKnown_ = false;
}

void Renderer::buildFarthestDepth() {
    farthestDepth_s_->use();
    depth_.bind(0);
    int w = farthestDepth_.desc().width, h = farthestDepth_.desc().height;
    for (int level = 0; level < OCCLUSION_LEVELS; ++level) {
        if (level == 1) farthestDepth_.bind(0);
        farthestDepth_.bindImage(0, gl::WRITE_ONLY, level);
        farthestDepth_s_->setInt("u_srcMip", std::max(level - 1, 0));
        farthestDepth_s_->dispatch(unsigned(w + 7) / 8, unsigned(h + 7) / 8);
        gl::MemoryBarrier(gl::SHADER_IMAGE_ACCESS_BARRIER_BIT | gl::TEXTURE_FETCH_BARRIER_BIT);
        w = std::max(1, w / 2), h = std::max(1, h / 2);
    }
}

void Renderer::ensureInstanceNumbers(size_t count) {
    if (count * sizeof(uint32_t) <= instanceNumbers_.size()) return;
    std::vector<uint32_t> numbers(count * 2);
    for (size_t i = 0; i < numbers.size(); ++i) numbers[i] = uint32_t(i);
    instanceNumbers_ = Buffer(numbers.size() * sizeof(uint32_t), numbers.data(), 0);
}

/** The model matrix a rigid object had last frame: the nearest place of the same mesh, or none if nothing moved. */
const Mat4* Renderer::previousModel(const PbrDrawItem& d) const {
    if (!taaValid_ || d.boneBase >= 0) return nullptr;
    const auto first = std::lower_bound(prevPbrModels_.begin(), prevPbrModels_.end(), d.mesh.firstIndex, [](const PlacedModel& p, uint32_t mesh) { return p.mesh < mesh; });
    const Mat4* nearest = nullptr;
    float nearestSq = LARGEST_STEP_METRES * LARGEST_STEP_METRES;
    for (auto it = first; it != prevPbrModels_.end() && it->mesh == d.mesh.firstIndex; ++it) {
        const Vec3 step = placeOf(it->model) - placeOf(d.model);
        const float sq = dot(step, step);
        if (sq < nearestSq) nearestSq = sq, nearest = &it->model;
    }
    return nearest && nearest->m != d.model.m ? nearest : nullptr;
}

void Renderer::rememberPbrModels() {
    prevPbrModels_.clear();
    if (!settings.taaOn()) return;
    for (const PbrDrawItem& d : pbrItems)
        if (d.boneBase < 0 && d.mesh.indexCount > 0) prevPbrModels_.push_back({d.mesh.firstIndex, d.model});
    std::sort(prevPbrModels_.begin(), prevPbrModels_.end(), [](const PlacedModel& a, const PlacedModel& b) { return a.mesh < b.mesh; });
}

int32_t Renderer::pushPbrExtra(const PbrDrawItem& d, bool ownItem) {
    const Mat4* previous = ownItem ? previousModel(d) : nullptr;
    const bool drifts = dot(d.drift, d.drift) > 0.0f;
    if (!previous && !drifts && d.dyeMask == 0) return 0;
    const int32_t index = int32_t(pbrExtras_.size());
    for (int k = 0; k < DYE_COLOURS; ++k) pbrExtras_.push_back(withAlpha(d.dyeColors[size_t(k)]));
    for (int r = 0; r < 3 && (previous || drifts); ++r) pbrExtras_.push_back(row(previous ? *previous : d.model, r));
    if (drifts) pbrExtras_.push_back(withAlpha(d.drift));
    return index << EXTRA_INDEX_SHIFT | (previous ? EXTRA_MOVED : 0) | (drifts ? EXTRA_DRIFTS : 0) | int32_t(d.dyeMask & 15);
}

uint64_t Renderer::pbrSortKey(const PbrDrawItem& d, uint8_t ruin, PbrPass pass) const {
    const PbrMaterialBinding& m = pbrMaterials_->material(d.materialId);
    if (pass == PbrPass::Shadow) {
        const bool lighter = d.shadowMesh.indexCount > 0;
        uint64_t key = lighter ? d.shadowMesh.firstIndex : d.mesh.firstIndex;
        if (m.gpu.alphaMode == ALPHA_MASKED) return key | SHADOW_MASKED_BIT | uint64_t(m.baseColorTex) << STATE_SHIFT;
        return ruin != 0 ? key | SHADOW_CUT_BIT : key;
    }
    if (pass == PbrPass::Glass) return uint64_t(d.materialId) << STATE_SHIFT | d.mesh.firstIndex;
    return (d.isCharacter ? CHARACTER_BIT : 0) | (m.gpu.alphaMode == ALPHA_MASKED ? MASKED_BIT : 0) | (m.gpu.doubleSided ? DOUBLE_SIDED_BIT : 0) |
           uint64_t(pbrMaterials_->textureSet(d.materialId)) << STATE_SHIFT | d.mesh.firstIndex;
}

void Renderer::collectPbr(PbrList& list, PbrPass pass, int cascade) {
    list.entries.clear();
    const bool shadow = pass == PbrPass::Shadow;
    const float smallestCaster = shadow ? (cascade < CASCADES ? cascadeTexel_[size_t(cascade)] * SMALLEST_CASTER_TEXELS : SMALLEST_LAMP_CASTER) : 0.0f;
    const Frustum* reach = !shadow ? nullptr : cascade < CASCADES ? &cascadeFrustum_[size_t(cascade)] : &lampFrustum_[size_t(cascade - CASCADES)];
    auto offer = [&](const PbrDrawItem& d, uint8_t ruin, uint8_t fade, bool castsShadow, bool shadowOnly, bool ownItem) {
        if (d.mesh.indexCount == 0 || (shadow ? !castsShadow : shadowOnly)) return;
        const bool blended = pbrMaterials_->material(d.materialId).gpu.alphaMode == ALPHA_BLENDED;
        if (blended != (pass == PbrPass::Glass)) return;
        if (shadow) {
            Vec3 center;
            float radius;
            if (shadowBounds(d, d.shadowMesh.indexCount > 0 ? d.shadowMesh : d.mesh, center, radius) &&
                (radius < smallestCaster || !reach->sphereVisible(center, radius)))
                return;
        }
        list.entries.push_back({pbrSortKey(d, ruin, pass), &d, ruin, fade, ownItem});
    };
    if (!settings.studio)
        for (const PbrSceneRef& s : staticPbrScene) offer(*s.item, s.ruin, s.fade, s.castsShadow, s.shadowOnly, false);
    for (const PbrDrawItem& d : pbrItems) offer(d, d.ruin, FADE_SOLID, d.castsShadow, d.shadowOnly, true);
}

void Renderer::buildPbrList(PbrList& list, PbrPass pass, int cascade) {
    collectPbr(list, pass, cascade);
    sortByKey(list.entries, pbrSortScratch_);
    const bool shadow = pass == PbrPass::Shadow;
    const size_t materials = pbrMaterials_->materialCount();
    list.instances.clear(), list.commands.clear(), list.groups.clear(), list.commandOf.clear(), list.bounds.clear();
    list.triangles = 0;
    const MeshHandle* previousMesh = nullptr;
    uint64_t state = ~0ull;
    for (const PbrEntry& e : list.entries) {
        const PbrDrawItem& d = *e.item;
        const MeshHandle& mesh = shadow && d.shadowMesh.indexCount > 0 ? d.shadowMesh : d.mesh;
        const bool newGroup = e.key >> STATE_SHIFT != state;
        if (newGroup) {
            state = e.key >> STATE_SHIFT;
            const PbrMaterialGpu& m = pbrMaterials_->material(d.materialId).gpu;
            const bool solidCaster = shadow && (e.key & (SHADOW_CUT_BIT | SHADOW_MASKED_BIT)) == 0;
            list.groups.push_back({d.materialId, uint32_t(list.commands.size()), 0, m.doubleSided != 0, d.isCharacter, m.alphaMode == ALPHA_MASKED, solidCaster});
        }
        if (newGroup || !sameMesh(*previousMesh, mesh)) {
            list.commands.push_back({mesh.indexCount, 0, mesh.firstIndex, mesh.baseVertex, uint32_t(list.instances.size())});
            const Vec3 half = mesh.half + Vec3{1, 1, 1} * CLOTH_MARGIN;
            list.bounds.push_back({withAlpha(mesh.center), {half.x, half.y, half.z, dot(mesh.half, mesh.half) > 0.0f ? 1.0f : 0.0f}});
            ++list.groups.back().commandCount;
            previousMesh = &mesh;
        }
        ++list.commands.back().instanceCount;
        list.triangles += int64_t(mesh.indexCount / 3);
        list.commandOf.push_back(uint32_t(list.commands.size() - 1));
        PbrInstanceGpu gpu;
        gpu.row0 = row(d.model, 0), gpu.row1 = row(d.model, 1), gpu.row2 = row(d.model, 2);
        gpu.boneBase = int32_t(d.boneBase);
        gpu.materialIdx = int32_t(d.materialId < materials ? d.materialId : 0u);
        gpu.flags = int32_t(d.flags | uint32_t(e.ruin) << 8);
        if (e.fade != FADE_SOLID) gpu.flags |= int32_t(PBR_FADING | uint32_t(e.fade) << PBR_FLASH_SHIFT);
        gpu.extra = pass != PbrPass::Glass ? pushPbrExtra(d, e.ownItem && !shadow) : 0;
        list.instances.push_back(gpu);
    }
    ensureInstanceNumbers(list.instances.size());
    if (list.instances.empty()) return;
    list.instanceOffset = ring_->push(list.instances);
    list.commandOffset = ring_->push(list.commands);
}

void Renderer::preparePbr() {
    CpuScope s(cpu_, "Zeichenlisten");
    pbrMaterials_->uploadMaterialBuffer();
    pbrExtras_.clear();
    buildPbrList(pbrMainList_, PbrPass::Main, 0);
    buildPbrList(pbrGlassList_, PbrPass::Glass, 0);
    for (int c = 0; c < CASCADES; ++c) {
        PbrList& list = pbrShadowList_[size_t(c)];
        if (settings.shadowsOn() && (stats_.cascadesUpdated & (1 << c))) buildPbrList(list, PbrPass::Shadow, c);
        else list.commands.clear();
    }
    for (int k = 0; k < LAMP_SHADOWS; ++k) {
        PbrList& list = pbrLampList_[size_t(k)];
        if (gaslight_->shadowLamps()[size_t(k)].strength > 0.0f) buildPbrList(list, PbrPass::Shadow, CASCADES + k);
        else list.commands.clear();
    }
    if (pbrExtras_.empty()) pbrExtras_.push_back({});
    const size_t bytes = pbrExtras_.size() * sizeof(Vec4);
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, EXTRA_SSBO, ring_->id(), gl::GLintptr(ring_->push(pbrExtras_)), gl::GLsizeiptr(bytes));
    rememberPbrModels();
}

void Renderer::bindPbrInstances(const PbrList& list) {
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, INSTANCE_SSBO, ring_->id(), gl::GLintptr(list.instanceOffset),
                        gl::GLsizeiptr(list.instances.size() * sizeof(PbrInstanceGpu)));
    pbrMaterials_->gpuBuffer().bindBase(gl::SHADER_STORAGE_BUFFER, MATERIAL_SSBO);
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

void Renderer::applyHeldGround(Shader& shader) const {
    const int count = std::min(int(heldGrounds.size()), MAX_HELD_GROUNDS);
    shader.setInt("u_heldCount", count);
    if (count == 0) return;
    std::array<Vec4, MAX_HELD_GROUNDS> area, tone;
    for (int i = 0; i < count; ++i) {
        const HeldGround& held = heldGrounds[size_t(i)];
        area[size_t(i)] = {held.at.x, held.at.y, held.radius, held.share};
        tone[size_t(i)] = {held.tone.x, held.tone.y, held.tone.z, float(held.motif)};
    }
    shader.setVec4Array("u_heldArea", &area[0].x, count);
    shader.setVec4Array("u_heldTone", &tone[0].x, count);
}

void Renderer::drawPbrShadow(const PbrList& list, const float* lightViewProj) {
    if (list.commands.empty()) return;
    bindPbrInstances(list);
    gl::VertexArrayVertexBuffer(pbrVao_, INSTANCE_NUMBER_BINDING, instanceNumbers_.id(), 0, sizeof(uint32_t));
    const Shader* active = nullptr;
    uint32_t boundBase = UINT32_MAX;
    for (const PbrGroup& g : list.groups) {
        Shader& shader = g.solidCaster ? *pbrShadowSolid_ : *pbrShadow_;
        if (active != &shader) {
            active = &shader;
            shader.use().setMat4("u_lightViewProj", lightViewProj);
            if (!g.solidCaster) applyRuins(shader);
        }
        if (g.masked) pbrMaterials_->bindBaseColorCached(g.materialId, boundBase);
        multiDrawIndirect(pbrVao_, ring_->id(), list.commandOffset + g.firstCommand * sizeof(DrawElementsCmd), int(g.commandCount));
    }
    gpuStats.triangles += list.triangles;
}

void Renderer::drawPbrGroups(Shader& shader, const PbrList& list, gl::GLuint commands, size_t commandOffset, PbrPass pass) {
    const bool glass = pass == PbrPass::Glass;
    std::array<uint32_t, 5> bound;
    bound.fill(UINT32_MAX);
    for (const PbrGroup& g : list.groups) {
        pbrMaterials_->bindMaterialTexturesCached(g.materialId, bound, glass);
        if (!glass) {
            if (g.doubleSided) gl::Disable(gl::CULL_FACE);
            else gl::Enable(gl::CULL_FACE);
            shader.setInt("u_isCharacterPass", g.isCharacter ? 1 : 0);
        }
        multiDrawIndirect(pbrVao_, commands, commandOffset + g.firstCommand * sizeof(DrawElementsCmd), int(g.commandCount));
    }
    if (!glass) gl::Enable(gl::CULL_FACE);
}

void Renderer::drawPbrDirect(Shader& shader, const PbrList& list, PbrPass pass) {
    gl::VertexArrayVertexBuffer(pbrVao_, INSTANCE_NUMBER_BINDING, instanceNumbers_.id(), 0, sizeof(uint32_t));
    drawPbrGroups(shader, list, ring_->id(), list.commandOffset, pass);
    gpuStats.triangles += list.triangles;
}

void Renderer::prepareOcclusionPasses(const PbrList& list) {
    const size_t commandCount = list.commands.size(), instanceCount = list.instances.size();
    occlusionCommands_.clear();
    for (uint32_t pass = 0; pass < 2; ++pass)
        for (DrawElementsCmd c : list.commands) {
            c.instanceCount = 0;
            c.baseInstance += pass * uint32_t(instanceCount);
            occlusionCommands_.push_back(c);
        }
    const size_t commandBytes = occlusionCommands_.size() * sizeof(DrawElementsCmd), visibleBytes = instanceCount * 3 * sizeof(uint32_t);
    if (culledCommands_.size() < commandBytes) culledCommands_ = Buffer(commandBytes * 2, nullptr, 0);
    if (visibleInstances_.size() < visibleBytes) visibleInstances_ = Buffer(visibleBytes * 2, nullptr, 0);
    gl::CopyNamedBufferSubData(ring_->id(), culledCommands_.id(), gl::GLintptr(ring_->push(occlusionCommands_)), 0, gl::GLsizeiptr(commandBytes));
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    auto bindFromRing = [&](gl::GLuint binding, size_t offset, size_t bytes) {
        gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, binding, ring_->id(), gl::GLintptr(offset), gl::GLsizeiptr(bytes));
    };
    bindFromRing(0, ring_->push(list.commandOf), instanceCount * sizeof(uint32_t));
    bindFromRing(1, ring_->push(list.bounds), commandCount * sizeof(PbrBounds));
    culledCommands_.bindBase(gl::SHADER_STORAGE_BUFFER, 2);
    visibleInstances_.bindBase(gl::SHADER_STORAGE_BUFFER, 3);
}

void Renderer::cullOccluded(const PbrList& list, const Mat4& occluderViewProj, float zNear, bool secondPass) {
    farthestDepth_.bind(0);
    occlusionCull_->use()
        .setMat4("u_occluderViewProj", occluderViewProj.data())
        .setVec2("u_depthSize", float(width_), float(height_))
        .setFloat("u_near", zNear)
        .setInt("u_instances", int(list.instances.size()))
        .setInt("u_commandsPerPass", int(list.commands.size()))
        .setInt("u_secondPass", secondPass ? 1 : 0)
        .setInt("u_occludersKnown", occludersKnown_ ? 1 : 0);
    occlusionCull_->dispatch(unsigned((list.instances.size() + 63) / 64));
    gl::MemoryBarrier(gl::COMMAND_BARRIER_BIT | gl::VERTEX_ATTRIB_ARRAY_BARRIER_BIT | gl::SHADER_STORAGE_BARRIER_BIT);
}

void Renderer::drawPbrMain(const Camera& cam, int hasPrevBones, const FrameState& f) {
    const PbrList& list = pbrMainList_;
    if (list.commands.empty()) {
        occludersKnown_ = false;
        return;
    }
    bindPbrInstances(list);
    probeSsbo_.bindBase(gl::SHADER_STORAGE_BUFFER, PROBE_SSBO);
    auto useMain = [&] {
        ibl_->irradiance().bind(5);
        pbrMain_->use()
            .setVec4("u_cameraCutaway", cameraCutaway.x, cameraCutaway.y, cameraCutaway.z, cameraCutaway.w)
            .setMat4("u_currUnjitVP", cam.unjitteredViewProj.data())
            .setMat4("u_prevUnjitVP", prevViewProj_.data())
            .setFloat("u_mipBias", textureMipBias())
            .setFloat("u_stoneCalm", f.dusk)
            .setInt("u_hasPrevBones", hasPrevBones);
    };
    ibl_->prefilter().bind(8);
    ibl_->brdfLut().bind(9);
    pbrMain_->use();
    setBounceUniforms(*pbrMain_, f.lampLevel);
    applyRuins(*pbrMain_);
    applyHeldGround(*pbrMain_);
    if (!settings.occlusion || list.instances.size() < FEWEST_CULLED_INSTANCES) {
        occludersKnown_ = false;
        useMain();
        drawPbrDirect(*pbrMain_, list, PbrPass::Main);
        return;
    }
    prepareOcclusionPasses(list);
    gl::VertexArrayVertexBuffer(pbrVao_, INSTANCE_NUMBER_BINDING, visibleInstances_.id(), 0, sizeof(uint32_t));
    cullOccluded(list, prevViewProj_, cam.zNear, false);
    useMain();
    drawPbrGroups(*pbrMain_, list, culledCommands_.id(), 0, PbrPass::Main);
    buildFarthestDepth();
    occludersKnown_ = true;
    cullOccluded(list, cam.viewProj, cam.zNear, true);
    useMain();
    drawPbrGroups(*pbrMain_, list, culledCommands_.id(), list.commands.size() * sizeof(DrawElementsCmd), PbrPass::Main);
    gpuStats.triangles += list.triangles;
}

void Renderer::drawGlass(const FrameState& f) {
    if (pbrGlassList_.commands.empty()) return;
    gl::DepthMask(gl::FALSE_);
    gl::Disable(gl::CULL_FACE);
    gl::Enable(gl::BLEND);
    gl::BlendFunc(gl::ONE, gl::SRC1_COLOR);
    ibl_->irradiance().bind(5);
    ibl_->prefilter().bind(8);
    pbrGlass_->use()
        .setFloat("u_glassInterior", settings.glassInteriorDistance)
        .setFloat("u_authoredSky", usesCustomSky() ? customSkyGain_ * (1.0f - 0.78f * f.night) : 0.0f);
    applyRuins(*pbrGlass_);
    bindPbrInstances(pbrGlassList_);
    drawPbrDirect(*pbrGlass_, pbrGlassList_, PbrPass::Glass);
    if (skinLayers_ > 0) skinDetail_.bind(5);
    terrain_->materials().aux.bind(8);
    depthCopy_.bind(3);
    sceneCopy_.bind(4);
}

}  // namespace mm
