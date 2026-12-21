#include "port/visuals/game_corner.h"

#include <nitro.h>
#include <simulator/glad/glad.h>
#include <simulator/imgui/imgui.hpp>
#include <simulator/sim.h>

// libntr skips the hidden engine in top-only mode. Use its scanline renderer
// for the slot machine's single scenery layer and priority-2 sprites.
extern GLuint s_bgTextureId[4];
extern u32 OBJLine[2][256];
void G2SIM_DrawBG(u8 bgNum, u8 bgMode, u8 bg03D, u8 isSub);
void G2SIM_DrawOBJ(u32 line, u8 isSub, int priority, BOOL fieldOnly);

namespace {
struct Texture {
    GLuint id;
    int width, height;

    void bind(int w, int h)
    {
        if (!id) {
            glGenTextures(1, &id);
        }
        glBindTexture(GL_TEXTURE_2D, id);
        if (width != w || height != h) {
            width = w;
            height = h;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
    }
};

Texture cabinet, sprites;

ImU32 Color(u16 color)
{
    u8 r, g, b;
    SIM_u16ToRGB(color, &r, &g, &b);
    return IM_COL32(r, g, b, 255);
}

void DrawSprites()
{
    static ImU32 pixels[192][256];
    ImU32 palette[256] = { };
    for (int i = 1; i < 256; i++) {
        palette[i] = Color(((const u16 *)HW_DB_OBJ_PLTT)[i]);
    }
    for (int y = 0; y < 192; y++) {
        memset(OBJLine[1], 0, sizeof(OBJLine[1]));
        G2SIM_DrawOBJ(y, TRUE, 2 << 10, FALSE);
        for (int x = 0; x < 256; x++) {
            pixels[y][x] = palette[OBJLine[1][x] & 255];
        }
    }
    sprites.bind(256, 192);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 192, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}
}

void GameCorner_Draw(int reel)
{
    ImVec2 size = ImGui::GetIO().DisplaySize;
    if (size.x <= 0 || size.y <= 0) {
        return;
    }
    // VBlank runs after the main engine draws and before the interface pass.
    // Copy the reels on the GPU, including the native payout and message windows.
    GLint view[4], unit, binding;
    glGetIntegerv(GL_VIEWPORT, view);
    int w = SDL_min(view[2], (view[3] * 4 + 1) / 3);
    if (!w || !view[3]) {
        return;
    }
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE3);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &binding);
    cabinet.bind(w, view[3]);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, view[0] + (view[2] - w) / 2, view[1], w, view[3]);
    G2SIM_DrawBG(3, 0, 0, TRUE);
    DrawSprites();
    glBindTexture(GL_TEXTURE_2D, binding);
    glActiveTexture(unit);

    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    draw->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerNearest, nullptr);
    float scale = SDL_min(size.y / 192, size.x / 256);
    float top = (size.y - 192 * scale) / 2;
    float bottom = top + 192 * scale;
    float stage = SDL_clamp(size.x / scale - 256, 88.f, 256.f) * scale;
    float width = SDL_min(size.x - stage, 256 * scale);
    float left = (size.x - width - stage) / 2;
    float right = left + width;
    float center = right + stage / 2;
    float y = size.y / 2 - width * 3 / 8;
    float x = center - 128 * scale;

    draw->AddRectFilled({ 0, 0 }, size, IM_COL32_BLACK);
    draw->AddRectFilled({ 0, top }, { size.x, bottom }, Color(*(const u16 *)HW_DB_BG_PLTT));
    // Repeat only the distant terrain, keeping a single moon over the stage.
    draw->AddImage(s_bgTextureId[3], { x, top }, { x + 256 * scale, bottom }, { 0, 0.5f }, { 1, 0 });
    for (float edge = x; edge > 0; edge -= 160 * scale) {
        draw->AddImage(s_bgTextureId[3], { edge - 80 * scale, top }, { edge, bottom }, { 80.f / 256, 0.5f }, { 0, 0 });
        draw->AddImage(s_bgTextureId[3], { edge - 160 * scale, top }, { edge - 80 * scale, bottom }, { 0, 0.5f }, { 80.f / 256, 0 });
    }

    for (float edge = x + 256 * scale; edge < size.x; edge += 160 * scale) {
        draw->AddImage(s_bgTextureId[3], { edge, top }, { edge + 80 * scale, bottom }, { 1, 0.5f }, { 176.f / 256, 0 });
        draw->AddImage(s_bgTextureId[3], { edge + 80 * scale, top }, { edge + 160 * scale, bottom }, { 176.f / 256, 0.5f }, { 1, 0 });
    }

    draw->AddImage(sprites.id, { x, top }, { x + 256 * scale, bottom });
    int fade = SDL_clamp(-GXS_GetMasterBrightness(), 0, 16);
    draw->AddRectFilled({ 0, top }, { size.x, bottom }, IM_COL32(0, 0, 0, fade * 255 / 16));

    float dot = width / 256;
    draw->AddRectFilled({ left - 2 * dot, y - 2 * dot }, { right + 2 * dot, y + 194 * dot }, IM_COL32(47, 21, 39, 255));
    draw->AddImage(cabinet.id, { left, y }, { right, y + 192 * dot }, { 0, 1 }, { 1, 0 });
    draw->AddCallback(ImGui::GetPlatformIO().DrawCallback_SetSamplerLinear, nullptr);
    if (reel >= 0) {
        const int buttons[] = { 68, 128, 188 };
        ImVec2 button = { left + buttons[reel] * dot, y + 144 * dot };
        draw->AddCircle(button, 10 * dot, IM_COL32(60, 19, 51, 255), 32, 4 * dot);
        draw->AddCircle(button, 10 * dot, IM_COL32(255, 255, 108, 255), 32, 2 * dot);
    }
}

void GameCorner_Free(void)
{
    glDeleteTextures(1, &cabinet.id);
    glDeleteTextures(1, &sprites.id);
    cabinet = { };
    sprites = { };
}
