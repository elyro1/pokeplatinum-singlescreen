#include "port/visuals/screen_ui.h"

#include <simulator/sim.h>

#include "constants/charcode.h"

#include "font.h"
#include "text.h"

void ScreenUI_LoadPalette(PaletteData *palette)
{
    static const u16 colors[16] = {
        0, GX_RGB(31, 31, 31), GX_RGB(4, 3, 8), GX_RGB(9, 6, 14), GX_RGB(31, 26, 12), GX_RGB(30, 8, 14), GX_RGB(16, 13, 23), GX_RGB(13, 8, 20), GX_RGB(31, 14, 17), GX_RGB(14, 26, 31), GX_RGB(31, 17, 26), GX_RGB(13, 29, 19), GX_RGB(31, 27, 10), GX_RGB(23, 21, 26), GX_RGB(7, 5, 11), GX_RGB(31, 29, 22)
    };
    if (palette) {
        PaletteData_LoadBuffer(palette, colors, PLTTBUF_MAIN_BG, PLTT_DEST(15), sizeof(colors));
    } else {
        GX_LoadBGPltt(colors, 15 * PALETTE_SIZE_BYTES, sizeof(colors));
    }
}

void ScreenUI_Print(Window *window, const String *text, int x, int y, int width, int color)
{
    int size = Font_CalcStringWidth(FONT_SYSTEM, text, 0);
    int font = FONT_SYSTEM;
    if (size > width) {
        font = FONT_SUBSCREEN;
        size = Font_CalcStringWidth(font, text, 0);
    }
    Text_AddPrinterWithParamsAndColor(window, font, text, x + SDL_max(0, (width - size) / 2), y, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(color, 2, 0), NULL);
}

void ScreenUI_Label(Window *window, const char *text, int x, int y, int width, int color)
{
    String *str = String_Init(40, HEAP_ID_APPLICATION);
    for (; *text; text++) {
        char c = *text;
        if (c >= 'A' && c <= 'Z') {
            String_AppendChar(str, CHAR_A + c - 'A');
        } else if (c >= 'a' && c <= 'z') {
            String_AppendChar(str, CHAR_a + c - 'a');
        } else if (c >= '0' && c <= '9') {
            String_AppendChar(str, CHAR_0 + c - '0');
        } else if (c == '/') {
            String_AppendChar(str, CHAR_SLASH);
        } else if (c == ':') {
            String_AppendChar(str, CHAR_COLON);
        } else if (c == '?') {
            String_AppendChar(str, CHAR_QUESTION);
        } else if (c == '-') {
            String_AppendChar(str, CHAR_MINUS);
        } else {
            String_AppendChar(str, CHAR_SPACE);
        }
    }
    ScreenUI_Print(window, str, x, y, width, color);
    String_Free(str);
}

void ScreenUI_Button(Window *window, int x, int y, int width, int height, BOOL selected)
{
    Window_FillRectWithColor(window, selected ? 4 : 6, x + 1, y + 1, width - 2, height - 2);
    Window_FillRectWithColor(window, selected ? 7 : 3, x + 3, y + 3, width - 6, height - 6);
}
