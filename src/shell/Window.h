#pragma once
#include <functional>
#include <string>

struct GLFWwindow;
struct GLFWcursor;
struct GLFWmonitor;

namespace wakesim {

enum class CursorShape { Arrow, Crosshair };

class Window {
public:
    Window() = default;
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // false without gl 4.5
    bool create(const char* title, int baseW, int baseH, int minW, int minH, bool visible = true);

    GLFWwindow* handle() const { return win_; }
    bool shouldClose() const;
    void swap();

    void toggleFullscreen();
    bool minimised() const;
    void waitEvents();
    // repaints during modal resize
    void setRefreshHandler(std::function<void()> f) { refresh_ = std::move(f); }
    bool fullscreen() const { return fullscreen_; }

    float contentScale() const { return scale_; }
    // true once per change
    bool consumeScaleChanged();

    void framebufferSize(int& w, int& h) const;
    void setCursor(CursorShape c);

private:
    static void onRefresh(GLFWwindow* w);
    static void onContentScale(GLFWwindow* w, float xs, float ys);
    void applySizeLimits();
    GLFWmonitor* currentMonitor() const;
    void fitToWorkArea();

    std::function<void()> refresh_;
    GLFWwindow* win_ = nullptr;
    GLFWcursor* arrow_ = nullptr;
    GLFWcursor* crosshair_ = nullptr;
    CursorShape cursor_ = CursorShape::Arrow;
    bool fullscreen_ = false;
    bool scaleChanged_ = false;
    float scale_ = 1.0f;
    int minW_ = 0, minH_ = 0;
    int savedX_ = 0, savedY_ = 0, savedW_ = 0, savedH_ = 0;
};

}
