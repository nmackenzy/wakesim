#pragma once
#include <span>
#include <string>

#include "model/Body.h"

namespace wakesim {

const char* kindName(BodyKind k);
// name of body i
std::string bodyName(std::span<const Body> bodies, size_t i);
// next name for kind k
std::string nextName(std::span<const Body> bodies, BodyKind k);

}
