#pragma once
#include <exception>
#include <memory>

#include "FieldRenderer.h"
#include "ISolver.h"
#include "SolverSync.h"
#include "Window.h"
#include "model/Model.h"
#include "tools/Tools.h"

namespace wakesim {

class App {
public:
    App();
    ~App();
    int run();

private:
    void frame();
    void tick();
    void handleResize(double now);
    void handleShortcuts();
    void updateStats(double now, long long cellSteps);
    FieldDrawParams drawParams() const;
    ViewMap canvasView() const;
    void handleCanvasInput(const ViewMap& view);

    Window window_;
    Model model_;
    Tools tools_;
    std::unique_ptr<FieldRenderer> renderer_;
    std::unique_ptr<ISolver> solver_;
    SolverSync sync_;
    bool cudaProbed_ = false;

    bool polling_ = false;
    std::exception_ptr pending_;  // thrown inside a windows callback

    // resize debounce
    int fbW_ = 0, fbH_ = 0;
    double resizeAt_ = -1.0;

    // fps and mlups
    double statsStart_ = 0.0;
    int statsFrames_ = 0;
    long long statsCells_ = 0;
};

}
