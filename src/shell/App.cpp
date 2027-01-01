#include "App.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cmath>
#include <exception>
#include <string>

#include "Backends.h"
#include "Chrome.h"
#include "Errors.h"
#include "GpuPreference.h"
#include "Overlay.h"
#include "Panel.h"
#include "Style.h"

namespace wakesim {
namespace {

constexpr double kResizeSettle = 0.250;  // seconds
constexpr Color kBackground = hexColor(0x121316);

}

App::App() {
    if (!window_.create("WakeSim", 1600, 900, 960, 600)) throw GlUnavailableError();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui_ImplGlfw_InitForOpenGL(window_.handle(), true);
    ImGui_ImplOpenGL3_Init("#version 450 core");
    ui::loadFonts();
    ui::applyStyle(window_.contentScale());

    renderer_ = std::make_unique<FieldRenderer>();
    solver_ = createSolver(Backend::OpenGL);
    if (const GLubyte* r = glGetString(GL_RENDERER)) model_.setGpuRenderer(reinterpret_cast<const char*>(r));

    window_.framebufferSize(fbW_, fbH_);
    model_.setViewport(float(fbW_), float(fbH_));
    model_.resetAll();
    statsStart_ = glfwGetTime();

    // keep drawing during a border drag
    window_.setRefreshHandler([this] {
        if (!polling_ || pending_ || window_.minimised()) return;
        try {
            tick();
        } catch (...) {
            pending_ = std::current_exception();  // must not unwind through win32
        }
    });
}

App::~App() {
    solver_.reset();
    renderer_.reset();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

int App::run() {
    while (!window_.shouldClose()) frame();
    return 0;
}

void App::handleResize(double now) {
    int w = 0, h = 0;
    window_.framebufferSize(w, h);
    if (w != fbW_ || h != fbH_) {
        fbW_ = w;
        fbH_ = h;
        resizeAt_ = now;
    }
    if (w > 0 && h > 0) model_.setViewport(float(w), float(h));
    if (resizeAt_ >= 0.0 && now - resizeAt_ >= kResizeSettle && w > 0 && h > 0) {
        resizeAt_ = -1.0;
        model_.requestFlowReset();  // bodies stay put
    }
}

void App::handleShortcuts() {
    if (ImGui::GetIO().WantCaptureKeyboard) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) model_.toggleRun();
    if (ImGui::IsKeyPressed(ImGuiKey_Period, false)) model_.requestStep();
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
        model_.removeSelected();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        if (model_.drawing()) model_.cancelDrawing();
        else model_.deselect();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) model_.requestFullscreenToggle();
    if (ImGui::IsKeyPressed(ImGuiKey_Tab, false)) model_.togglePanel();
}

void App::updateStats(double now, long long cellSteps) {
    ++statsFrames_;
    statsCells_ += cellSteps;
    double dt = now - statsStart_;
    if (dt >= 0.5) {
        model_.setStats(float(double(statsFrames_) / dt), float(double(statsCells_) / dt / 1e6));
        statsStart_ = now;
        statsFrames_ = 0;
        statsCells_ = 0;
    }
}

FieldDrawParams App::drawParams() const {
    FieldDrawParams p;
    p.mode = FieldMode(int(model_.mode()));
    const ViewColors& c = model_.colors();
    p.colors = {c.clockwise, c.neutral, c.counterClockwise, c.slow, c.fast, c.dye, c.fluid};
    p.u = model_.sim().u;
    p.fbW = fbW_;
    p.fbH = fbH_;
    p.background = kBackground;
    Grid g = sync_.grid();
    // letterbox the old grid while resizing
    PixelRect r = fieldRect(g.aspect(), float(fbW_), float(fbH_));
    p.rectX = int(std::lround(r.x));
    p.rectY = int(std::lround(r.y));
    p.rectW = int(std::lround(r.w));
    p.rectH = int(std::lround(r.h));
    return p;
}

ViewMap App::canvasView() const {
    // imgui coords = framebuffer pixels
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    Grid g = sync_.grid();
    return ViewMap::make(fieldRect(g.ny > 0 ? g.aspect() : model_.pendingGrid().aspect(), d.x, d.y));
}

void App::handleCanvasInput(const ViewMap& view) {
    ImGuiIO& io = ImGui::GetIO();
    const bool valid = ImGui::IsMousePosValid();
    const Vec2 world = view.toWorld({io.MousePos.x, io.MousePos.y});
    const bool canvas = valid && !io.WantCaptureMouse;
    const ToolState st = tools_.state(model_);
    const bool busy = st == ToolState::Dragging || st == ToolState::Holding;
    if (canvas && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        tools_.press(model_, world);
    } else if (busy && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        tools_.release(model_, world);
    } else if (busy) {
        tools_.move(model_, world);
    } else {
        tools_.hover(model_, world, canvas);
    }
    if (tools_.wantsCrosshair(model_, world, canvas)) {
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        window_.setCursor(CursorShape::Crosshair);
    } else {
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    }
}

void App::frame() {
    // events
    polling_ = true;
    glfwPollEvents();
    polling_ = false;
    if (pending_) std::rethrow_exception(pending_);
    if (window_.minimised()) {
        // minimised
        window_.waitEvents();
        statsStart_ = glfwGetTime();
        statsFrames_ = 0;
        statsCells_ = 0;
        return;
    }
    tick();
}

void App::tick() {
    const double now = glfwGetTime();
    if (window_.consumeScaleChanged()) ui::applyStyle(window_.contentScale());
    handleResize(now);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    handleShortcuts();

    // panel
    ui::beginUi();
    ui::drawPanel(model_);
    ui::drawChrome(model_);
    ui::endUi(model_);

    if (model_.consumeFullscreenToggle()) window_.toggleFullscreen();
    if (auto g = model_.consumeGpuRequest()) {
        // gpu change needs a new process
        const int pref = *g < 0 ? kGpuPrefAuto : model_.gpu().adapters[size_t(*g)].preference;
        const std::string err = gpu::applyAndRelaunch(pref);
        model_.onGpuResult(err);
        if (err.empty()) glfwSetWindowShouldClose(window_.handle(), GLFW_TRUE);
    }
    model_.setFullscreen(window_.fullscreen());

    // canvas input
    const ViewMap view = canvasView();
    model_.setPixelMetrics(view.worldPerPixel(), window_.contentScale());
    handleCanvasInput(view);

    // sync and step
    long long cellSteps = 0;
    const bool step = model_.consumeStepRequest();
    if (fbW_ > 0 && fbH_ > 0) {
        try {
            const SolverSync::Result sr = sync_.sync(model_, solver_, *renderer_);
            if (model_.running() || step) {
                solver_->step(model_.sim().stepsPerFrame);
                solver_->publish();
                cellSteps = (long long)model_.sim().stepsPerFrame * sync_.grid().nx * sync_.grid().ny;
            } else if (sr.reset || sr.maskChanged) {
                solver_->publish();  // refresh while paused
            }
        } catch (const std::exception& e) {
            // fall back to opengl
            if (model_.backend().active == Backend::OpenGL) throw;
            solver_ = createSolver(Backend::OpenGL);
            model_.onBackendResult(Backend::OpenGL, e.what());
            model_.requestFlowReset();
        }
    }
    updateStats(now, cellSteps);

    // field
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    renderer_->draw(drawParams());

    // overlay, then imgui
    ui::drawOverlay(model_, view);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    window_.swap();

    // slow probe, after first frame
    if (!cudaProbed_) {
        cudaProbed_ = true;
        CudaAvailability cuda = detectCuda();
        model_.setBackendAvailability(cuda.built, cuda.usable, cuda.reason);
        gpu::Listing l = gpu::list();
        model_.setGpuAdapters(std::move(l.adapters), l.choice);
    }
}

}
