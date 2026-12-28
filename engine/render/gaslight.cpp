#include "engine/render/gaslight.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/shaders_gaslight.hpp"

namespace mm {
namespace {
constexpr gl::GLenum TEXTURE_3D = 0x806F, TEXTURE_WRAP_R = 0x8072;

struct GpuLight {
    Vec4 posRadius, colourFlicker;
};
struct GpuSteam {  // SteamParticle in shaders_gaslight.hpp
    Vec4 posAge, velLife, origin, dirCycle, shape, litSun, litAmb;
};
}  // namespace

Gaslight::Gaslight() {
    using namespace shaders;
    cull_ = std::make_unique<Shader>(ComputeSource{gasCullCs(MAX_VISIBLE, SORT_CAP)}, "gas-cull");
    sort_ = std::make_unique<Shader>(ComputeSource{gasSortCs(MAX_VISIBLE, SORT_CAP)}, "gas-sort");
    cluster_ = std::make_unique<Shader>(ComputeSource{GAS_CLUSTER_CS}, "gas-clusters");
    haze_ = std::make_unique<Shader>(ComputeSource{GAS_HAZE_CS}, "gas-haze");
    steamSim_ = std::make_unique<Shader>(ComputeSource{STEAM_SIM_CS}, "steam-sim");
    steam_ = std::make_unique<Shader>(STEAM_VS, STEAM_FS, "steam");
    composite_ = std::make_unique<Shader>(FULLSCREEN_VS, STEAM_COMPOSITE_FS, "steam-composite");
    visible_ = Buffer(16 + size_t(MAX_VISIBLE) * sizeof(GpuLight) + size_t(SORT_CAP) * 4);
    constexpr gl::GLbitfield rb = gl::MAP_READ_BIT | gl::MAP_PERSISTENT_BIT | gl::MAP_COHERENT_BIT;
    readback_ = Buffer(4 * 16, nullptr, rb);
    readbackPtr_ = static_cast<const uint32_t*>(gl::MapNamedBufferRange(readback_.id(), 0, 4 * 16, rb));
    const GpuLight none{};
    staticLights_ = Buffer(sizeof(GpuLight), &none);
    const uint32_t zero[4] = {0, 0, 0, 0};
    clusters_ = Buffer(sizeof(zero), zero);
    steam_buf_ = Buffer(sizeof(GpuSteam));
    gl::CreateTextures(TEXTURE_3D, 1, &hazeTex_);
    gl::TextureStorage3D(hazeTex_, 1, gl::R11F_G11F_B10F, 1, 1, 1);
    hazeW_ = hazeH_ = hazeD_ = 1;
}

Gaslight::~Gaslight() { gl::DeleteTextures(1, &hazeTex_); }

void Gaslight::setLights(const std::vector<PointLight>& lights) {
    std::vector<GpuLight> g;
    g.reserve(lights.size());
    for (const PointLight& l : lights)
        g.push_back({{l.pos.x, l.pos.y, l.pos.z, l.radius}, {l.colour.x, l.colour.y, l.colour.z, std::clamp(l.flicker, 0.0f, 1.0f)}});
    staticCount_ = int(g.size());
    placedLights_ = lights;
    if (g.empty()) g.push_back({});
    staticLights_ = Buffer(g.size() * sizeof(GpuLight), g.data());
}

const ShadowLamps& Gaslight::chooseShadows(const Vec3& focus, int count) {
    shadowLamps_ = count > 0 ? chooseShadowLamps(placedLights_, focus, count) : ShadowLamps{};
    return shadowLamps_;
}

void Gaslight::setEmitters(const std::vector<SteamEmitter>& emitters) {
    emitters_ = emitters;
    rebuildSteam();
}

void Gaslight::rebuildSteam() {
    steamPool_ = settings_.steamParticles;
    const std::vector<int> slots = steamSlots(emitters_, steamPool_);
    std::vector<GpuSteam> p;
    for (size_t e = 0; e < emitters_.size(); ++e) {
        const SteamEmitter& em = emitters_[e];
        const Vec3 d = normalize(em.dir);
        for (int j = 0; j < slots[e]; ++j) {
            const uint32_t slot = uint32_t(p.size());
            const SteamSpawn s = steamSpawn(em, slot, 0);
            // first births spread over one mean lifetime: the plume is a steady stream from frame 1 on
            const float age = -float(j) / float(slots[e]) * STEAM_LIFE;
            p.push_back({{s.pos.x, s.pos.y, s.pos.z, age},
                         {s.vel.x, s.vel.y, s.vel.z, s.life},
                         {em.pos.x, em.pos.y, em.pos.z, em.size},
                         {d.x, d.y, d.z, 0},
                         {s.size, float(gasHash(slot) >> 8) / 16777216.0f, 0, s.size},
                         {},
                         {}});
        }
    }
    steamCount_ = int(p.size());
    if (p.empty()) p.push_back({});
    steam_buf_ = Buffer(p.size() * sizeof(GpuSteam), p.data());
}

void Gaslight::configure(const GaslightSettings& s, float haze, bool volumetricSun) {
    const bool steamChanged = s.steamParticles != settings_.steamParticles;
    settings_ = s;
    if (steamChanged && !emitters_.empty()) rebuildSteam();
    grid_.nx = CLUSTERS_X;
    grid_.ny = CLUSTERS_Y;
    grid_.nz = std::clamp(s.clusterZ, 4, 64);
    grid_.near = 0.5f;
    grid_.far = std::max(s.clusterFar, 10.0f);
    stride_ = clusterStride(s.lightsPerCluster);
    const size_t bytes = size_t(grid_.count()) * size_t(stride_) * 4;
    if (clusters_.size() != bytes) clusters_ = Buffer(bytes);
    hazeOn_ = (haze > 0 || volumetricSun) && s.hazeTile > 0 && s.hazeSlices > 0;
    if (hazeOn_) {
        const int w = grid_.nx * s.hazeTile, h = grid_.ny * s.hazeTile, d = grid_.nz * s.hazeSlices;
        if (w != hazeW_ || h != hazeH_ || d != hazeD_) {
            gl::DeleteTextures(1, &hazeTex_);
            gl::CreateTextures(TEXTURE_3D, 1, &hazeTex_);
            gl::TextureStorage3D(hazeTex_, 1, gl::R11F_G11F_B10F, w, h, d);
            gl::TextureParameteri(hazeTex_, gl::TEXTURE_MIN_FILTER, gl::LINEAR);
            gl::TextureParameteri(hazeTex_, gl::TEXTURE_MAG_FILTER, gl::LINEAR);
            for (gl::GLenum wrap : {gl::TEXTURE_WRAP_S, gl::TEXTURE_WRAP_T, TEXTURE_WRAP_R})
                gl::TextureParameteri(hazeTex_, wrap, gl::CLAMP_TO_EDGE);
            hazeW_ = w, hazeH_ = h, hazeD_ = d;
        }
    }
}

void Gaslight::bindEmpty() {
    clusters_.bindBase(gl::SHADER_STORAGE_BUFFER, 7);
    visible_.bindBase(gl::SHADER_STORAGE_BUFFER, 8);
    bindHaze();
}

void Gaslight::bindHaze() const { gl::BindTextureUnit(15, hazeTex_); }

void Gaslight::buildClusters(RingBuffer& ring, const Frustum& frustum, const std::vector<PointLight>& dynamic, float lampLevel) {
    const uint32_t zero[4] = {0, 0, 0, 0};
    visible_.update(0, sizeof(zero), zero);
    const int nDyn = int(std::min(dynamic.size(), size_t(std::max(0, std::min(MAX_VISIBLE, MAX_SOURCES - staticCount_)))));
    if (nDyn > 0) {  // dynamic lights (flashes) through the ring buffer; the scratch vector keeps its capacity
        dynScratch_.clear();
        for (int i = 0; i < nDyn; ++i) {
            const PointLight& l = dynamic[size_t(i)];
            dynScratch_.push_back({l.pos.x, l.pos.y, l.pos.z, l.radius});
            dynScratch_.push_back({l.colour.x, l.colour.y, l.colour.z, std::clamp(l.flicker, 0.0f, 1.0f)});
        }
        gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, 0, ring.id(), gl::GLintptr(ring.push(dynScratch_)),
                            gl::GLsizeiptr(dynScratch_.size() * sizeof(Vec4)));
    } else {
        staticLights_.bindBase(gl::SHADER_STORAGE_BUFFER, 0);  // placeholder, never read
    }
    staticLights_.bindBase(gl::SHADER_STORAGE_BUFFER, 6);
    visible_.bindBase(gl::SHADER_STORAGE_BUFFER, 8);
    gl::MemoryBarrier(gl::BUFFER_UPDATE_BARRIER_BIT);
    const int nStatic = lampLevel > 0 ? std::min(staticCount_, MAX_SOURCES) : 0;
    float planes[24] = {};
    for (int i = 0; i < frustum.count; ++i) {
        const Vec4& p = frustum.planes[size_t(i)];
        planes[i * 4 + 0] = p.x, planes[i * 4 + 1] = p.y, planes[i * 4 + 2] = p.z, planes[i * 4 + 3] = p.w;
    }
    cull_->use()
        .setInt("u_static", nStatic)
        .setInt("u_dynamic", nDyn)
        .setFloat("u_lampLevel", lampLevel)
        .setVec4Array("u_planes", planes, frustum.count)
        .setInt("u_planeCount", frustum.count);
    cull_->dispatch(unsigned(nStatic + nDyn + 63) / 64);
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT);
    std::array<Vec4, LAMP_SHADOWS> shadows;
    for (size_t k = 0; k < shadows.size(); ++k) shadows[k] = {shadowLamps_[k].pos.x, shadowLamps_[k].pos.y, shadowLamps_[k].pos.z, shadowLamps_[k].strength};
    sort_->use()
        .setInt("u_static", nStatic)
        .setInt("u_capacity", MAX_VISIBLE)
        .setFloat("u_lampLevel", lampLevel)
        .setVec4Array("u_shadowLamps", &shadows[0].x, LAMP_SHADOWS);
    sort_->dispatch(1);
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT);
    clusters_.bindBase(gl::SHADER_STORAGE_BUFFER, 7);
    cluster_->use().setInt("u_capacity", MAX_VISIBLE);
    cluster_->dispatch(unsigned(grid_.count() + 63) / 64);
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT | gl::BUFFER_UPDATE_BARRIER_BIT);
    // debug stats: copy this frame's header, read the one from 3 frames ago (the ring's fences have
    // retired that frame by now, so this never stalls)
    if (readbackPtr_) {
        gl::CopyNamedBufferSubData(visible_.id(), readback_.id(), 0, gl::GLintptr((frame_ & 3u) * 16), 16);
        const uint32_t* h = readbackPtr_ + ((frame_ + 1u) & 3u) * 4;
        if (frame_ >= 3) stats_ = {int(h[1]), int(h[1] - h[0]), int(h[2])};
        ++frame_;
    }
}

void Gaslight::buildHaze() {
    gl::BindImageTexture(0, hazeTex_, 0, gl::TRUE_, 0, gl::WRITE_ONLY, gl::R11F_G11F_B10F);
    haze_->use();
    haze_->dispatch(unsigned(hazeW_ + 7) / 8, unsigned(hazeH_ + 7) / 8);
    gl::MemoryBarrier(gl::TEXTURE_FETCH_BARRIER_BIT | gl::SHADER_IMAGE_ACCESS_BARRIER_BIT);
    bindHaze();
}

void Gaslight::simulateSteam(float dt) {
    if (steamCount_ == 0) return;
    steam_buf_.bindBase(gl::SHADER_STORAGE_BUFFER, 9);
    steamSim_->use().setInt("u_count", steamCount_).setFloat("u_dt", std::clamp(dt, 0.0f, 0.1f));
    steamSim_->dispatch(unsigned(steamCount_ + 63) / 64);
    gl::MemoryBarrier(gl::SHADER_STORAGE_BARRIER_BIT);
}

void Gaslight::createSteamTargets(int w, int h) {
    steamW_ = w, steamH_ = h;
    TextureDesc d;
    d.width = w, d.height = h;
    d.format = gl::RGBA16F;
    steamAccum_ = GpuTexture(d);
    d.format = gl::R16F;
    steamWeight_ = GpuTexture(d);
    steamFbo_ = std::make_unique<FrameTarget>();
    steamFbo_->attachColor(0, steamAccum_);
    steamFbo_->attachColor(1, steamWeight_);
    steamFbo_->setDrawBuffers(2);
}

void Gaslight::drawSteam(int w, int h, gl::GLuint sceneFbo, gl::GLuint emptyVao) {
    if (steamCount_ == 0) return;
    const int div = settings_.steamHalfRes ? 2 : 1;
    const int sw = std::max(1, w / div), sh = std::max(1, h / div);
    if (sw != steamW_ || sh != steamH_ || !steamFbo_) createSteamTargets(sw, sh);
    steamFbo_->bind(sw, sh);
    steamFbo_->clearColor(0, 0, 0, 0, 1);
    steamFbo_->clearColor(1, 0, 0, 0, 0);
    gl::Disable(gl::DEPTH_TEST);
    gl::DepthMask(gl::FALSE_);
    gl::Enable(gl::BLEND);
    gl::BlendFuncSeparate(gl::ONE, gl::ONE, gl::ZERO, gl::ONE_MINUS_SRC_ALPHA);
    steam_buf_.bindBase(gl::SHADER_STORAGE_BUFFER, 9);
    steam_->use().setFloat("u_depthScale", float(w) / float(sw));
    gl::BindVertexArray(emptyVao);
    gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, steamCount_);
    gpuStats.drawCalls++;
    // composite: weighted average colour over the scene with the product of (1 - alpha) as coverage
    gl::BindFramebuffer(gl::FRAMEBUFFER, sceneFbo);
    gl::Viewport(0, 0, w, h);
    gl::BlendFunc(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA);
    steamAccum_.bind(0);
    steamWeight_.bind(1);
    composite_->use();
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
    setBlend(BlendMode::None);
}

}  // namespace mm
