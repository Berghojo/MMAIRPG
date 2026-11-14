#include "engine/render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/render/shaders_mesh.hpp"
#include "engine/render/shaders_post.hpp"

namespace mm {
namespace {
constexpr int BLOOM_LEVELS = 6;
constexpr int LUM_SIZE = 256;

Vec4 v4(Vec3 v, float w) { return {v.x, v.y, v.z, w}; }

GpuTexture makeTarget(int w, int h, gl::GLenum fmt, gl::GLenum filter = gl::LINEAR, int levels = 1) {
    TextureDesc d;
    d.width = std::max(1, w);
    d.height = std::max(1, h);
    d.format = fmt;
    d.levels = levels;
    d.minFilter = levels > 1 ? gl::LINEAR_MIPMAP_LINEAR : filter;
    d.magFilter = filter;
    return GpuTexture(d);
}
}  // namespace

Renderer::Renderer(JobSystem& jobs, const Heightfield& hf, MeshPool& meshes, const std::vector<MaterialPixels>& terrainLayers,
                   const std::vector<MaterialPixels>& vegetationLayers, std::vector<VegetationType> vegTypes,
                   std::vector<PlacementRule> rules)
    : hf_(hf), meshes_(meshes) {
    gl::ClipControl(gl::LOWER_LEFT, gl::ZERO_TO_ONE);  // reverse-Z with [0,1] depth
    terrain_ = std::make_unique<TerrainRenderer>(hf, terrainLayers);
    vegetation_ = std::make_unique<VegetationSystem>(jobs, hf, meshes, std::move(vegTypes), std::move(rules));
    grass_ = std::make_unique<GrassSystem>();
    atmosphere_ = std::make_unique<Atmosphere>();
    ring_ = std::make_unique<RingBuffer>(8u << 20, 3);

    // vegetation material arrays
    if (!vegetationLayers.empty()) {
        TextureDesc d;
        d.width = d.height = vegetationLayers[0].size;
        d.layers = int(vegetationLayers.size());
        d.levels = 0;
        d.format = 0x8C43;  // SRGB8_ALPHA8
        d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
        d.wrap = gl::REPEAT;
        d.anisotropy = 8;
        vegAlbedo_ = GpuTexture(d);
        d.format = gl::RGBA8;
        vegNormal_ = GpuTexture(d);
        for (size_t i = 0; i < vegetationLayers.size(); ++i) {
            vegAlbedo_.upload(0, int(i), gl::RGBA, gl::UNSIGNED_BYTE, vegetationLayers[i].albedo.data());
            vegNormal_.upload(0, int(i), gl::RGBA, gl::UNSIGNED_BYTE, vegetationLayers[i].normal.data());
        }
        vegAlbedo_.generateMips();
        vegNormal_.generateMips();
    }

    // cascaded shadow map: one depth array, one framebuffer per layer
    TextureDesc sd;
    sd.width = sd.height = SHADOW_SIZE;
    sd.layers = CASCADES;
    sd.format = gl::DEPTH_COMPONENT32F;
    sd.shadowCompare = true;
    shadowMap_ = GpuTexture(sd);
    for (int i = 0; i < CASCADES; ++i) {
        shadowFbo_[size_t(i)] = std::make_unique<FrameTarget>();
        shadowFbo_[size_t(i)]->attachDepth(shadowMap_, i);
        shadowFbo_[size_t(i)]->setDrawBuffer(false);
    }

    using namespace shaders;
    resolve_ = std::make_unique<Shader>(FULLSCREEN_VS, RESOLVE_FS, "resolve");
    ssao_ = std::make_unique<Shader>(FULLSCREEN_VS, SSAO_FS, "ssao");
    aoBlur_s_ = std::make_unique<Shader>(FULLSCREEN_VS, AO_BLUR_FS, "ao-blur");
    luminance_ = std::make_unique<Shader>(FULLSCREEN_VS, LUMINANCE_FS, "luminance");
    exposureCs_ = std::make_unique<Shader>(ComputeSource{EXPOSURE_CS}, "exposure");
    prefilter_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_PREFILTER_FS, "bloom-prefilter");
    down_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_DOWN_FS, "bloom-down");
    up_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_UP_FS, "bloom-up");
    tonemap_ = std::make_unique<Shader>(FULLSCREEN_VS, TONEMAP_FS, "tonemap");
    fxaa_ = std::make_unique<Shader>(FULLSCREEN_VS, FXAA_FS, "fxaa");
    water_ = std::make_unique<Shader>(WATER_VS, WATER_FS, "water");
    particle_ = std::make_unique<Shader>(PARTICLE_VS, PARTICLE_FS, "particles");
    vegMain_ = std::make_unique<Shader>(vegetationVS(false), VEGETATION_FS, "vegetation");
    vegShadow_ = std::make_unique<Shader>(vegetationVS(true), VEGETATION_SHADOW_FS, "vegetation-shadow");
    dynMain_ = std::make_unique<Shader>(dynamicVS(false), DYNAMIC_FS, "dynamic");
    dynShadow_ = std::make_unique<Shader>(dynamicVS(true), EMPTY_FS, "dynamic-shadow");

    gl::CreateVertexArrays(1, &emptyVao_);
    // dynamic meshes: pool vertices + per-instance attributes from the ring buffer (binding 1)
    gl::CreateVertexArrays(1, &dynVao_);
    gl::VertexArrayVertexBuffer(dynVao_, 0, meshes_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(dynVao_, meshes_.ibo());
    setupMeshVertexFormat(dynVao_);
    gl::VertexArrayBindingDivisor(dynVao_, 1, 1);
    for (gl::GLuint a = 5; a <= 10; ++a) {
        gl::EnableVertexArrayAttrib(dynVao_, a);
        gl::VertexArrayAttribFormat(dynVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(dynVao_, a, 1);
    }
    // particles: unit quad + instances
    quad_ = createUnitQuad();
    gl::CreateVertexArrays(1, &particleVao_);
    gl::VertexArrayVertexBuffer(particleVao_, 0, quad_, 0, 8);
    gl::EnableVertexArrayAttrib(particleVao_, 0);
    gl::VertexArrayAttribFormat(particleVao_, 0, 2, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(particleVao_, 0, 0);
    gl::VertexArrayBindingDivisor(particleVao_, 1, 1);
    for (gl::GLuint a = 5; a <= 6; ++a) {
        gl::EnableVertexArrayAttrib(particleVao_, a);
        gl::VertexArrayAttribFormat(particleVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(particleVao_, a, 1);
    }
    // water: radial-density grid
    const int N = 160;
    std::vector<float> g;
    for (int z = 0; z <= N; ++z)
        for (int x = 0; x <= N; ++x) g.insert(g.end(), {float(x) / N * 2 - 1, float(z) / N * 2 - 1});
    std::vector<uint32_t> idx;
    for (int z = 0; z < N; ++z)
        for (int x = 0; x < N; ++x) {
            const uint32_t a = uint32_t(z * (N + 1) + x), b = a + 1, c = a + N + 1, d = c + 1;
            idx.insert(idx.end(), {a, c, d, a, d, b});
        }
    waterIndices_ = gl::GLsizei(idx.size());
    waterVbo_ = Buffer(g.size() * 4, g.data(), 0);
    waterIbo_ = Buffer(idx.size() * 4, idx.data(), 0);
    gl::CreateVertexArrays(1, &waterVao_);
    gl::VertexArrayVertexBuffer(waterVao_, 0, waterVbo_.id(), 0, 8);
    gl::VertexArrayElementBuffer(waterVao_, waterIbo_.id());
    gl::EnableVertexArrayAttrib(waterVao_, 0);
    gl::VertexArrayAttribFormat(waterVao_, 0, 2, gl::FLOAT, gl::FALSE_, 0);
    gl::VertexArrayAttribBinding(waterVao_, 0, 0);

    // exposure lives on the GPU (1x1 float image)
    exposure_ = makeTarget(1, 1, gl::R32F, gl::NEAREST);
    const float unset = -1.0f;  // the exposure shader starts at the target on the first frame
    exposure_.upload(0, 0, gl::RED, gl::FLOAT, &unset);
}

Renderer::~Renderer() {
    const gl::GLuint vaos[] = {emptyVao_, dynVao_, particleVao_, waterVao_};
    gl::DeleteVertexArrays(4, vaos);
    gl::DeleteBuffers(1, &quad_);
}

void Renderer::createTargets(int w, int h) {
    width_ = w;
    height_ = h;
    direct_ = makeTarget(w, h, gl::RGBA16F);
    ambient_ = makeTarget(w, h, gl::R11F_G11F_B10F);
    depth_ = makeTarget(w, h, gl::DEPTH_COMPONENT32F, gl::NEAREST);
    depthCopy_ = makeTarget(w, h, gl::DEPTH_COMPONENT32F, gl::NEAREST);
    ao_ = makeTarget(w / 2, h / 2, gl::R8);
    aoBlur_ = makeTarget(w / 2, h / 2, gl::R8);
    resolved_ = makeTarget(w, h, gl::RGBA16F);
    sceneCopy_ = makeTarget(w, h, gl::RGBA16F);
    lum_ = makeTarget(LUM_SIZE, LUM_SIZE, gl::R16F, gl::LINEAR, 9);
    ldr_ = makeTarget(w, h, gl::RGBA8);
    bloom_.clear();
    bloomFbo_.clear();
    for (int i = 0; i < BLOOM_LEVELS; ++i) {
        bloom_.push_back(makeTarget(std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)), gl::R11F_G11F_B10F));
        auto f = std::make_unique<FrameTarget>();
        f->attachColor(0, bloom_.back());
        f->setDrawBuffer(true);
        bloomFbo_.push_back(std::move(f));
    }
    mainFbo_ = std::make_unique<FrameTarget>();
    mainFbo_->attachColor(0, direct_);
    mainFbo_->attachColor(1, ambient_);
    mainFbo_->attachDepth(depth_);
    mainFbo_->setDrawBuffers(2);
    depthCopyFbo_ = std::make_unique<FrameTarget>();
    depthCopyFbo_->attachDepth(depthCopy_);
    depthCopyFbo_->setDrawBuffer(false);
    aoFbo_ = std::make_unique<FrameTarget>();
    aoFbo_->attachColor(0, ao_);
    aoFbo_->setDrawBuffer(true);
    aoBlurFbo_ = std::make_unique<FrameTarget>();
    aoBlurFbo_->attachColor(0, aoBlur_);
    aoBlurFbo_->setDrawBuffer(true);
    resolveFbo_ = std::make_unique<FrameTarget>();
    resolveFbo_->attachColor(0, resolved_);
    resolveFbo_->attachDepth(depth_);
    resolveFbo_->setDrawBuffer(true);
    sceneCopyFbo_ = std::make_unique<FrameTarget>();
    sceneCopyFbo_->attachColor(0, sceneCopy_);
    sceneCopyFbo_->setDrawBuffer(true);
    lumFbo_ = std::make_unique<FrameTarget>();
    lumFbo_->attachColor(0, lum_);
    lumFbo_->setDrawBuffer(true);
    ldrFbo_ = std::make_unique<FrameTarget>();
    ldrFbo_->attachColor(0, ldr_);
    ldrFbo_->setDrawBuffer(true);
}

void Renderer::computeCascades(const Camera& cam, Vec3 sunDir) {
    const float n = cam.zNear, f = settings.shadowDistance;
    const float tanY = std::tan(cam.fovY / 2), tanX = tanY * cam.aspect();
    const bool sunMoved = dot(sunDir, lastLightDir_) < 0.99995f;  // re-render everything after big sun steps
    if (sunMoved) lastLightDir_ = sunDir;
    stats_.cascadesUpdated = 0;
    float start = n;
    for (int i = 0; i < CASCADES; ++i) {
        const float k = float(i + 1) / CASCADES;
        const float end = 0.78f * n * std::pow(f / n, k) + 0.22f * (n + (f - n) * k);
        const bool due = forceCascades_ || sunMoved || i < 2 || (i == 2 && frame_ % 2 == 0) || (i == 3 && frame_ % 4 == 1);
        const float s0 = start;
        start = end;
        if (!due) continue;
        // bounding sphere of the slice -> rotation/translation stable shadows
        Vec3 center{0, 0, 0};
        Vec3 corners[8];
        int c = 0;
        for (float d : {s0, end})
            for (int sy = -1; sy <= 1; sy += 2)
                for (int sx = -1; sx <= 1; sx += 2) {
                    corners[c] = cam.eye + cam.forward * d + cam.right * (tanX * d * float(sx)) + cam.up * (tanY * d * float(sy));
                    center += corners[c++];
                }
        center = center / 8.0f;
        float radius = 0;
        for (const Vec3& p : corners) radius = std::max(radius, length(p - center));
        radius = std::ceil(radius * 16.0f) / 16.0f;
        const float back = radius + 260.0f;
        const Vec3 up = std::abs(sunDir.y) > 0.98f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        const Mat4 lv = Mat4::lookAt(center + sunDir * back, center, up);
        Mat4 m = Mat4::orthoZO(-radius, radius, -radius, radius, 0.0f, back + radius);
        m = m * lv;
        const Vec4 o = m * Vec4{0, 0, 0, 1};
        const float half = SHADOW_SIZE / 2.0f;
        m(0, 3) += (std::round(o.x * half) - o.x * half) / half;
        m(1, 3) += (std::round(o.y * half) - o.y * half) / half;
        cascadeMat_[size_t(i)] = m;
        cascadeEnd_[size_t(i)] = end;
        cascadeTexel_[size_t(i)] = 2 * radius / SHADOW_SIZE;
        cascadeFrustum_[size_t(i)] = Frustum::fromMatrix(m);
        stats_.cascadesUpdated |= 1 << i;
    }
    forceCascades_ = false;
}

void Renderer::drawFullscreen() {
    gl::BindVertexArray(emptyVao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
}

void Renderer::render(Camera& cam, const Environment& env, float dt, const std::vector<DynamicInstance>& dynamic,
                      const std::vector<Particle>& particles, int w, int h) {
    cpu_.beginFrame();
    gpuStats.reset();
    timers_.beginFrame();
    ++frame_;
    if (w != width_ || h != height_) {
        createTargets(w, h);
        forceCascades_ = true;
    }
    ring_->beginFrame();
    cam.update(w, h);

    const bool day = env.sunDir.y > -0.02f;
    Vec3 lightDir = env.sunDir;
    Vec3 lightColor = Atmosphere::sunRadiance(env.sunDir);
    float night = 0;
    if (!day) {  // moonlight from the opposite side of the sky
        lightDir = normalize(Vec3{-env.sunDir.x, std::max(-env.sunDir.y, 0.25f), -env.sunDir.z});
        night = std::clamp(-env.sunDir.y * 6.0f, 0.0f, 1.0f);
        lightColor = Vec3{0.13f, 0.17f, 0.27f} * night;
    }

    // ---------------------------------------------------------------- CPU work
    float camAlt;
    {
        CpuScope s(cpu_, "terrain select");
        camAlt = std::max(cam.eye.y - hf_.height(cam.eye.x, cam.eye.z, 6), 1.0f);
        terrain_->select(cam, camAlt);
    }
    {
        CpuScope s(cpu_, "vegetation stream");
        if (settings.vegetation) vegetation_->update(cam.eye, frame_ == 1 ? 0 : 6);
    }
    computeCascades(cam, lightDir);

    FrameUbo ubo{};
    ubo.view = cam.view;
    ubo.proj = cam.proj;
    ubo.viewProj = cam.viewProj;
    ubo.invViewProj = cam.invViewProj;
    ubo.camPos = v4(cam.eye, 0);
    static float time = 0;
    time += dt;
    ubo.camPos.w = std::fmod(time, 3600.0f);
    ubo.sunDir = v4(lightDir, day ? 1.f : 0.f);
    ubo.sunColor = v4(lightColor, 0);
    const float skyScale = 1.0f;
    ubo.fog = {0.0011f, 0.0095f, 0.35f, skyScale};
    ubo.viewport = {float(w), float(h), 1.0f / float(w), 1.0f / float(h)};
    ubo.wind = {env.windDir.x, env.windDir.y, env.windStrength, 0};
    const Vec2 so = hf_.seedOffset();
    ubo.seed = {so.x, so.y, Heightfield::SEA_LEVEL, env.cloudCoverage};
    for (int i = 0; i < CASCADES; ++i) ubo.shadowMat[i] = cascadeMat_[size_t(i)];
    ubo.cascadeSplits = {cascadeEnd_[0], cascadeEnd_[1], cascadeEnd_[2], settings.shadows ? cascadeEnd_[3] : -1.0f};
    ubo.cascadeTexel = {cascadeTexel_[0], cascadeTexel_[1], cascadeTexel_[2], cascadeTexel_[3]};
    ubo.misc = {skyScale, night, float(frame_ % 1024), cam.zNear};
    ubo.focus = v4(focus, 0);
    const size_t uboOff = ring_->push(&ubo, sizeof(ubo));
    gl::BindBufferRange(gl::UNIFORM_BUFFER, 0, ring_->id(), gl::GLintptr(uboOff), sizeof(FrameUbo));

    // dynamic instances grouped by mesh
    struct DynGpu {
        Mat4 m;
        Vec4 albedoRough, material;
    };
    std::vector<const DynamicInstance*> sorted;
    for (const DynamicInstance& d : dynamic) sorted.push_back(&d);
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->mesh.firstIndex < b->mesh.firstIndex; });
    std::vector<DynGpu> dynData;
    for (const DynamicInstance* d : sorted)
        dynData.push_back({d->model, v4(d->albedo, d->roughness), {d->metallic, d->emissive, float(d->material), d->seed}});
    stats_.dynamicInstances = dynData.size();
    // one indirect command per distinct mesh -> every pass draws all dynamic meshes with ONE call
    struct DrawCmd {
        uint32_t count, instanceCount, firstIndex;
        int32_t baseVertex;
        uint32_t baseInstance;
    };
    std::vector<DrawCmd> dynCmds;
    int64_t dynTris = 0;
    for (size_t i = 0; i < sorted.size();) {
        size_t j = i;
        while (j < sorted.size() && sorted[j]->mesh.firstIndex == sorted[i]->mesh.firstIndex) ++j;
        const MeshHandle& m = sorted[i]->mesh;
        dynCmds.push_back({m.indexCount, uint32_t(j - i), m.firstIndex, m.baseVertex, uint32_t(i)});
        dynTris += int64_t(m.indexCount / 3) * int64_t(j - i);
        i = j;
    }
    size_t dynCmdOffset = 0;
    if (!dynData.empty()) {
        gl::VertexArrayVertexBuffer(dynVao_, 1, ring_->id(), gl::GLintptr(ring_->push(dynData)), sizeof(DynGpu));
        dynCmdOffset = ring_->push(dynCmds);
    }
    auto drawDynamic = [&](Shader& s) {
        if (dynCmds.empty()) return;
        s.use();
        gl::BindVertexArray(dynVao_);
        gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, ring_->id());
        gl::MultiDrawElementsIndirect(gl::TRIANGLES, gl::UNSIGNED_INT, reinterpret_cast<const void*>(dynCmdOffset), gl::GLsizei(dynCmds.size()),
                                      sizeof(DrawCmd));
        gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, 0);
        gpuStats.drawCalls++;
        gpuStats.triangles += dynTris;
    };

    // ---------------------------------------------------------------- GPU
    {
        GpuScope g(timers_, "Atmosphaere");
        stats_.skyUpdated = atmosphere_->update(env.sunDir);
    }
    atmosphere_->lut().bind(7);
    if (settings.vegetation) {
        GpuScope g(timers_, "Culling (Compute)");
        Frustum views[1 + CASCADES];
        float maxd[1 + CASCADES];
        views[0] = cam.frustum;
        maxd[0] = 1e9f;
        for (int i = 0; i < CASCADES; ++i) {
            views[i + 1] = cascadeFrustum_[size_t(i)];
            maxd[i + 1] = cascadeEnd_[size_t(i)] + 30.0f;
        }
        vegetation_->cull(views, maxd, 1 + CASCADES, cam.eye);
    }
    if (settings.grass) {
        GpuScope g(timers_, "Gras (Compute)");
        grass_->generate(cam);
    }

    // ---- 1. shadow cascades
    gl::Enable(gl::DEPTH_TEST);
    gl::DepthMask(gl::TRUE_);
    setBlend(BlendMode::None);
    if (settings.shadows) {
        GpuScope g(timers_, "Schatten");
        gl::Enable(gl::DEPTH_CLAMP);  // casters behind the near plane are pancaked
        gl::Enable(gl::POLYGON_OFFSET_FILL);
        gl::PolygonOffset(1.5f, 2.0f);
        gl::Disable(gl::CULL_FACE);
        gl::DepthFunc(gl::LESS);
        vegAlbedo_.bind(3);
        for (int i = 0; i < CASCADES; ++i) {
            if (!(stats_.cascadesUpdated & (1 << i))) continue;
            shadowFbo_[size_t(i)]->bind(SHADOW_SIZE, SHADOW_SIZE);
            shadowFbo_[size_t(i)]->clearDepth(1.0f);
            const float* lm = cascadeMat_[size_t(i)].data();
            terrain_->drawShadow(*ring_, cascadeFrustum_[size_t(i)], cascadeMat_[size_t(i)], camAlt);
            if (settings.vegetation) {
                vegShadow_->use().setMat4("u_lightViewProj", lm);
                vegetation_->draw(i + 1);
            }
            dynShadow_->use().setMat4("u_lightViewProj", lm);
            drawDynamic(*dynShadow_);
        }
        gl::Disable(gl::POLYGON_OFFSET_FILL);
        gl::Disable(gl::DEPTH_CLAMP);
    }
    shadowMap_.bind(6);

    // ---- 2. main pass (MRT: direct light, ambient light)
    {
        GpuScope g(timers_, "Szene");
        mainFbo_->bind(w, h);
        mainFbo_->clearColor(0, 0, 0, 0, 0);
        mainFbo_->clearColor(1, 0, 0, 0, 0);
        mainFbo_->clearDepth(0.0f);
        gl::DepthFunc(gl::GREATER);
        gl::Enable(gl::CULL_FACE);
        gl::CullFace(gl::BACK);
        gl::FrontFace(gl::CCW);
        terrain_->drawMain(*ring_, camAlt);
        gl::Disable(gl::CULL_FACE);
        terrain_->albedo().bind(1);
        terrain_->normals().bind(2);
        vegAlbedo_.bind(3);
        vegNormal_.bind(4);
        if (settings.vegetation) {
            vegMain_->use();
            vegetation_->draw(0);
        }
        if (settings.grass) grass_->draw();
        gl::Enable(gl::CULL_FACE);
        drawDynamic(*dynMain_);
        gl::Disable(gl::CULL_FACE);
    }
    gl::BlitNamedFramebuffer(mainFbo_->id(), depthCopyFbo_->id(), 0, 0, w, h, 0, 0, w, h, gl::DEPTH_BUFFER_BIT, gl::NEAREST);
    gl::Disable(gl::DEPTH_TEST);
    gl::DepthMask(gl::FALSE_);
    depthCopy_.bind(3);

    // ---- 3. SSAO (half resolution) + depth-aware blur
    {
        GpuScope g(timers_, "SSAO");
        if (settings.ssao) {
            aoFbo_->bind(std::max(1, w / 2), std::max(1, h / 2));
            ssao_->use();
            drawFullscreen();
            aoBlurFbo_->bind(std::max(1, w / 2), std::max(1, h / 2));
            ao_.bind(0);
            aoBlur_s_->use().setFloat("u_near", cam.zNear);
            drawFullscreen();
        } else {
            aoBlurFbo_->clearColor(0, 1, 1, 1, 1);
        }
    }

    // ---- 4. resolve: sky, clouds, aerial perspective, ambient * AO
    {
        GpuScope g(timers_, "Resolve/Himmel");
        resolveFbo_->bind(w, h);
        direct_.bind(0);
        ambient_.bind(1);
        aoBlur_.bind(2);
        resolve_->use();
        drawFullscreen();
    }

    // ---- 5. water + particles (forward, over the resolved image)
    {
        GpuScope g(timers_, "Wasser/Partikel");
        gl::BlitNamedFramebuffer(resolveFbo_->id(), sceneCopyFbo_->id(), 0, 0, w, h, 0, 0, w, h, gl::COLOR_BUFFER_BIT, gl::NEAREST);
        resolveFbo_->bind(w, h);
        gl::Enable(gl::DEPTH_TEST);
        gl::DepthFunc(gl::GREATER);
        sceneCopy_.bind(4);
        setBlend(BlendMode::Alpha);
        water_->use().setFloat("u_extent", 1500.0f);
        gl::BindVertexArray(waterVao_);
        gl::DrawElements(gl::TRIANGLES, waterIndices_, gl::UNSIGNED_INT, nullptr);
        gpuStats.drawCalls++;
        if (!particles.empty()) {
            std::vector<float> pd;
            pd.reserve(particles.size() * 8);
            for (const Particle& p : particles)
                pd.insert(pd.end(), {p.pos.x, p.pos.y, p.pos.z, p.size, p.color.x, p.color.y, p.color.z, p.additive ? -p.alpha : p.alpha});
            gl::VertexArrayVertexBuffer(particleVao_, 1, ring_->id(), gl::GLintptr(ring_->push(pd)), 32);
            gl::Enable(gl::BLEND);
            gl::BlendFunc(gl::ONE, gl::ONE_MINUS_SRC_ALPHA);
            particle_->use();
            gl::BindVertexArray(particleVao_);
            gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, gl::GLsizei(particles.size()));
            gpuStats.drawCalls++;
        }
        setBlend(BlendMode::None);
        gl::Disable(gl::DEPTH_TEST);
    }

    // ---- 6. exposure (GPU only), bloom, tone mapping, FXAA
    {
        GpuScope g(timers_, "Post (Bloom/Tonemap/FXAA)");
        lumFbo_->bind(LUM_SIZE, LUM_SIZE);
        resolved_.bind(0);
        luminance_->use();
        drawFullscreen();
        lum_.generateMips();
        lum_.bind(0);
        exposure_.bindImage(0, gl::READ_WRITE);
        exposureCs_->use().setFloat("u_dt", std::min(dt, 0.1f)).setFloat("u_lod", 8.0f).setFloat("u_bias", settings.exposureBias);
        exposureCs_->dispatch(1);
        gl::MemoryBarrier(gl::TEXTURE_FETCH_BARRIER_BIT | gl::SHADER_IMAGE_ACCESS_BARRIER_BIT);

        if (settings.bloom) {
            bloomFbo_[0]->bind(bloom_[0].desc().width, bloom_[0].desc().height);
            resolved_.bind(0);
            exposure_.bind(1);
            prefilter_->use();
            drawFullscreen();
            for (int i = 1; i < BLOOM_LEVELS; ++i) {
                bloomFbo_[size_t(i)]->bind(bloom_[size_t(i)].desc().width, bloom_[size_t(i)].desc().height);
                bloom_[size_t(i - 1)].bind(0);
                down_->use();
                drawFullscreen();
            }
            gl::Enable(gl::BLEND);
            gl::BlendFunc(gl::ONE, gl::ONE);
            for (int i = BLOOM_LEVELS - 1; i > 0; --i) {
                bloomFbo_[size_t(i - 1)]->bind(bloom_[size_t(i - 1)].desc().width, bloom_[size_t(i - 1)].desc().height);
                bloom_[size_t(i)].bind(0);
                up_->use();
                drawFullscreen();
            }
            setBlend(BlendMode::None);
        }
        ldrFbo_->bind(w, h);
        resolved_.bind(0);
        bloom_[0].bind(1);
        exposure_.bind(2);
        tonemap_->use().setFloat("u_bloomStrength", settings.bloom ? 0.08f : 0.0f).setFloat("u_time", ubo.camPos.w);
        drawFullscreen();

        gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
        gl::Viewport(0, 0, w, h);
        ldr_.bind(0);
        fxaa_->use().setInt("u_enabled", settings.fxaa ? 1 : 0);
        drawFullscreen();
    }
    gl::BindVertexArray(0);
    gl::DepthMask(gl::TRUE_);
    ring_->endFrame();

    stats_.terrainNodes = terrain_->nodeCount();
    stats_.vegetationInstances = vegetation_->instanceCount();
    stats_.vegetationCells = vegetation_->cellCount();
    cpu_.endFrame();
}

}  // namespace mm
