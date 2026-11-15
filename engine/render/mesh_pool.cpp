#include "engine/render/mesh.hpp"

namespace mm {

MeshHandle MeshPool::add(const MeshData& m) {
    MeshHandle h;
    h.firstIndex = uint32_t(indices_.size());
    h.indexCount = uint32_t(m.indices.size());
    h.baseVertex = int32_t(vertices_.size());
    m.bounds(h.center, h.radius);
    vertices_.insert(vertices_.end(), m.vertices.begin(), m.vertices.end());
    if (m.skin.size() == m.vertices.size()) skin_.insert(skin_.end(), m.skin.begin(), m.skin.end());
    else skin_.resize(vertices_.size());
    indices_.insert(indices_.end(), m.indices.begin(), m.indices.end());
    return h;
}

void setupMeshVertexFormat(gl::GLuint vao) {
    auto attr = [&](gl::GLuint i, int n, gl::GLenum type, bool norm, gl::GLuint off) {
        gl::EnableVertexArrayAttrib(vao, i);
        gl::VertexArrayAttribFormat(vao, i, n, type, norm ? gl::TRUE_ : gl::FALSE_, off);
        gl::VertexArrayAttribBinding(vao, i, 0);
    };
    attr(0, 3, gl::FLOAT, false, 0);
    attr(1, 4, gl::INT_2_10_10_10_REV, true, 12);
    attr(2, 2, gl::FLOAT, false, 16);
    attr(3, 4, gl::UNSIGNED_BYTE, true, 24);
    attr(4, 4, gl::UNSIGNED_BYTE, false, 28);
}

void MeshPool::upload() {
    vbo_ = Buffer(vertices_.size() * sizeof(MeshVertex), vertices_.data(), 0);
    ibo_ = Buffer(indices_.size() * 4, indices_.data(), 0);
    if (skin_.empty()) skin_.resize(1);
    skinVbo_ = Buffer(skin_.size() * sizeof(SkinInfluence), skin_.data(), 0);
    gl::CreateVertexArrays(1, &vao_);
    gl::VertexArrayVertexBuffer(vao_, 0, vbo_.id(), 0, sizeof(MeshVertex));
    gl::VertexArrayElementBuffer(vao_, ibo_.id());
    setupMeshVertexFormat(vao_);
}

MeshPool::~MeshPool() {
    if (vao_) gl::DeleteVertexArrays(1, &vao_);
}

}  // namespace mm
