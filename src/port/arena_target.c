// The BW2 arena is one pass in libntr's 3D framebuffer. Match its three
// RGBA8 attachments (scene, fog, emission) and packed depth/stencil so
// sprites can still intersect the stage and use its reflection mask.
#include <nitro.h>
#include <simulator/g3_draw.h>

#include "port/arena_target.h"

static struct {
    GLuint framebuffer;
    GLuint buffers[4];
    GLint width, height;
    GLint viewport[4];
    GLint draw, read, readBuffer;
    BOOL active;
} sTarget;

static const GLenum sColors[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };

static BOOL ResizeTarget(int width, int height)
{
    if (!sTarget.framebuffer) {
        glGenFramebuffers(1, &sTarget.framebuffer);
        glGenRenderbuffers(4, sTarget.buffers);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, sTarget.framebuffer);
    if (width == sTarget.width && height == sTarget.height) {
        return TRUE;
    }

    GLint previous;
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous);
    for (int i = 0; i < 4; i++) {
        glBindRenderbuffer(GL_RENDERBUFFER, sTarget.buffers[i]);
        glRenderbufferStorage(GL_RENDERBUFFER, i == 3 ? GL_DEPTH24_STENCIL8 : GL_RGBA8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, i == 3 ? GL_DEPTH_STENCIL_ATTACHMENT : sColors[i],
            GL_RENDERBUFFER, sTarget.buffers[i]);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, previous);
    glDrawBuffers(3, sColors);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &sTarget.framebuffer);
        glDeleteRenderbuffers(4, sTarget.buffers);
        sTarget.framebuffer = 0;
        sTarget.width = sTarget.height = 0;
        return FALSE;
    }
    sTarget.width = width;
    sTarget.height = height;
    return TRUE;
}

static void CopyViewport(const GLint *src, const GLint *dst)
{
    for (int i = 0; i < 3; i++) {
        GLenum colors[3] = { GL_NONE, GL_NONE, GL_NONE };
        colors[i] = sColors[i];
        glReadBuffer(sColors[i]);
        glDrawBuffers(3, colors);
        GLbitfield mask = GL_COLOR_BUFFER_BIT;
        if (i == 0) {
            mask |= GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT;
        }
        glBlitFramebuffer(src[0], src[1], src[0] + src[2], src[1] + src[3],
            dst[0], dst[1], dst[0] + dst[2], dst[1] + dst[3], mask, GL_NEAREST);
    }
    glDrawBuffers(3, sColors);
}

// SIM_SetArena has already flushed the earlier 3D background. Carry it
// into the pass, including the clear values in uncovered parts of the view.
void ArenaTarget_Begin(int height)
{
    GLint *view = sTarget.viewport;
    if (height <= 0) {
        return;
    }
    glGetIntegerv(GL_VIEWPORT, view);
    GLint samples;
    glGetIntegerv(GL_SAMPLES, &samples);
    // Scaled blits require single-sample targets. Never supersample a
    // small internal view or disturb a clipped draw.
    if (samples || glIsEnabled(GL_SCISSOR_TEST) || view[3] <= height || view[2] <= 0) {
        return;
    }
    int width = (view[2] * height + view[3] / 2) / view[3];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &sTarget.draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &sTarget.read);
    if (!ResizeTarget(width, height)) {
        glBindFramebuffer(GL_FRAMEBUFFER, sTarget.draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.read);
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.draw);
    glGetIntegerv(GL_READ_BUFFER, &sTarget.readBuffer);
    const GLint small[] = { 0, 0, width, height };
    CopyViewport(view, small);
    glReadBuffer(sTarget.readBuffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.framebuffer);
    glViewport(0, 0, width, height);
    sTarget.active = TRUE;
}

void ArenaTarget_End(void)
{
    if (!sTarget.active) {
        return;
    }
    // Drain translucent polygons while the shader still sees the small viewport.
    G3SIM_FlushArray();
    G3SIM_DrawItems();
    const GLint small[] = { 0, 0, sTarget.width, sTarget.height };
    const GLint *view = sTarget.viewport;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sTarget.draw);
    CopyViewport(small, view);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.read);
    glViewport(view[0], view[1], view[2], view[3]);
    sTarget.active = FALSE;
}
