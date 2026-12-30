#include "port/visuals/screen_controls.h"

#include <simulator/imgui/imgui.hpp>
#include <simulator/sim.h>

#include "applications/pc_boxes/compare_mode_helper.h"

namespace {
constexpr ImU32 Ink = IM_COL32(22, 38, 63, 245);
constexpr ImU32 Gold = IM_COL32(255, 219, 91, 255);
constexpr ImU32 White = IM_COL32(255, 255, 255, 255);
constexpr ImU32 Frame = IM_COL32(66, 90, 115, 255);
constexpr ImU32 Trim = IM_COL32(173, 189, 198, 255);
constexpr ImU32 Text = IM_COL32(16, 24, 33, 255);
constexpr ImU32 Shadow = IM_COL32(173, 189, 189, 255);
constexpr ImU32 Green = IM_COL32(0, 132, 74, 255);
constexpr ImU32 Side[] = { IM_COL32(16, 123, 239, 255), IM_COL32(247, 107, 41, 255) };
constexpr ImU32 SideShadow[] = { IM_COL32(24, 74, 165, 255), IM_COL32(173, 57, 16, 255) };
constexpr ImU32 Stripe[] = { IM_COL32(231, 244, 255, 255), IM_COL32(255, 240, 230, 255) };

struct Glyph {
    u8 tiles[128];
    u8 width;
};

Glyph sGlyphs[128];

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

    void fill(int x, int y, int w, int h, ImU32 color) const
    {
        draw->AddRectFilled(point(x, y), point(x + w, y + h), color);
    }

    void frame(int x, int y, int w, int h) const
    {
        fill(x + 2, y, w - 4, h, Frame);
        fill(x, y + 2, w, h - 4, Frame);
        fill(x + 2, y + 2, w - 4, h - 4, Trim);
        fill(x + 4, y + 4, w - 8, h - 8, White);
    }

    // Both the system glyphs and the native name windows are tiled 4bpp.
    void tiles(int left, int top, const u8 *data, int stride, int width, ImU32 color, ImU32 shadow) const
    {
        for (int y = 0; y < 16; y++) {
            int start = 0;
            int last = 0;
            for (int x = 0; x <= width; x++) {
                int pixel = 0;
                if (x < width) {
                    int tile = (y / 8) * stride + x / 8;
                    pixel = (data[tile * 32 + (y % 8) * 4 + (x % 8) / 2] >> ((x % 2) * 4)) & 15;
                }
                if (pixel != last) {
                    if (last) {
                        fill(left + start, top + y, x - start, 1, last == 15 ? color : shadow);
                    }
                    start = x;
                    last = pixel;
                }
            }
        }
    }

    void label(int x, int y, int width, const char *text, ImU32 color = Text, ImU32 shadow = Shadow) const
    {
        int length = 0;
        for (const char *p = text; *p; p++) {
            length += sGlyphs[(u8)*p].width;
        }
        x += (width - length) / 2;
        for (; *text; text++) {
            const Glyph &glyph = sGlyphs[(u8)*text];
            tiles(x, y, glyph.tiles, 2, glyph.width, color, shadow);
            x += glyph.width;
        }
    }

    void key(int x, int y, const char *text) const
    {
        fill(x + 1, y + 1, 12, 14, Frame);
        fill(x, y + 2, 14, 12, Frame);
        label(x, y, 14, text, White, Ink);
    }
};
}

void ScreenControls_DrawBadgeSelection(int selection)
{
    Canvas c;
    int x = 20 + 56 * (selection % 4);
    int y = 36 + 56 * (selection / 4);
    c.draw->AddRect(c.point(x, y), c.point(x + 48, y + 48), Ink, 6 * c.scale, 3 * c.scale);
    c.draw->AddRect(c.point(x, y), c.point(x + 48, y + 48), Gold, 6 * c.scale, 1.5f * c.scale);
}

void ScreenControls_SetCompareGlyph(u8 ch, const u8 *tiles, u8 width)
{
    Glyph &glyph = sGlyphs[ch];
    SDL_memcpy(glyph.tiles, tiles, sizeof(glyph.tiles));
    glyph.width = width;
}

void ScreenControls_DrawCompare(const CompareModeHelper *compare, BOOL open, BOOL preview, const u8 *names)
{
    Canvas c;
    if (open) {
        static const char *pages[] = { "STATS", "CONTEST", "MOVES" };
        c.frame(0, 160, 256, 32);
        c.key(11, 168, "L");
        c.label(26, 168, 32, "PREV");
        c.label(64, 168, 64, pages[compare->compareMode], SideShadow[0]);
        c.key(136, 168, "R");
        c.label(151, 168, 32, "NEXT");
        c.fill(191, 166, 1, 20, Trim);
        c.key(200, 168, "B");
        c.label(215, 168, 32, "BACK");
        return;
    }

    c.frame(206, 4, 50, 24);
    c.key(211, 8, "X");
    c.label(226, 8, 26, "VIEW");
    if (c.size.x < 340 * c.scale) {
        return;
    }

    bool present[2] = { compare->compareSlotHasMon[0] != 0, compare->compareSlotHasMon[1] != 0 };
    present[compare->compareMonSlot] &= preview != 0;
    for (int i = 0; i < 2; i++) {
        int x = i ? 212 : -40;
        const PCCompareMon &mon = compare->compareMons[i];
        bool stats = present[i] && !mon.isEgg;
        c.frame(x, 34, 84, stats ? 126 : 28);
        c.fill(x + 4, 38, 76, 20, Side[i]);
        if (!present[i]) {
            c.label(x + 4, 40, 76, i ? "SET ON RIGHT" : "SET ON LEFT", White, SideShadow[i]);
            continue;
        }

        c.tiles(x + 6, 40, names + i * 18 * 32, 9, 72, White, SideShadow[i]);
        if (!stats) {
            continue;
        }
        const PCCompareMon &other = compare->compareMons[i ^ 1];
        static const char *labels[] = { "Lv.", "HP", "ATTACK", "DEFENSE", "SP. ATK", "SP. DEF", "SPEED" };
        for (int j = 0; j < 7; j++) {
            int y = 58 + j * 14;
            if (j % 2 == 0) {
                c.fill(x + 4, y, 76, 14, Stripe[i]);
            }
            u16 value = PCCompareMon_GetStat(&mon, j);
            bool better = j && present[i ^ 1] && !other.isEgg && value > PCCompareMon_GetStat(&other, j);
            char number[8];
            SDL_snprintf(number, sizeof(number), "%d", value);
            c.label(x + 4, y - 1, 50, labels[j], Frame);
            c.label(x + 54, y - 1, 26, number, better ? Green : Text);
        }
    }
}
