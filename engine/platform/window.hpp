#pragma once
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace mm {

/** Keyboard/mouse state. Key codes are GLFW_KEY_* values. */
class Input {
public:
    bool isDown(int key) const { return enabled && key >= 0 && key <= GLFW_KEY_LAST && down_[size_t(key)]; }
    template <typename... K>
    bool anyDown(K... keys) const { return (isDown(keys) || ...); }
    bool wasPressed(int key) const { return key >= 0 && key <= GLFW_KEY_LAST && pressed_[size_t(key)]; }
    template <typename... K>
    bool anyPressed(K... keys) const { return (wasPressed(keys) || ...); }
    double consumeWheel() { const double w = wheel_; wheel_ = 0; return w; }
    /** Mouse movement since the last call (pixels). */
    void consumeMouseDelta(double& dx, double& dy) {
        dx = mdx_;
        dy = mdy_;
        mdx_ = mdy_ = 0;
    }
    bool mouseDown(int button) const { return enabled && button >= 0 && button < 8 && mouse_[size_t(button)]; }
    bool mousePressed(int button) const { return button >= 0 && button < 8 && mousePressed_[size_t(button)]; }
    /** UTF-8 text typed since the last call. */
    std::string consumeText() { std::string t; t.swap(text_); return t; }
    /** Clears per-frame "pressed" state; call after the update that consumed it. */
    void endFrame() {
        pressed_.fill(false);
        mousePressed_.fill(false);
    }

    bool enabled = true;  // false while a text field has focus
    double mouseX = 0, mouseY = 0;

private:
    friend class Window;
    std::array<bool, GLFW_KEY_LAST + 1> down_{}, pressed_{};
    std::array<bool, 8> mouse_{}, mousePressed_{};
    double wheel_ = 0, mdx_ = 0, mdy_ = 0, lastX_ = 0, lastY_ = 0;
    bool hasLast_ = false;
    std::string text_;
};

struct WindowConfig {
    int width = 1280, height = 720;
    std::string title = "MMAIRPG";
    bool visible = true;
    bool vsync = true;
    bool debugGl = false;
    bool fullscreen = false;  // borderless fullscreen on the primary monitor
};

/** GLFW window with an OpenGL 3.3 core context and the engine's GL loader. */
class Window {
public:
    explicit Window(const WindowConfig& cfg);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const { return glfwWindowShouldClose(handle_) != 0; }
    void close() { glfwSetWindowShouldClose(handle_, 1); }
    void pollEvents() { glfwPollEvents(); }
    void swap() { glfwSwapBuffers(handle_); }
    double time() const { return glfwGetTime(); }

    int framebufferWidth() const;
    int framebufferHeight() const;
    /** Framebuffer px per window px (HiDPI). */
    double pixelRatio() const;
    /** Reads the current back buffer as top-down RGBA. */
    std::vector<uint8_t> readPixels(int& w, int& h) const;
    std::string glInfo() const;
    /** Hides and captures the cursor for mouse-look. */
    void captureMouse(bool capture);
    bool mouseCaptured() const { return captured_; }
    /** Switches between windowed and fullscreen (monitor's current video mode, no title bar/borders). */
    void setFullscreen(bool on);
    void toggleFullscreen() { setFullscreen(!fullscreen()); }
    bool fullscreen() const { return glfwGetWindowMonitor(handle_) != nullptr; }

    Input& input() { return input_; }

private:
    GLFWwindow* handle_ = nullptr;
    Input input_;
    bool captured_ = false;
    int winX_ = 100, winY_ = 100, winW_ = 1280, winH_ = 720;  // windowed geometry to restore
};

}  // namespace mm
