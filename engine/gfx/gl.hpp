#pragma once
/**
 * Self-contained OpenGL 3.3 core loader: only the types, constants and functions this
 * engine uses. No glad/GLEW, no system GL headers.
 */
#include <cstddef>
#include <cstdint>

#if defined(_WIN32) && !defined(__CYGWIN__)
#define MM_APIENTRY __stdcall
#else
#define MM_APIENTRY
#endif

namespace mm::gl {

using GLenum = unsigned int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLint = int;
using GLuint = unsigned int;
using GLsizei = int;
using GLfloat = float;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;

// clang-format off
constexpr GLenum FALSE_ = 0, TRUE_ = 1, NO_ERROR = 0, ZERO = 0, ONE = 1;
constexpr GLenum TRIANGLES = 0x0004, TRIANGLE_STRIP = 0x0005;
constexpr GLenum BYTE = 0x1400, UNSIGNED_BYTE = 0x1401, SHORT = 0x1402, UNSIGNED_SHORT = 0x1403, INT = 0x1404, UNSIGNED_INT = 0x1405, FLOAT = 0x1406;
constexpr GLenum SRC_ALPHA = 0x0302, ONE_MINUS_SRC_ALPHA = 0x0303;
constexpr GLenum CULL_FACE = 0x0B44, DEPTH_TEST = 0x0B71, BLEND = 0x0BE2;
constexpr GLbitfield COLOR_BUFFER_BIT = 0x00004000;
constexpr GLenum UNPACK_ALIGNMENT = 0x0CF5, PACK_ALIGNMENT = 0x0D05;
constexpr GLenum TEXTURE_2D = 0x0DE1, TEXTURE0 = 0x84C0;
constexpr GLenum TEXTURE_MAG_FILTER = 0x2800, TEXTURE_MIN_FILTER = 0x2801, TEXTURE_WRAP_S = 0x2802, TEXTURE_WRAP_T = 0x2803;
constexpr GLenum NEAREST = 0x2600, LINEAR = 0x2601, REPEAT = 0x2901, CLAMP_TO_EDGE = 0x812F;
constexpr GLenum RED = 0x1903, RGB = 0x1907, RGBA = 0x1908, RGBA8 = 0x8058, RG = 0x8227, R8 = 0x8229, RG8 = 0x822B;
constexpr GLenum ARRAY_BUFFER = 0x8892, STREAM_DRAW = 0x88E0, STATIC_DRAW = 0x88E4, DYNAMIC_DRAW = 0x88E8;
constexpr GLenum FRAGMENT_SHADER = 0x8B30, VERTEX_SHADER = 0x8B31, COMPILE_STATUS = 0x8B81, LINK_STATUS = 0x8B82, INFO_LOG_LENGTH = 0x8B84;
constexpr GLenum FRAMEBUFFER = 0x8D40, COLOR_ATTACHMENT0 = 0x8CE0, FRAMEBUFFER_COMPLETE = 0x8CD5;
constexpr GLenum VENDOR = 0x1F00, RENDERER = 0x1F01, VERSION = 0x1F02, FRONT = 0x0404, BACK = 0x0405, NONE = 0;
constexpr GLbitfield DEPTH_BUFFER_BIT = 0x00000100;
constexpr GLenum LESS = 0x0201, LEQUAL = 0x0203, CCW = 0x0901;
constexpr GLenum HALF_FLOAT = 0x140B, RGBA16F = 0x881A, RGB16F = 0x881B, R11F_G11F_B10F = 0x8C3A;
constexpr GLenum DEPTH_COMPONENT = 0x1902, DEPTH_COMPONENT24 = 0x81A6, DEPTH_ATTACHMENT = 0x8D00, RENDERBUFFER = 0x8D41;
constexpr GLenum TEXTURE_2D_ARRAY = 0x8C1A, NEAREST_MIPMAP_LINEAR = 0x2702, LINEAR_MIPMAP_LINEAR = 0x2703, TEXTURE_MAX_LEVEL = 0x813D;
constexpr GLenum TEXTURE_COMPARE_MODE = 0x884C, TEXTURE_COMPARE_FUNC = 0x884D, COMPARE_REF_TO_TEXTURE = 0x884E;
constexpr GLenum ELEMENT_ARRAY_BUFFER = 0x8893, POLYGON_OFFSET_FILL = 0x8037;
// clang-format on

#define MM_GL_FUNCTIONS(X)                                                                                     \
    X(const GLubyte*, GetString, (GLenum name))                                                                \
    X(GLenum, GetError, ())                                                                                    \
    X(void, Viewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                                \
    X(void, ClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                                          \
    X(void, Clear, (GLbitfield mask))                                                                          \
    X(void, Enable, (GLenum cap))                                                                              \
    X(void, Disable, (GLenum cap))                                                                             \
    X(void, BlendFunc, (GLenum s, GLenum d))                                                                   \
    X(void, BlendFuncSeparate, (GLenum sRgb, GLenum dRgb, GLenum sA, GLenum dA))                               \
    X(void, PixelStorei, (GLenum p, GLint v))                                                                  \
    X(void, ReadBuffer, (GLenum mode))                                                                         \
    X(void, ReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void* data))              \
    X(void, GenTextures, (GLsizei n, GLuint * t))                                                              \
    X(void, DeleteTextures, (GLsizei n, const GLuint* t))                                                      \
    X(void, BindTexture, (GLenum target, GLuint t))                                                            \
    X(void, ActiveTexture, (GLenum unit))                                                                      \
    X(void, TexParameteri, (GLenum target, GLenum p, GLint v))                                                 \
    X(void, TexImage2D, (GLenum target, GLint lvl, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, \
                         GLenum type, const void* data))                                                       \
    X(void, TexSubImage2D, (GLenum target, GLint lvl, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt,      \
                            GLenum type, const void* data))                                                    \
    X(void, GenBuffers, (GLsizei n, GLuint * b))                                                               \
    X(void, DeleteBuffers, (GLsizei n, const GLuint* b))                                                       \
    X(void, BindBuffer, (GLenum target, GLuint b))                                                             \
    X(void, BufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage))                      \
    X(void, BufferSubData, (GLenum target, GLintptr off, GLsizeiptr size, const void* data))                   \
    X(void, GenVertexArrays, (GLsizei n, GLuint * a))                                                          \
    X(void, DeleteVertexArrays, (GLsizei n, const GLuint* a))                                                  \
    X(void, BindVertexArray, (GLuint a))                                                                       \
    X(void, EnableVertexAttribArray, (GLuint i))                                                               \
    X(void, VertexAttribPointer, (GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride,           \
                                  const void* ptr))                                                            \
    X(void, VertexAttribDivisor, (GLuint i, GLuint divisor))                                                   \
    X(void, DrawArrays, (GLenum mode, GLint first, GLsizei count))                                             \
    X(void, DrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, GLsizei instances))                 \
    X(GLuint, CreateShader, (GLenum type))                                                                     \
    X(void, ShaderSource, (GLuint s, GLsizei n, const GLchar* const* src, const GLint* len))                   \
    X(void, CompileShader, (GLuint s))                                                                         \
    X(void, GetShaderiv, (GLuint s, GLenum p, GLint * v))                                                      \
    X(void, GetShaderInfoLog, (GLuint s, GLsizei max, GLsizei * len, GLchar * log))                            \
    X(void, DeleteShader, (GLuint s))                                                                          \
    X(GLuint, CreateProgram, ())                                                                               \
    X(void, AttachShader, (GLuint p, GLuint s))                                                                \
    X(void, LinkProgram, (GLuint p))                                                                           \
    X(void, GetProgramiv, (GLuint p, GLenum pname, GLint * v))                                                 \
    X(void, GetProgramInfoLog, (GLuint p, GLsizei max, GLsizei * len, GLchar * log))                           \
    X(void, DeleteProgram, (GLuint p))                                                                         \
    X(void, UseProgram, (GLuint p))                                                                            \
    X(GLint, GetUniformLocation, (GLuint p, const GLchar* name))                                               \
    X(void, Uniform1i, (GLint l, GLint v))                                                                     \
    X(void, Uniform1f, (GLint l, GLfloat v))                                                                   \
    X(void, Uniform2f, (GLint l, GLfloat a, GLfloat b))                                                        \
    X(void, Uniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                                             \
    X(void, Uniform4f, (GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d))                                  \
    X(void, GenFramebuffers, (GLsizei n, GLuint * f))                                                          \
    X(void, DeleteFramebuffers, (GLsizei n, const GLuint* f))                                                  \
    X(void, BindFramebuffer, (GLenum target, GLuint f))                                                        \
    X(void, FramebufferTexture2D, (GLenum target, GLenum att, GLenum textarget, GLuint tex, GLint lvl))        \
    X(GLenum, CheckFramebufferStatus, (GLenum target))                                                        \
    X(void, DepthFunc, (GLenum f))                                                                             \
    X(void, DepthMask, (GLboolean flag))                                                                       \
    X(void, CullFace, (GLenum mode))                                                                           \
    X(void, FrontFace, (GLenum mode))                                                                          \
    X(void, PolygonOffset, (GLfloat factor, GLfloat units))                                                    \
    X(void, DrawBuffer, (GLenum mode))                                                                         \
    X(void, DrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))                      \
    X(void, DrawElementsInstanced, (GLenum mode, GLsizei count, GLenum type, const void* idx, GLsizei n))      \
    X(void, VertexAttribIPointer, (GLuint i, GLint size, GLenum type, GLsizei stride, const void* ptr))        \
    X(void, UniformMatrix4fv, (GLint l, GLsizei n, GLboolean transpose, const GLfloat* v))                     \
    X(void, Uniform3fv, (GLint l, GLsizei n, const GLfloat* v))                                                \
    X(void, Uniform4fv, (GLint l, GLsizei n, const GLfloat* v))                                                \
    X(void, TexImage3D, (GLenum target, GLint lvl, GLint ifmt, GLsizei w, GLsizei h, GLsizei d, GLint border,  \
                         GLenum fmt, GLenum type, const void* data))                                           \
    X(void, TexSubImage3D, (GLenum target, GLint lvl, GLint x, GLint y, GLint z, GLsizei w, GLsizei h,         \
                            GLsizei d, GLenum fmt, GLenum type, const void* data))                             \
    X(void, GenerateMipmap, (GLenum target))                                                                   \
    X(void, GenRenderbuffers, (GLsizei n, GLuint * r))                                                         \
    X(void, DeleteRenderbuffers, (GLsizei n, const GLuint* r))                                                 \
    X(void, BindRenderbuffer, (GLenum target, GLuint r))                                                       \
    X(void, RenderbufferStorage, (GLenum target, GLenum fmt, GLsizei w, GLsizei h))                            \
    X(void, FramebufferRenderbuffer, (GLenum target, GLenum att, GLenum rbTarget, GLuint r))

#define MM_GL_DECLARE(ret, name, args) \
    using PFN_##name = ret(MM_APIENTRY*) args; \
    extern PFN_##name name;
MM_GL_FUNCTIONS(MM_GL_DECLARE)
#undef MM_GL_DECLARE

using ProcLoader = void* (*)(const char* name);
/** Resolves all functions; returns the name of the first missing one, or nullptr on success. */
const char* load(ProcLoader loader);

}  // namespace mm::gl

namespace mm {

/** Per-frame GPU counters for the debug HUD. */
struct GpuStats {
    int drawCalls = 0;
    int instances = 0;
    void reset() { drawCalls = instances = 0; }
};
extern GpuStats gpuStats;

enum class BlendMode { None, Alpha, Additive };
void setBlend(BlendMode mode);

/** Shared unit quad (0..1) as a 4-vertex triangle strip, bound to attribute 0. */
gl::GLuint createUnitQuad();
void bindUnitQuad(gl::GLuint quad);

}  // namespace mm
