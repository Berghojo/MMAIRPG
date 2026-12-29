#include "engine/gfx/gl.hpp"

#include <cstdio>
#include <initializer_list>

namespace mm::gl {

#define MM_GL_DEFINE(ret, name, args) PFN_##name name = nullptr;
MM_GL_FUNCTIONS(MM_GL_DEFINE)
#undef MM_GL_DEFINE

const char* load(ProcLoader loader) {
#define MM_GL_LOAD(ret, name, args)                           \
    name = reinterpret_cast<PFN_##name>(loader("gl" #name)); \
    if (!name) return "gl" #name;
    MM_GL_FUNCTIONS(MM_GL_LOAD)
#undef MM_GL_LOAD
    return nullptr;
}

void compileShadersInParallel(ProcLoader loader) {
    using MaxShaderCompilerThreads = void(MM_APIENTRY*)(GLuint count);
    constexpr GLuint AS_MANY_AS_POSSIBLE = 0xFFFFFFFFu;
    for (const char* name : {"glMaxShaderCompilerThreadsKHR", "glMaxShaderCompilerThreadsARB"}) {
        const auto setThreads = reinterpret_cast<MaxShaderCompilerThreads>(loader(name));
        if (!setThreads) continue;
        setThreads(AS_MANY_AS_POSSIBLE);
        return;
    }
}

void enableDebugOutput() {
    Enable(DEBUG_OUTPUT);
    Enable(DEBUG_OUTPUT_SYNCHRONOUS);
    DebugMessageCallback(
        [](GLenum, GLenum, GLuint, GLenum severity, GLsizei, const GLchar* msg, const void*) {
            if (severity == DEBUG_SEVERITY_NOTIFICATION) return;
            std::fprintf(stderr, "[GL %s] %s\n", severity == DEBUG_SEVERITY_HIGH ? "FEHLER" : "Hinweis", msg);
        },
        nullptr);
}

}  // namespace mm::gl

namespace mm {

GpuStats gpuStats;

void setBlend(BlendMode mode) {
    using namespace gl;
    if (mode == BlendMode::None) {
        Disable(BLEND);
        return;
    }
    Enable(BLEND);
    if (mode == BlendMode::Alpha) BlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ONE_MINUS_SRC_ALPHA);
    else BlendFunc(ONE, ONE);
}

gl::GLuint createUnitQuad() {
    static const float verts[] = {0, 0, 1, 0, 0, 1, 1, 1};
    gl::GLuint buf = 0;
    gl::GenBuffers(1, &buf);
    gl::BindBuffer(gl::ARRAY_BUFFER, buf);
    gl::BufferData(gl::ARRAY_BUFFER, sizeof(verts), verts, gl::STATIC_DRAW);
    return buf;
}

void bindUnitQuad(gl::GLuint quad) {
    gl::BindBuffer(gl::ARRAY_BUFFER, quad);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 2, gl::FLOAT, gl::FALSE_, 8, nullptr);
    gl::VertexAttribDivisor(0, 0);
}

}  // namespace mm
