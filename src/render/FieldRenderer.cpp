#include "FieldRenderer.h"

#include <glad/gl.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "embed/embed_field_frag.h"
#include "embed/embed_fullscreen_vert.h"

namespace wakesim {
namespace {

GLuint compileStage(GLenum type, const char* src, const char* label) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(len > 0 ? len : 1), '\0');
        glGetShaderInfoLog(s, len, nullptr, log.data());
        glDeleteShader(s);
        throw std::runtime_error(std::string("shader ") + label + " failed to compile:\n" + log);
    }
    return s;
}

GLuint linkProgram(std::initializer_list<GLuint> stages, const char* label) {
    GLuint p = glCreateProgram();
    for (GLuint s : stages) glAttachShader(p, s);
    glLinkProgram(p);
    for (GLuint s : stages) { glDetachShader(p, s); glDeleteShader(s); }
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(len > 0 ? len : 1), '\0');
        glGetProgramInfoLog(p, len, nullptr, log.data());
        glDeleteProgram(p);
        throw std::runtime_error(std::string("program ") + label + " failed to link:\n" + log);
    }
    return p;
}

void setRgb(GLuint prog, int loc, const Rgb& c) { glProgramUniform3f(prog, loc, c[0], c[1], c[2]); }

}

FieldRenderer::FieldRenderer() {
    GLuint vs = compileStage(GL_VERTEX_SHADER, reinterpret_cast<const char*>(embed_fullscreen_vert), "fullscreen.vert");
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, reinterpret_cast<const char*>(embed_field_frag), "field.frag");
    program_ = linkProgram({vs, fs}, "field");
    glCreateVertexArrays(1, &vao_);
    glCreateBuffers(1, &palette_);
    std::vector<float> zero(256 * 4, 0.0f);
    glNamedBufferStorage(palette_, GLsizeiptr(zero.size() * sizeof(float)), zero.data(), GL_DYNAMIC_STORAGE_BIT);
}

FieldRenderer::~FieldRenderer() {
    releaseRetired();
    if (output_) glDeleteBuffers(1, &output_);
    if (palette_) glDeleteBuffers(1, &palette_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (program_) glDeleteProgram(program_);
}

void FieldRenderer::releaseRetired() {
    if (retired_) glDeleteBuffers(1, &retired_);
    retired_ = 0;
}

std::uint32_t FieldRenderer::resize(int nx, int ny) {
    releaseRetired();
    retired_ = output_;
    nx_ = nx;
    ny_ = ny;
    glCreateBuffers(1, &output_);
    // start quiet
    std::vector<float> zero(size_t(nx) * size_t(ny) * 4, 0.0f);
    glNamedBufferStorage(output_, GLsizeiptr(zero.size() * sizeof(float)), zero.data(), GL_DYNAMIC_STORAGE_BIT);
    return output_;
}

void FieldRenderer::setPalette(std::span<const std::array<float, 4>, 256> palette) {
    glNamedBufferSubData(palette_, 0, GLsizeiptr(palette.size_bytes()), palette.data());
}

void FieldRenderer::draw(const FieldDrawParams& p) {
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, p.fbW, p.fbH);
    glClearColor(p.background[0], p.background[1], p.background[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!output_ || p.rectW <= 0 || p.rectH <= 0) return;

    int glY = p.fbH - p.rectY - p.rectH;
    glViewport(p.rectX, glY, p.rectW, p.rectH);

    glProgramUniform2i(program_, 0, nx_, ny_);
    glProgramUniform4f(program_, 1, float(p.rectX), float(glY), float(p.rectW), float(p.rectH));
    glProgramUniform1i(program_, 2, int(p.mode));
    glProgramUniform1f(program_, 3, p.u);
    glProgramUniform1f(program_, 4, p.gain);
    setRgb(program_, 5, p.colors.clockwise);
    setRgb(program_, 6, p.colors.neutral);
    setRgb(program_, 7, p.colors.counterClockwise);
    setRgb(program_, 8, p.colors.slow);
    setRgb(program_, 9, p.colors.fast);
    setRgb(program_, 10, p.colors.dye);
    setRgb(program_, 11, p.colors.fluid);

    glUseProgram(program_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, output_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, palette_);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(0);
    glViewport(0, 0, p.fbW, p.fbH);
}

}
