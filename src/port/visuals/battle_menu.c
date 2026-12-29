#include "port/visuals/battle_menu.h"

#include <nnsys.h>

#include "constants/graphics.h"
#include "port/visuals/widescreen.h"

#include "vram_transfer.h"

void BattleMenu_Begin(u32 backgroundMask)
{
    if (Widescreen_IsSingleScreen() && Widescreen_BattleMenusEnabled()) {
        SIM_SetMenuBackground(FALSE, backgroundMask, SIM_MENU_BACKGROUND_EXTEND_TOP_RIGHT);
    }
}

void BattleMenu_End(void)
{
    SIM_SetMenuBackground(FALSE, 0, SIM_MENU_BACKGROUND_EXTEND_EDGES);
}

void BattleMenu_ScrollButton(Window *window, u8 direction, u8 distance)
{
    Window_Scroll(window, direction, distance, 0);

    // The tilemap is already in place. Queue the pixels with the button and
    // sprites, since Window_ScheduleCopyToVRAM loads the pixels immediately.
    GF_ASSERT(window->bgLayer == BG_LAYER_MAIN_0 || window->bgLayer == BG_LAYER_MAIN_1);
    NNS_GFD_DST_TYPE target = window->bgLayer == BG_LAYER_MAIN_0 ? NNS_GFD_DST_2D_BG0_CHAR_MAIN : NNS_GFD_DST_2D_BG1_CHAR_MAIN;
    VramTransfer_Request(target, window->baseTile * TILE_SIZE_4BPP, window->pixels, window->width * window->height * TILE_SIZE_4BPP);
}
