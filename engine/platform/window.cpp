#include "engine/platform/window.hpp"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "engine/gfx/gl.hpp"

namespace mm {
namespace {

void appendUtf8(std::string& s, unsigned cp) {
    if (cp < 0x80) {
        s += char(cp);
    } else if (cp < 0x800) {
        s += char(0xc0 | (cp >> 6));
        s += char(0x80 | (cp & 0x3f));
    } else if (cp < 0x10000) {
        s += char(0xe0 | (cp >> 12));
        s += char(0x80 | ((cp >> 6) & 0x3f));
        s += char(0x80 | (cp & 0x3f));
    } else {
        s += char(0xf0 | (cp >> 18));
        s += char(0x80 | ((cp >> 12) & 0x3f));
        s += char(0x80 | ((cp >> 6) & 0x3f));
        s += char(0x80 | (cp & 0x3f));
    }
}

Input& inputOf(GLFWwindow* w) { return *static_cast<Input*>(glfwGetWindowUserPointer(w)); }

}  // namespace

Window::Window(const WindowConfig& cfg) {
    glfwSetErrorCallback([](int code, const char* desc) { fprintf(stderr, "GLFW Fehler %d: %s\n", code, desc); });
    if (!glfwInit()) throw std::runtime_error("GLFW konnte nicht initialisiert werden");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    if (cfg.debugGl) glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, cfg.visible ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    handle_ = glfwCreateWindow(cfg.width, cfg.height, cfg.title.c_str(), nullptr, nullptr);
    if (!handle_) {
        glfwTerminate();
        throw std::runtime_error("Fenster/OpenGL-4.5-Kontext konnte nicht erstellt werden (GPU/Treiber zu alt?)");
    }
    glfwMakeContextCurrent(handle_);
    glfwSwapInterval(cfg.vsync ? 1 : 0);
    if (const char* missing = gl::load([](const char* n) { return reinterpret_cast<void*>(glfwGetProcAddress(n)); }))
        throw std::runtime_error(std::string("OpenGL-Funktion fehlt: ") + missing);
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    gl::PixelStorei(gl::PACK_ALIGNMENT, 1);
    gl::Disable(gl::DEPTH_TEST);
    gl::Disable(gl::CULL_FACE);
    if (cfg.debugGl) gl::enableDebugOutput();
    winW_ = cfg.width;
    winH_ = cfg.height;
    if (cfg.fullscreen && cfg.visible) setFullscreen(true);

    glfwSetWindowUserPointer(handle_, &input_);
    glfwSetKeyCallback(handle_, [](GLFWwindow* w, int key, int, int action, int) {
        if (key < 0 || key > GLFW_KEY_LAST) return;
        Input& in = inputOf(w);
        if (action == GLFW_PRESS) {
            in.down_[size_t(key)] = true;
            in.pressed_[size_t(key)] = true;
        } else if (action == GLFW_REPEAT && key == GLFW_KEY_BACKSPACE) {
            in.pressed_[size_t(key)] = true;
        } else if (action == GLFW_RELEASE) {
            in.down_[size_t(key)] = false;
        }
    });
    glfwSetCharCallback(handle_, [](GLFWwindow* w, unsigned cp) { appendUtf8(inputOf(w).text_, cp); });
    glfwSetScrollCallback(handle_, [](GLFWwindow* w, double, double dy) { inputOf(w).wheel_ += dy; });
    glfwSetCursorPosCallback(handle_, [](GLFWwindow* w, double x, double y) {
        Input& in = inputOf(w);
        if (in.hasLast_) {
            in.mdx_ += x - in.lastX_;
            in.mdy_ += y - in.lastY_;
        }
        in.lastX_ = x;
        in.lastY_ = y;
        in.hasLast_ = true;
        in.mouseX = x;
        in.mouseY = y;
    });
    glfwSetMouseButtonCallback(handle_, [](GLFWwindow* w, int button, int action, int) {
        if (button < 0 || button >= 8) return;
        Input& in = inputOf(w);
        in.mouse_[size_t(button)] = action == GLFW_PRESS;
        if (action == GLFW_PRESS) in.mousePressed_[size_t(button)] = true;
    });
    glfwSetWindowFocusCallback(handle_, [](GLFWwindow* w, int focused) {
        if (!focused) inputOf(w).down_.fill(false);
    });
}

Window::~Window() {
    if (handle_) glfwDestroyWindow(handle_);
    glfwTerminate();
}

int Window::framebufferWidth() const {
    int w, h;
    glfwGetFramebufferSize(handle_, &w, &h);
    return w;
}

int Window::framebufferHeight() const {
    int w, h;
    glfwGetFramebufferSize(handle_, &w, &h);
    return h;
}

double Window::pixelRatio() const {
    int ww, wh;
    glfwGetWindowSize(handle_, &ww, &wh);
    return ww > 0 ? double(framebufferWidth()) / ww : 1.0;
}

std::vector<uint8_t> Window::readPixels(int& w, int& h) const {
    w = framebufferWidth();
    h = framebufferHeight();
    std::vector<uint8_t> px(size_t(w) * size_t(h) * 4), out(px.size());
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
    gl::ReadBuffer(gl::BACK);
    gl::ReadPixels(0, 0, w, h, gl::RGBA, gl::UNSIGNED_BYTE, px.data());
    const size_t row = size_t(w) * 4;
    for (int y = 0; y < h; ++y) std::copy_n(px.begin() + ptrdiff_t(size_t(h - 1 - y) * row), row, out.begin() + ptrdiff_t(size_t(y) * row));
    for (size_t i = 3; i < out.size(); i += 4) out[i] = 255;
    return out;
}

void Window::captureMouse(bool capture) {
    captured_ = capture;
    glfwSetInputMode(handle_, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (capture && glfwRawMouseMotionSupported()) glfwSetInputMode(handle_, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
}

void Window::setFullscreen(bool on) {
    if (on == fullscreen()) return;
    if (on) {
        glfwGetWindowPos(handle_, &winX_, &winY_);
        glfwGetWindowSize(handle_, &winW_, &winH_);
        // Use the monitor the window is mostly on, falling back to the primary one.
        GLFWmonitor* best = glfwGetPrimaryMonitor();
        int count = 0, bestArea = 0;
        GLFWmonitor** mons = glfwGetMonitors(&count);
        for (int i = 0; i < count; ++i) {
            const GLFWvidmode* m = glfwGetVideoMode(mons[i]);
            int mx, my;
            glfwGetMonitorPos(mons[i], &mx, &my);
            const int ox = std::max(0, std::min(winX_ + winW_, mx + m->width) - std::max(winX_, mx));
            const int oy = std::max(0, std::min(winY_ + winH_, my + m->height) - std::max(winY_, my));
            if (ox * oy > bestArea) bestArea = ox * oy, best = mons[i];
        }
        if (!best) return;
        // Current video mode -> no mode switch, just a borderless fullscreen window.
        const GLFWvidmode* mode = glfwGetVideoMode(best);
        glfwSetWindowMonitor(handle_, best, 0, 0, mode->width, mode->height, mode->refreshRate);
    } else {
        glfwSetWindowMonitor(handle_, nullptr, winX_, winY_, winW_, winH_, 0);
    }
    input_.hasLast_ = false;  // avoid a mouse-look jump from the resize
}

std::string Window::glInfo() const {
    auto str = [](gl::GLenum e) { const auto* s = gl::GetString(e); return s ? std::string(reinterpret_cast<const char*>(s)) : std::string("?"); };
    return str(gl::VERSION) + " | " + str(gl::RENDERER);
}

}  // namespace mm
