#include "GlSolver.h"

#include <glad/gl.h>

#include <stdexcept>
#include <string>

#include "embed/embed_apply_mask_comp.h"
#include "embed/embed_collide_stream_comp.h"
#include "embed/embed_common_glsl.h"
#include "embed/embed_dye_comp.h"
#include "embed/embed_outflow_comp.h"
#include "embed/embed_publish_comp.h"

namespace wakesim {
namespace {

constexpr int kGroup = 16;

const char* text(const unsigned char* s) { return reinterpret_cast<const char*>(s); }

// prepends common.glsl
GLuint buildCompute(const unsigned char* body, const char* label) {
    const char* srcs[2] = {text(embed_common_glsl), text(body)};
    GLuint s = glCreateShader(GL_COMPUTE_SHADER);
    glShaderSource(s, 2, srcs, nullptr);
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
    GLuint p = glCreateProgram();
    glAttachShader(p, s);
    glLinkProgram(p);
    glDetachShader(p, s);
    glDeleteShader(s);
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

GLuint makeBuffer(size_t bytes) {
    GLuint b = 0;
    glCreateBuffers(1, &b);
    glNamedBufferStorage(b, GLsizeiptr(bytes), nullptr, GL_DYNAMIC_STORAGE_BIT);
    return b;
}

void barrier() { glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); }

}

GlSolver::GlSolver() {
    const unsigned char* bodies[ProgCount] = {embed_apply_mask_comp, embed_collide_stream_comp, embed_outflow_comp,
                                              embed_dye_comp, embed_publish_comp};
    const char* labels[ProgCount] = {"apply_mask.comp", "collide_stream.comp", "outflow.comp", "dye.comp",
                                     "publish.comp"};
    for (int i = 0; i < ProgCount; ++i) {
        Program& p = progs_[size_t(i)];
        p.id = buildCompute(bodies[i], labels[i]);
        p.grid = glGetUniformLocation(p.id, "uGrid");
        p.u = glGetUniformLocation(p.id, "uU");
        p.kick = glGetUniformLocation(p.id, "uKick");
        p.tau0 = glGetUniformLocation(p.id, "uTau0");
        p.cs = glGetUniformLocation(p.id, "uCs");
        p.init = glGetUniformLocation(p.id, "uInit");
    }
}

GlSolver::~GlSolver() {
    release();
    for (auto& p : progs_)
        if (p.id) glDeleteProgram(p.id);
}

void GlSolver::release() {
    GLuint bufs[] = {f_[0], f_[1], dye_[0], dye_[1], vel_, mask_, maskPrev_};
    for (GLuint b : bufs)
        if (b) glDeleteBuffers(1, &b);
    f_[0] = f_[1] = dye_[0] = dye_[1] = vel_ = mask_ = maskPrev_ = 0;
}

void GlSolver::reset(GridSize g, std::uint32_t glOutputBuffer) {
    release();
    grid_ = g;
    out_ = glOutputBuffer;
    const size_t n = size_t(g.nx) * size_t(g.ny);
    for (int k = 0; k < 2; ++k) {
        f_[k] = makeBuffer(9 * n * sizeof(float));
        dye_[k] = makeBuffer(n * sizeof(float));
    }
    vel_ = makeBuffer(n * 2 * sizeof(float));
    mask_ = makeBuffer(n * sizeof(std::uint32_t));
    maskPrev_ = makeBuffer(n * sizeof(std::uint32_t));
    std::uint32_t zero = 0;
    glClearNamedBufferData(mask_, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
    glClearNamedBufferData(maskPrev_, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
    cur_ = 0;
    stepCount_ = 0;
    pendingInit_ = true;
    wide_.reserve(n);
}

void GlSolver::setParams(const SimParams& p) { params_ = p; }

void GlSolver::bindAll() {
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, f_[cur_]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, f_[1 - cur_]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, vel_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, dye_[cur_]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, dye_[1 - cur_]);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, mask_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 6, maskPrev_);
    if (out_) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, out_);
}

void GlSolver::setCommon(const Program& p) {
    glUseProgram(p.id);
    glProgramUniform2i(p.id, p.grid, grid_.nx, grid_.ny);
    glProgramUniform1f(p.id, p.u, params_.u);
    glProgramUniform1f(p.id, p.tau0, 3.0f * params_.nu + 0.5f);
    glProgramUniform1f(p.id, p.cs, params_.cSmag);
    float kick = stepCount_ < params_.kickSteps ? params_.kickFrac * params_.u : 0.0f;
    glProgramUniform1f(p.id, p.kick, kick);
}

void GlSolver::dispatch2d(const Program& p) {
    setCommon(p);
    glDispatchCompute(GLuint((grid_.nx + kGroup - 1) / kGroup), GLuint((grid_.ny + kGroup - 1) / kGroup), 1);
}

void GlSolver::runApplyMask(bool init) {
    const Program& p = progs_[ApplyMask];
    glProgramUniform1i(p.id, p.init, init ? 1 : 0);
    bindAll();
    dispatch2d(p);
    barrier();
}

void GlSolver::setMask(std::span<const std::uint8_t> ids) {
    if (!mask_ || ids.size() != size_t(grid_.nx) * size_t(grid_.ny)) return;
    // widen to 32 bits
    wide_.assign(ids.begin(), ids.end());
    glNamedBufferSubData(mask_, 0, GLsizeiptr(wide_.size() * sizeof(std::uint32_t)), wide_.data());
    if (!pendingInit_) runApplyMask(false);
}

void GlSolver::step(int n) {
    if (!mask_) return;
    if (pendingInit_) {
        runApplyMask(true);
        pendingInit_ = false;
    }
    const GLuint rowGroups = GLuint((grid_.ny + 255) / 256);
    for (int s = 0; s < n; ++s) {
        bindAll();
        dispatch2d(progs_[CollideStream]);
        barrier();
        setCommon(progs_[Outflow]);
        glDispatchCompute(rowGroups, 1, 1);
        barrier();
        dispatch2d(progs_[Dye]);
        barrier();
        cur_ = 1 - cur_;
        ++stepCount_;
    }
    glUseProgram(0);
}

void GlSolver::publish() {
    if (!mask_ || !out_) return;
    if (pendingInit_) {
        runApplyMask(true);
        pendingInit_ = false;
    }
    bindAll();
    dispatch2d(progs_[Publish]);
    barrier();
    glUseProgram(0);
}

std::unique_ptr<ISolver> makeGlSolver() { return std::make_unique<GlSolver>(); }

}
