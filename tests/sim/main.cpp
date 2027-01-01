// one hidden window for all tests
#include <catch2/catch_session.hpp>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <cstdio>

#include "GlContext.h"

// request the discrete gpu
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace testgl {
static bool g_ok = false;
bool available() { return g_ok; }
}

int main(int argc, char** argv) {
    if (glfwInit()) {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        GLFWwindow* w = glfwCreateWindow(64, 64, "wakesim tests", nullptr, nullptr);
        if (w) {
            glfwMakeContextCurrent(w);
            testgl::g_ok = gladLoadGL(glfwGetProcAddress) != 0 && GLAD_GL_VERSION_4_5;
            if (testgl::g_ok)
                std::printf("gl: %s / %s\n", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
        }
    }
    int rc = Catch::Session().run(argc, argv);
    glfwTerminate();
    return rc;
}
