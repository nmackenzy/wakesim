#pragma once
// in-progress shape
#include <optional>
#include <vector>

#include "geometry/Intersect.h"
#include "geometry/Shapes.h"

namespace wakesim {

class Drawing {
public:
    const std::vector<Vec2>& vertices() const { return vertices_; }
    const std::vector<Polyline>& segments() const { return segments_; }  // flattened
    int pointCount() const { return int(vertices_.size()); }

    Polyline candidate(Vec2 p, Connector c) const;
    Polyline closing(Connector c) const;

    bool candidateOk(Vec2 p, Connector c, float minLength) const;
    bool closingOk(Connector c, float minLength) const;            // min 3 vertices

    void placeFirst(Vec2 p);
    // appends if valid
    bool tryPlace(Vec2 p, Connector c, float minLength);
    // closed ccw polygon if valid
    std::optional<Outline> tryClose(Connector c, float minLength) const;

private:
    std::vector<Vec2> vertices_;
    std::vector<Polyline> segments_;
};

}
