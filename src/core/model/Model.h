#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "geometry/Shapes.h"
#include "model/Body.h"
#include "model/GpuChoice.h"
#include "model/Presets.h"
#include "model/Units.h"
#include "tools/Drawing.h"

namespace wakesim {

enum class ViewMode : int { Vorticity = 0, Speed = 1, Dye = 2 };
enum class Backend : int { OpenGL = 0, Cuda = 1 };

enum class ColorSlot : int { Clockwise, Neutral, CounterClockwise, Slow, Fast, Dye, Fluid };
inline constexpr int kColorSlots = 7;

struct ViewColors {
    Color clockwise = hexColor(0x3a6dff);
    Color neutral = hexColor(0x0c1422);
    Color counterClockwise = hexColor(0xff4d4d);
    Color slow = hexColor(0x000000);
    Color fast = hexColor(0xffffff);
    Color dye = hexColor(0xff4fa3);
    Color fluid = hexColor(0x12224a);
    Color& operator[](ColorSlot s);
    const Color& operator[](ColorSlot s) const;
};

struct SimSettings {
    float u = kDefaultInflow;
    float nuSlider = kDefaultNu;
    int rows = kDefaultRows;
    int stepsPerFrame = kDefaultStepsPerFrame;
};

struct BackendInfo {
    Backend active = Backend::OpenGL;
    bool cudaBuilt = false;
    bool cudaUsable = false;
    std::string cudaReason;     // tooltip
    std::string switchError;    // last failure
};

struct Stats {
    float fps = 0.0f;
    float mlups = 0.0f;
};

struct ReReadout {
    bool valid = false;
    bool approx = false;  // drawn shape
    float value = 0.0f;
    std::string text;
    std::string reason;   // why n/a
};

std::string formatRe(float re, bool approx);

class Model {
public:
    Model();

    // state
    const std::vector<Body>& bodies() const { return bodies_; }
    int selected() const { return selected_; }
    const SimSettings& sim() const { return sim_; }
    ViewMode mode() const { return mode_; }
    const ViewColors& colors() const { return colors_; }
    bool running() const { return running_; }
    Grid grid() const { return grid_; }
    float domainAspect() const { return grid_.ny > 0 ? grid_.aspect() : pendingAspect(); }
    const std::optional<Vec2>& tempObstacle() const { return temp_; }
    const Outline& tempOutline() const { return tempOutline_; }
    const std::optional<Drawing>& drawing() const { return drawing_; }
    Connector activeConnector() const { return connector_; }
    const BackendInfo& backend() const { return backend_; }
    const GpuInfo& gpu() const { return gpu_; }
    const Stats& stats() const { return stats_; }
    bool panelCollapsed() const { return panelCollapsed_; }
    bool fullscreen() const { return fullscreen_; }
    float solverNu() const { return nuSolver(sim_.nuSlider, sim_.rows); }
    ReReadout reynolds() const;
    std::string ghostName() const;
    bool atBodyLimit() const { return int(bodies_.size()) >= kMaxBodies; }
    // 4 px
    float minSegmentWorld() const { return 4.0f * uiScale_ * worldPerPixel_; }
    // 12 px
    float snapRadiusWorld() const { return 12.0f * uiScale_ * worldPerPixel_; }
    float uiScale() const { return uiScale_; }
    float worldPerPixel() const { return worldPerPixel_; }
    bool canFinishDrawing() const;

    struct DrawPreview {
        bool active = false;   // drawing, cursor over domain
        Polyline points;
        bool valid = false;    // invalid = dashed
        bool snapping = false; // near first vertex
    };
    DrawPreview drawPreview() const;
    const std::optional<Vec2>& drawCursor() const { return drawCursor_; }

    // change tracking
    std::uint64_t sceneVersion() const { return sceneVersion_; }
    std::uint64_t paramsVersion() const { return paramsVersion_; }
    std::uint64_t paletteVersion() const { return paletteVersion_; }

    // shell
    void setViewport(float w, float h);  // pixels
    void setPixelMetrics(float worldPerPixel, float uiScale);
    void requestFlowReset() { flowResetPending_ = true; }
    bool consumeFlowReset();
    Grid pendingGrid() const;  // grid after next reset
    void onFlowReset(Grid g);  // clamps bodies
    std::optional<Backend> consumeBackendRequest();
    void onBackendResult(Backend active, const std::string& error);
    void setBackendAvailability(bool built, bool usable, const std::string& reason);
    bool consumeStepRequest();
    bool consumeFullscreenToggle();
    void setFullscreen(bool f) { fullscreen_ = f; }
    void setStats(float fps, float mlups) { stats_ = {fps, mlups}; }
    void setGpuAdapters(std::vector<GpuAdapter> adapters, int choice);
    void setGpuRenderer(std::string renderer) { gpu_.renderer = std::move(renderer); }
    std::optional<int> consumeGpuRequest();  // adapter index, -1 = auto
    void onGpuResult(const std::string& error) { gpu_.error = error; }

    // actions
    void resetAll();                 // keeps the backend
    void applyRegime(Regime r);
    void setInflow(float u);
    void setViscosity(float nuSlider);
    void setRows(int rows);
    void setStepsPerFrame(int n);
    void setMode(ViewMode m);
    void setColor(ColorSlot s, Color c);
    void toggleRun();
    void requestStep();              // paused only
    void requestBackend(Backend b);
    void requestGpu(int adapter);    // -1 = auto, relaunches
    void togglePanel() { panelCollapsed_ = !panelCollapsed_; }
    void requestFullscreenToggle() { fullscreenToggle_ = true; }

    void addBody(BodyKind k);        // presets only
    void removeBody(int i);
    void removeSelected();
    void clearAll();
    void select(int i);
    void deselect();
    void setBodyScale(int i, float s);
    void setBodyAngle(int i, float radians);
    void setBodyColor(int i, Color c);
    void moveBody(int i, Vec2 center);  // clamped
    int hitTest(Vec2 world) const;      // topmost, -1 = none
    bool insideDomain(Vec2 world) const;

    void setTempObstacle(Vec2 center);
    void clearTempObstacle();

    void beginDrawing(Connector c);
    void setConnector(Connector c);
    enum class DrawResult { Ignored, Placed, Rejected, Finished };
    DrawResult drawClick(Vec2 world);
    void setDrawCursor(std::optional<Vec2> world) { drawCursor_ = world; }
    bool finishDrawing();
    void cancelDrawing();

private:
    float pendingAspect() const;
    Vec2 clampToDomain(Vec2 p) const;
    void addDefaultCircle();
    void sceneChanged() { ++sceneVersion_; }
    void paletteChanged() { ++paletteVersion_; }
    void paramsChanged() { ++paramsVersion_; }
    void registerShape(Outline worldPoly);

    std::vector<Body> bodies_;
    int selected_ = -1;
    std::uint64_t nextSeq_ = 1;
    SimSettings sim_;
    ViewMode mode_ = ViewMode::Vorticity;
    ViewColors colors_;
    bool running_ = true;
    Grid grid_{};
    float vpW_ = 1600.0f, vpH_ = 900.0f;
    float worldPerPixel_ = 1.0f / 900.0f, uiScale_ = 1.0f;
    std::optional<Vec2> temp_;
    Outline tempOutline_;
    std::optional<Drawing> drawing_;
    std::optional<Vec2> drawCursor_;
    Connector connector_ = Connector::Line;
    BackendInfo backend_;
    GpuInfo gpu_;
    Stats stats_;
    bool panelCollapsed_ = false;
    bool fullscreen_ = false;

    bool flowResetPending_ = true;
    std::optional<Backend> backendRequest_;
    std::optional<int> gpuRequest_;
    bool stepRequest_ = false;
    bool fullscreenToggle_ = false;
    std::uint64_t sceneVersion_ = 1, paramsVersion_ = 1, paletteVersion_ = 1;
};

}
