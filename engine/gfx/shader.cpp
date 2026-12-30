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

std::vector<Shader*>& unprovenShaders() {
    static std::vector<Shader*> shaders;
    return shaders;
}

std::string compileError(gl::GLenum type, gl::GLuint id, const std::string& src, const std::string& name) {
    gl::GLint len = 0;
    gl::GetShaderiv(id, gl::INFO_LOG_LENGTH, &len);
    std::vector<char> infoLog(size_t(len) + 1, '\0');
    gl::GetShaderInfoLog(id, len, nullptr, infoLog.data());
    std::ostringstream os;
    os << "Shader \"" << name << "\" (" << stageName(type) << ") kompiliert nicht:\n" << infoLog.data() << "\n";
    std::istringstream lines(src);
    std::string line;
    for (int n = 1; std::getline(lines, line); ++n) os << n << ": " << line << "\n";
    return os.str();
}

}  // namespace

Shader::Shader(const std::string& vs, const std::string& fs, std::string name) : name_(std::move(name)) {
    const int dump = dumpIndex();
    addStage(gl::VERTEX_SHADER, vs, dump);
    addStage(gl::FRAGMENT_SHADER, fs, dump);
    startLinking();
}

Shader::Shader(const ComputeSource& cs, std::string name) : name_(std::move(name)) {
    addStage(gl::COMPUTE_SHADER, cs.src, dumpIndex());
    startLinking();
}

Shader::~Shader() {
    releaseStages();
    if (program_) gl::DeleteProgram(program_);
}

void Shader::addStage(gl::GLenum type, const std::string& source, int dump) {
    if (dump >= 0) dumpStage(std::getenv("MM_DUMP_SHADERS"), dump, type, source, name_);
    const gl::GLuint id = gl::CreateShader(type);
    const char* text = source.c_str();
    gl::ShaderSource(id, 1, &text, nullptr);
    gl::CompileShader(id);
    unproven_.push_back({type, id, source});
}

void Shader::startLinking() {
    program_ = gl::CreateProgram();
    for (const Stage& stage : unproven_) gl::AttachShader(program_, stage.id);
    gl::LinkProgram(program_);
    unprovenShaders().push_back(this);
}

void Shader::prove() {
    gl::GLint linked = 0;
    gl::GetProgramiv(program_, gl::LINK_STATUS, &linked);
    if (linked) {
        releaseStages();
        return;
    }
    for (const Stage& stage : unproven_) {
        gl::GLint compiled = 0;
        gl::GetShaderiv(stage.id, gl::COMPILE_STATUS, &compiled);
        if (!compiled) throw std::runtime_error(compileError(stage.type, stage.id, stage.source, name_));
    }
    char log[4096] = {};
    gl::GetProgramInfoLog(program_, sizeof(log) - 1, nullptr, log);
    throw std::runtime_error("Shader \"" + name_ + "\" linkt nicht: " + log);
}

void Shader::releaseStages() {
    if (unproven_.empty()) return;
    for (const Stage& stage : unproven_) gl::DeleteShader(stage.id);
    unproven_.clear();
    std::erase(unprovenShaders(), this);
}

void Shader::proveAll() {
    while (!unprovenShaders().empty()) unprovenShaders().back()->prove();
}

Shader& Shader::use() {
    if (!unproven_.empty()) prove();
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
