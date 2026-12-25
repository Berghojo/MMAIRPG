#include "engine/gfx/shader.hpp"

#include <atomic>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace mm {
namespace {

const char* stageName(gl::GLenum type) {
    return type == gl::VERTEX_SHADER ? "vertex" : type == gl::FRAGMENT_SHADER ? "fragment" : "compute";
}

// MM_DUMP_SHADERS=<dir>: write each stage exactly as passed to glShaderSource to <dir>/<name>.<n>.<ext>
// (offline validation by tools/check.sh --static). One getenv per program; nothing else when unset.
void dumpStage(const char* dir, int n, gl::GLenum type, const std::string& src, std::string name) {
    for (char& c : name)
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-') c = '_';
    const char* ext = type == gl::VERTEX_SHADER ? "vert" : type == gl::FRAGMENT_SHADER ? "frag" : "comp";
    std::ofstream(std::string(dir) + "/" + name + "." + std::to_string(n) + "." + ext, std::ios::binary) << src;
}

int dumpIndex() {
    static std::atomic<int> counter{0};
    return std::getenv("MM_DUMP_SHADERS") ? counter++ : -1;
}

gl::GLuint compile(gl::GLenum type, const std::string& src, const std::string& name, int dump = -1) {
    if (dump >= 0) dumpStage(std::getenv("MM_DUMP_SHADERS"), dump, type, src, name);
    const gl::GLuint sh = gl::CreateShader(type);
    const char* p = src.c_str();
    gl::ShaderSource(sh, 1, &p, nullptr);
    gl::CompileShader(sh);
    gl::GLint ok = 0;
    gl::GetShaderiv(sh, gl::COMPILE_STATUS, &ok);
    if (!ok) {
        gl::GLint len = 0;
        gl::GetShaderiv(sh, gl::INFO_LOG_LENGTH, &len);
        std::vector<char> infoLog(size_t(len) + 1, '\0');
        gl::GetShaderInfoLog(sh, len, nullptr, infoLog.data());
        std::ostringstream os;
        os << "Shader \"" << name << "\" (" << stageName(type) << ") kompiliert nicht:\n" << infoLog.data() << "\n";
        std::istringstream lines(src);
        std::string line;
        for (int n = 1; std::getline(lines, line); ++n) os << n << ": " << line << "\n";
        gl::DeleteShader(sh);
        throw std::runtime_error(os.str());
    }
    return sh;
}

gl::GLuint link(std::initializer_list<gl::GLuint> shaders, const std::string& name) {
    const gl::GLuint p = gl::CreateProgram();
    for (gl::GLuint s : shaders) gl::AttachShader(p, s);
    gl::LinkProgram(p);
    for (gl::GLuint s : shaders) gl::DeleteShader(s);
    gl::GLint ok = 0;
    gl::GetProgramiv(p, gl::LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        gl::GetProgramInfoLog(p, sizeof(log) - 1, nullptr, log);
        throw std::runtime_error("Shader \"" + name + "\" linkt nicht: " + log);
    }
    return p;
}

}  // namespace

Shader::Shader(const std::string& vs, const std::string& fs, std::string name) : name_(std::move(name)) {
    const int dump = dumpIndex();
    program_ = link({compile(gl::VERTEX_SHADER, vs, name_, dump), compile(gl::FRAGMENT_SHADER, fs, name_, dump)}, name_);
}

Shader::Shader(const ComputeSource& cs, std::string name) : name_(std::move(name)) {
    program_ = link({compile(gl::COMPUTE_SHADER, cs.src, name_, dumpIndex())}, name_);
}

Shader::~Shader() {
    if (program_) gl::DeleteProgram(program_);
}

Shader& Shader::use() {
    gl::UseProgram(program_);
    return *this;
}

void Shader::dispatch(unsigned x, unsigned y, unsigned z) {
    gl::DispatchCompute(x, y, z);
    gpuStats.dispatches++;
}

gl::GLint Shader::loc(const char* name) {
    auto it = locations_.find(std::string_view(name));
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
Shader& Shader::setVec4Array(const char* n, const float* v, int c) { gl::Uniform4fv(loc(n), c, v); return *this; }
Shader& Shader::setIntArray(const char* n, const int* v, int c) { gl::Uniform1iv(loc(n), c, v); return *this; }
Shader& Shader::setFloatArray(const char* n, const float* v, int c) { gl::Uniform1fv(loc(n), c, v); return *this; }

}  // namespace mm
