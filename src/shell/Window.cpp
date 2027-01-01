#include "Window.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

namespace wakesim {

Window::~Window() {
    if (arrow_) glfwDestroyCursor(arrow_);
    if (crosshair_) glfwDestroyCursor(crosshair_);
    if (win_) glfwDestroyWindow(win_);
    glfwTerminate();
}

bool Window::create(const char* title, int baseW, int baseH, int minW, int minH, bool visible) {
    if (!glfwInit()) return false;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);  // 100% scale units
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);  // shown after fitting
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_DEPTH_BITS, 0);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
#ifdef WAKESIM_DEV
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif
    win_ = glfwCreateWindow(baseW, baseH, title, nullptr, nullptr);
    if (!win_) return false;
    fitToWorkArea();
    if (visible) glfwShowWindow(win_);
    glfwMakeContextCurrent(win_);
    int ver = gladLoadGL(glfwGetProcAddress);
    if (GLAD_VERSION_MAJOR(ver) < 4 || (GLAD_VERSION_MAJOR(ver) == 4 && GLAD_VERSION_MINOR(ver) < 5)) return false;
    glfwSwapInterval(1);  // vsync

    float xs = 1.0f, ys = 1.0f;
    glfwGetWindowContentScale(win_, &xs, &ys);
    scale_ = xs;
    minW_ = minW;
    minH_ = minH;
    applySizeLimits();
    glfwSetWindowUserPointer(win_, this);
    glfwSetWindowContentScaleCallback(win_, &Window::onContentScale);
    glfwSetWindowRefreshCallback(win_, &Window::onRefresh);

    arrow_ = glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
    crosshair_ = glfwCreateStandardCursor(GLFW_CROSSHAIR_CURSOR);
    return true;
}

void Window::fitToWorkArea() {
    // fit the work area at 16:9
    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    if (!mon) return;
    int wx, wy, ww, wh;
    glfwGetMonitorWorkarea(mon, &wx, &wy, &ww, &wh);
    int l, t, r, b;
    glfwGetWindowFrameSize(win_, &l, &t, &r, &b);
    int w, h;
    glfwGetWindowSize(win_, &w, &h);
    int availW = ww - l - r, availH = wh - t - b;
    if (w > availW || h > availH) {
        float k = std::min(float(availW) / float(w), float(availH) / float(h));
        w = int(float(w) * k);
        h = int(float(h) * k);
        glfwSetWindowSize(win_, w, h);
    }
    glfwSetWindowPos(win_, wx + l + (availW - w) / 2, wy + t + (availH - h) / 2);
}

bool Window::shouldClose() const { return glfwWindowShouldClose(win_) != 0; }

void Window::swap() { glfwSwapBuffers(win_); }

void Window::applySizeLimits() {
    if (fullscreen_) {
        glfwSetWindowSizeLimits(win_, GLFW_DONT_CARE, GLFW_DONT_CARE, GLFW_DONT_CARE, GLFW_DONT_CARE);
        return;
    }
    int w = int(std::lround(minW_ * scale_)), h = int(std::lround(minH_ * scale_));
    if (GLFWmonitor* mon = currentMonitor()) {
        // minimum must fit the work area
        int wx, wy, ww, wh, l, t, r, b;
        glfwGetMonitorWorkarea(mon, &wx, &wy, &ww, &wh);
        glfwGetWindowFrameSize(win_, &l, &t, &r, &b);
        w = std::max(1, std::min(w, ww - l - r));
        h = std::max(1, std::min(h, wh - t - b));
    }
    glfwSetWindowSizeLimits(win_, w, h, GLFW_DONT_CARE, GLFW_DONT_CARE);
}

GLFWmonitor* Window::currentMonitor() const {
    int x, y, w, h;
    glfwGetWindowPos(win_, &x, &y);
    glfwGetWindowSize(win_, &w, &h);
    const int cx = x + w / 2, cy = y + h / 2;
    int count = 0;
    GLFWmonitor** mons = glfwGetMonitors(&count);
    for (int i = 0; i < count; ++i) {
        int mx, my;
        glfwGetMonitorPos(mons[i], &mx, &my);
        const GLFWvidmode* m = glfwGetVideoMode(mons[i]);
        if (m && cx >= mx && cx < mx + m->width && cy >= my && cy < my + m->height) return mons[i];
    }
    return glfwGetPrimaryMonitor();
}

void Window::onContentScale(GLFWwindow* w, float xs, float) {
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
    if (!self || xs == self->scale_) return;
    self->scale_ = xs;
    self->scaleChanged_ = true;
    self->applySizeLimits();
}

void Window::onRefresh(GLFWwindow* w) {
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
    if (self && self->refresh_) self->refresh_();
}

bool Window::minimised() const {
    int w = 0, h = 0;
    glfwGetFramebufferSize(win_, &w, &h);
    return w == 0 || h == 0 || glfwGetWindowAttrib(win_, GLFW_ICONIFIED) != 0;
}

void Window::waitEvents() { glfwWaitEventsTimeout(0.25); }

bool Window::consumeScaleChanged() {
    bool c = scaleChanged_;
    scaleChanged_ = false;
    return c;
}

void Window::framebufferSize(int& w, int& h) const { glfwGetFramebufferSize(win_, &w, &h); }

void Window::setCursor(CursorShape c) {
    // not cached, imgui sets it too
    cursor_ = c;
    glfwSetCursor(win_, c == CursorShape::Crosshair ? crosshair_ : arrow_);
}

void Window::toggleFullscreen() {
    if (!fullscreen_) {
        // borderless
        glfwGetWindowPos(win_, &savedX_, &savedY_);
        glfwGetWindowSize(win_, &savedW_, &savedH_);
        GLFWmonitor* target = currentMonitor();
        if (!target) return;
        int mx, my;
        glfwGetMonitorPos(target, &mx, &my);
        const GLFWvidmode* m = glfwGetVideoMode(target);
        fullscreen_ = true;
        applySizeLimits();
        glfwSetWindowAttrib(win_, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowMonitor(win_, nullptr, mx, my, m->width, m->height, 0);
    } else {
        fullscreen_ = false;
        glfwSetWindowAttrib(win_, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowMonitor(win_, nullptr, savedX_, savedY_, savedW_, savedH_, 0);
        applySizeLimits();
    }
}

}
