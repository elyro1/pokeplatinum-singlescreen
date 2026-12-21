#include "port/visuals/stylus.h"

#include <nitro.h>

#include "port/visuals/widescreen.h"

#include "char_transfer.h"
#include "pltt_transfer.h"
#include "system.h"

#define STYLUS_PALETTE 15

void ScreenStylus_Init(ScreenStylus *stylus, int x, int y, BOOL sub)
{
    stylus->enabled = Widescreen_IsSingleScreen();
    if (!stylus->enabled) {
        return;
    }

    stylus->x = x;
    stylus->y = y;
    stylus->sub = sub;

    // The overlay owns the transfer buffers for the cursor's entire lifetime.
    static const u32 pixels[8] = {
        0x00001000, 0x00012100, 0x00112110, 0x01223221,
        0x00112110, 0x00012100, 0x00001000, 0
    };
    NNS_G2D_VRAM_TYPE type = sub ? NNS_G2D_VRAM_TYPE_2DSUB : NNS_G2D_VRAM_TYPE_2DMAIN;
    CharTransferAllocation allocation;
    // Signature maps only the low tiles of its 128 KiB bank. Capsules use the sub transfer pool.
    BOOL atEnd = sub;
    if (!CharTransfer_AllocRange(sizeof(pixels), atEnd, type, &allocation)) {
        stylus->tile = -1;
        return;
    }
    PlttTransfer_MarkReservedSlots(1 << STYLUS_PALETTE, type);
    GXOBJVRamModeChar mode = sub ? GXS_GetOBJVRamModeChar() : GX_GetOBJVRamModeChar();
    stylus->tile = allocation.offset / sizeof(pixels) / CharTransfer_GetBlockSize(mode);
    if (sub) {
        GXS_LoadOBJ(pixels, allocation.offset, sizeof(pixels));
    } else {
        GX_LoadOBJ(pixels, allocation.offset, sizeof(pixels));
    }
}

// Limit simulated touches to the original editor's input handlers.
void ScreenStylus_BeginInput(ScreenStylus *stylus)
{
    stylus->previous = (StylusTouch){ gSystem.touchX, gSystem.touchY, gSystem.touchHeld, gSystem.touchPressed };
    ScreenPointer *pointer = &stylus->pointer;
    ScreenPointer_Read(pointer);

    int dx = !!(gSystem.heldKeys & PAD_KEY_RIGHT) - !!(gSystem.heldKeys & PAD_KEY_LEFT);
    int dy = !!(gSystem.heldKeys & PAD_KEY_DOWN) - !!(gSystem.heldKeys & PAD_KEY_UP);
    if (dx || dy || (gSystem.heldKeys & PAD_BUTTON_A)) {
        pointer->mouse = FALSE;
    }
    if (pointer->mouse) {
        stylus->x = pointer->x;
        stylus->y = pointer->y;
    }
    stylus->moveFrames = dx || dy ? stylus->moveFrames + 1 : 0;
    int step = stylus->moveFrames > 5 ? 3 : 1;
    stylus->x = SDL_clamp(stylus->x + dx * step, 0, 255);
    stylus->y = SDL_clamp(stylus->y + dy * step, 0, 191);

    gSystem.touchX = stylus->x;
    gSystem.touchY = stylus->y;
    gSystem.touchHeld = pointer->held || (gSystem.heldKeys & PAD_BUTTON_A);
    gSystem.touchPressed = pointer->pressed || (gSystem.pressedKeys & PAD_BUTTON_A);
}

void ScreenStylus_EndInput(ScreenStylus *stylus)
{
    gSystem.touchX = stylus->previous.x;
    gSystem.touchY = stylus->previous.y;
    gSystem.touchHeld = stylus->previous.held;
    gSystem.touchPressed = stylus->previous.pressed;
}

void ScreenStylus_VBlank(const ScreenStylus *stylus, BOOL visible)
{
    if (!stylus->enabled || stylus->tile < 0) {
        return;
    }

    static const u16 colors[16] = { 0, GX_RGB(3, 3, 7), GX_RGB(31, 31, 31), GX_RGB(31, 12, 4) };
    GXOamAttr cursor = { 0 };
    BOOL show = visible && !stylus->pointer.mouse;
    G2_SetOBJAttr(&cursor, stylus->x - 3, stylus->y - 3, 0, GX_OAM_MODE_NORMAL, FALSE, show ? GX_OAM_EFFECT_NONE : GX_OAM_EFFECT_NODISPLAY, GX_OAM_SHAPE_8x8, GX_OAM_COLORMODE_16, stylus->tile, STYLUS_PALETTE, 0);
    if (stylus->sub) {
        GXS_LoadOBJPltt(colors, STYLUS_PALETTE * sizeof(colors), sizeof(colors));
        GXS_LoadOAM(&cursor, 0, sizeof(cursor));
    } else {
        GX_LoadOBJPltt(colors, STYLUS_PALETTE * sizeof(colors), sizeof(colors));
        GX_LoadOAM(&cursor, 0, sizeof(cursor));
    }
}
