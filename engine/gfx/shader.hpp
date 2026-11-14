#pragma once
#include <string>
#include <unordered_map>

#include "engine/gfx/gl.hpp"

namespace mm {

/** GLSL 330 program with a uniform location cache. Move-only. */
class Shader {
public:
    Shader(const std::string& vertexSrc, const std::string& fragmentSrc, std::string name = "shader");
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
    Shader& setVec3Array(const char* name, const float* v, int count);
    Shader& setVec4Array(const char* name, const float* v, int count);

private:
    gl::GLint loc(const char* name);
    gl::GLuint program_ = 0;
    std::string name_;
    std::unordered_map<std::string, gl::GLint> locations_;
};

/** GLSL snippet shared by all world-space shaders: origin-relative world px -> clip space. */
inline constexpr const char* GLSL_VIEW = R"(
uniform vec2 u_cam;       // camera centre relative to the render origin (world px)
uniform vec2 u_viewport;  // target size in device px
uniform float u_zoom;     // device px per world px
vec4 worldToClip(vec2 world) {
  vec2 s = (world - u_cam) * u_zoom / (u_viewport * 0.5);
  return vec4(s.x, -s.y, 0.0, 1.0);
}
)";

}  // namespace mm
