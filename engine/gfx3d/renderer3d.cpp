#include "engine/gfx3d/renderer3d.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/core/math.hpp"
#include "engine/gfx3d/shaders3d.hpp"

namespace mm {
namespace {
constexpr int BOX_FLOATS = 17;  // mat4 + packed colour
constexpr int PARTICLE_FLOATS = 5;
constexpr int BLOOM_LEVELS = 5;
}  // namespace

Renderer3D::Renderer3D(World& world, const SpriteAtlas& atlas, ChunkMesher& mesher)
    : world_(world), atlas_(atlas), mesher_(mesher), infoData_(size_t(INFO_SIZE) * INFO_SIZE * 4) {
    using namespace shaders3d;
    textures_ = std::make_unique<TextureArray>(atlas);
    terrain_ = std::make_unique<Shader>(TERRAIN_VS, TERRAIN_FS, "terrain");
    water_ = std::make_unique<Shader>(TERRAIN_VS, WATER_FS, "water");
    box_ = std::make_unique<Shader>(BOX_VS, BOX_FS, "box");
    shadowTerrain_ = std::make_unique<Shader>(SHADOW_TERRAIN_VS, SHADOW_TERRAIN_FS, "shadow-terrain");
    shadowBox_ = std::make_unique<Shader>(SHADOW_BOX_VS, EMPTY_FS, "shadow-box");
    particle_ = std::make_unique<Shader>(PARTICLE_VS, PARTICLE_FS, "particle");
    sky_ = std::make_unique<Shader>(FULLSCREEN_VS, SKY_FS, "sky");
    prefilter_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_PREFILTER_FS, "bloom-prefilter");
    down_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_DOWN_FS, "bloom-down");
    up_ = std::make_unique<Shader>(FULLSCREEN_VS, BLOOM_UP_FS, "bloom-up");
    composite_ = std::make_unique<Shader>(FULLSCREEN_VS, COMPOSITE_FS, "composite");

    shadowMap_ = std::make_unique<Framebuffer>(settings.shadowMapSize, settings.shadowMapSize, 0, Framebuffer::Depth::ShadowTexture);
    hdr_ = std::make_unique<Framebuffer>(4, 4, gl::RGBA16F, Framebuffer::Depth::Renderbuffer);
    for (int i = 0; i < BLOOM_LEVELS; ++i) bloom_.push_back(std::make_unique<Framebuffer>(4 >> 1, 4 >> 1, gl::RGBA16F, Framebuffer::Depth::None));
    info_ = std::make_unique<Texture>(INFO_SIZE, INFO_SIZE, TexFormat::RGBA8, TexFilter::Linear, infoData_.data());
    world.onTileChanged([this](const TileChange&) { infoDirty_ = true; });

    quad_ = createUnitQuad();
    gl::GenVertexArrays(1, &emptyVao_);

    // unit cube (-0.5..0.5) with face normals for entity boxes
    std::vector<float> cv;
    std::vector<uint32_t> ci;
    MeshBuilder mb;
    mb.box({-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}, QuadStyle{});
    for (const Vertex3D& v : mb.vertices) cv.insert(cv.end(), {v.px, v.py, v.pz, v.nx / 127.f, v.ny / 127.f, v.nz / 127.f});
    gl::GenVertexArrays(1, &cubeVao_);
    gl::BindVertexArray(cubeVao_);
    gl::GenBuffers(1, &cubeVbo_);
    gl::BindBuffer(gl::ARRAY_BUFFER, cubeVbo_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(cv.size() * 4), cv.data(), gl::STATIC_DRAW);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 3, gl::FLOAT, gl::FALSE_, 24, nullptr);
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 3, gl::FLOAT, gl::FALSE_, 24, reinterpret_cast<const void*>(12));
    gl::GenBuffers(1, &cubeIbo_);
    gl::BindBuffer(gl::ELEMENT_ARRAY_BUFFER, cubeIbo_);
    gl::BufferData(gl::ELEMENT_ARRAY_BUFFER, gl::GLsizeiptr(mb.indices.size() * 4), mb.indices.data(), gl::STATIC_DRAW);
    gl::GenBuffers(1, &boxInstances_);
    gl::BindBuffer(gl::ARRAY_BUFFER, boxInstances_);
    for (int c = 0; c < 4; ++c) {
        gl::EnableVertexAttribArray(gl::GLuint(2 + c));
        gl::VertexAttribPointer(gl::GLuint(2 + c), 4, gl::FLOAT, gl::FALSE_, BOX_FLOATS * 4, reinterpret_cast<const void*>(size_t(c) * 16));
        gl::VertexAttribDivisor(gl::GLuint(2 + c), 1);
    }
    gl::EnableVertexAttribArray(6);
    gl::VertexAttribPointer(6, 4, gl::UNSIGNED_BYTE, gl::TRUE_, BOX_FLOATS * 4, reinterpret_cast<const void*>(64));
    gl::VertexAttribDivisor(6, 1);

    // camera-facing particle quads
    gl::GenVertexArrays(1, &particleVao_);
    gl::BindVertexArray(particleVao_);
    bindUnitQuad(quad_);
    gl::GenBuffers(1, &particleVbo_);
    gl::BindBuffer(gl::ARRAY_BUFFER, particleVbo_);
    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 4, gl::FLOAT, gl::FALSE_, PARTICLE_FLOATS * 4, nullptr);
    gl::VertexAttribDivisor(1, 1);
    gl::EnableVertexAttribArray(2);
    gl::VertexAttribPointer(2, 4, gl::UNSIGNED_BYTE, gl::TRUE_, PARTICLE_FLOATS * 4, reinterpret_cast<const void*>(16));
    gl::VertexAttribDivisor(2, 1);
    gl::BindVertexArray(0);
}

Renderer3D::~Renderer3D() {
    meshes_.clear();
    const gl::GLuint bufs[] = {cubeVbo_, cubeIbo_, boxInstances_, particleVbo_, quad_};
    gl::DeleteBuffers(5, bufs);
    const gl::GLuint vaos[] = {emptyVao_, cubeVao_, particleVao_};
    gl::DeleteVertexArrays(3, vaos);
}

Renderer3D::ChunkMesh* Renderer3D::ensure(int cx, int cz, bool allowBuild) {
    const Chunk& chunk = world_.getChunk(cx, cz);
    auto it = meshes_.find(chunk.key());
    const bool stale = it == meshes_.end() || it->second.version != chunk.version || it->second.uid != chunk.uid;
    if (stale && allowBuild) {
        ChunkMesh& m = meshes_[chunk.key()];
        mesher_.build(chunk, scratch_);
        if (!m.opaque) {
            m.opaque = std::make_unique<GpuMesh>();
            m.water = std::make_unique<GpuMesh>();
        }
        m.opaque->upload(scratch_.opaque);
        m.water->upload(scratch_.water);
        m.lights = scratch_.lights;
        m.version = chunk.version;
        m.uid = chunk.uid;
        m.minY = scratch_.minY;
        m.maxY = scratch_.maxY;
        stats_.chunksBuilt++;
        it = meshes_.find(chunk.key());
    }
    if (it == meshes_.end()) return nullptr;
    it->second.lastUsed = frame_;
    return &it->second;
}

void Renderer3D::collectTileLights(double x, double z, double radius, std::vector<Light3D>& out) const {
    const int r = int(std::ceil(radius / CHUNK_SIZE)) + 1;
    const int ccx = chunkOf(int(std::floor(x))), ccz = chunkOf(int(std::floor(z)));
    for (int cz = ccz - r; cz <= ccz + r; ++cz)
        for (int cx = ccx - r; cx <= ccx + r; ++cx) {
            auto it = meshes_.find(chunkKey(cx, cz));
            if (it == meshes_.end()) continue;
            for (const Light3D& l : it->second.lights)
                if (std::abs(l.x - x) < radius && std::abs(l.z - z) < radius) out.push_back(l);
        }
}

void Renderer3D::updateTileInfo(int fx, int fz) {
    const int half = INFO_SIZE / 2;
    const bool recenter = !hasInfo_ || std::abs(fx - (infoOriginX_ + half)) > 24 || std::abs(fz - (infoOriginZ_ + half)) > 24;
    const bool fovChanged = fov && fov->version() != lastFovVersion_;
    if (!recenter && !fovChanged && !infoDirty_) return;
    if (recenter) {
        infoOriginX_ = fx - half;
        infoOriginZ_ = fz - half;
        hasInfo_ = true;
    }
    infoDirty_ = false;
    lastFovVersion_ = fov ? fov->version() : ~0u;
    const TileRegistry& reg = world_.registry();
    const FieldOfView* f = settings.fogOfWar ? fov : nullptr;
    for (int y = 0; y < INFO_SIZE;) {
        const int wz = infoOriginZ_ + y;
        const int rows = std::min(INFO_SIZE - y, CHUNK_SIZE - (wz & CHUNK_MASK));
        for (int x = 0; x < INFO_SIZE;) {
            const int wx = infoOriginX_ + x;
            const int cols = std::min(INFO_SIZE - x, CHUNK_SIZE - (wx & CHUNK_MASK));
            const Chunk& chunk = world_.getChunk(chunkOf(wx), chunkOf(wz));
            for (int j = 0; j < rows; ++j)
                for (int i = 0; i < cols; ++i) {
                    const int ci = localIndex(wx + i, wz + j);
                    uint8_t* o = &infoData_[(size_t(y + j) * INFO_SIZE + size_t(x + i)) * 4];
                    o[0] = reg.opaque[chunk.tiles[size_t(ci)]] ? 255 : 0;
                    o[1] = !f || f->isVisible(wx + i, wz + j) ? 255 : 0;
                    o[2] = chunk.roof[size_t(ci)];
                    o[3] = !f || (*chunk.explored)[size_t(ci)] ? 255 : 0;
                }
            x += cols;
        }
        y += rows;
    }
    info_->upload(infoData_.data());
}

void Renderer3D::setLighting(Shader& s, const Camera3D& cam, const Environment& env) {
    const Vec3 eye = cam.eye();
    const float lum = 0.3f * env.ambientSky.x + 0.59f * env.ambientSky.y + 0.11f * env.ambientSky.z;
    s.use()
        .setMat4("u_viewProj", cam.viewProj().data())
        .setMat4("u_lightViewProj", lightViewProj_.data())
        .setInt("u_tex", 0)
        .setInt("u_shadow", 1)
        .setInt("u_tileInfo", 2)
        .setVec2("u_infoOrigin", float(infoOriginX_ - cam.originX()), float(infoOriginZ_ - cam.originZ()))
        .setFloat("u_infoSize", float(INFO_SIZE))
        .setVec3("u_sunDir", env.sunDir.x, env.sunDir.y, env.sunDir.z)
        .setVec3("u_sunColor", env.sunColor.x, env.sunColor.y, env.sunColor.z)
        .setVec3("u_ambientSky", env.ambientSky.x, env.ambientSky.y, env.ambientSky.z)
        .setVec3("u_ambientGround", env.ambientGround.x, env.ambientGround.y, env.ambientGround.z)
        .setVec3("u_fogColor", env.horizon.x, env.horizon.y, env.horizon.z)
        .setFloat("u_fogDensity", env.fogDensity)
        .setVec3("u_camPos", eye.x, eye.y, eye.z)
        .setInt("u_fogOfWar", settings.fogOfWar && fov ? 1 : 0)
        .setFloat("u_memoryLight", 0.25f + 0.5f * lum)
        .setInt("u_lightCount", stats_.lights);
    if (stats_.lights > 0) s.setVec4Array("u_lightPos", lightPos_.data(), stats_.lights).setVec4Array("u_lightColor", lightColor_.data(), stats_.lights);
}

void Renderer3D::drawBoxes(size_t count) {
    gl::BindVertexArray(cubeVao_);
    gl::DrawElementsInstanced(gl::TRIANGLES, 36, gl::UNSIGNED_INT, nullptr, gl::GLsizei(count));
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;
    gpuStats.instances += int(count);
}

void Renderer3D::render(Camera3D& cam, int w, int h, float time, const Environment& env, const std::vector<Light3D>& extraLights,
                        const std::vector<BoxInstance>& boxes, const std::vector<ParticleInstance>& particles, double focusX,
                        double focusY, double focusZ) {
    gpuStats.reset();
    ++frame_;
    stats_ = {};
    cam.update(w, h);
    const int ftx = int(std::floor(focusX)), ftz = int(std::floor(focusZ));
    updateTileInfo(ftx, ftz);
    const Vec3 focus = cam.rel(focusX, focusY, focusZ);

    // ---- visible chunks (frustum culled), nearest first; limited rebuilds per frame
    const Frustum frustum = Frustum::fromMatrix(cam.viewProj());
    struct Visible {
        ChunkMesh* mesh;
        Vec3 offset;
        float dist;
        bool inView;
    };
    std::vector<std::pair<float, std::pair<int, int>>> order;
    const int R = settings.viewChunks;
    const int fcx = chunkOf(ftx), fcz = chunkOf(ftz);
    for (int cz = fcz - R; cz <= fcz + R; ++cz)
        for (int cx = fcx - R; cx <= fcx + R; ++cx) {
            const float dx = (cx + 0.5f) * CHUNK_SIZE - float(focusX), dz = (cz + 0.5f) * CHUNK_SIZE - float(focusZ);
            order.push_back({dx * dx + dz * dz, {cx, cz}});
        }
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Visible> visible;
    const int budget = meshes_.empty() ? 1 << 30 : settings.buildBudget;  // first frame: build everything
    for (const auto& [d2, c] : order) {
        const Vec3 off = cam.rel(double(c.first * CHUNK_SIZE), 0, double(c.second * CHUNK_SIZE));
        const Vec3 lo{off.x, -4, off.z}, hi{off.x + CHUNK_SIZE, 24, off.z + CHUNK_SIZE};
        const bool inView = frustum.aabbVisible(lo, hi);
        const bool nearShadow = std::sqrt(d2) < settings.shadowRadius + CHUNK_SIZE;
        if (!inView && !nearShadow) continue;
        ChunkMesh* m = ensure(c.first, c.second, stats_.chunksBuilt < budget);
        if (m) visible.push_back({m, off, std::sqrt(d2), inView});
    }
    stats_.meshes = meshes_.size();

    // ---- lights: nearest to the focus, flicker on the CPU
    std::vector<Light3D> lights;
    collectTileLights(focusX, focusZ, 40, lights);
    lights.insert(lights.end(), extraLights.begin(), extraLights.end());
    std::sort(lights.begin(), lights.end(), [&](const Light3D& a, const Light3D& b) {
        const double da = std::hypot(a.x - focusX, a.z - focusZ) - a.radius, db = std::hypot(b.x - focusX, b.z - focusZ) - b.radius;
        return da < db;
    });
    lightPos_.clear();
    lightColor_.clear();
    for (const Light3D& l : lights) {
        if (int(lightPos_.size()) / 4 >= shaders3d::MAX_LIGHTS) break;
        const Vec3 p = cam.rel(l.x, l.y, l.z);
        const float seed = float(std::fmod(l.x * 0.37 + l.z * 0.71, 100.0));
        const float f = std::sin(time * 11 + seed) * 0.5f + std::sin(time * 17.3f + seed * 2.1f) * 0.3f + std::sin(time * 4.1f + seed * 0.7f) * 0.2f;
        const float k = l.intensity * (1 + l.flicker * 0.15f * f);
        const Rgb c = hexToRgb(l.color);
        lightPos_.insert(lightPos_.end(), {p.x, p.y, p.z, l.radius});
        lightColor_.insert(lightColor_.end(), {c.r * c.r * k * 2.2f, c.g * c.g * k * 2.2f, c.b * c.b * k * 2.2f, l.shadows ? 1.f : 0.f});
    }
    stats_.lights = int(lightPos_.size() / 4);

    // ---- box instances (origin relative)
    boxData_.resize(boxes.size() * BOX_FLOATS);
    for (size_t i = 0; i < boxes.size(); ++i) {
        const BoxInstance& b = boxes[i];
        const Mat4 m = Mat4::translate(cam.rel(b.x, b.y, b.z)) * b.local;
        std::memcpy(&boxData_[i * BOX_FLOATS], m.data(), 64);
        const uint32_t c = packColor((b.color >> 16) & 255, (b.color >> 8) & 255, b.color & 255, uint32_t(std::min(255.f, b.emissive * 32)));
        std::memcpy(&boxData_[i * BOX_FLOATS + 16], &c, 4);
    }
    if (!boxes.empty()) {
        gl::BindBuffer(gl::ARRAY_BUFFER, boxInstances_);
        gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(boxData_.size() * 4), boxData_.data(), gl::STREAM_DRAW);
    }

    // ---- 1. shadow map (sun or moon), texel-snapped to avoid shimmering
    {
        const Vec3 up = std::abs(env.sunDir.y) > 0.95f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        const Mat4 lv = Mat4::lookAt(focus + env.sunDir * 80.f, focus, up);
        const float r = settings.shadowRadius;
        Mat4 lp = Mat4::ortho(-r, r, -r, r, 1, 200);
        Mat4 s = lp * lv;
        const Vec4 o = s * Vec4{0, 0, 0, 1};
        const float half = float(settings.shadowMapSize) / 2;
        s(0, 3) += (std::round(o.x * half) - o.x * half) / half;
        s(1, 3) += (std::round(o.y * half) - o.y * half) / half;
        lightViewProj_ = s;
    }
    gl::Enable(gl::DEPTH_TEST);
    gl::DepthFunc(gl::LEQUAL);
    gl::DepthMask(gl::TRUE_);
    setBlend(BlendMode::None);
    shadowMap_->bind();
    gl::Clear(gl::DEPTH_BUFFER_BIT);
    if (settings.shadows && env.sunDir.y > 0.05f) {
        gl::Disable(gl::CULL_FACE);
        gl::Enable(gl::POLYGON_OFFSET_FILL);
        gl::PolygonOffset(1.5f, 2.f);
        textures_->bind(0);
        shadowTerrain_->use().setMat4("u_lightViewProj", lightViewProj_.data()).setInt("u_tex", 0);
        for (const Visible& v : visible) {
            if (v.dist > settings.shadowRadius + CHUNK_SIZE) continue;
            shadowTerrain_->setVec3("u_offset", v.offset.x, 0, v.offset.z);
            v.mesh->opaque->draw();
        }
        if (!boxes.empty()) {
            shadowBox_->use().setMat4("u_lightViewProj", lightViewProj_.data());
            drawBoxes(boxes.size());
        }
        gl::Disable(gl::POLYGON_OFFSET_FILL);
    }

    // ---- 2. scene into HDR
    hdr_->resize(w, h);
    hdr_->bind();
    gl::Clear(gl::COLOR_BUFFER_BIT | gl::DEPTH_BUFFER_BIT);
    textures_->bind(0);
    shadowMap_->bindDepth(1);
    info_->bind(2);

    gl::Disable(gl::DEPTH_TEST);
    gl::DepthMask(gl::FALSE_);
    const Vec3 f = cam.forward(), rt = cam.right(), u = cam.up();
    sky_->use()
        .setVec3("u_camForward", f.x, f.y, f.z)
        .setVec3("u_camRight", rt.x, rt.y, rt.z)
        .setVec3("u_camUp", u.x, u.y, u.z)
        .setFloat("u_tanHalfFov", std::tan(cam.fovY / 2))
        .setFloat("u_aspect", float(w) / float(h))
        .setVec3("u_zenith", env.zenith.x, env.zenith.y, env.zenith.z)
        .setVec3("u_horizon", env.horizon.x, env.horizon.y, env.horizon.z)
        .setVec3("u_sunDir", env.sunDir.x, env.sunDir.y, env.sunDir.z)
        .setVec3("u_sunColor", env.sunColor.x, env.sunColor.y, env.sunColor.z)
        .setFloat("u_stars", env.stars)
        .setFloat("u_isMoon", env.isMoon ? 1.f : 0.f);
    gl::BindVertexArray(emptyVao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);

    gl::Enable(gl::DEPTH_TEST);
    gl::DepthMask(gl::TRUE_);
    gl::Enable(gl::CULL_FACE);
    gl::CullFace(gl::BACK);
    gl::FrontFace(gl::CCW);
    setLighting(*terrain_, cam, env);
    terrain_->setFloat("u_time", time).setVec3("u_focus", focus.x, focus.y, focus.z);
    for (const Visible& v : visible) {
        if (!v.inView) continue;
        terrain_->setVec3("u_offset", v.offset.x, 0, v.offset.z);
        v.mesh->opaque->draw();
        stats_.triangles += v.mesh->opaque->triangles();
        stats_.chunksDrawn++;
    }
    if (!boxes.empty()) {
        setLighting(*box_, cam, env);
        drawBoxes(boxes.size());
    }

    // water: blended, no depth writes
    gl::Disable(gl::CULL_FACE);
    gl::DepthMask(gl::FALSE_);
    setBlend(BlendMode::Alpha);
    setLighting(*water_, cam, env);
    const Vec3 refl = env.horizon * 0.6f + env.zenith * 0.4f;
    water_->setFloat("u_time", time).setVec3("u_skyReflect", refl.x, refl.y, refl.z);
    for (const Visible& v : visible) {
        if (!v.inView || v.mesh->water->empty()) continue;
        water_->setVec3("u_offset", v.offset.x, 0, v.offset.z);
        v.mesh->water->draw();
    }

    // particles
    if (!particles.empty()) {
        particleData_.resize(particles.size() * PARTICLE_FLOATS);
        const float layer = float(atlas_.index("spark"));
        for (bool additive : {false, true}) {
            size_t n = 0;
            for (const ParticleInstance& p : particles) {
                if (p.additive != additive) continue;
                const Vec3 r = cam.rel(p.x, p.y, p.z);
                float* d = &particleData_[n * PARTICLE_FLOATS];
                d[0] = r.x;
                d[1] = r.y;
                d[2] = r.z;
                d[3] = p.size;
                std::memcpy(&d[4], &p.color, 4);
                ++n;
            }
            if (!n) continue;
            gl::BindBuffer(gl::ARRAY_BUFFER, particleVbo_);
            gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(n * PARTICLE_FLOATS * 4), particleData_.data(), gl::STREAM_DRAW);
            particle_->use()
                .setMat4("u_viewProj", cam.viewProj().data())
                .setVec3("u_camRight", rt.x, rt.y, rt.z)
                .setVec3("u_camUp", u.x, u.y, u.z)
                .setInt("u_tex", 0)
                .setFloat("u_layer", layer)
                .setFloat("u_boost", additive ? 4.f : 1.f);
            setBlend(additive ? BlendMode::Additive : BlendMode::Alpha);
            gl::BindVertexArray(particleVao_);
            gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, gl::GLsizei(n));
            gpuStats.drawCalls++;
        }
    }
    gl::DepthMask(gl::TRUE_);
    gl::Disable(gl::DEPTH_TEST);
    setBlend(BlendMode::None);

    // ---- 3. bloom
    gl::BindVertexArray(emptyVao_);
    if (settings.bloom) {
        int bw = w, bh = h;
        for (int i = 0; i < BLOOM_LEVELS; ++i) {
            bw = std::max(1, bw / 2);
            bh = std::max(1, bh / 2);
            bloom_[size_t(i)]->resize(bw, bh);
        }
        bloom_[0]->bind();
        hdr_->bindColor(0);
        prefilter_->use().setInt("u_src", 0).setVec2("u_texel", 1.f / float(w), 1.f / float(h)).setFloat("u_threshold", 1.4f);
        gl::DrawArrays(gl::TRIANGLES, 0, 3);
        for (int i = 1; i < BLOOM_LEVELS; ++i) {
            bloom_[size_t(i)]->bind();
            bloom_[size_t(i - 1)]->bindColor(0);
            down_->use().setInt("u_src", 0).setVec2("u_texel", 1.f / float(bloom_[size_t(i - 1)]->width()), 1.f / float(bloom_[size_t(i - 1)]->height()));
            gl::DrawArrays(gl::TRIANGLES, 0, 3);
        }
        setBlend(BlendMode::Additive);
        gl::BlendFunc(gl::ONE, gl::ONE);
        for (int i = BLOOM_LEVELS - 1; i > 0; --i) {
            bloom_[size_t(i - 1)]->bind();
            bloom_[size_t(i)]->bindColor(0);
            up_->use().setInt("u_src", 0).setVec2("u_texel", 1.f / float(bloom_[size_t(i)]->width()), 1.f / float(bloom_[size_t(i)]->height()));
            gl::DrawArrays(gl::TRIANGLES, 0, 3);
        }
        setBlend(BlendMode::None);
    }

    // ---- 4. present
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::Viewport(0, 0, w, h);
    hdr_->bindColor(0);
    bloom_[0]->bindColor(1);
    composite_->use()
        .setInt("u_hdr", 0)
        .setInt("u_bloom", 1)
        .setFloat("u_exposure", env.exposure)
        .setFloat("u_bloomStrength", settings.bloom ? 0.55f : 0.f)
        .setFloat("u_time", time);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gl::Disable(gl::CULL_FACE);
    evict();
}

void Renderer3D::evict() {
    if (frame_ % 120 != 0) return;
    for (auto it = meshes_.begin(); it != meshes_.end();) {
        if (frame_ - it->second.lastUsed > 600) it = meshes_.erase(it);
        else ++it;
    }
}

}  // namespace mm
