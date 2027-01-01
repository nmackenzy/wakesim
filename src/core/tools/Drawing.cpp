#include "tools/Drawing.h"

namespace wakesim {

Polyline Drawing::candidate(Vec2 p, Connector c) const {
    if (vertices_.empty()) return {};
    return flattenConnector(vertices_.back(), p, c);
}

Polyline Drawing::closing(Connector c) const {
    if (vertices_.size() < 3) return {};
    return flattenConnector(vertices_.back(), vertices_.front(), c);
}

bool Drawing::candidateOk(Vec2 p, Connector c, float minLength) const {
    if (vertices_.empty()) return true;
    Polyline cand = candidate(p, c);
    return candidateValid(segments_, cand, minLength);
}

bool Drawing::closingOk(Connector c, float minLength) const {
    if (vertices_.size() < 3) return false;
    Polyline cl = closing(c);
    return closingValid(segments_, cl, minLength);
}

void Drawing::placeFirst(Vec2 p) {
    vertices_.assign(1, p);
    segments_.clear();
}

bool Drawing::tryPlace(Vec2 p, Connector c, float minLength) {
    if (vertices_.empty()) {
        placeFirst(p);
        return true;
    }
    Polyline cand = candidate(p, c);
    if (!candidateValid(segments_, cand, minLength)) return false;
    vertices_.push_back(p);
    segments_.push_back(std::move(cand));
    return true;
}

std::optional<Outline> Drawing::tryClose(Connector c, float minLength) const {
    if (!closingOk(c, minLength)) return std::nullopt;
    Polyline cl = closing(c);
    return closedPolygon(segments_, cl);
}

}
