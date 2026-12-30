#pragma once
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/gfx/gl.hpp"

namespace mm {

/** Tag type selecting the compute-shader constructor. */
struct ComputeSource {
    std::string src;
};

/**
 * GLSL program (vertex+fragment or compute) with a uniform location cache. Non-copyable.
 * The driver builds it in the background; errors are thrown on first use or by proveAll().
 */
class Shader {
public:
    Shader(const std::string& vertexSrc, const std::string& fragmentSrc, std::string name = "shader");
    /** Compute program. */
    Shader(const ComputeSource& compute, std::string name);
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader& use();
    Shader& setInt(const char* name, int v);
    Shader& setFloat(const char* name, float v);
    Shader& setVec2(const char* name, float x, float y);
    Shader& setVec3(const char* name, float x, float y, float z);
    Shader& setVec4(const char* name, float x, float y, float z, float w);
    Shader& setMat4(const char* name, const float* columnMajor);
    Shader& setVec4Array(const char* name, const float* v, int count);
    Shader& setIntArray(const char* name, const int* v, int count);
    Shader& setFloatArray(const char* name, const float* v, int count);
    /** Dispatch a compute program (must be bound). */
    void dispatch(unsigned x, unsigned y = 1, unsigned z = 1);
    /** Waits for every program not used yet and throws if one of them does not compile or link. */
    static void proveAll();

private:
    struct Stage {
        gl::GLenum type;
        gl::GLuint id;
        std::string source;
    };
    void addStage(gl::GLenum type, const std::string& source, int dump);
    void startLinking();
    void prove();
    void releaseStages();
    gl::GLint loc(const char* name);
    gl::GLuint program_ = 0;
    std::string name_;
    std::vector<Stage> unproven_;
    struct NameHash {  // heterogeneous lookup: set*("u_x") never builds a std::string
        using is_transparent = void;
        size_t operator()(std::string_view s) const { return std::hash<std::string_view>{}(s); }
    };
    std::unordered_map<std::string, gl::GLint, NameHash, std::equal_to<>> locations_;
};

/** GLSL snippet for the old 2D sprite path (UI). */
inline constexpr const char* GLSL_VIEW = R"(
uniform vec2 u_cam;
uniform vec2 u_viewport;
uniform float u_zoom;
vec4 worldToClip(vec2 world) {
  vec2 s = (world - u_cam) * u_zoom / (u_viewport * 0.5);
  return vec4(s.x, -s.y, 0.0, 1.0);
}
)";

}  // namespace mm
