#include "engine/gfx/shader.hpp"

#include <sstream>
#include <stdexcept>
#include <vector>

namespace mm {
namespace {

gl::GLuint compile(gl::GLenum type, const std::string& src, const std::string& name) {
    const gl::GLuint sh = gl::CreateShader(type);
    const char* p = src.c_str();
    gl::ShaderSource(sh, 1, &p, nullptr);
    gl::CompileShader(sh);
    gl::GLint ok = 0;
    gl::GetShaderiv(sh, gl::COMPILE_STATUS, &ok);
    if (!ok) {
        gl::GLint len = 0;
        gl::GetShaderiv(sh, gl::INFO_LOG_LENGTH, &len);
        std::vector<char> log(size_t(len) + 1);
        gl::GetShaderInfoLog(sh, len, nullptr, log.data());
        std::ostringstream os;
        os << "Shader \"" << name << "\" (" << (type == gl::VERTEX_SHADER ? "vertex" : "fragment")
           << ") kompiliert nicht:\n" << log.data() << "\n";
        std::istringstream lines(src);
        std::string line;
        for (int n = 1; std::getline(lines, line); ++n) os << n << ": " << line << "\n";
        gl::DeleteShader(sh);
        throw std::runtime_error(os.str());
    }
    return sh;
}

}  // namespace

Shader::Shader(const std::string& vs, const std::string& fs, std::string name) : name_(std::move(name)) {
    const gl::GLuint v = compile(gl::VERTEX_SHADER, vs, name_);
    const gl::GLuint f = compile(gl::FRAGMENT_SHADER, fs, name_);
    program_ = gl::CreateProgram();
    gl::AttachShader(program_, v);
    gl::AttachShader(program_, f);
    gl::LinkProgram(program_);
    gl::DeleteShader(v);
    gl::DeleteShader(f);
    gl::GLint ok = 0;
    gl::GetProgramiv(program_, gl::LINK_STATUS, &ok);
    if (!ok) {
        char log[2048] = {};
        gl::GetProgramInfoLog(program_, sizeof(log) - 1, nullptr, log);
        throw std::runtime_error("Shader \"" + name_ + "\" linkt nicht: " + log);
    }
}

Shader::~Shader() {
    if (program_) gl::DeleteProgram(program_);
}

Shader& Shader::use() {
    gl::UseProgram(program_);
    return *this;
}

gl::GLint Shader::loc(const char* name) {
    auto it = locations_.find(name);
    if (it != locations_.end()) return it->second;
    const gl::GLint l = gl::GetUniformLocation(program_, name);
    locations_.emplace(name, l);
    return l;
}

Shader& Shader::setInt(const char* n, int v) { gl::Uniform1i(loc(n), v); return *this; }
Shader& Shader::setFloat(const char* n, float v) { gl::Uniform1f(loc(n), v); return *this; }
Shader& Shader::setVec2(const char* n, float x, float y) { gl::Uniform2f(loc(n), x, y); return *this; }
Shader& Shader::setVec3(const char* n, float x, float y, float z) { gl::Uniform3f(loc(n), x, y, z); return *this; }
Shader& Shader::setVec4(const char* n, float x, float y, float z, float w) { gl::Uniform4f(loc(n), x, y, z, w); return *this; }

Shader& Shader::setMat4(const char* n, const float* m) { gl::UniformMatrix4fv(loc(n), 1, gl::FALSE_, m); return *this; }
Shader& Shader::setVec3Array(const char* n, const float* v, int c) { gl::Uniform3fv(loc(n), c, v); return *this; }
Shader& Shader::setVec4Array(const char* n, const float* v, int c) { gl::Uniform4fv(loc(n), c, v); return *this; }

}  // namespace mm
