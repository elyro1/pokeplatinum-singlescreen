#include "port/visuals/pc_box_ui.h"

#include <simulator/sim.h>

#include "constants/charcode.h"
#include "constants/graphics.h"

#include "applications/pc_boxes/box_app_manager.h"
#include "port/visuals/screen_controls.h"

#include "menu.h"
#include "render_window.h"
#include "text.h"

// Cover the Pokédex number without obscuring the first row.
#define FILTER_Y 4

// Cursor positions relative to the window. The left frame takes eight pixels.
static const u8 sFilterX[PC_MARKINGS_BUTTON_TYPES] = { 0, 46, 86, 112, 138, 164, 190, 216 };

int PCFilter_HitTest(int x, int y)
{
    if (y < FILTER_Y || y >= FILTER_Y + 32) {
        return -1;
    }

    for (int i = PC_MARKINGS_BUTTON_TYPES - 1; i > 0; i--) {
        if (x >= sFilterX[i] + 8) {
            return i;
        }
    }
    return 0;
}

void PCFilter_Draw(UnkStruct_ov19_021DB6F0 *menu, int selection, BOOL open)
{
    static const charcode_t clear[] = { CHAR_C, CHAR_L, CHAR_E, CHAR_A, CHAR_R, CHAR_EOS };

    // The context menu is closed during filtering. Reuse its tiles and pixel buffer.
    Window bar = menu->unk_18[1];
    bar.tilemapLeft = 1;
    bar.tilemapTop = 1;
    bar.width = 30;
    bar.height = 2;
    Bg_SetOffset(bar.bgConfig, bar.bgLayer, BG_OFFSET_UPDATE_SET_Y, open ? -FILTER_Y : 0);
    if (!open) {
        Window_EraseStandardFrame(&bar, FALSE);
        return;
    }

    u32 mask = BoxApp_GetMonSpriteTransparencyMask(menu->unk_08);
    Window_FillTilemap(&bar, 15);
    String_CopyChars(menu->unk_30, clear);
    Text_AddPrinterWithParamsAndColor(&bar, FONT_SYSTEM, menu->unk_30, sFilterX[0] + 10, 0, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(11, 12, 15), NULL);
    MessageLoader_GetString(menu->unk_14, 24 + BOX_MENU_ITEM, menu->unk_30);
    u32 itemColor = (mask & 1) ? TEXT_COLOR(3, 4, 15) : TEXT_COLOR(11, 12, 15);
    Text_AddPrinterWithParamsAndColor(&bar, FONT_SYSTEM, menu->unk_30, sFilterX[1] + 10, 0, TEXT_SPEED_NO_TRANSFER, itemColor, NULL);

    for (int i = 2; i < PC_MARKINGS_BUTTON_TYPES; i++) {
        BOOL active = mask & (1 << (i - 1));
        Window_BlitBitmapRect(&bar, menu->unk_28->pRawData, (i - 2) * 8, active ? 0 : 8, 48, 16, sFilterX[i] + 10, 4, 8, 8);
    }
    Window_DrawMenuCursor(&bar, sFilterX[selection], 0);
    Window_DrawStandardFrame(&bar, FALSE, 512, 7);
}

static void CacheGlyph(u8 ch, charcode_t code)
{
    const TextGlyph *glyph = Font_TryLoadGlyph(FONT_SYSTEM, code);
    ScreenControls_SetCompareGlyph(ch, glyph->gfx, glyph->width);
}

void PCCompare_SetBackground(BOOL open)
{
    // The box rails are on main BG2. Each comparison page has its own sub background.
    u32 layers = GX_PLANEMASK_BG2 | GX_PLANEMASK_BG3;
    SIM_SetMenuBackground(open, open ? layers | GX_PLANEMASK_BG1 : layers, SIM_MENU_BACKGROUND_EXTEND_EDGES);
}

void PCCompare_ClearTouchButtons(void)
{
    // The sub backgrounds have no RAM tilemap. Remove the button shadows
    // before their edge pixels are extended across the widescreen margins.
    u16(*stats)[32] = G2S_GetBG1ScrPtr();
    u16(*contest)[32] = G2S_GetBG2ScrPtr();
    u16(*moves)[32] = G2S_GetBG3ScrPtr();
    for (int y = 17; y < 24; y++) {
        for (int x = 0; x < 32; x++) {
            if (y >= 20) {
                stats[y][x] = contest[y][x] = moves[y][x] = stats[0][0];
            } else if (x < 3 || x >= 29) {
                stats[y][x] = stats[0][0];
                // Mirror the top corners of the contest graph.
                contest[y][x] = contest[23 - y][x] ^ BG_TILE_FLIP_V;
            } else if (x < 6 || x >= 26) {
                // Continue the graph's lower border under the name columns.
                contest[y][x] = contest[y][6];
            }
        }
    }
}

void PCCompare_InitFont(void)
{
    // Load the PC font before VBlank so drawing never touches the game's text printer.
    Text_GenerateFontHalfRowLookupTable(15, 0, 14);
    for (int i = 0; i < 26; i++) {
        CacheGlyph('A' + i, CHAR_A + i);
    }
    for (int i = 0; i < 10; i++) {
        CacheGlyph('0' + i, CHAR_0 + i);
    }
    CacheGlyph(' ', CHAR_SPACE);
    CacheGlyph('.', CHAR_PERIOD);
    CacheGlyph('v', CHAR_v);
}
