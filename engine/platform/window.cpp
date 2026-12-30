#include "engine/platform/window.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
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

bool runningOnWsl() {
#ifdef __linux__
    if (std::getenv("WSL_DISTRO_NAME")) return true;
    std::ifstream f("/proc/sys/kernel/osrelease");
    const std::string rel{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    return rel.find("microsoft") != std::string::npos || rel.find("WSL") != std::string::npos;
#else
    return false;
#endif
}

/** Mouse-look mode: "soft" (hidden cursor, deltas from absolute positions) where GLFW's disabled cursor gets
 * no motion - WSLg forwards the pointer over RDP without warping or XInput2 raw events. MM_MOUSE_LOOK=soft|lock
 * overrides the detection. */
bool useSoftLook() {
    if (const char* m = std::getenv("MM_MOUSE_LOOK")) return std::strcmp(m, "lock") != 0;
    return runningOnWsl();
}

bool envIs(const char* value, const char* want) { return value && std::strcmp(value, want) == 0; }

/** MM_FULLSCREEN=borderless|exclusive|auto; auto = borderless: an exclusive window minimises as soon as another
 * one comes to the front, and WSLg keeps the Windows frame around it. */
FullscreenMode chooseFullscreenMode() {
    const char* m = std::getenv("MM_FULLSCREEN");
    if (envIs(m, "borderless")) return FullscreenMode::Borderless;
    if (envIs(m, "exclusive")) return FullscreenMode::Exclusive;
    if (m && !envIs(m, "auto") && *m) fprintf(stderr, "MM_FULLSCREEN=%s unbekannt (borderless|exclusive|auto), nehme auto\n", m);
    return FullscreenMode::Borderless;
}

/** Picks the GLFW platform before glfwInit. MM_GLFW_PLATFORM=x11|wayland|auto. auto = X11 (XWayland) for visible
 * windows on WSL: there a window can be positioned and undecorated, which borderless fullscreen needs (Wayland
 * gives a client no position). Elsewhere GLFW decides. Returns true when a platform was forced by auto, so a
 * failed init can retry with GLFW's own choice. */
bool hintPlatform([[maybe_unused]] bool visible) {
#ifdef GLFW_PLATFORM
    const char* p = std::getenv("MM_GLFW_PLATFORM");
    int want = GLFW_ANY_PLATFORM;
    bool fromAuto = false;
    if (envIs(p, "x11")) want = GLFW_PLATFORM_X11;
    else if (envIs(p, "wayland")) want = GLFW_PLATFORM_WAYLAND;
    else {
        if (p && *p && !envIs(p, "auto")) fprintf(stderr, "MM_GLFW_PLATFORM=%s unbekannt (x11|wayland|auto), nehme auto\n", p);
        if (visible && runningOnWsl() && std::getenv("DISPLAY") && glfwPlatformSupported(GLFW_PLATFORM_X11)) {
            want = GLFW_PLATFORM_X11;
            fromAuto = true;
        }
    }
    glfwInitHint(GLFW_PLATFORM, want);
    return fromAuto;
#else
    if (std::getenv("MM_GLFW_PLATFORM")) fprintf(stderr, "MM_GLFW_PLATFORM braucht GLFW >= 3.4, ignoriert\n");
    return false;
#endif
}

const char* platformName() {
#ifdef GLFW_PLATFORM
    switch (glfwGetPlatform()) {
        case GLFW_PLATFORM_X11: return "X11";
        case GLFW_PLATFORM_WAYLAND: return "Wayland";
        case GLFW_PLATFORM_WIN32: return "Win32";
        case GLFW_PLATFORM_COCOA: return "Cocoa";
        case GLFW_PLATFORM_NULL: return "Null";
        default: return "?";
    }
#else
    return "Standard";
#endif
}

const char* modeName(FullscreenMode m) { return m == FullscreenMode::Borderless ? "randlos" : "exklusiv"; }

}  // namespace

Window::Window(const WindowConfig& cfg) {
    glfwSetErrorCallback([](int code, const char* desc) { fprintf(stderr, "GLFW Fehler %d: %s\n", code, desc); });
    auto create = [&]() -> GLFWwindow* {
        if (!glfwInit()) return nullptr;
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        if (cfg.debugGl) glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_VISIBLE, cfg.visible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_DEPTH_BITS, 0);
        glfwWindowHint(GLFW_STENCIL_BITS, 0);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
        glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);
        GLFWwindow* w = glfwCreateWindow(cfg.width, cfg.height, cfg.title.c_str(), nullptr, nullptr);
        if (!w) glfwTerminate();
        return w;
    };
    const bool autoPlatform = hintPlatform(cfg.visible);
    handle_ = create();
#ifdef GLFW_PLATFORM
    if (!handle_ && autoPlatform) {  // X11 picked by auto but unusable (no XWayland/GLX): let GLFW choose
        std::printf("Fenster: X11 nicht nutzbar, nehme GLFW-Standardplattform\n");
        glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
        handle_ = create();
    }
#else
    (void)autoPlatform;
#endif
    if (!handle_) throw std::runtime_error("Fenster/OpenGL-4.5-Kontext konnte nicht erstellt werden (GPU/Treiber zu alt?)");
    glfwMakeContextCurrent(handle_);
    softLook_ = useSoftLook();
    fsMode_ = chooseFullscreenMode();
#ifdef GLFW_PLATFORM
    canPosition_ = glfwGetPlatform() != GLFW_PLATFORM_WAYLAND;
#endif
    if (cfg.visible)
        std::printf("Fenster: Plattform %s, Vollbild %s, Mausblick %s\n", platformName(), modeName(fsMode_), softLook_ ? "weich (ohne Zeigerfang)" : "gefangen");
    if (cfg.fullscreen && cfg.visible) setFullscreen(true);
    glfwSwapInterval(cfg.vsync ? 1 : 0);
    const gl::ProcLoader findFunction = [](const char* name) { return reinterpret_cast<void*>(glfwGetProcAddress(name)); };
    if (const char* missing = gl::load(findFunction)) throw std::runtime_error(std::string("OpenGL-Funktion fehlt: ") + missing);
    gl::compileShadersInParallel(findFunction);
    gl::PixelStorei(gl::UNPACK_ALIGNMENT, 1);
    gl::PixelStorei(gl::PACK_ALIGNMENT, 1);
    gl::Disable(gl::DEPTH_TEST);
    gl::Disable(gl::CULL_FACE);
    if (cfg.debugGl) gl::enableDebugOutput();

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
        if (focused) return;
        inputOf(w).down_.fill(false);
        inputOf(w).mouse_.fill(false);  // a button release may never arrive (would keep mouse-look captured)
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
    // GLFW remembers the cursor position when disabling it and puts it back when it is shown again.
    // Drop pending motion and re-base the next delta so the mode switch (cursor warp) never reads as a jump.
    input_.mdx_ = input_.mdy_ = 0;
    input_.hasLast_ = false;
    if (softLook_) {  // hide only: motion keeps arriving as absolute positions (stops at the screen edge)
        glfwSetInputMode(handle_, GLFW_CURSOR, capture ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
        return;
    }
    glfwSetInputMode(handle_, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (capture && glfwRawMouseMotionSupported()) glfwSetInputMode(handle_, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
}

void Window::setFullscreen(bool on) {
    if (on == fullscreen_) return;
    if (on) {
        GLFWmonitor* mon = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = mon ? glfwGetVideoMode(mon) : nullptr;
        if (!mode) {
            std::printf("Vollbild nicht moeglich: kein Monitor gefunden\n");
            return;
        }
        // Remember the windowed rect (client area, screen coordinates) to restore it exactly on the way back.
        if (canPosition_) glfwGetWindowPos(handle_, &winX_, &winY_);
        glfwGetWindowSize(handle_, &winW_, &winH_);
        int mx = 0, my = 0;
        glfwGetMonitorPos(mon, &mx, &my);
        if (fsMode_ == FullscreenMode::Borderless) {
            // Undecorate first so the window manager does not keep room for a frame, then cover the monitor.
            glfwSetWindowAttrib(handle_, GLFW_DECORATED, GLFW_FALSE);
            if (canPosition_) glfwSetWindowPos(handle_, mx, my);
            glfwSetWindowSize(handle_, mode->width, mode->height);
        } else {
            glfwSetWindowMonitor(handle_, mon, 0, 0, mode->width, mode->height, mode->refreshRate);
        }
        std::printf("Vollbild an: %s, %dx%d bei %d,%d (Plattform %s)\n", modeName(fsMode_), mode->width, mode->height, mx, my, platformName());
    } else {
        if (fsMode_ == FullscreenMode::Borderless) {
            glfwSetWindowAttrib(handle_, GLFW_DECORATED, GLFW_TRUE);
            glfwSetWindowSize(handle_, winW_, winH_);
            if (canPosition_) glfwSetWindowPos(handle_, winX_, winY_);
        } else {
            glfwSetWindowMonitor(handle_, nullptr, winX_, winY_, winW_, winH_, 0);
        }
        std::printf("Vollbild aus: Fenster %dx%d bei %d,%d\n", winW_, winH_, winX_, winY_);
    }
    fullscreen_ = on;
    input_.hasLast_ = false;  // the window moved under the cursor: re-base the next mouse delta
}

std::string Window::glInfo() const {
    auto str = [](gl::GLenum e) { const auto* s = gl::GetString(e); return s ? std::string(reinterpret_cast<const char*>(s)) : std::string("?"); };
    return str(gl::VERSION) + " | " + str(gl::RENDERER);
}

}  // namespace mm
