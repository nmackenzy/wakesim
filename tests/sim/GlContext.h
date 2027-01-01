#pragma once
#include <catch2/catch_test_macros.hpp>

namespace testgl {
bool available();
}

// skip without gl 4.5
#define REQUIRE_GL() do { if (!testgl::available()) SKIP("no opengl 4.5 context"); } while (0)
