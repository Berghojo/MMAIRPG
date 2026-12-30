#pragma once
/**
 * Self-contained OpenGL 4.5 core loader: only the types, constants and functions this engine
 * uses (DSA, compute, indirect drawing, persistent mapping, queries). No glad/GLEW.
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
using GLdouble = double;
using GLchar = char;
using GLubyte = unsigned char;
using GLsizeiptr = std::ptrdiff_t;
using GLintptr = std::ptrdiff_t;
using GLuint64 = uint64_t;
typedef struct __GLsync* GLsync;  // typedef, not using: cppcheck 2.19 can't parse T(*)(...) with a pointer alias T
using GLDEBUGPROC = void(MM_APIENTRY*)(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* msg,
                                         const void* user);

// clang-format off
constexpr GLenum FALSE_ = 0, TRUE_ = 1, NONE = 0, ZERO = 0, ONE = 1;
constexpr GLenum POINTS = 0x0000, LINES = 0x0001, TRIANGLES = 0x0004, TRIANGLE_STRIP = 0x0005;
constexpr GLenum BYTE = 0x1400, UNSIGNED_BYTE = 0x1401, SHORT = 0x1402, UNSIGNED_SHORT = 0x1403, INT = 0x1404,
                 UNSIGNED_INT = 0x1405, FLOAT = 0x1406, HALF_FLOAT = 0x140B, INT_2_10_10_10_REV = 0x8D9F;
constexpr GLenum SRC_ALPHA = 0x0302, ONE_MINUS_SRC_ALPHA = 0x0303, DST_COLOR = 0x0306, SRC1_COLOR = 0x88F9;
constexpr GLenum CULL_FACE = 0x0B44, DEPTH_TEST = 0x0B71, BLEND = 0x0BE2, DEPTH_CLAMP = 0x864F, POLYGON_OFFSET_FILL = 0x8037, SCISSOR_TEST = 0x0C11;
constexpr GLenum FRONT = 0x0404, BACK = 0x0405, FRONT_AND_BACK = 0x0408, CCW = 0x0901, LINE = 0x1B01, FILL = 0x1B02;
constexpr GLenum NEVER = 0x0200, LESS = 0x0201, EQUAL = 0x0202, LEQUAL = 0x0203, GREATER = 0x0204, GEQUAL = 0x0206, ALWAYS = 0x0207;
constexpr GLbitfield DEPTH_BUFFER_BIT = 0x00000100, COLOR_BUFFER_BIT = 0x00004000;
constexpr GLenum COLOR = 0x1800, DEPTH = 0x1801;
constexpr GLenum UNPACK_ALIGNMENT = 0x0CF5, PACK_ALIGNMENT = 0x0D05;
constexpr GLenum VENDOR = 0x1F00, RENDERER = 0x1F01, VERSION = 0x1F02;
// textures
constexpr GLenum TEXTURE_2D = 0x0DE1, TEXTURE_2D_ARRAY = 0x8C1A, TEXTURE_CUBE_MAP = 0x8513, TEXTURE_CUBE_MAP_SEAMLESS = 0x884F, TEXTURE0 = 0x84C0;
constexpr GLenum TEXTURE_MAG_FILTER = 0x2800, TEXTURE_MIN_FILTER = 0x2801, TEXTURE_WRAP_S = 0x2802, TEXTURE_WRAP_T = 0x2803,
                 TEXTURE_MAX_LEVEL = 0x813D, TEXTURE_MAX_ANISOTROPY = 0x84FE, TEXTURE_BORDER_COLOR = 0x1004;
constexpr GLenum NEAREST = 0x2600, LINEAR = 0x2601, NEAREST_MIPMAP_NEAREST = 0x2700, LINEAR_MIPMAP_LINEAR = 0x2703, NEAREST_MIPMAP_LINEAR = 0x2702,
                 REPEAT = 0x2901, CLAMP_TO_EDGE = 0x812F, CLAMP_TO_BORDER = 0x812D;
constexpr GLenum TEXTURE_COMPARE_MODE = 0x884C, TEXTURE_COMPARE_FUNC = 0x884D, COMPARE_REF_TO_TEXTURE = 0x884E;
constexpr GLenum RED = 0x1903, RG = 0x8227, RGB = 0x1907, RGBA = 0x1908, DEPTH_COMPONENT = 0x1902;
constexpr GLenum R8 = 0x8229, RG8 = 0x822B, RGBA8 = 0x8058, RGB10_A2 = 0x8059, R16F = 0x822D, R32F = 0x822E, RG16F = 0x822F,
                 RG32F = 0x8230, RGBA16F = 0x881A, RGBA32F = 0x8814, R11F_G11F_B10F = 0x8C3A,
                 DEPTH_COMPONENT24 = 0x81A6, DEPTH_COMPONENT32F = 0x8CAC, SRGB8_ALPHA8 = 0x8C43;
// block-compressed formats that are core in GL 4.2+ (RGTC since 3.0, BPTC since 4.2)
constexpr GLenum COMPRESSED_RG_RGTC2 = 0x8DBD, COMPRESSED_RGBA_BPTC_UNORM = 0x8E8C, COMPRESSED_SRGB_ALPHA_BPTC_UNORM = 0x8E8D;
constexpr GLenum READ_ONLY = 0x88B8, WRITE_ONLY = 0x88B9, READ_WRITE = 0x88BA;
// buffers
constexpr GLenum ARRAY_BUFFER = 0x8892, ELEMENT_ARRAY_BUFFER = 0x8893, UNIFORM_BUFFER = 0x8A11, SHADER_STORAGE_BUFFER = 0x90D2,
                 DRAW_INDIRECT_BUFFER = 0x8F3F, DISPATCH_INDIRECT_BUFFER = 0x90EE;
constexpr GLenum STREAM_DRAW = 0x88E0, STATIC_DRAW = 0x88E4, DYNAMIC_DRAW = 0x88E8;
constexpr GLbitfield MAP_READ_BIT = 0x0001, MAP_WRITE_BIT = 0x0002, MAP_PERSISTENT_BIT = 0x0040, MAP_COHERENT_BIT = 0x0080,
                     DYNAMIC_STORAGE_BIT = 0x0100;
constexpr GLbitfield VERTEX_ATTRIB_ARRAY_BARRIER_BIT = 0x0001, ELEMENT_ARRAY_BARRIER_BIT = 0x0002, UNIFORM_BARRIER_BIT = 0x0004,
                     TEXTURE_FETCH_BARRIER_BIT = 0x0008, SHADER_IMAGE_ACCESS_BARRIER_BIT = 0x0020, COMMAND_BARRIER_BIT = 0x0040,
                     BUFFER_UPDATE_BARRIER_BIT = 0x0200, SHADER_STORAGE_BARRIER_BIT = 0x2000, ALL_BARRIER_BITS = 0xFFFFFFFF;
// shaders / framebuffers
constexpr GLenum FRAGMENT_SHADER = 0x8B30, VERTEX_SHADER = 0x8B31, COMPUTE_SHADER = 0x91B9;
constexpr GLenum COMPILE_STATUS = 0x8B81, LINK_STATUS = 0x8B82, INFO_LOG_LENGTH = 0x8B84;
constexpr GLenum FRAMEBUFFER = 0x8D40, READ_FRAMEBUFFER = 0x8CA8, DRAW_FRAMEBUFFER = 0x8CA9, COLOR_ATTACHMENT0 = 0x8CE0,
                 DEPTH_ATTACHMENT = 0x8D00, FRAMEBUFFER_COMPLETE = 0x8CD5;
// queries / sync / misc
constexpr GLenum TIME_ELAPSED = 0x88BF, QUERY_RESULT = 0x8866, QUERY_RESULT_AVAILABLE = 0x8867;
constexpr GLenum SYNC_GPU_COMMANDS_COMPLETE = 0x9117, ALREADY_SIGNALED = 0x911A, TIMEOUT_EXPIRED = 0x911B,
                 CONDITION_SATISFIED = 0x911C, WAIT_FAILED = 0x911D;
constexpr GLbitfield SYNC_FLUSH_COMMANDS_BIT = 0x0001;
constexpr GLenum LOWER_LEFT = 0x8CA1, ZERO_TO_ONE = 0x935F, NEGATIVE_ONE_TO_ONE = 0x935E;
// texture streaming / memory queries (HIRES)
constexpr GLenum PIXEL_UNPACK_BUFFER = 0x88EC, TEXTURE_MIN_LOD = 0x813A, TEXTURE_BASE_LEVEL = 0x813C, EXTENSIONS = 0x1F03,
                 NUM_EXTENSIONS = 0x821D, MAX_TEXTURE_MAX_ANISOTROPY = 0x84FF;
constexpr GLenum GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX = 0x9047, GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX = 0x9048,
                 GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX = 0x9049, TEXTURE_FREE_MEMORY_ATI = 0x87FC;
constexpr GLenum DEBUG_OUTPUT = 0x92E0, DEBUG_OUTPUT_SYNCHRONOUS = 0x8242, DEBUG_SEVERITY_HIGH = 0x9146,
                 DEBUG_SEVERITY_MEDIUM = 0x9147, DEBUG_SEVERITY_LOW = 0x9148, DEBUG_SEVERITY_NOTIFICATION = 0x826B;
// clang-format on

#define MM_GL_FUNCTIONS(X)                                                                                                   \
    X(const GLubyte*, GetString, (GLenum name))                                                                              \
    X(GLenum, GetError, ())                                                                                                  \
    X(void, GetIntegerv, (GLenum p, GLint * v))                                                                              \
    X(const GLubyte*, GetStringi, (GLenum name, GLuint index))                                                               \
    X(void, GetFloatv, (GLenum p, GLfloat * v))                                                                              \
    X(void, Viewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                                              \
    X(void, Scissor, (GLint x, GLint y, GLsizei w, GLsizei h))                                                               \
    X(void, ClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                                                        \
    X(void, Clear, (GLbitfield mask))                                                                                        \
    X(void, Enable, (GLenum cap))                                                                                            \
    X(void, Disable, (GLenum cap))                                                                                           \
    X(void, BlendFunc, (GLenum s, GLenum d))                                                                                 \
    X(void, BlendFunci, (GLuint slot, GLenum s, GLenum d))                                                                   \
    X(void, BlendFuncSeparate, (GLenum sRgb, GLenum dRgb, GLenum sA, GLenum dA))                                             \
    X(void, ColorMask, (GLboolean r, GLboolean g, GLboolean b, GLboolean a))                                                 \
    X(void, DepthFunc, (GLenum f))                                                                                           \
    X(void, DepthMask, (GLboolean flag))                                                                                     \
    X(void, CullFace, (GLenum mode))                                                                                         \
    X(void, FrontFace, (GLenum mode))                                                                                        \
    X(void, PolygonOffset, (GLfloat factor, GLfloat units))                                                                  \
    X(void, PolygonMode, (GLenum face, GLenum mode))                                                                         \
    X(void, ClipControl, (GLenum origin, GLenum depth))                                                                      \
    X(void, PixelStorei, (GLenum p, GLint v))                                                                                \
    X(void, ReadBuffer, (GLenum mode))                                                                                       \
    X(void, DrawBuffer, (GLenum mode))                                                                                       \
    X(void, ReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void* data))                            \
    /* classic objects (2D UI path) */                                                                                       \
    X(void, GenTextures, (GLsizei n, GLuint * t))                                                                            \
    X(void, DeleteTextures, (GLsizei n, const GLuint* t))                                                                    \
    X(void, BindTexture, (GLenum target, GLuint t))                                                                          \
    X(void, ActiveTexture, (GLenum unit))                                                                                    \
    X(void, TexParameteri, (GLenum target, GLenum p, GLint v))                                                               \
    X(void, TexImage2D, (GLenum target, GLint lvl, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum fmt, GLenum type,  \
                         const void* data))                                                                                  \
    X(void, TexSubImage2D, (GLenum target, GLint lvl, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type,       \
                            const void* data))                                                                               \
    X(void, GenBuffers, (GLsizei n, GLuint * b))                                                                             \
    X(void, DeleteBuffers, (GLsizei n, const GLuint* b))                                                                     \
    X(void, BindBuffer, (GLenum target, GLuint b))                                                                           \
    X(void, BufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage))                                    \
    X(void, BufferSubData, (GLenum target, GLintptr off, GLsizeiptr size, const void* data))                                 \
    X(void, GenVertexArrays, (GLsizei n, GLuint * a))                                                                        \
    X(void, DeleteVertexArrays, (GLsizei n, const GLuint* a))                                                                \
    X(void, BindVertexArray, (GLuint a))                                                                                     \
    X(void, EnableVertexAttribArray, (GLuint i))                                                                             \
    X(void, VertexAttribPointer, (GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void* ptr))       \
    X(void, VertexAttribDivisor, (GLuint i, GLuint divisor))                                                                 \
    X(void, GenFramebuffers, (GLsizei n, GLuint * f))                                                                        \
    X(void, DeleteFramebuffers, (GLsizei n, const GLuint* f))                                                                \
    X(void, BindFramebuffer, (GLenum target, GLuint f))                                                                      \
    X(void, FramebufferTexture2D, (GLenum target, GLenum att, GLenum textarget, GLuint tex, GLint lvl))                      \
    X(GLenum, CheckFramebufferStatus, (GLenum target))                                                                       \
    /* draws */                                                                                                              \
    X(void, DrawArrays, (GLenum mode, GLint first, GLsizei count))                                                           \
    X(void, DrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, GLsizei instances))                               \
    X(void, DrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))                                    \
    X(void, DrawElementsInstancedBaseVertexBaseInstance, (GLenum mode, GLsizei count, GLenum type, const void* idx,          \
                                                          GLsizei n, GLint baseVertex, GLuint baseInstance))                 \
    X(void, DrawArraysIndirect, (GLenum mode, const void* indirect))                                                         \
    X(void, MultiDrawElementsIndirect, (GLenum mode, GLenum type, const void* indirect, GLsizei count, GLsizei stride))      \
    X(void, DispatchCompute, (GLuint x, GLuint y, GLuint z))                                                                 \
    X(void, MemoryBarrier, (GLbitfield barriers))                                                                            \
    /* shaders */                                                                                                            \
    X(GLuint, CreateShader, (GLenum type))                                                                                   \
    X(void, ShaderSource, (GLuint s, GLsizei n, const GLchar* const* src, const GLint* len))                                 \
    X(void, CompileShader, (GLuint s))                                                                                       \
    X(void, GetShaderiv, (GLuint s, GLenum p, GLint * v))                                                                    \
    X(void, GetShaderInfoLog, (GLuint s, GLsizei max, GLsizei * len, GLchar * log))                                          \
    X(void, DeleteShader, (GLuint s))                                                                                        \
    X(GLuint, CreateProgram, ())                                                                                             \
    X(void, AttachShader, (GLuint p, GLuint s))                                                                              \
    X(void, LinkProgram, (GLuint p))                                                                                         \
    X(void, GetProgramiv, (GLuint p, GLenum pname, GLint * v))                                                               \
    X(void, GetProgramInfoLog, (GLuint p, GLsizei max, GLsizei * len, GLchar * log))                                         \
    X(void, DeleteProgram, (GLuint p))                                                                                       \
    X(void, UseProgram, (GLuint p))                                                                                          \
    X(GLint, GetUniformLocation, (GLuint p, const GLchar* name))                                                             \
    X(void, Uniform1i, (GLint l, GLint v))                                                                                   \
    X(void, Uniform1f, (GLint l, GLfloat v))                                                                                 \
    X(void, Uniform2f, (GLint l, GLfloat a, GLfloat b))                                                                      \
    X(void, Uniform3f, (GLint l, GLfloat a, GLfloat b, GLfloat c))                                                           \
    X(void, Uniform4f, (GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d))                                                \
    X(void, Uniform1iv, (GLint l, GLsizei n, const GLint* v))                                                                \
    X(void, Uniform1fv, (GLint l, GLsizei n, const GLfloat* v))                                                              \
    X(void, Uniform4fv, (GLint l, GLsizei n, const GLfloat* v))                                                              \
    X(void, UniformMatrix4fv, (GLint l, GLsizei n, GLboolean transpose, const GLfloat* v))                                   \
    /* DSA: buffers */                                                                                                       \
    X(void, CreateBuffers, (GLsizei n, GLuint * b))                                                                          \
    X(void, NamedBufferStorage, (GLuint b, GLsizeiptr size, const void* data, GLbitfield flags))                             \
    X(void, NamedBufferData, (GLuint b, GLsizeiptr size, const void* data, GLenum usage))                                    \
    X(void, NamedBufferSubData, (GLuint b, GLintptr off, GLsizeiptr size, const void* data))                                 \
    X(void, CopyNamedBufferSubData, (GLuint src, GLuint dst, GLintptr srcOff, GLintptr dstOff, GLsizeiptr size))             \
    X(void*, MapNamedBufferRange, (GLuint b, GLintptr off, GLsizeiptr len, GLbitfield access))                               \
    X(GLboolean, UnmapNamedBuffer, (GLuint b))                                                                               \
    X(void, BindBufferBase, (GLenum target, GLuint index, GLuint b))                                                         \
    X(void, BindBufferRange, (GLenum target, GLuint index, GLuint b, GLintptr off, GLsizeiptr size))                         \
    /* DSA: textures */                                                                                                      \
    X(void, CreateTextures, (GLenum target, GLsizei n, GLuint * t))                                                          \
    X(void, TextureStorage2D, (GLuint t, GLsizei levels, GLenum ifmt, GLsizei w, GLsizei h))                                 \
    X(void, TextureStorage3D, (GLuint t, GLsizei levels, GLenum ifmt, GLsizei w, GLsizei h, GLsizei d))                      \
    X(void, TextureSubImage2D, (GLuint t, GLint lvl, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLenum type,        \
                                const void* data))                                                                           \
    X(void, TextureSubImage3D, (GLuint t, GLint lvl, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei d, GLenum fmt, \
                                GLenum type, const void* data))                                                              \
    X(void, CompressedTextureSubImage2D, (GLuint t, GLint lvl, GLint x, GLint y, GLsizei w, GLsizei h, GLenum fmt, GLsizei size, const void* data)) \
    X(void, CompressedTextureSubImage3D, (GLuint t, GLint lvl, GLint x, GLint y, GLint z, GLsizei w, GLsizei h, GLsizei d,   \
                                          GLenum fmt, GLsizei size, const void* data))                                     \
    X(void, TextureParameteri, (GLuint t, GLenum p, GLint v))                                                                \
    X(void, TextureParameterf, (GLuint t, GLenum p, GLfloat v))                                                              \
    X(void, TextureParameterfv, (GLuint t, GLenum p, const GLfloat* v))                                                      \
    X(void, GenerateTextureMipmap, (GLuint t))                                                                               \
    X(void, BindTextureUnit, (GLuint unit, GLuint t))                                                                        \
    X(void, BindImageTexture, (GLuint unit, GLuint t, GLint lvl, GLboolean layered, GLint layer, GLenum access, GLenum fmt)) \
    /* DSA: framebuffers */                                                                                                  \
    X(void, CreateFramebuffers, (GLsizei n, GLuint * f))                                                                     \
    X(void, NamedFramebufferTexture, (GLuint f, GLenum att, GLuint t, GLint lvl))                                            \
    X(void, NamedFramebufferTextureLayer, (GLuint f, GLenum att, GLuint t, GLint lvl, GLint layer))                          \
    X(void, NamedFramebufferDrawBuffer, (GLuint f, GLenum buf))                                                              \
    X(void, NamedFramebufferDrawBuffers, (GLuint f, GLsizei n, const GLenum* bufs))                                          \
    X(void, NamedFramebufferReadBuffer, (GLuint f, GLenum buf))                                                              \
    X(GLenum, CheckNamedFramebufferStatus, (GLuint f, GLenum target))                                                        \
    X(void, ClearNamedFramebufferfv, (GLuint f, GLenum buffer, GLint drawbuffer, const GLfloat* value))                      \
    X(void, BlitNamedFramebuffer, (GLuint src, GLuint dst, GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, \
                                   GLint dx1, GLint dy1, GLbitfield mask, GLenum filter))                                    \
    /* DSA: vertex arrays */                                                                                                 \
    X(void, CreateVertexArrays, (GLsizei n, GLuint * a))                                                                     \
    X(void, VertexArrayVertexBuffer, (GLuint vao, GLuint binding, GLuint b, GLintptr off, GLsizei stride))                   \
    X(void, VertexArrayElementBuffer, (GLuint vao, GLuint b))                                                                \
    X(void, EnableVertexArrayAttrib, (GLuint vao, GLuint index))                                                             \
    X(void, VertexArrayAttribFormat, (GLuint vao, GLuint index, GLint size, GLenum type, GLboolean norm, GLuint relOff))     \
    X(void, VertexArrayAttribIFormat, (GLuint vao, GLuint index, GLint size, GLenum type, GLuint relOff))                    \
    X(void, VertexArrayAttribBinding, (GLuint vao, GLuint index, GLuint binding))                                            \
    X(void, VertexArrayBindingDivisor, (GLuint vao, GLuint binding, GLuint divisor))                                         \
    /* queries, sync, debug */                                                                                               \
    X(void, GenQueries, (GLsizei n, GLuint * q))                                                                             \
    X(void, DeleteQueries, (GLsizei n, const GLuint* q))                                                                     \
    X(void, BeginQuery, (GLenum target, GLuint q))                                                                           \
    X(void, EndQuery, (GLenum target))                                                                                       \
    X(void, GetQueryObjectiv, (GLuint q, GLenum pname, GLint * v))                                                           \
    X(void, GetQueryObjectui64v, (GLuint q, GLenum pname, GLuint64 * v))                                                     \
    X(GLsync, FenceSync, (GLenum condition, GLbitfield flags))                                                               \
    X(GLenum, ClientWaitSync, (GLsync s, GLbitfield flags, GLuint64 timeout))                                                \
    X(void, DeleteSync, (GLsync s))                                                                                          \
    X(void, DebugMessageCallback, (GLDEBUGPROC cb, const void* user))

#define MM_GL_DECLARE(ret, name, args) \
    using PFN_##name = ret(MM_APIENTRY*) args; \
    extern PFN_##name name;
MM_GL_FUNCTIONS(MM_GL_DECLARE)
#undef MM_GL_DECLARE

using ProcLoader = void* (*)(const char* name);
/** Resolves all functions; returns the name of the first missing one, or nullptr. */
const char* load(ProcLoader loader);
/** Lets the driver compile shaders on as many threads as it likes, where it knows the extension. */
void compileShadersInParallel(ProcLoader loader);
/** Routes GL debug messages (errors, perf warnings) to stderr. */
void enableDebugOutput();

}  // namespace mm::gl

namespace mm {

/** Per-frame counters for the profiler overlay. */
struct GpuStats {
    int drawCalls = 0;
    int dispatches = 0;
    int64_t triangles = 0;
    void reset() { drawCalls = dispatches = 0; triangles = 0; }
};
extern GpuStats gpuStats;

enum class BlendMode { None, Alpha, Additive };
void setBlend(BlendMode mode);

/** Shared unit quad (0..1) as a 4-vertex triangle strip (2D UI path). */
gl::GLuint createUnitQuad();
void bindUnitQuad(gl::GLuint quad);

}  // namespace mm
