#include "tools/Tools.h"

namespace wakesim {

ToolState Tools::state(const Model& m) const {
    if (m.drawing()) return ToolState::Drawing;
    return local_;
}

int Tools::dragIndex(const Model& m) const {
    const auto& b = m.bodies();
    for (int i = 0; i < int(b.size()); ++i)
        if (b[size_t(i)].seq == dragSeq_) return i;
    return -1;
}

void Tools::press(Model& m, Vec2 world) {
    if (m.drawing()) {
        // every click is a placement attempt
        m.setDrawCursor(world);
        m.drawClick(world);
        return;
    }
    if (local_ != ToolState::Idle) return;
    if (!m.insideDomain(world)) {
        m.deselect();  // letterbox
        return;
    }
    int hit = m.hitTest(world);
    if (hit >= 0) {
        // select and drag in one gesture
        m.select(hit);
        const Body& b = m.bodies()[size_t(hit)];
        dragSeq_ = b.seq;
        grab_ = world - b.center;
        local_ = ToolState::Dragging;
    } else {
        m.deselect();
        m.setTempObstacle(world);
        local_ = ToolState::Holding;
    }
}

void Tools::move(Model& m, Vec2 world) {
    if (m.drawing()) {
        m.setDrawCursor(world);
        return;
    }
    switch (local_) {
    case ToolState::Dragging: {
        int i = dragIndex(m);
        if (i < 0) {
            local_ = ToolState::Idle;  // deleted mid-drag
            break;
        }
        m.moveBody(i, world - grab_);
        break;
    }
    case ToolState::Holding: m.setTempObstacle(world); break;  // may leave the domain
    default: break;
    }
}

void Tools::release(Model& m, Vec2 world) {
    move(m, world);
    if (local_ == ToolState::Holding) m.clearTempObstacle();
    local_ = ToolState::Idle;
}

void Tools::hover(Model& m, Vec2 world, bool overCanvas) {
    if (m.drawing()) m.setDrawCursor(overCanvas ? std::optional<Vec2>(world) : std::nullopt);
}

bool Tools::wantsCrosshair(const Model& m, Vec2 world, bool overCanvas) const {
    return m.drawing().has_value() && overCanvas && m.insideDomain(world);
}

}
