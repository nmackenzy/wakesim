#pragma once
#include <stdexcept>

namespace wakesim {

struct GlUnavailableError : std::runtime_error {
    GlUnavailableError() : std::runtime_error("WakeSim needs a graphics driver that supports OpenGL 4.5.") {}
};

}
