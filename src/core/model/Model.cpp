#include "model/Model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

#include "geometry/HitTest.h"
#include "model/Naming.h"

namespace wakesim {

Color& ViewColors::operator[](ColorSlot s) {
    switch (s) {
    case ColorSlot::Clockwise: return clockwise;
    case ColorSlot::Neutral: return neutral;
    case ColorSlot::CounterClockwise: return counterClockwise;
    case ColorSlot::Slow: return slow;
    case ColorSlot::Fast: return fast;
    case ColorSlot::Dye: return dye;
    case ColorSlot::Fluid: return fluid;
    }
    return neutral;
}

const Color& ViewColors::operator[](ColorSlot s) const { return const_cast<ViewColors&>(*this)[s]; }

std::string formatRe(float re, bool approx) {
    char buf[32];
    if (re < 10.0f) std::snprintf(buf, sizeof buf, "%.1f", double(re));
    else std::snprintf(buf, sizeof buf, "%.0f", double(re));
    return approx ? std::string("\xE2\x89\x88 ") + buf : std::string(buf);
}

Model::Model() {
    tempOutline_ = circleOutline();
}

// queries

float Model::pendingAspect() const { return gridForViewport(vpW_, vpH_, sim_.rows).aspect(); }

Grid Model::pendingGrid() const { return gridForViewport(vpW_, vpH_, sim_.rows); }

Vec2 Model::clampToDomain(Vec2 p) const {
    float a = domainAspect();
    return {std::clamp(p.x, 0.0f, a), std::clamp(p.y, 0.0f, 1.0f)};
}

bool Model::insideDomain(Vec2 p) const {
    return p.x >= 0.0f && p.x <= domainAspect() && p.y >= 0.0f && p.y <= 1.0f;
}

ReReadout Model::reynolds() const {
    ReReadout r;
    if (bodies_.size() != 1) {
        r.text = "N/A";
        r.reason = bodies_.empty() ? "Re is shown when the scene holds exactly one body. The scene is empty."
                                   : "Re is shown only when the scene holds exactly one body.";
        return r;
    }
    const Body& b = bodies_[0];
    float l = 0.0f;
    switch (b.kind) {
    case BodyKind::Circle: l = kCircleDiameter * b.scale; break;
    case BodyKind::Square: l = projectedHeight(b.outline, b.transform()); break;
    case BodyKind::Airfoil: l = kAirfoilChord * b.scale; break;
    case BodyKind::Shape:
        l = projectedHeight(b.outline, b.transform());
        r.approx = true;
        break;
    }
    r.valid = true;
    r.value = wakesim::reynolds(sim_.u, l, sim_.rows, solverNu());
    r.text = formatRe(r.value, r.approx);
    return r;
}

std::string Model::ghostName() const { return nextName(bodies_, BodyKind::Shape); }

int Model::hitTest(Vec2 world) const {
    for (int i = int(bodies_.size()) - 1; i >= 0; --i) {
        const Body& b = bodies_[size_t(i)];
        if (hitBody(b.outline, b.transform(), world)) return i;
    }
    return -1;
}

bool Model::canFinishDrawing() const {
    return drawing_ && drawing_->pointCount() >= 3 && drawing_->closingOk(connector_, minSegmentWorld());
}

// shell

void Model::setViewport(float w, float h) {
    vpW_ = std::max(w, 1.0f);
    vpH_ = std::max(h, 1.0f);
}

void Model::setPixelMetrics(float worldPerPixel, float uiScale) {
    worldPerPixel_ = worldPerPixel;
    uiScale_ = uiScale;
}

bool Model::consumeFlowReset() {
    bool r = flowResetPending_;
    flowResetPending_ = false;
    return r;
}

void Model::onFlowReset(Grid g) {
    grid_ = g;
    for (Body& b : bodies_) b.center = clampToDomain(b.center);
    sceneChanged();
    paramsChanged();
}

std::optional<Backend> Model::consumeBackendRequest() {
    auto r = backendRequest_;
    backendRequest_.reset();
    return r;
}

void Model::onBackendResult(Backend active, const std::string& error) {
    backend_.active = active;
    backend_.switchError = error;
}

void Model::setBackendAvailability(bool built, bool usable, const std::string& reason) {
    backend_.cudaBuilt = built;
    backend_.cudaUsable = usable;
    backend_.cudaReason = reason;
}

void Model::setGpuAdapters(std::vector<GpuAdapter> adapters, int choice) {
    gpu_.adapters = std::move(adapters);
    gpu_.choice = choice >= 0 && choice < int(gpu_.adapters.size()) ? choice : -1;
    gpu_.listed = true;
}

std::optional<int> Model::consumeGpuRequest() {
    auto r = gpuRequest_;
    gpuRequest_.reset();
    return r;
}

bool Model::consumeStepRequest() {
    bool r = stepRequest_;
    stepRequest_ = false;
    return r;
}

bool Model::consumeFullscreenToggle() {
    bool r = fullscreenToggle_;
    fullscreenToggle_ = false;
    return r;
}

// actions

void Model::addDefaultCircle() {
    Body b;
    b.kind = BodyKind::Circle;
    b.seq = nextSeq_++;
    b.outline = circleOutline();
    b.center = {pendingAspect() * 0.25f, 0.5f};
    bodies_.push_back(std::move(b));
}

void Model::resetAll() {
    bodies_.clear();
    selected_ = -1;
    drawing_.reset();
    temp_.reset();
    connector_ = Connector::Line;
    sim_ = SimSettings{};
    mode_ = ViewMode::Vorticity;
    colors_ = ViewColors{};
    running_ = true;
    addDefaultCircle();
    flowResetPending_ = true;
    sceneChanged();
    paletteChanged();
    paramsChanged();
}

void Model::applyRegime(Regime r) {
    const RegimePreset& p = kRegimes[size_t(r)];
    bodies_.clear();
    selected_ = -1;
    drawing_.reset();
    temp_.reset();
    sim_.u = p.u;
    sim_.nuSlider = p.nuSlider;
    addDefaultCircle();
    flowResetPending_ = true;
    sceneChanged();
    paletteChanged();
    paramsChanged();
}

void Model::setInflow(float u) {
    if (!std::isfinite(u)) return;  // typed nan
    u = std::clamp(u, kMinInflow, kMaxInflow);
    if (u == sim_.u) return;
    sim_.u = u;
    paramsChanged();
}

void Model::setViscosity(float nu) {
    if (!std::isfinite(nu)) return;
    nu = std::clamp(nu, kMinNu, kMaxNu);
    if (nu == sim_.nuSlider) return;
    sim_.nuSlider = nu;
    paramsChanged();
}

void Model::setRows(int rows) {
    if (std::find(kRowOptions.begin(), kRowOptions.end(), rows) == kRowOptions.end() || rows == sim_.rows) return;
    sim_.rows = rows;
    flowResetPending_ = true;
    paramsChanged();
}

void Model::setStepsPerFrame(int n) { sim_.stepsPerFrame = std::clamp(n, kMinStepsPerFrame, kMaxStepsPerFrame); }

void Model::setMode(ViewMode m) { mode_ = m; }

void Model::setColor(ColorSlot s, Color c) { colors_[s] = c; }

void Model::toggleRun() { running_ = !running_; }

void Model::requestStep() {
    if (!running_) stepRequest_ = true;
}

void Model::requestBackend(Backend b) {
    if (b == Backend::Cuda && !(backend_.cudaBuilt && backend_.cudaUsable)) return;
    backendRequest_ = b;
}

void Model::requestGpu(int adapter) {
    if (!gpu_.listed || adapter == gpu_.choice) return;
    if (adapter < -1 || adapter >= int(gpu_.adapters.size())) return;
    if (adapter >= 0 && gpu_.adapters[size_t(adapter)].preference == kGpuPrefAuto) return;
    gpuRequest_ = adapter;
}

void Model::addBody(BodyKind k) {
    if (atBodyLimit() || k == BodyKind::Shape) return;
    Body b;
    b.kind = k;
    b.seq = nextSeq_++;
    b.outline = k == BodyKind::Circle ? circleOutline() : k == BodyKind::Square ? squareOutline() : airfoilOutline();
    b.center = {domainAspect() * 0.5f, 0.5f};
    bodies_.push_back(std::move(b));
    selected_ = int(bodies_.size()) - 1;
    sceneChanged();
    paletteChanged();
}

void Model::removeBody(int i) {
    if (i < 0 || i >= int(bodies_.size())) return;
    bodies_.erase(bodies_.begin() + i);
    if (selected_ == i) selected_ = -1;
    else if (selected_ > i) --selected_;
    sceneChanged();
    paletteChanged();
}

void Model::removeSelected() {
    if (drawing_) return;
    removeBody(selected_);
}

void Model::clearAll() {
    bodies_.clear();
    selected_ = -1;
    drawing_.reset();
    sceneChanged();
    paletteChanged();
}

void Model::select(int i) {
    if (i < 0 || i >= int(bodies_.size())) return;
    selected_ = i;
}

void Model::deselect() { selected_ = -1; }

void Model::setBodyScale(int i, float s) {
    if (i < 0 || i >= int(bodies_.size())) return;
    selected_ = i;
    if (!std::isfinite(s)) return;
    s = std::clamp(s, kMinBodyScale, kMaxBodyScale);
    if (bodies_[size_t(i)].scale == s) return;
    bodies_[size_t(i)].scale = s;
    sceneChanged();
}

void Model::setBodyAngle(int i, float a) {
    if (i < 0 || i >= int(bodies_.size())) return;
    selected_ = i;
    if (!std::isfinite(a)) return;
    const float pi = std::numbers::pi_v<float>;
    a = std::remainder(a, 2.0f * pi);  // wrap to -pi..pi
    if (bodies_[size_t(i)].angle == a) return;
    bodies_[size_t(i)].angle = a;
    sceneChanged();
}

void Model::setBodyColor(int i, Color c) {
    if (i < 0 || i >= int(bodies_.size())) return;
    selected_ = i;
    bodies_[size_t(i)].color = c;
    paletteChanged();
}

void Model::moveBody(int i, Vec2 center) {
    if (i < 0 || i >= int(bodies_.size())) return;
    if (!std::isfinite(center.x) || !std::isfinite(center.y)) return;
    Vec2 c = clampToDomain(center);
    if (bodies_[size_t(i)].center == c) return;
    bodies_[size_t(i)].center = c;
    sceneChanged();
}

void Model::setTempObstacle(Vec2 center) {
    if (temp_ && *temp_ == center) return;
    temp_ = center;
    sceneChanged();
}

void Model::clearTempObstacle() {
    if (!temp_) return;
    temp_.reset();
    sceneChanged();
}

void Model::beginDrawing(Connector c) {
    connector_ = c;
    if (drawing_) return;
    if (atBodyLimit()) return;
    selected_ = -1;
    drawing_.emplace();
}

void Model::setConnector(Connector c) { connector_ = c; }

Model::DrawPreview Model::drawPreview() const {
    DrawPreview p;
    if (!drawing_ || !drawCursor_ || drawing_->pointCount() == 0 || !insideDomain(*drawCursor_)) return p;
    const Drawing& d = *drawing_;
    p.active = true;
    if (d.pointCount() >= 3 && length(*drawCursor_ - d.vertices().front()) <= snapRadiusWorld()) {
        p.snapping = true;
        p.points = d.closing(connector_);
        p.valid = d.closingOk(connector_, minSegmentWorld());
    } else {
        p.points = d.candidate(*drawCursor_, connector_);
        p.valid = d.candidateOk(*drawCursor_, connector_, minSegmentWorld());
    }
    return p;
}

Model::DrawResult Model::drawClick(Vec2 world) {
    const float snapRadiusWorld = this->snapRadiusWorld();
    if (!drawing_ || !insideDomain(world)) return DrawResult::Ignored;
    Drawing& d = *drawing_;
    if (d.pointCount() == 0) {
        d.placeFirst(world);
        return DrawResult::Placed;
    }
    if (d.pointCount() >= 3 && length(world - d.vertices().front()) <= snapRadiusWorld) {
        auto poly = d.tryClose(connector_, minSegmentWorld());
        if (!poly) return DrawResult::Rejected;
        registerShape(std::move(*poly));
        return DrawResult::Finished;
    }
    return d.tryPlace(world, connector_, minSegmentWorld()) ? DrawResult::Placed : DrawResult::Rejected;
}

bool Model::finishDrawing() {
    if (!canFinishDrawing()) return false;
    auto poly = drawing_->tryClose(connector_, minSegmentWorld());
    if (!poly) return false;
    registerShape(std::move(*poly));
    return true;
}

void Model::registerShape(Outline poly) {
    Body b;
    b.kind = BodyKind::Shape;
    b.seq = nextSeq_++;
    b.center = recentre(poly);
    b.outline = std::move(poly);
    bodies_.push_back(std::move(b));
    selected_ = int(bodies_.size()) - 1;
    drawing_.reset();
    drawCursor_.reset();
    sceneChanged();
    paletteChanged();
}

void Model::cancelDrawing() {
    drawing_.reset();
    drawCursor_.reset();
}

}
