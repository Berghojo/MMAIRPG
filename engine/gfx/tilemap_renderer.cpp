#include "engine/gfx/tilemap_renderer.hpp"

#include <cmath>
#include <string>

#include "engine/core/rng.hpp"

namespace mm {
namespace {

const std::string VS = std::string(R"(#version 330 core
layout(location = 0) in vec2 a_corner;
layout(location = 1) in vec2 i_tile;    // local tile x,y (0..31)
layout(location = 2) in vec2 i_anim;    // frame count, flags
layout(location = 3) in float i_sprite; // atlas cell index
layout(location = 4) in vec4 i_tint;
)") + GLSL_VIEW + R"(
uniform vec2 u_chunkOrigin;
uniform float u_tileSize;
uniform float u_atlasCols;
uniform float u_cellUv;
uniform float u_time;
out vec2 v_uv;
out vec3 v_tint;
out vec2 v_world;
flat out float v_flags;
void main() {
  vec2 world = u_chunkOrigin + (i_tile + a_corner) * u_tileSize;
  gl_Position = worldToClip(world);
  float frames = max(i_anim.x, 1.0);
  float idx = i_sprite + mod(floor(u_time * 3.0), frames);
  vec2 cell = vec2(mod(idx, u_atlasCols), floor(idx / u_atlasCols));
  v_uv = (cell + a_corner) * u_cellUv;
  v_tint = i_tint.rgb;
  v_world = world;
  v_flags = i_anim.y;
})";

const char* FS = R"(#version 330 core
uniform sampler2D u_atlas;
uniform float u_time;
in vec2 v_uv;
in vec3 v_tint;
in vec2 v_world;
flat in float v_flags;
out vec4 o_color;
void main() {
  vec4 c = texture(u_atlas, v_uv);
  if (c.a < 0.5) discard;
  vec3 col = c.rgb * v_tint;
  if (mod(v_flags, 2.0) >= 1.0) {
    // liquids: caustic shimmer in world space (seamless across tiles)
    float s = sin(v_world.x * 0.19 + u_time * 1.7) * sin(v_world.y * 0.23 - u_time * 1.3);
    col *= 1.0 + 0.09 * s;
  }
  o_color = vec4(col, 1.0);
})";

constexpr int STRIDE = 12;  // x,y,frames,flags (u8) | sprite u16 | pad u16 | tint rgba u8
constexpr uint8_t FLAG_LIQUID = 1;

}  // namespace

TilemapRenderer::TilemapRenderer(gl::GLuint quad, World& world, const SpriteAtlas& atlas, const Texture& atlasTexture)
    : quad_(quad), world_(world), atlas_(atlas), atlasTexture_(atlasTexture), shader_(VS, FS, "tilemap"),
      scratch_(size_t(CHUNK_AREA) * 2 * STRIDE) {
    const TileRegistry& reg = world.registry();
    for (const TileDef& d : reg.defs()) {
        sprite_.push_back({atlas.index(d.sprite), atlas.count(d.sprite), d.animated});
        hasFace_.push_back(!d.face.empty());
        face_.push_back(d.face.empty() ? SpriteInfo{} : SpriteInfo{atlas.index(d.face), atlas.count(d.face), d.animated});
        under_.push_back(d.under.empty() ? -1 : d.under == "auto" ? -2 : int(reg.id(d.under)));
    }
}

TilemapRenderer::~TilemapRenderer() {
    for (auto& [k, m] : meshes_) {
        gl::DeleteBuffers(1, &m.buffer);
        gl::DeleteVertexArrays(1, &m.vao);
    }
}

uint8_t TilemapRenderer::autoGround(int wx, int wy) {
    const TileRegistry& reg = world_.registry();
    const uint8_t n[4] = {world_.getTile(wx, wy + 1), world_.getTile(wx - 1, wy), world_.getTile(wx + 1, wy), world_.getTile(wx, wy - 1)};
    for (uint8_t t : n) {
        if (reg.solid[t] || under_[t] == -2) continue;
        return under_[t] >= 0 ? uint8_t(under_[t]) : t;
    }
    return reg.defaultGround;
}

void TilemapRenderer::build(const Chunk& chunk, ChunkMesh& mesh) {
    const TileRegistry& reg = world_.registry();
    uint8_t* out = scratch_.data();
    int n = 0;
    mesh.lights.clear();

    auto emit = [&](int lx, int ly, const SpriteInfo& s, uint32_t h, float jitter, uint8_t flags) {
        uint8_t* o = out + size_t(n) * STRIDE;
        o[0] = uint8_t(lx);
        o[1] = uint8_t(ly);
        o[2] = uint8_t(s.animated ? s.count : 1);
        o[3] = flags;
        const auto sprite = uint16_t(s.animated ? s.base : s.base + int(h % uint32_t(s.count)));
        o[4] = uint8_t(sprite);
        o[5] = uint8_t(sprite >> 8);
        o[6] = o[7] = 0;
        const auto b = uint8_t(std::lround(255 * (1 - jitter * float((h >> 12) & 255) / 255.f)));
        o[8] = o[9] = o[10] = b;
        o[11] = 255;
        ++n;
    };

    for (int ly = 0; ly < CHUNK_SIZE; ++ly)
        for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
            const uint8_t id = chunk.get(lx, ly);
            const TileDef& def = reg.get(id);
            const int wx = chunk.tileX() + lx, wy = chunk.tileY() + ly;
            int underId = under_[id];
            if (underId == -2) underId = autoGround(wx, wy);
            if (underId >= 0) {
                const TileDef& ud = reg.get(uint8_t(underId));
                emit(lx, ly, sprite_[size_t(underId)], hash2(0x51f15e, wx, wy), ud.jitter, ud.liquid ? FLAG_LIQUID : 0);
            }
            const SpriteInfo* s = &sprite_[id];
            if (hasFace_[id] && !hasFace_[world_.getTile(wx, wy + 1)]) s = &face_[id];
            emit(lx, ly, *s, hash2(0x7a11, wx, wy), def.jitter, def.liquid ? FLAG_LIQUID : 0);
            if (def.light) {
                PlacedLight l;
                static_cast<TileLight&>(l) = *def.light;
                l.x = (wx + 0.5) * TILE_SIZE;
                l.y = (wy + 0.5) * TILE_SIZE;
                mesh.lights.push_back(l);
            }
        }

    if (!mesh.vao) {
        gl::GenVertexArrays(1, &mesh.vao);
        gl::GenBuffers(1, &mesh.buffer);
        gl::BindVertexArray(mesh.vao);
        bindUnitQuad(quad_);
        gl::BindBuffer(gl::ARRAY_BUFFER, mesh.buffer);
        auto attr = [](gl::GLuint loc, int size, gl::GLenum type, bool norm, size_t off) {
            gl::EnableVertexAttribArray(loc);
            gl::VertexAttribPointer(loc, size, type, norm ? gl::TRUE_ : gl::FALSE_, STRIDE, reinterpret_cast<const void*>(off));
            gl::VertexAttribDivisor(loc, 1);
        };
        attr(1, 2, gl::UNSIGNED_BYTE, false, 0);
        attr(2, 2, gl::UNSIGNED_BYTE, false, 2);
        attr(3, 1, gl::UNSIGNED_SHORT, false, 4);
        attr(4, 4, gl::UNSIGNED_BYTE, true, 8);
        gl::BindVertexArray(0);
    }
    gl::BindBuffer(gl::ARRAY_BUFFER, mesh.buffer);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(n) * STRIDE, out, gl::STATIC_DRAW);
    mesh.count = n;
    mesh.version = chunk.version;
    mesh.chunkUid = chunk.uid;
    ++rebuilds_;
}

TilemapRenderer::ChunkMesh& TilemapRenderer::ensure(int cx, int cy) {
    const Chunk& chunk = world_.getChunk(cx, cy);
    ChunkMesh& mesh = meshes_[chunk.key()];
    if (!mesh.vao || mesh.version != chunk.version || mesh.chunkUid != chunk.uid) build(chunk, mesh);
    mesh.lastUsed = frame_;
    return mesh;
}

void TilemapRenderer::visibleChunks(const Camera2D& cam, double marginTiles, int& x0, int& y0, int& x1, int& y1) const {
    const Bounds b = cam.bounds(marginTiles * TILE_SIZE);
    const double cs = CHUNK_SIZE * TILE_SIZE;
    x0 = int(std::floor(b.x0 / cs));
    y0 = int(std::floor(b.y0 / cs));
    x1 = int(std::floor(b.x1 / cs));
    y1 = int(std::floor(b.y1 / cs));
}

void TilemapRenderer::collectLights(const Camera2D& camera, std::vector<PlacedLight>& out) {
    int x0, y0, x1, y1;
    visibleChunks(camera, 12, x0, y0, x1, y1);
    for (int cy = y0; cy <= y1; ++cy)
        for (int cx = x0; cx <= x1; ++cx) {
            const ChunkMesh& m = ensure(cx, cy);
            out.insert(out.end(), m.lights.begin(), m.lights.end());
        }
}

void TilemapRenderer::render(const Camera2D& camera, float time) {
    ++frame_;
    rebuilds_ = 0;
    int x0, y0, x1, y1;
    visibleChunks(camera, 1, x0, y0, x1, y1);
    shader_.use()
        .setVec2("u_cam", camera.relX(), camera.relY())
        .setVec2("u_viewport", float(camera.viewportWidth()), float(camera.viewportHeight()))
        .setFloat("u_zoom", float(camera.zoom))
        .setFloat("u_tileSize", float(TILE_SIZE))
        .setFloat("u_atlasCols", float(atlas_.cols()))
        .setFloat("u_cellUv", float(atlas_.cell()) / float(atlas_.size()))
        .setFloat("u_time", time)
        .setInt("u_atlas", 0);
    atlasTexture_.bind(0);
    setBlend(BlendMode::None);
    const double cs = CHUNK_SIZE * TILE_SIZE;
    for (int cy = y0; cy <= y1; ++cy)
        for (int cx = x0; cx <= x1; ++cx) {
            ChunkMesh& mesh = ensure(cx, cy);
            if (mesh.count == 0) continue;
            shader_.setVec2("u_chunkOrigin", float(cx * cs - camera.originX()), float(cy * cs - camera.originY()));
            gl::BindVertexArray(mesh.vao);
            gl::DrawArraysInstanced(gl::TRIANGLE_STRIP, 0, 4, mesh.count);
            gpuStats.drawCalls++;
            gpuStats.instances += mesh.count;
        }
    gl::BindVertexArray(0);
    evict();
}

void TilemapRenderer::evict() {
    if (frame_ % 60 != 0) return;
    for (auto it = meshes_.begin(); it != meshes_.end();) {
        if (frame_ - it->second.lastUsed > 300) {
            gl::DeleteBuffers(1, &it->second.buffer);
            gl::DeleteVertexArrays(1, &it->second.vao);
            it = meshes_.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace mm
