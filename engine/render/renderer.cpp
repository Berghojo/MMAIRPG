#include "engine/render/renderer.hpp"

#include <string>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/render/shaders_mesh.hpp"
#include "engine/render/shaders_city.hpp"  // CITY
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

namespace {
// Ground telegraphs: one quad per marker, shape and fill evaluated per pixel, drawn additively.
const std::string MARKER_VS = glsl::HEADER + R"(
uniform vec4 u_m0;  // centre xyz, extent
out vec2 v_local;
void main() {
  vec2 c = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, 1.0))[gl_VertexID];
  v_local = c * u_m0.w;
  gl_Position = u_viewProj * vec4(u_m0.xyz + vec3(v_local.x, 0.06, v_local.y), 1.0);
}
)";
const std::string MARKER_FS = glsl::HEADER + R"(
uniform vec4 u_m0;  // centre xyz, outer radius
uniform vec4 u_m1;  // shape, inner radius, half angle, yaw
uniform vec4 u_m2;  // colour rgb, progress
in vec2 v_local;
layout(location = 0) out vec4 o_color;
void main() {
  float R = u_m0.w, r = length(v_local);
  int shape = int(u_m1.x + 0.5);
  float ang = abs(mod(atan(v_local.x, v_local.y) - u_m1.w + 3.14159265, 6.2831853) - 3.14159265);
  float px = fwidth(r) * 1.5;
  // signed distance to the shape boundary in metres (negative inside)
  float d = r - R;
  if (shape == 1) d = max(d, u_m1.y - r);
  if (shape == 2) d = max(d, (ang - u_m1.z) * max(r, 0.5));
  if (d > px) discard;
  float inside = smoothstep(px, -px, d);
  float edge = smoothstep(0.18, 0.0, abs(d)) * inside + smoothstep(px, 0.0, abs(d));
  // fill sweeps outwards (inwards for rings) as the attack winds up
  float k = shape == 1 ? (R - r) / max(R - u_m1.y, 0.01) : r / R;
  float fill = step(k, u_m2.w) * inside;
  float front = smoothstep(0.06, 0.0, abs(k - u_m2.w)) * inside;
  float a = 0.07 * inside + 0.16 * fill + 0.9 * edge + 0.8 * front;
  o_color = vec4(u_m2.rgb * a, 0.0);  // additive with the particle blend (ONE, ONE_MINUS_SRC_ALPHA)
}
)";
}  // namespace

Renderer::Renderer(JobSystem& jobs, const Heightfield& hf, MeshPool& meshes, MaterialArrays terrainMaterials,
                   MaterialArrays vegetationMaterials, std::vector<VegetationType> vegTypes, std::vector<PlacementRule> rules)
    : hf_(hf), meshes_(meshes), vegMaterials_(std::move(vegetationMaterials)) {
    gl::ClipControl(gl::LOWER_LEFT, gl::ZERO_TO_ONE);  // reverse-Z with [0,1] depth
    terrain_ = std::make_unique<TerrainRenderer>(hf, std::move(terrainMaterials));
    vegetation_ = std::make_unique<VegetationSystem>(jobs, hf, meshes, std::move(vegTypes), std::move(rules));
    grass_ = std::make_unique<GrassSystem>();
    atmosphere_ = std::make_unique<Atmosphere>();
    gaslight_ = std::make_unique<Gaslight>();  // GASLIGHT
    ring_ = std::make_unique<RingBuffer>(8u << 20, 3);

    createShadowMap(settings.shadowSize);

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
    marker_ = std::make_unique<Shader>(MARKER_VS, MARKER_FS, "ground-marker");
    vegMain_ = std::make_unique<Shader>(vegetationVS(false), VEGETATION_FS, "vegetation");
    vegShadow_ = std::make_unique<Shader>(vegetationVS(true), VEGETATION_SHADOW_FS, "vegetation-shadow");
    dynMain_ = std::make_unique<Shader>(dynamicVS(false), DYNAMIC_FS, "dynamic");
    dynShadow_ = std::make_unique<Shader>(dynamicVS(true), EMPTY_FS, "dynamic-shadow");
    dynShadowHair_ = std::make_unique<Shader>(dynamicVS(true), DYNAMIC_SHADOW_FS, "dynamic-shadow-hair");
    {  // hair fringe: the same shader, blended, keeping only the strand ends below the opaque cut
        std::string fs = DYNAMIC_FS;
        fs.insert(fs.find('\n') + 1, "#define HAIR_FRINGE\n");
        dynHairFringe_ = std::make_unique<Shader>(dynamicVS(false), fs, "dynamic-hair-fringe");
    }

    gl::CreateVertexArrays(1, &emptyVao_);
    // dynamic meshes: pool vertices + per-instance attributes from the ring buffer (binding 1)
    gl::CreateVertexArrays(1, &dynVao_);
    gl::VertexArrayVertexBuffer(dynVao_, 0, meshes_.vbo(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(dynVao_, meshes_.ibo());
    setupMeshVertexFormat(dynVao_);
    gl::VertexArrayBindingDivisor(dynVao_, 1, 1);
    for (gl::GLuint a = 5; a <= 11; ++a) {
        gl::EnableVertexArrayAttrib(dynVao_, a);
        gl::VertexArrayAttribFormat(dynVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 5) * 16);
        gl::VertexArrayAttribBinding(dynVao_, a, 1);
    }
    for (gl::GLuint a = 14; a <= 15; ++a) {  // lipstick, surface relief (after the skin influences at 12, 13)
        gl::EnableVertexArrayAttrib(dynVao_, a);
        gl::VertexArrayAttribFormat(dynVao_, a, 4, gl::FLOAT, gl::FALSE_, (a - 7) * 16);
        gl::VertexArrayAttribBinding(dynVao_, a, 1);
    }
    // skin influences: second per-vertex stream, indexed like the pool's vertex buffer
    gl::VertexArrayVertexBuffer(dynVao_, 2, meshes_.skinVbo(), 0, sizeof(SkinInfluence));
    gl::EnableVertexArrayAttrib(dynVao_, 12);
    gl::VertexArrayAttribIFormat(dynVao_, 12, 4, gl::UNSIGNED_BYTE, 0);
    gl::VertexArrayAttribBinding(dynVao_, 12, 2);
    gl::EnableVertexArrayAttrib(dynVao_, 13);
    gl::VertexArrayAttribFormat(dynVao_, 13, 4, gl::UNSIGNED_BYTE, gl::TRUE_, 4);
    gl::VertexArrayAttribBinding(dynVao_, 13, 2);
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

size_t Renderer::materialBytes() const {
    return terrain_->materials().bytes + vegMaterials_.bytes + charMaterials_.bytes + cityMaterials_.bytes + underMaterials_.bytes;
}

void Renderer::setCharacterMaterials(MaterialArrays m) {
    charMaterials_ = std::move(m);
    int mask = 0;
    for (int i = 0; i < std::min(charMaterials_.layers, 16); ++i) mask |= charMaterials_.tileMetres[i] > 0.0f ? 1 << i : 0;
    for (Shader* s : {dynMain_.get(), dynHairFringe_.get()}) s->use().setInt("u_cScanMask", mask);
}

// SCANS: undercity photo scans for DYNAMIC_FS types 5/6
void Renderer::setUndercityMaterials(MaterialArrays m) {
    underMaterials_ = std::move(m);
    for (Shader* s : {dynMain_.get(), dynHairFringe_.get()}) {
        s->use().setInt("u_uLayers", underMaterials_.layers);
        for (int i = 0; i < 8; ++i) s->setFloat(("u_uTile[" + std::to_string(i) + "]").c_str(), underMaterials_.tileMetres[i]);
    }
}

// CITY: static props of the steam city
void Renderer::setCity(std::vector<StaticPropType> types, const std::vector<StaticInstance>& instances, MaterialArrays materials) {
    city_ = std::make_unique<StaticProps>(meshes_, std::move(types), instances);
    cityMaterials_ = std::move(materials);
    cityMain_ = std::make_unique<Shader>(shaders::cityVS(false), shaders::CITY_FS, "city");
    cityMain_->use();
    for (int i = 0; i < 8; ++i) cityMain_->setFloat(("u_cityTile[" + std::to_string(i) + "]").c_str(), cityMaterials_.tileMetres[i]);
    cityShadow_ = std::make_unique<Shader>(shaders::cityVS(true), shaders::EMPTY_FS, "city-shadow");
}

Renderer::~Renderer() {
    const gl::GLuint vaos[] = {emptyVao_, dynVao_, particleVao_, waterVao_};
    gl::DeleteVertexArrays(4, vaos);
    gl::DeleteBuffers(1, &quad_);
}

// cascaded shadow map: one depth array, one framebuffer per layer
void Renderer::createShadowMap(int size) {
    shadowSize_ = std::clamp(size, 256, 8192);
    TextureDesc sd;
    sd.width = sd.height = shadowSize_;
    sd.layers = CASCADES;
    sd.format = gl::DEPTH_COMPONENT32F;
    sd.shadowCompare = true;
    shadowMap_ = GpuTexture(sd);
    for (int i = 0; i < CASCADES; ++i) {
        shadowFbo_[size_t(i)] = std::make_unique<FrameTarget>();
        shadowFbo_[size_t(i)]->attachDepth(shadowMap_, i);
        shadowFbo_[size_t(i)]->setDrawBuffer(false);
    }
    forceCascades_ = true;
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
    ldr_ = makeTarget(w, h, gl::RGBA16F);  // GASLIGHT: quantised to 8 bit (dithered) only at output resolution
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
    const int active = std::clamp(settings.shadowCascades, 1, CASCADES);
    if (active != activeCascades_) forceCascades_ = true;
    activeCascades_ = active;
    float start = n;
    for (int i = 0; i < active; ++i) {
        const float k = float(i + 1) / float(active);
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
        const float half = float(shadowSize_) / 2.0f;
        m(0, 3) += (std::round(o.x * half) - o.x * half) / half;
        m(1, 3) += (std::round(o.y * half) - o.y * half) / half;
        cascadeMat_[size_t(i)] = m;
        cascadeEnd_[size_t(i)] = end;
        cascadeTexel_[size_t(i)] = 2 * radius / float(shadowSize_);
        cascadeFrustum_[size_t(i)] = Frustum::fromMatrix(m);
        stats_.cascadesUpdated |= 1 << i;
    }
    // unused cascades collapse onto the last active one, so the shader never selects them
    for (int i = active; i < CASCADES; ++i) {
        cascadeEnd_[size_t(i)] = cascadeEnd_[size_t(active - 1)];
        cascadeMat_[size_t(i)] = cascadeMat_[size_t(active - 1)];
        cascadeTexel_[size_t(i)] = cascadeTexel_[size_t(active - 1)];
    }
    forceCascades_ = false;
}

void Renderer::drawFullscreen() {
    gl::BindVertexArray(emptyVao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gpuStats.drawCalls++;
}

void Renderer::render(Camera& cam, const Environment& env, float dt, const std::vector<DynamicInstance>& dynamic,
                      const std::vector<Particle>& particles, int outW, int outH) {
    cpu_.beginFrame();
    gpuStats.reset();
    timers_.beginFrame();
    ++frame_;
    // everything up to the final pass runs at the internal resolution
    const float scale = std::clamp(settings.renderScale, 0.25f, 1.0f);
    const int w = std::max(16, int(std::lround(float(outW) * scale))), h = std::max(16, int(std::lround(float(outH) * scale)));
    if (settings.shadowSize != shadowSize_) createShadowMap(settings.shadowSize);
    grass_->radius = settings.grassRadius;
    grass_->nearRadius = settings.grassNearRadius;
    grass_->cell = settings.grassCell;
    terrain_->detail = settings.terrainDetail;
    terrain_->parallaxRange = settings.terrainParallax;  // HIRES
    vegetation_->lodScale = settings.vegetationLod;
    vegetation_->distanceScale = settings.vegetationDistance;
    vegetation_->shadowLod1 = settings.vegetationShadowLod1;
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
    // double: a float accumulator loses the frame step after hours (ULP 8 ms at 18 h) and the wind stutters
    static double time = 0;
    time += double(dt);
    ubo.camPos.w = float(std::fmod(time, 3600.0));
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
    // ---- GASLIGHT: cluster grid, haze and weather of this frame
    gaslight_->configure(settings.gaslight, env.haze);
    const bool gasLights = gaslight_->lightsActive(dynamicLights.size(), env.lampLevel);
    const bool gasHaze = gasLights && gaslight_->hazeActive();
    {
        const ClusterGrid& cg = gaslight_->grid();
        ubo.lightGrid = {float(cg.nx), float(cg.ny), float(cg.nz), gasLights ? float(gaslight_->stride()) : 0.0f};
        ubo.lightDepth = {cg.near, cg.far, float(cg.nz) / std::log2(cg.far / cg.near), gasHaze ? float(gaslight_->hazeSub()) : 0.0f};
        ubo.weather = {std::clamp(env.wetness, 0.0f, 1.0f), env.haze, float(gaslight_->hazeTile()), 0};
        ubo.fogTint = v4(env.fogTint, 0);
        ubo.fog.x *= env.fogDensity;
    }
    // ---- GASLIGHT end
    const size_t uboOff = ring_->push(&ubo, sizeof(ubo));
    gl::BindBufferRange(gl::UNIFORM_BUFFER, 0, ring_->id(), gl::GLintptr(uboOff), sizeof(FrameUbo));
    {  // CITY: flat district ground, read by Heightfield::glsl() (terrain, grass, water, resolve)
        const Heightfield::Plateau& pl = hf_.plateau;
        const float plateau[8] = {pl.x0, pl.z0, pl.x1, pl.z1, pl.height, pl.blend, 0, 0};
        gl::BindBufferRange(gl::UNIFORM_BUFFER, Heightfield::PLATEAU_UBO, ring_->id(), gl::GLintptr(ring_->push(plateau, sizeof(plateau))),
                            sizeof(plateau));
    }

    // dynamic instances grouped by mesh
    struct DynGpu {
        Mat4 m;
        Vec4 albedoRough, material, skin, lips, surface;
    };
    std::vector<const DynamicInstance*> sorted;
    for (const DynamicInstance& d : dynamic) sorted.push_back(&d);
    // hair (material 12) last: shadows and the blended fringe draw it as a range of its own
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) {
        return std::pair(a->material == 12, a->mesh.firstIndex) < std::pair(b->material == 12, b->mesh.firstIndex);
    });
    std::vector<DynGpu> dynData;
    for (const DynamicInstance* d : sorted) {
        // skin detail: layer, brow opacity, brow colour packed as 3x8 bit sqrt(linear) (exact in a float)
        const bool detail = d->detailLayer >= 0 && d->detailLayer < (d->material == 12 ? hairLayers_ : skinLayers_);
        auto q = [](float c) { return uint32_t(std::lround(std::sqrt(std::clamp(c, 0.0f, 1.0f)) * 255.0f)); };
        const uint32_t brow = q(d->browColour.x) | q(d->browColour.y) << 8 | q(d->browColour.z) << 16;
        // surface relief: layer (< 0 none), scale, strength, 1 if the body relief map has this detail layer
        const bool relief = d->surfaceLayer >= 0 && d->surfaceLayer < charMaterials_.layers;
        const bool bodyRelief = detail && d->material != 12 && d->detailLayer < skinNormalLayers_;
        dynData.push_back({d->model, v4(d->albedo, d->roughness), {d->metallic, d->emissive, float(d->material), d->seed},
                           {float(d->boneBase), detail ? float(d->detailLayer) : -1.0f, d->brows, float(brow)},
                           v4(d->lipColour, d->lips),
                           {relief ? float(d->surfaceLayer) : -1.0f, d->surfaceScale, d->surfaceDepth, bodyRelief ? 1.0f : 0.0f}});
    }
    stats_.dynamicInstances = dynData.size();
    // one indirect command per distinct mesh -> every pass draws all dynamic meshes with ONE call
    struct DrawCmd {
        uint32_t count, instanceCount, firstIndex;
        int32_t baseVertex;
        uint32_t baseInstance;
    };
    std::vector<DrawCmd> dynCmds;
    int64_t dynTris = 0, hairTris = 0;
    size_t hairCmd = 0;  // first command of the hair range
    for (size_t i = 0; i < sorted.size();) {
        size_t j = i;
        const bool hair = sorted[i]->material == 12;
        while (j < sorted.size() && sorted[j]->mesh.firstIndex == sorted[i]->mesh.firstIndex && (sorted[j]->material == 12) == hair) ++j;
        const MeshHandle& m = sorted[i]->mesh;
        if (!hair) hairCmd = dynCmds.size() + 1;
        dynCmds.push_back({m.indexCount, uint32_t(j - i), m.firstIndex, m.baseVertex, uint32_t(i)});
        (hair ? hairTris : dynTris) += int64_t(m.indexCount / 3) * int64_t(j - i);
        i = j;
    }
    size_t dynCmdOffset = 0;
    if (!dynData.empty()) {
        gl::VertexArrayVertexBuffer(dynVao_, 1, ring_->id(), gl::GLintptr(ring_->push(dynData)), sizeof(DynGpu));
        dynCmdOffset = ring_->push(dynCmds);
    }
    // bone palette for skinned instances (binding 4 is reserved for it; compute passes use 0..3)
    if (bones.empty()) bones.push_back(Mat4{});
    const size_t bonesBytes = bones.size() * sizeof(Mat4);
    gl::BindBufferRange(gl::SHADER_STORAGE_BUFFER, 4, ring_->id(), gl::GLintptr(ring_->push(bones.data(), bonesBytes)), gl::GLsizeiptr(bonesBytes));
    // commands [first, last) of the dynamic meshes; [0, hairCmd) is everything but the hair
    auto drawDynamic = [&](Shader& s, size_t first, size_t last, int64_t tris) {
        if (first >= last) return;
        s.use();
        gl::BindVertexArray(dynVao_);
        gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, ring_->id());
        gl::MultiDrawElementsIndirect(gl::TRIANGLES, gl::UNSIGNED_INT, reinterpret_cast<const void*>(dynCmdOffset + first * sizeof(DrawCmd)),
                                      gl::GLsizei(last - first), sizeof(DrawCmd));
        gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, 0);
        gpuStats.drawCalls++;
        gpuStats.triangles += tris;
    };

    // ---------------------------------------------------------------- GPU
    {
        GpuScope g(timers_, "Atmosphaere");
        stats_.skyUpdated = atmosphere_->update(env.sunDir);
    }
    atmosphere_->lut().bind(7);
    gaslight_->bindEmpty();  // GASLIGHT: SSBO 7/8 + haze unit 15 always valid
    if (gasLights) {
        GpuScope g(timers_, "Gaslicht (Compute)");
        gaslight_->buildClusters(*ring_, cam.frustum, dynamicLights, env.lampLevel);
    }
    stats_.gaslight = gasLights ? gaslight_->stats() : GaslightStats{};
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
    const bool drawCity = city_ && settings.city;
    if (drawCity) {  // CITY
        GpuScope g(timers_, "Stadt (Compute)");
        Frustum views[1 + CASCADES];
        float maxd[1 + CASCADES];
        views[0] = cam.frustum;
        maxd[0] = 1e9f;
        for (int i = 0; i < CASCADES; ++i) {  // no distance cap: tall far casters reach into near cascades at a low sun
            views[i + 1] = cascadeFrustum_[size_t(i)];
            maxd[i + 1] = 1e9f;
        }
        city_->cull(views, maxd, 1 + CASCADES, cam.eye);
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
        vegMaterials_.albedo.bind(3);
        if (hairLayers_ > 0) hair_.bind(10);
        for (int i = 0; i < CASCADES; ++i) {
            if (!(stats_.cascadesUpdated & (1 << i))) continue;
            shadowFbo_[size_t(i)]->bind(shadowSize_, shadowSize_);
            shadowFbo_[size_t(i)]->clearDepth(1.0f);
            const float* lm = cascadeMat_[size_t(i)].data();
            terrain_->drawShadow(*ring_, cascadeFrustum_[size_t(i)], cascadeMat_[size_t(i)], camAlt);
            if (settings.vegetation && i < settings.vegetationShadowCascades) {
                vegShadow_->use().setMat4("u_lightViewProj", lm);
                vegetation_->draw(i + 1);
            }
            if (drawCity) {  // CITY
                cityShadow_->use().setMat4("u_lightViewProj", lm);
                city_->draw(i + 1);
            }
            dynShadow_->use().setMat4("u_lightViewProj", lm);
            drawDynamic(*dynShadow_, 0, hairCmd, dynTris);  // depth only
            dynShadowHair_->use().setMat4("u_lightViewProj", lm);
            drawDynamic(*dynShadowHair_, hairCmd, dynCmds.size(), hairTris);  // strands cut out
        }
        gl::Disable(gl::POLYGON_OFFSET_FILL);
        gl::Disable(gl::DEPTH_CLAMP);
    }
    shadowMap_.bind(6);
    if (gaslight_->steamActive()) {  // GASLIGHT: steam pool (needs shadows + sky)
        GpuScope g(timers_, "Dampf (Compute)");
        gaslight_->simulateSteam(dt);
    }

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
        terrain_->materials().albedo.bind(1);
        terrain_->materials().normal.bind(2);
        terrain_->materials().aux.bind(8);
        vegMaterials_.albedo.bind(3);
        vegMaterials_.normal.bind(4);
        vegMaterials_.aux.bind(9);
        if (skinLayers_ > 0) skinDetail_.bind(5);
        if (skinNormalLayers_ > 0) skinNormal_.bind(11);
        if (charMaterials_.layers > 0) {
            charMaterials_.albedo.bind(12);
            charMaterials_.normal.bind(13);
            charMaterials_.aux.bind(14);
        }
        if (underMaterials_.layers > 0) {  // SCANS: undercity works
            underMaterials_.albedo.bind(19);
            underMaterials_.normal.bind(20);
            underMaterials_.aux.bind(21);
        }
        if (hairLayers_ > 0) hair_.bind(10);
        // opaque characters and ruins first: early depth rejection then skips the terrain, grass and
        // foliage they cover (a dungeon platform hides a lot of expensively shaded ground)
        drawDynamic(*dynMain_, 0, dynCmds.size(), dynTris + hairTris);
        if (drawCity) {  // CITY: buildings occlude most of the terrain and grass in the district
            cityMaterials_.albedo.bind(16);
            cityMaterials_.normal.bind(17);
            cityMaterials_.aux.bind(18);
            cityMain_->use();
            city_->draw(0);
        }
        terrain_->drawMain(*ring_, camAlt);
        gl::Disable(gl::CULL_FACE);
        if (settings.vegetation) {
            vegMain_->use();
            vegetation_->draw(0);
        }
        if (settings.grass) grass_->draw();
        if (hairCmd < dynCmds.size()) {  // soft hair ends over the finished opaque scene (no depth writes)
            gl::Enable(gl::BLEND);
            gl::BlendFuncSeparate(gl::SRC_ALPHA, gl::ONE_MINUS_SRC_ALPHA, gl::ZERO, gl::ONE);
            gl::DepthMask(gl::FALSE_);
            gl::Enable(gl::CULL_FACE);
            drawDynamic(*dynHairFringe_, hairCmd, dynCmds.size(), hairTris);
            gl::Disable(gl::CULL_FACE);
            gl::DepthMask(gl::TRUE_);
            gl::Disable(gl::BLEND);
        }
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

    if (gasHaze) {  // GASLIGHT: lamp haze volume
        GpuScope g(timers_, "Gaslicht-Dunst");
        gaslight_->buildHaze();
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
        if (!markers.empty()) {
            gl::Enable(gl::BLEND);
            gl::BlendFunc(gl::ONE, gl::ONE_MINUS_SRC_ALPHA);
            gl::DepthMask(gl::FALSE_);
            marker_->use();
            gl::BindVertexArray(emptyVao_);
            for (const GroundMarker& m : markers) {
                marker_->setVec4("u_m0", m.center.x, m.center.y, m.center.z, m.radius)
                    .setVec4("u_m1", float(m.shape), m.inner, m.halfAngle, m.yaw)
                    .setVec4("u_m2", m.color.x, m.color.y, m.color.z, std::clamp(m.progress, 0.0f, 1.0f));
                gl::DrawArrays(gl::TRIANGLE_STRIP, 0, 4);
                gpuStats.drawCalls++;
            }
        }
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
    if (gaslight_->steamActive()) {  // GASLIGHT: steam plumes (WBOIT, optionally half resolution)
        GpuScope g(timers_, "Dampf");
        depthCopy_.bind(3);
        gaslight_->drawSteam(w, h, resolveFbo_->id(), emptyVao_);
        gl::DepthMask(gl::FALSE_);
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
        exposureCs_->use().setFloat("u_dt", std::min(dt, 0.1f)).setFloat("u_lod", 8.0f).setFloat("u_bias", settings.exposureBias)
            .setFloat("u_key", 0.14f * (1.0f - 0.55f * night));  // GASLIGHT: darker night key, lamps read as pools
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
        gl::Viewport(0, 0, outW, outH);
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

const char* qualityName(Quality q) {
    switch (q) {
        case Quality::Potato: return "potato";
        case Quality::Low: return "low";
        case Quality::Medium: return "medium";
        case Quality::High: return "high";
        case Quality::Ultra: return "ultra";
    }
    return "high";
}

bool parseQuality(const std::string& s, Quality& q) {
    for (Quality c : {Quality::Potato, Quality::Low, Quality::Medium, Quality::High, Quality::Ultra})
        if (s == qualityName(c)) {
            q = c;
            return true;
        }
    return false;
}

RenderSettings RenderSettings::preset(Quality q) {
    RenderSettings s;  // defaults = High
    switch (q) {
        case Quality::Potato:
            s.renderScale = 0.5f;
            s.shadowCascades = 2;
            s.shadowSize = 1024;
            s.vegetationShadowCascades = 1;
            s.shadowDistance = 70.0f;
            s.ssao = false;
            s.bloom = false;
            s.terrainDetail = false;
            s.grassRadius = 16.0f, s.grassNearRadius = 6.0f, s.grassCell = 0.24f;
            s.vegetationLod = 0.35f, s.vegetationDistance = 0.6f, s.vegetationShadowLod1 = true;
            s.gaslight = {16, 100.0f, 64, 4, 2, 2048, true};  // GASLIGHT
            break;
        case Quality::Low:
            s.renderScale = 0.67f;
            s.shadowCascades = 3;
            s.shadowSize = 1024;
            s.vegetationShadowCascades = 2;
            s.shadowDistance = 120.0f;
            s.ssao = false;
            s.terrainDetail = false;
            s.grassRadius = 24.0f, s.grassNearRadius = 8.0f, s.grassCell = 0.2f;
            s.vegetationLod = 0.55f, s.vegetationDistance = 0.75f, s.vegetationShadowLod1 = true;
            s.gaslight = {20, 120.0f, 96, 5, 2, 4096, true};  // GASLIGHT
            break;
        case Quality::Medium:
            s.renderScale = 0.85f;
            s.shadowSize = 1536;
            s.vegetationShadowCascades = 3;
            s.shadowDistance = 180.0f;
            s.grassRadius = 30.0f, s.grassNearRadius = 10.0f, s.grassCell = 0.17f;
            s.vegetationLod = 0.8f, s.vegetationShadowLod1 = true;
            s.gaslight = {24, 150.0f, 128, 6, 2, 8192, true};  // GASLIGHT
            break;
        case Quality::High: break;
        case Quality::Ultra:
            s.shadowSize = 4096;
            s.shadowDistance = 300.0f;
            s.gaslight = {32, 250.0f, 192, 10, 3, 16384, false};  // GASLIGHT
            break;
    }
    {  // ---- HIRES: material texture VRAM budget (MiB) and streaming upload per frame (MiB). Every preset keeps the
       // full 2K terrain/vegetation/character sets (~300 MiB); only 4K (ultra/ files) or extra sets are trimmed.
        constexpr int budget[] = {512, 640, 1024, 1536, 3072}, upload[] = {8, 12, 16, 24, 32};
        s.textureBudgetMB = budget[int(q)];
        s.textureUploadMB = upload[int(q)];
        constexpr float parallax[] = {0.0f, 0.0f, 10.0f, 16.0f, 24.0f};
        s.terrainParallax = parallax[int(q)];
    }
    return s;
}

}  // namespace mm
