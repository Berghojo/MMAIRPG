#include "engine/render/mesh.hpp"

#include <algorithm>

namespace mm {

namespace {
constexpr size_t SPARE_VERTICES = 400'000, SPARE_INDICES = 1'600'000;
}

MeshHandle MeshPool::add(const MeshData& m) {
    MeshHandle h;
    h.firstIndex = uint32_t(indices_.size());
    h.indexCount = uint32_t(m.indices.size());
    h.baseVertex = int32_t(vertices_.size());
    m.bounds(h.center, h.radius);
    h.half = m.halfExtent(h.center);
    vertices_.insert(vertices_.end(), m.vertices.begin(), m.vertices.end());
    if (m.skin.size() == m.vertices.size()) skin_.insert(skin_.end(), m.skin.begin(), m.skin.end());
    else skin_.resize(vertices_.size());
    indices_.insert(indices_.end(), m.indices.begin(), m.indices.end());
    return h;
}

MeshRegion MeshPool::reserve(uint32_t vertices, uint32_t indices) {
    const MeshRegion region{uint32_t(vertices_.size()), vertices, uint32_t(indices_.size()), indices};
    vertices_.resize(vertices_.size() + vertices);
    skin_.resize(vertices_.size());
    indices_.resize(indices_.size() + indices);
    return region;
}

bool MeshPool::rewrite(const MeshRegion& region, const std::vector<MeshVertex>& vertices, const std::vector<SkinInfluence>& skin,
                       const std::vector<uint32_t>& indices) {
    const bool fits = vertices.size() <= region.vertexCapacity && indices.size() <= region.indexCapacity && skin.size() == vertices.size();
    if (!fits || vertices.empty() || indices.empty()) return false;
    const size_t vertexBytes = vertices.size() * sizeof(MeshVertex), skinBytes = skin.size() * sizeof(SkinInfluence);
    const size_t indexBytes = indices.size() * sizeof(uint32_t);
    const Buffer vertexStaging(vertexBytes, vertices.data(), 0), skinStaging(skinBytes, skin.data(), 0), indexStaging(indexBytes, indices.data(), 0);
    vbo_.copyFrom(vertexStaging, 0, region.firstVertex * sizeof(MeshVertex), vertexBytes);
    skinVbo_.copyFrom(skinStaging, 0, region.firstVertex * sizeof(SkinInfluence), skinBytes);
    ibo_.copyFrom(indexStaging, 0, region.firstIndex * sizeof(uint32_t), indexBytes);
    std::copy(vertices.begin(), vertices.end(), vertices_.begin() + region.firstVertex);
    std::copy(skin.begin(), skin.end(), skin_.begin() + region.firstVertex);
    std::copy(indices.begin(), indices.end(), indices_.begin() + region.firstIndex);
    return true;
}

void MeshPool::truncate(Mark m) {
    if (m.vertices < vertices_.size()) vertices_.resize(m.vertices);
    if (m.vertices < skin_.size()) skin_.resize(m.vertices);
    if (m.indices < indices_.size()) indices_.resize(m.indices);
    uploaded_ = {std::min(uploaded_.vertices, vertices_.size()), std::min(uploaded_.indices, indices_.size())};
}

void setupMeshVertexFormat(gl::GLuint vao) {
    auto attr = [&](gl::GLuint i, int n, gl::GLenum type, bool norm, gl::GLuint off) {
        gl::EnableVertexArrayAttrib(vao, i);
        gl::VertexArrayAttribFormat(vao, i, n, type, norm ? gl::TRUE_ : gl::FALSE_, off);
        gl::VertexArrayAttribBinding(vao, i, 0);
    };
    attr(0, 3, gl::FLOAT, false, 0);
    attr(1, 4, gl::INT_2_10_10_10_REV, true, 12);
    attr(2, 2, gl::FLOAT, false, 20);
    attr(3, 4, gl::UNSIGNED_BYTE, true, 28);
    attr(4, 4, gl::UNSIGNED_BYTE, false, 32);
}

void setupPbrVertexFormat(gl::GLuint vao) {
    auto attr = [&](gl::GLuint i, int n, gl::GLenum type, bool norm, gl::GLuint off) {
        gl::EnableVertexArrayAttrib(vao, i);
        gl::VertexArrayAttribFormat(vao, i, n, type, norm ? gl::TRUE_ : gl::FALSE_, off);
        gl::VertexArrayAttribBinding(vao, i, 0);
    };
    attr(0, 3, gl::FLOAT, false, 0);
    attr(1, 4, gl::INT_2_10_10_10_REV, true, 12);
    attr(2, 4, gl::INT_2_10_10_10_REV, true, 16);
    attr(3, 2, gl::FLOAT, false, 20);
    attr(4, 4, gl::UNSIGNED_BYTE, true, 28);
    attr(5, 4, gl::UNSIGNED_BYTE, false, 32);
}

Buffer MeshPool::withSpare(const void* data, size_t bytes, size_t spareBytes) {
    const Buffer staging(bytes, data, 0);
    Buffer roomy(bytes + spareBytes, nullptr, 0);
    if (bytes > 0) roomy.copyFrom(staging, 0, 0, bytes);
    return roomy;
}

bool MeshPool::append() {
    const size_t vertices = vertices_.size() - uploaded_.vertices, indices = indices_.size() - uploaded_.indices;
    if (vao_ == 0 || vertices_.size() > room_.vertices || indices_.size() > room_.indices) return false;
    auto copy = [](const Buffer& to, const void* data, size_t at, size_t bytes) {
        if (bytes > 0) to.copyFrom(Buffer(bytes, data, 0), 0, at, bytes);
    };
    copy(vbo_, vertices_.data() + uploaded_.vertices, uploaded_.vertices * sizeof(MeshVertex), vertices * sizeof(MeshVertex));
    copy(skinVbo_, skin_.data() + uploaded_.vertices, uploaded_.vertices * sizeof(SkinInfluence), vertices * sizeof(SkinInfluence));
    copy(ibo_, indices_.data() + uploaded_.indices, uploaded_.indices * sizeof(uint32_t), indices * sizeof(uint32_t));
    uploaded_ = mark();
    return true;
}

void MeshPool::upload() {
    if (append()) return;
    vbo_ = withSpare(vertices_.data(), vertices_.size() * sizeof(MeshVertex), SPARE_VERTICES * sizeof(MeshVertex));
    ibo_ = withSpare(indices_.data(), indices_.size() * sizeof(uint32_t), SPARE_INDICES * sizeof(uint32_t));
    skinVbo_ = withSpare(skin_.data(), skin_.size() * sizeof(SkinInfluence), SPARE_VERTICES * sizeof(SkinInfluence));
    uploaded_ = mark();
    room_ = {vertices_.size() + SPARE_VERTICES, indices_.size() + SPARE_INDICES};
    const bool fresh = vao_ == 0;
    if (fresh) gl::CreateVertexArrays(1, &vao_);
    gl::VertexArrayVertexBuffer(vao_, 0, vbo_.id(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, ibo_.id());
    if (fresh) setupMeshVertexFormat(vao_);
    ++generation_;
}

MeshPool::~MeshPool() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

}  // namespace mm
