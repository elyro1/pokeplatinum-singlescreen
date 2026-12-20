// The BW2 arena is one pass in libntr's 3D framebuffer. Match its three
// RGBA8 attachments (scene, fog, emission) and packed depth/stencil so
// sprites can still intersect the stage and use its reflection mask.
#include <nitro.h>
#include <simulator/g3_draw.h>

#include "port/arena_target.h"

typedef struct {
    GLuint framebuffer;
    GLuint buffers[4];
    GLint rect[4];
} ArenaBuffer;

static struct {
    ArenaBuffer samples, pixels;
    ArenaBuffer *current;
    BOOL upscale;
    GLint viewport[4];
    GLint draw, read;
} sTarget;

static const GLenum sColors[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };

static BOOL ResizeTarget(ArenaBuffer *target, int width, int height)
{
    if (!target->framebuffer) {
        glGenFramebuffers(1, &target->framebuffer);
        glGenRenderbuffers(4, target->buffers);
    }
    if (width == target->rect[2] && height == target->rect[3]) {
        return TRUE;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, target->framebuffer);
    GLint previous;
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous);
    for (int i = 0; i < 4; i++) {
        glBindRenderbuffer(GL_RENDERBUFFER, target->buffers[i]);
        glRenderbufferStorage(GL_RENDERBUFFER, i == 3 ? GL_DEPTH24_STENCIL8 : GL_RGBA8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, i == 3 ? GL_DEPTH_STENCIL_ATTACHMENT : sColors[i],
            GL_RENDERBUFFER, target->buffers[i]);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, previous);
    glDrawBuffers(3, sColors);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &target->framebuffer);
        glDeleteRenderbuffers(4, target->buffers);
        target->framebuffer = 0;
        target->rect[2] = target->rect[3] = 0;
        return FALSE;
    }
    target->rect[2] = width;
    target->rect[3] = height;
    return TRUE;
}

static ArenaBuffer *PrepareTarget(int width, int height)
{
    sTarget.upscale = height < sTarget.viewport[3];
    if (sTarget.upscale && !ResizeTarget(&sTarget.pixels, width, height)) {
        return NULL;
    }
    if (ResizeTarget(&sTarget.samples, width * 2, height * 2)) {
        return &sTarget.samples;
    }
    // Keep the preset's pixel grid even when the larger buffer is unavailable.
    return sTarget.upscale ? &sTarget.pixels : NULL;
}

static void CopyViewport(const GLint *src, const GLint *dst, GLenum filter)
{
    // Depth and the reflection stencil must always come from a single sample.
    glBlitFramebuffer(src[0], src[1], src[0] + src[2], src[1] + src[3],
        dst[0], dst[1], dst[0] + dst[2], dst[1] + dst[3], GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
    for (int i = 0; i < 3; i++) {
        GLenum colors[3] = { GL_NONE, GL_NONE, GL_NONE };
        colors[i] = sColors[i];
        glReadBuffer(sColors[i]);
        glDrawBuffers(3, colors);
        glBlitFramebuffer(src[0], src[1], src[0] + src[2], src[1] + src[3],
            dst[0], dst[1], dst[0] + dst[2], dst[1] + dst[3], GL_COLOR_BUFFER_BIT, filter);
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
    // Scaled blits require single-sample targets and an unclipped draw.
    if (samples || glIsEnabled(GL_SCISSOR_TEST) || view[2] <= 0 || view[3] <= 0) {
        return;
    }
    if (height > view[3]) {
        height = view[3];
    }
    int width = (view[2] * height + view[3] / 2) / view[3];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &sTarget.draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &sTarget.read);

    ArenaBuffer *target = PrepareTarget(width, height);
    if (!target) {
        glBindFramebuffer(GL_FRAMEBUFFER, sTarget.draw);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.read);
        return;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target->framebuffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.draw);
    GLint readBuffer;
    glGetIntegerv(GL_READ_BUFFER, &readBuffer);
    CopyViewport(view, target->rect, GL_NEAREST);
    glReadBuffer(readBuffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target->framebuffer);
    glViewport(0, 0, target->rect[2], target->rect[3]);
    sTarget.current = target;
}

void ArenaTarget_End(void)
{
    ArenaBuffer *target = sTarget.current;
    if (!target) {
        return;
    }
    // Drain translucent polygons while the shader still sees the arena viewport.
    G3SIM_FlushArray();
    G3SIM_DrawItems();
    const GLint *view = sTarget.viewport;
    // At exactly 2:1, linear filtering averages each 2x2 block. Only the
    // resolved pixels get enlarged, so the grid stays sharp during pans.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target->framebuffer);
    if (target == &sTarget.samples && sTarget.upscale) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sTarget.pixels.framebuffer);
        CopyViewport(target->rect, sTarget.pixels.rect, GL_LINEAR);
        target = &sTarget.pixels;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target->framebuffer);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sTarget.draw);
    CopyViewport(target->rect, view, sTarget.upscale ? GL_NEAREST : GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTarget.read);
    glViewport(view[0], view[1], view[2], view[3]);
    sTarget.current = NULL;
}
