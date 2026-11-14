#include "engine/gfx/world_renderer.hpp"

#include <cmath>
#include <algorithm>
#include <cstdlib>

namespace mm {
namespace {

const char* FULLSCREEN_VS = R"(#version 330 core
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

const char* COMPOSITE_FS = R"(#version 330 core
uniform sampler2D u_scene;
uniform sampler2D u_light;
uniform sampler2D u_tileInfo;   // r shadow caster, g visible, b roof, a explored
uniform vec2 u_cam;
uniform vec2 u_viewport;
uniform float u_zoom;
uniform vec2 u_infoOrigin;
uniform float u_infoSize;
uniform float u_tileSize;
uniform vec3 u_ambientSky;
uniform vec3 u_ambientCave;
uniform float u_lighting;
uniform float u_memoryLight;
uniform float u_time;
in vec2 v_uv;
out vec4 o_color;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main() {
  vec3 scene = texture(u_scene, v_uv).rgb;
  vec2 world = u_cam + vec2(v_uv.x - 0.5, 0.5 - v_uv.y) * u_viewport / u_zoom;
  vec4 info = texture(u_tileInfo, (world - u_infoOrigin) / (u_tileSize * u_infoSize));

  vec3 light = vec3(1.0);
  if (u_lighting > 0.5) light = mix(u_ambientSky, u_ambientCave, info.b) + texture(u_light, v_uv).rgb * 2.0;
  vec3 lit = scene * light;
  lit = lit / (1.0 + max(lit - 0.85, 0.0) * 0.6);  // soft shoulder for over-bright areas

  // separate visible / explored channels: the soft edge between visible and
  // unexplored never passes through the "remembered" look
  float visible = smoothstep(0.15, 0.85, info.g);
  float remembered = clamp(info.a - visible, 0.0, 1.0);
  float lum = dot(scene, vec3(0.299, 0.587, 0.114));
  vec3 memory = vec3(lum) * vec3(0.42, 0.47, 0.62) * u_memoryLight * (1.0 - 0.65 * info.b);
  vec3 col = lit * visible + memory * remembered;

  vec2 q = v_uv - 0.5;
  col *= 1.0 - dot(q, q) * 0.55;
  col += (hash(gl_FragCoord.xy + fract(u_time) * 61.0) - 0.5) / 255.0;
  o_color = vec4(col, 1.0);
})";

constexpr int RECENTER = 24;

}  // namespace

WorldRenderer::WorldRenderer(World& world, const SpriteAtlas& atlas)
    : world_(world), atlas_(atlas), infoData_(size_t(INFO_SIZE) * INFO_SIZE * 4) {
    quad_ = createUnitQuad();
    gl::GenVertexArrays(1, &emptyVao_);
    atlasTexture_ = std::make_unique<Texture>(atlas.size(), atlas.size(), TexFormat::RGBA8, TexFilter::Nearest, atlas.pixels().data());
    batch_ = std::make_unique<SpriteBatch>(quad_);
    tilemap_ = std::make_unique<TilemapRenderer>(quad_, world, atlas, *atlasTexture_);
    lights_ = std::make_unique<LightRenderer>(quad_);
    composite_ = std::make_unique<Shader>(FULLSCREEN_VS, COMPOSITE_FS, "composite");
    scene_ = std::make_unique<RenderTarget>(4, 4, TexFilter::Nearest);
    lightTarget_ = std::make_unique<RenderTarget>(2, 2, TexFilter::Linear);
    info_ = std::make_unique<Texture>(INFO_SIZE, INFO_SIZE, TexFormat::RGBA8, TexFilter::Linear, infoData_.data());
    world.onTileChanged([this](const TileChange&) { infoDirty_ = true; });
}

WorldRenderer::~WorldRenderer() {
    gl::DeleteVertexArrays(1, &emptyVao_);
    gl::DeleteBuffers(1, &quad_);
}

void WorldRenderer::updateTileInfo(const Camera2D& camera) {
    const int ctx = int(std::floor(camera.renderX() / TILE_SIZE));
    const int cty = int(std::floor(camera.renderY() / TILE_SIZE));
    const int half = INFO_SIZE / 2;
    const bool recenter = !hasInfoOrigin_ || std::abs(ctx - (infoOriginX_ + half)) > RECENTER ||
                          std::abs(cty - (infoOriginY_ + half)) > RECENTER;
    const bool fovChanged = fov && fov->version() != lastFovVersion_;
    if (!recenter && !fovChanged && !infoDirty_) return;
    if (recenter) {
        infoOriginX_ = ctx - half;
        infoOriginY_ = cty - half;
        hasInfoOrigin_ = true;
    }
    infoDirty_ = false;
    lastFovVersion_ = fov ? fov->version() : ~0u;

    const TileRegistry& reg = world_.registry();
    const FieldOfView* f = settings.fog ? fov : nullptr;
    uint8_t* d = infoData_.data();
    // walk chunk by chunk to avoid a hash lookup per tile
    for (int y = 0; y < INFO_SIZE;) {
        const int wy = infoOriginY_ + y;
        const int rows = std::min(INFO_SIZE - y, CHUNK_SIZE - (wy & CHUNK_MASK));
        for (int x = 0; x < INFO_SIZE;) {
            const int wx = infoOriginX_ + x;
            const int cols = std::min(INFO_SIZE - x, CHUNK_SIZE - (wx & CHUNK_MASK));
            const Chunk& chunk = world_.getChunk(chunkOf(wx), chunkOf(wy));
            for (int j = 0; j < rows; ++j)
                for (int i = 0; i < cols; ++i) {
                    const int ci = localIndex(wx + i, wy + j);
                    uint8_t* o = d + (size_t(y + j) * INFO_SIZE + size_t(x + i)) * 4;
                    o[0] = reg.shadow[chunk.tiles[ci]] ? 255 : 0;
                    o[1] = !f || f->isVisible(wx + i, wy + j) ? 255 : 0;
                    o[2] = chunk.roof[ci];
                    o[3] = !f || (*chunk.explored)[ci] ? 255 : 0;
                }
            x += cols;
        }
        y += rows;
    }
    info_->upload(d);
}

void WorldRenderer::render(Camera2D& camera, int w, int h, float time, const std::vector<PlacedLight>& extraLights,
                           const RenderHooks& hooks) {
    gpuStats.reset();
    if (scene_->width() != w || scene_->height() != h) {
        scene_->resize(w, h);
        lightTarget_->resize((w + 1) / 2, (h + 1) / 2);
    }
    camera.prepare(w, h);
    updateTileInfo(camera);
    const float infoOx = float(infoOriginX_ * double(TILE_SIZE) - camera.originX());
    const float infoOy = float(infoOriginY_ * double(TILE_SIZE) - camera.originY());

    // 1. scene
    scene_->bind();
    gl::ClearColor(0, 0, 0, 1);
    gl::Clear(gl::COLOR_BUFFER_BIT);
    tilemap_->render(camera, time);
    batch_->begin(camera);
    if (hooks.drawScene) hooks.drawScene(*batch_);
    batch_->end();

    // 2. lights at half resolution
    lightTarget_->bind();
    gl::Clear(gl::COLOR_BUFFER_BIT);
    lightList_.clear();
    if (settings.lighting) {
        tilemap_->collectLights(camera, lightList_);
        lightList_.insert(lightList_.end(), extraLights.begin(), extraLights.end());
        lights_->render(lightList_, camera, *info_, infoOx, infoOy, time);
    }

    // 3. composite to the default framebuffer
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::Viewport(0, 0, w, h);
    setBlend(BlendMode::None);
    const auto& s = settings;
    const float skyLum = 0.3f * s.ambientSky[0] + 0.59f * s.ambientSky[1] + 0.11f * s.ambientSky[2];
    composite_->use()
        .setInt("u_scene", 0)
        .setInt("u_light", 1)
        .setInt("u_tileInfo", 2)
        .setVec2("u_cam", camera.relX(), camera.relY())
        .setVec2("u_viewport", float(w), float(h))
        .setFloat("u_zoom", float(camera.zoom))
        .setVec2("u_infoOrigin", infoOx, infoOy)
        .setFloat("u_infoSize", float(INFO_SIZE))
        .setFloat("u_tileSize", float(TILE_SIZE))
        .setVec3("u_ambientSky", s.ambientSky[0], s.ambientSky[1], s.ambientSky[2])
        .setVec3("u_ambientCave", s.ambientCave[0], s.ambientCave[1], s.ambientCave[2])
        .setFloat("u_lighting", s.lighting ? 1.f : 0.f)
        .setFloat("u_memoryLight", s.lighting ? 0.3f + 0.45f * skyLum : 0.75f)
        .setFloat("u_time", time);
    scene_->texture().bind(0);
    lightTarget_->texture().bind(1);
    info_->bind(2);
    gl::BindVertexArray(emptyVao_);
    gl::DrawArrays(gl::TRIANGLES, 0, 3);
    gl::BindVertexArray(0);
    gpuStats.drawCalls++;

    // 4. world-space overlay
    batch_->begin(camera);
    if (hooks.drawOverlay) hooks.drawOverlay(*batch_);
    batch_->end();
}

}  // namespace mm
