#pragma once
// canvas state machine
#include <cstdint>

#include "math/Vec2.h"
#include "model/Model.h"

namespace wakesim {

enum class ToolState { Idle, Dragging, Holding, Drawing };

class Tools {
public:
    // drawing lives in the model
    ToolState state(const Model& m) const;

    // left button, world units
    void press(Model& m, Vec2 world);
    void move(Model& m, Vec2 world);
    void release(Model& m, Vec2 world);
    // cursor left the canvas
    void hover(Model& m, Vec2 world, bool overCanvas);

    // crosshair while drawing
    bool wantsCrosshair(const Model& m, Vec2 world, bool overCanvas) const;

private:
    int dragIndex(const Model& m) const;

    ToolState local_ = ToolState::Idle;
    std::uint64_t dragSeq_ = 0;          // by id, survives list edits
    Vec2 grab_{};                        // cursor - center
};

}
