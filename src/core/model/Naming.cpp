#include "model/Naming.h"

namespace wakesim {

const char* kindName(BodyKind k) {
    switch (k) {
    case BodyKind::Circle: return "Circle";
    case BodyKind::Square: return "Square";
    case BodyKind::Airfoil: return "Airfoil";
    case BodyKind::Shape: return "Shape";
    }
    return "Body";
}

namespace {
std::string numbered(BodyKind k, int n) {
    return n <= 1 ? std::string(kindName(k)) : std::string(kindName(k)) + " " + std::to_string(n);
}
}

std::string bodyName(std::span<const Body> bodies, size_t i) {
    int n = 0;
    for (size_t j = 0; j <= i && j < bodies.size(); ++j)
        if (bodies[j].kind == bodies[i].kind) ++n;
    return numbered(bodies[i].kind, n);
}

std::string nextName(std::span<const Body> bodies, BodyKind k) {
    int n = 1;
    for (const Body& b : bodies)
        if (b.kind == k) ++n;
    return numbered(k, n);
}

}
