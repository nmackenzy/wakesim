#include <catch2/catch_test_macros.hpp>

#include <glad/gl.h>

#include <array>
#include <cmath>
#include <vector>

#include "FieldRenderer.h"
#include "GlContext.h"
#include "ISolver.h"

using namespace wakesim;

namespace {

Rgb hex(unsigned v) { return {float((v >> 16) & 255) / 255.0f, float((v >> 8) & 255) / 255.0f, float(v & 255) / 255.0f}; }

struct Target {
    GLuint fbo = 0, tex = 0;
    int w, h;
    Target(int w_, int h_) : w(w_), h(h_) {
        glCreateTextures(GL_TEXTURE_2D, 1, &tex);
        glTextureStorage2D(tex, 1, GL_RGBA8, w, h);
        glCreateFramebuffers(1, &fbo);
        glNamedFramebufferTexture(fbo, GL_COLOR_ATTACHMENT0, tex, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    }
    ~Target() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &tex);
    }
    // top-left origin
    std::array<int, 3> at(int x, int yTop) const {
        unsigned char px[4];
        glReadPixels(x, h - 1 - yTop, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        return {px[0], px[1], px[2]};
    }
};

bool near(std::array<int, 3> a, Rgb b, int tol = 2) {
    for (int i = 0; i < 3; ++i)
        if (std::abs(a[i] - int(std::lround(b[i] * 255.0f))) > tol) return false;
    return true;
}

FieldColors defaults() {
    return {hex(0x3a6dff), hex(0x0c1422), hex(0xff4d4d), hex(0x000000), hex(0xffffff), hex(0xff4fa3), hex(0x12224a)};
}

}

TEST_CASE("field renderer colour maps, solids and letterbox", "[render]") {
    REQUIRE_GL();
    const int nx = 64, ny = 32;
    const float U = 0.05f;
    FieldRenderer r;
    GLuint buf = r.resize(nx, ny);

    std::array<std::array<float, 4>, 256> pal{};
    pal[3] = {0.25f, 0.5f, 0.75f, 1.0f};
    r.setPalette(pal);

    // left: dyed, fast, ccw shear; right: at rest
    // one solid, id 3
    std::vector<OutputCell> cells(size_t(nx) * ny);
    for (int y = 0; y < ny; ++y)
        for (int x = 0; x < nx; ++x) {
            OutputCell c{0, 0, 0, 0};
            if (x < nx / 2) {
                // counter-clockwise
                float k = 0.01f;
                c.ux = -k * float(y);
                c.uy = 0;
                c.dye = 1.0f;
            }
            if (x >= 44 && x < 52 && y >= 20 && y < 28) c.id = 3;
            cells[size_t(y) * nx + x] = c;
        }
    glNamedBufferSubData(buf, 0, GLsizeiptr(cells.size() * sizeof(OutputCell)), cells.data());

    // 200x100 rect with side bars
    Target t(400, 100);
    FieldDrawParams p;
    p.colors = defaults();
    p.u = U;
    p.fbW = 400;
    p.fbH = 100;
    p.rectX = 100;
    p.rectY = 0;
    p.rectW = 200;
    p.rectH = 100;
    p.background = hex(0x121316);

    SECTION("dye") {
        p.mode = FieldMode::Dye;
        r.draw(p);
        CHECK(near(t.at(130, 50), p.colors.dye));
        CHECK(near(t.at(260, 90), p.colors.fluid));
        CHECK(near(t.at(20, 50), p.background));   // left bar
        CHECK(near(t.at(380, 50), p.background));  // right bar
        // solid block
        CHECK(near(t.at(100 + 48 * 200 / 64, 100 - 24 * 100 / 32), Rgb{0.25f, 0.5f, 0.75f}));
    }
    SECTION("speed") {
        p.mode = FieldMode::Speed;
        // saturates to fast
        r.draw(p);
        CHECK(near(t.at(130, 30), p.colors.fast));
        CHECK(near(t.at(260, 90), p.colors.slow));
    }
    SECTION("vorticity") {
        p.mode = FieldMode::Vorticity;
        r.draw(p);
        // 20% towards ccw
        Rgb n = p.colors.neutral, c = p.colors.counterClockwise;
        Rgb expect{n[0] + 0.2f * (c[0] - n[0]), n[1] + 0.2f * (c[1] - n[1]), n[2] + 0.2f * (c[2] - n[2])};
        CHECK(near(t.at(130, 50), expect, 3));
        CHECK(near(t.at(260, 90), n));
    }
}
