#include "port/visuals/screen_controls.h"

#include <simulator/imgui/imgui.hpp>
#include <simulator/sim.h>

#include "applications/pc_boxes/compare_mode_helper.h"

namespace {
constexpr ImU32 Ink = IM_COL32(22, 38, 63, 245);
constexpr ImU32 White = IM_COL32(255, 255, 255, 255);
constexpr ImU32 Gold = IM_COL32(255, 219, 91, 255);
constexpr ImU32 Border = IM_COL32(147, 202, 231, 255);

// The simulator presents the selected engine before running VBlank tasks.
// Use the same centered DS coordinates as ScreenPointer, including on resize.
struct Canvas {
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float scale = SDL_min(size.x / 256, size.y / 192);
    ImVec2 point(float x, float y) const
    {
        return { size.x / 2 + (x - 128) * scale, size.y / 2 + (y - 96) * scale };
    }

    void label(float x, float y, float width, const char *text, ImU32 color = White) const
    {
        ImFont *font = ImGui::GetFont();
        float height = 11 * scale;
        float length = font->CalcTextSizeA(height, FLT_MAX, 0, text).x;
        if (length > (width - 4) * scale) {
            height *= (width - 4) * scale / length;
            length = (width - 4) * scale;
        }
        draw->AddText(font, height, point(x + (width - length / scale) / 2, y + (16 - height / scale) / 2), color, text);
    }

    void button(int x, int y, int width, const char *text, bool active = false) const
    {
        draw->AddRectFilled(point(x, y), point(x + width, y + 16), Ink, 4 * scale);
        draw->AddRect(point(x, y), point(x + width, y + 16), active ? Gold : Border, 4 * scale, scale);
        label(x, y, width, text, active ? Gold : White);
    }
};
}

void ScreenControls_DrawBadges(const ScreenControls *controls, BOOL open, BOOL canPolish)
{
    Canvas c;
    if (!open) {
        c.button(164, 17, 72, "X Badges");
        return;
    }
    if (canPolish) {
        int x = 20 + 56 * (controls->selection % 4);
        int y = 36 + 56 * (controls->selection / 4);
        c.draw->AddRect(c.point(x, y), c.point(x + 48, y + 48), Ink, 6 * c.scale, 3 * c.scale);
        c.draw->AddRect(c.point(x, y), c.point(x + 48, y + 48), Gold, 6 * c.scale, 1.5f * c.scale);
        c.button(4, 160, 104, "A Ring / Hold to Polish");
    }
    c.button(176, 160, 72, "B Back");
}

void ScreenControls_DrawFilter(const ScreenControls *controls, BOOL open, int mask)
{
    Canvas c;
    if (!open) {
        c.button(1, 23, 38, "X Find", mask != 0);
        return;
    }

    // Seven-pixel silhouettes in the same order as the summary screen.
    static const u8 shapes[][7] = {
        { 28, 62, 127, 127, 127, 62, 28 },
        { 8, 8, 28, 28, 62, 62, 127 },
        { 127, 127, 127, 127, 127, 127, 127 },
        { 54, 127, 127, 127, 62, 28, 8 },
        { 8, 28, 127, 62, 62, 54, 34 },
        { 8, 28, 62, 127, 62, 28, 8 },
    };
    c.draw->AddRectFilled(c.point(0, 0), c.point(256, 32), Ink);
    for (int i = 0; i < 8; i++) {
        int x = i * 32;
        bool active = i && (mask & (1 << (i - 1)));
        ImU32 color = active ? Ink : White;
        c.draw->AddRectFilled(c.point(x + 2, 4), c.point(x + 30, 28), active ? Gold : IM_COL32(49, 80, 110, 255), 3 * c.scale);
        if (i == controls->selection) {
            c.draw->AddRect(c.point(x + 1, 3), c.point(x + 31, 29), White, 4 * c.scale, 2 * c.scale);
        }
        if (i < 2) {
            c.label(x, 8, 32, i ? "Item" : "Clear", color);
            continue;
        }
        for (int y = 0; y < 7; y++) {
            for (int col = 0; col < 7; col++) {
                if (shapes[i - 2][y] & (1 << col)) {
                    c.draw->AddRectFilled(c.point(x + 9 + 2 * col, 9 + 2 * y), c.point(x + 11 + 2 * col, 11 + 2 * y), color);
                }
            }
        }
    }
}

// Read the original 4bpp name windows so nicknames use the game's full character set.
static void DrawName(const Canvas &c, int left, const u8 *tiles)
{
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 72; x++) {
            int tile = (y / 8) * 9 + x / 8;
            int pixel = tiles[tile * 32 + (y % 8) * 4 + (x % 8) / 2] >> ((x % 2) * 4);
            if ((pixel & 15) == 15) {
                c.draw->AddRectFilled(c.point(left + x, y + 39), c.point(left + x + 1, y + 40), White);
            }
        }
    }
}

void ScreenControls_DrawCompare(const CompareModeHelper *compare, BOOL open, BOOL preview, const u8 *names)
{
    Canvas c;
    if (open) {
        static const char *pages[] = { "Stats", "Contest", "Moves" };
        c.draw->AddRectFilled(c.point(0, 160), c.point(256, 192), Ink);
        c.button(4, 168, 56, "L Prev");
        c.label(64, 168, 64, pages[compare->compareMode], Gold);
        c.button(132, 168, 56, "R Next");
        c.button(196, 168, 56, "B Back");
        return;
    }

    c.button(213, 6, 42, "X View");
    if (c.size.x < 340 * c.scale) {
        return;
    }

    bool present[2] = { compare->compareSlotHasMon[0] != 0, compare->compareSlotHasMon[1] != 0 };
    present[compare->compareMonSlot] = present[compare->compareMonSlot] && preview;
    for (int i = 0; i < 2; i++) {
        int x = i ? 214 : -38;
        c.draw->AddRectFilled(c.point(x, 34), c.point(x + 80, 158), Ink, 5 * c.scale);
        if (!present[i]) {
            c.label(x, 87, 80, i ? "Set on Right" : "Set on Left");
            continue;
        }

        DrawName(c, x + 4, names + i * 18 * 32);
        const PCCompareMon &mon = compare->compareMons[i];
        if (mon.isEgg) {
            continue;
        }
        const PCCompareMon &other = compare->compareMons[i ^ 1];
        static const char *labels[] = { "Lv.", "HP", "Atk", "Def", "Sp.Atk", "Sp.Def", "Speed" };
        for (int j = 0; j < 7; j++) {
            int y = 54 + j * 14;
            u16 value = PCCompareMon_GetStat(&mon, j);
            bool better = j && present[i ^ 1] && !other.isEgg && value > PCCompareMon_GetStat(&other, j);
            char number[8];
            SDL_snprintf(number, sizeof(number), "%d", value);
            c.label(x, y, 44, labels[j], Border);
            c.label(x + 44, y, 34, number, better ? IM_COL32(101, 255, 157, 255) : White);
        }
    }
}
