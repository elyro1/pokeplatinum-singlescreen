#include "port/visuals/contest_ui.h"

#include <simulator/sim.h>
#include <stdio.h>

#include "constants/charcode.h"

#include "overlay022/ov22_022578F4.h"
#include "overlay022/ov22_02257F50.h"
#include "overlay022/ov22_022588F0.h"
#include "overlay022/ov22_022589E0.h"
#include "overlay022/ov22_02259560.h"
#include "overlay022/ov22_02259C58.h"
#include "overlay022/struct_ov22_02255040.h"
#include "port/debug/autoplay_test.h"

#include "char_transfer.h"
#include "font.h"
#include "message.h"
#include "string_gf.h"
#include "system.h"
#include "text.h"
#include "touch_screen.h"

void ContestUI_LoadPalette(PaletteData *palette)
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

void ContestUI_Print(Window *window, const String *text, int x, int y, int width, int color)
{
    int size = Font_CalcStringWidth(FONT_SYSTEM, text, 0);
    int font = FONT_SYSTEM;
    if (size > width) {
        font = FONT_SUBSCREEN;
        size = Font_CalcStringWidth(font, text, 0);
    }
    Text_AddPrinterWithParamsAndColor(window, font, text, x + SDL_max(0, (width - size) / 2), y, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(color, 2, 0), NULL);
}

void ContestUI_Label(Window *window, const char *text, int x, int y, int width, int color)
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
    ContestUI_Print(window, str, x, y, width, color);
    String_Free(str);
}

void ContestUI_Button(Window *window, int x, int y, int width, int height, BOOL selected)
{
    Window_FillRectWithColor(window, selected ? 4 : 6, x + 1, y + 1, width - 2, height - 2);
    Window_FillRectWithColor(window, selected ? 7 : 3, x + 3, y + 3, width - 6, height - 6);
}

enum {
    CURSOR_TILE = 960,
    CURSOR_PALETTE = 13,
    CURSOR_OAM = 124, // Outside the 124 entries managed by the dress-up overlay.
};

void ContestDress_ShowControls(ContestDressUI *ui, BgConfig *bg)
{
    static const char *const keys[] = { "A", "B", "X", "Y", "L/R", "Start" };
    static const char *const actions[] = { "Pick / Place", "Cancel/Remove", "Backdrops", "Worn items", "Pages", "Finish" };

    Font_InitManager(FONT_SUBSCREEN, HEAP_ID_14);
    ContestUI_LoadPalette(NULL);
    Window_Add(bg, &ui->hud, BG_LAYER_MAIN_3, 2, 4, 28, 9, 15, 512);
    Window_FillTilemap(&ui->hud, 3);
    Window_FillRectWithColor(&ui->hud, 7, 0, 0, 224, 18);
    ContestUI_Label(&ui->hud, "Drag with the mouse or use the D-pad", 0, 1, 224, 1);
    for (int i = 0; i < NELEMS(keys); i++) {
        int x = (i % 2) * 102;
        int keyWidth = i == 1 ? 20 : 32;
        int y = 19 + (i / 2) * 17;
        ContestUI_Label(&ui->hud, keys[i], x, y, keyWidth, 4);
        ContestUI_Label(&ui->hud, actions[i], x + keyWidth, y, (i % 2 ? 122 : 102) - keyWidth, 1);
    }
    Window_CopyToVRAM(&ui->hud);
}

void ContestDress_Init(ContestDressUI *ui, BgConfig *bg, int theme)
{
    static const u16 colors[16] = { 0, GX_RGB(5, 3, 10), GX_RGB(31, 31, 31), GX_RGB(31, 18, 8) };
    static const u32 tiles[32] = {
        0x00000010, 0x00000121, 0x00001221, 0x00012221, 0x00122221, 0x01222221, 0x12222221, 0x22222221, 0, 0, 0, 0, 0, 0, 0, 1, 0x22222221, 0x11122221, 0x32122121, 0x32121021, 0x21110011, 0x11000000, 0, 0, 0x1, 0x11, 0, 0x1, 0x1, 0, 0, 0
    };
    CharTransfer_ReserveVramRange(CURSOR_TILE * 32, sizeof(tiles), NNS_G2D_VRAM_TYPE_2DMAIN);
    GX_LoadOBJ(tiles, CURSOR_TILE * 32, sizeof(tiles));
    GX_LoadOBJPltt(colors, CURSOR_PALETTE * PALETTE_SIZE_BYTES, sizeof(colors));
    MessageLoader *loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_UNK_0385, HEAP_ID_13);
    ui->theme = MessageLoader_GetNewString(loader, 7 + theme);
    MessageLoader_Free(loader);
    Window_Remove(&ui->hud);
    Window_Add(bg, &ui->counter, BG_LAYER_MAIN_1, 0, 22, 12, 2, 15, 424);
    Window_Add(bg, &ui->hud, BG_LAYER_MAIN_1, 0, 0, 32, 2, 15, 448);
    ContestUI_LoadPalette(NULL);
    ui->lastCount = ui->lastSeconds = -1;
}

void ContestDress_VBlank(const ContestDressUI *ui)
{
    GXOamAttr cursor = { 0 };
    G2_SetOBJAttr(&cursor, ui->x, ui->y, 0, GX_OAM_MODE_NORMAL, FALSE, ui->showCursor ? GX_OAM_EFFECT_NONE : GX_OAM_EFFECT_NODISPLAY, GX_OAM_SHAPE_16x16, GX_OAM_COLORMODE_16, CURSOR_TILE, CURSOR_PALETTE, 0);
    GX_LoadOAM(&cursor, CURSOR_OAM * sizeof(cursor), sizeof(cursor));
}

void ContestDress_Free(ContestDressUI *ui)
{
    ContestUI_HidePointer();
    ui->showCursor = FALSE;
    ContestDress_VBlank(ui);
    if (ui->theme) {
        Font_Free(FONT_SUBSCREEN);
        String_Free(ui->theme);
        Window_Remove(&ui->counter);
        Window_Remove(&ui->hud);
    }
}

typedef UnkStruct_ov22_02259560 DressItem;

static void ItemCenter(DressItem *item, int *x, int *y)
{
    int w, h;
    ov22_02259648(item, x, y);
    ov22_02259698(item, &w, &h);
    *x += w / 2;
    *y += h / 2;
}

// Traverse both depth lists so even a fully covered accessory can be recovered.
static DressItem *SelectItem(DressItem *first, DressItem *second, DressItem *current, int direction)
{
    DressItem *head = NULL, *previous = NULL, *next = NULL;
    for (DressItem *list = first; list; list = list == first ? second : NULL) {
        for (DressItem *item = list->unk_08; item != list; item = item->unk_08) {
            if (item->unk_04 >= 2) {
                continue;
            }
            if (!head) {
                head = item;
            }
            if (current && previous == current && direction > 0) {
                return item;
            }
            if (item == current) {
                if (!direction) {
                    return item;
                }
                next = previous;
            }
            previous = item;
        }
    }
    return direction < 0 ? (next ? next : previous) : head;
}

static void DrawHud(ContestDressUI *ui, DressItem *item, BOOL backdrop, int count, int limit, int seconds)
{
    char text[24];
    if (count != ui->lastCount) {
        ui->lastCount = count;
        Window_FillTilemap(&ui->counter, 3);
        snprintf(text, sizeof(text), "%d / %d", count, limit);
        ContestUI_Label(&ui->counter, text, 0, 0, 96, count == limit ? 4 : 1);
        Window_ScheduleCopyToVRAM(&ui->counter);
    }
    if (seconds == ui->lastSeconds && item == ui->lastItem && backdrop == ui->lastBackdrop && ui->confirm == ui->lastConfirm) {
        return;
    }
    ui->lastSeconds = seconds;
    ui->lastItem = item;
    ui->lastBackdrop = backdrop;
    ui->lastConfirm = ui->confirm;
    Window *hud = &ui->hud;
    Window_FillTilemap(hud, 3);
    if (seconds > 0) {
        Window_FillRectWithColor(hud, 4, 0, 15, SDL_min(seconds, 60) * 256 / 60, 1);
    }
    if (ui->confirm) {
        ContestUI_Label(hud, "Finish?", 0, 0, 72, 4);
        ContestUI_Label(hud, "A Yes", 72, 0, 64, 1);
        ContestUI_Label(hud, "B No", 136, 0, 64, 1);
    } else {
        Window_FillRectWithColor(hud, 7, 0, 0, 124, 15);
        if (item) {
            UnkStruct_ov22_02255040 *sprite = item->unk_00;
            int bank = item->unk_04 == 1 ? TEXT_BANK_CONTEST_BACKDROP_NAMES : TEXT_BANK_CONTEST_ACCESSORY_NAMES;
            MessageLoader *loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, bank, HEAP_ID_13);
            String *name = MessageLoader_GetNewString(loader, sprite->unk_00);
            ContestUI_Print(hud, name, 0, 0, 124, 1);
            String_Free(name);
            MessageLoader_Free(loader);
        } else {
            ContestUI_Label(hud, backdrop ? "Backdrops" : "Accessories", 0, 0, 124, 1);
        }
        ContestUI_Print(hud, ui->theme, 124, 0, 90, 1);
    }
    snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
    ContestUI_Label(hud, text, 214, 0, 42, seconds <= 10 ? 8 : 4);
    Window_ScheduleCopyToVRAM(hud);
}

static void MoveItem(ContestDressUI *ui, UnkStruct_ov22_02258A48 *drag, BOOL expired)
{
    int dx = !!(gSystem.heldKeys & PAD_KEY_RIGHT) - !!(gSystem.heldKeys & PAD_KEY_LEFT);
    int dy = !!(gSystem.heldKeys & PAD_KEY_DOWN) - !!(gSystem.heldKeys & PAD_KEY_UP);
    ui->moveFrames = dx || dy ? ui->moveFrames + 1 : 0;
    int speed = ui->moveFrames > 6 ? 3 : 1;
    // Clamp the opaque pixels to the same stage edges used by ov22_02257C04.
    int top, bottom, left, right;
    ov22_02259724(ui->selected, &top, &bottom, &left, &right);
    ui->x += SDL_clamp(dx * speed, 138 - left, 245 - right);
    ui->y += SDL_clamp(dy * speed, 18 - top, 142 - bottom);

    if (expired || (gSystem.pressedKeys & PAD_BUTTON_B)) {
        ui->x = ui->originX;
        ui->y = ui->originY;
    }
    int w, h;
    ov22_02259698(ui->selected, &w, &h);
    ov22_022595F8(ui->selected, ui->x - w / 2, ui->y - h / 2);
    if (expired || (gSystem.pressedKeys & (PAD_BUTTON_A | PAD_BUTTON_B))) {
        drag->unk_08(drag);
        ui->selected = NULL;
        ui->placed = ui->dragging = FALSE;
    }
}

static void SelectAccessory(ContestDressUI *ui, UnkStruct_ov22_02257F50 *tray, UnkStruct_ov22_02257964 *stage, UnkStruct_ov22_02258A48 *drag)
{
    int keys = gSystem.pressedKeysRepeatable;
    int direction = !!(keys & (PAD_KEY_RIGHT | PAD_KEY_DOWN)) - !!(keys & (PAD_KEY_LEFT | PAD_KEY_UP));
    if (gSystem.pressedKeys & PAD_BUTTON_Y) {
        ui->placed = TRUE;
        direction = 1;
    } else if (direction) {
        ui->placed = FALSE;
    }

    if (ui->placed) {
        ui->selected = SelectItem(&stage->unk_00.unk_14, &stage->unk_00.unk_04, ui->selected, direction);
        ui->placed = ui->selected != NULL;
    }
    if (!ui->placed) {
        UnkStruct_ov22_02257F50_sub1_sub1 *pages = &tray->unk_00.unk_0C[ov22_02258414(tray)];
        ui->selected = SelectItem(&pages->unk_00[pages->unk_08], NULL, ui->selected, direction);
    }

    if (!ui->selected) {
        return;
    }
    ItemCenter(ui->selected, &ui->x, &ui->y);
    BOOL remove = ui->placed && (gSystem.pressedKeys & PAD_BUTTON_B);
    if (!(gSystem.pressedKeys & PAD_BUTTON_A) && !remove) {
        return;
    }

    ui->originX = ui->x;
    ui->originY = ui->y;
    ContestDress_PickUp(drag, ui->selected, ui->placed);
    if (remove || ui->selected->unk_04 == 1) {
        if (remove) {
            ov22_022595F8(ui->selected, 40, 56);
        }
        drag->unk_08(drag);
        ui->placed = FALSE;
        ui->selected = NULL;
        return;
    }
    if (!ui->placed) {
        ov22_02257CE0(stage, &ui->x, &ui->y);
        int w, h;
        ov22_02259698(ui->selected, &w, &h);
        ov22_022595F8(ui->selected, ui->x - w / 2, ui->y - h / 2);
    }
    ui->dragging = TRUE;
    ui->moveFrames = 0;
}

void ContestDress_Update(ContestDressUI *ui, UnkStruct_ov22_02257F50 *tray, UnkStruct_ov22_02257964 *stage, UnkStruct_ov22_02258A48 *drag, UnkStruct_ov22_02259D2C *buttons, int seconds)
{
    ContestPointer *p = &ui->pointer;
    ContestUI_ReadPointer(p);
    int keys = gSystem.pressedKeys;
    BOOL ready = ov22_02258460(tray);
    BOOL finish = FALSE;
    if (ui->dragging) {
        MoveItem(ui, drag, seconds == 0);
    } else if (ui->confirm) {
        finish = (keys & (PAD_BUTTON_A | PAD_BUTTON_START)) || (p->pressed && p->y < 16 && p->x >= 72 && p->x < 136);
        if ((keys & PAD_BUTTON_B) || p->pressed) {
            ui->confirm = FALSE;
        }
    } else if (ready && !drag->unk_18 && ((keys & PAD_BUTTON_START) || (p->pressed && p->x >= 184 && p->y >= 156))) {
        ui->confirm = TRUE;
    } else if (p->held || drag->unk_18) {
        // Only the original touch handlers need these coordinates.
        u16 x = gSystem.touchX, y = gSystem.touchY;
        BOOL held = gSystem.touchHeld, pressed = gSystem.touchPressed;
        gSystem.touchX = p->x;
        gSystem.touchY = p->y;
        gSystem.touchHeld = p->held && seconds;
        gSystem.touchPressed = p->pressed && seconds && ready;
        ov22_0225890C(drag);
        ov22_02259F88(buttons);
        gSystem.touchX = x;
        gSystem.touchY = y;
        gSystem.touchPressed = pressed;
        gSystem.touchHeld = held;
        ui->selected = NULL;
        ui->placed = FALSE;
    } else if (ready && seconds) {
        if (keys & (PAD_BUTTON_L | PAD_BUTTON_R | PAD_BUTTON_X)) {
            int button = (keys & PAD_BUTTON_X) ? (ov22_02258414(tray) ? 2 : 3) : !!(keys & PAD_BUTTON_L);
            if (button >= 2) {
                ov22_02259D2C(buttons, button, TOUCH_BUTTON_PRESSED);
            }
            ov22_02259D1C(&buttons->unk_00[button], TOUCH_BUTTON_PRESSED);
            ui->placed = FALSE;
            ui->selected = NULL;
        } else {
            SelectAccessory(ui, tray, stage, drag);
        }
    }

    if (!seconds) {
        ui->confirm = FALSE;
    } else if (finish) {
        ov22_02259D1C(&buttons->unk_40.unk_00, TOUCH_BUTTON_PRESSED);
    }
    ui->showCursor = seconds && (!p->mouse || ui->dragging) && ui->selected && !ui->confirm && !finish;
    int count = ov22_02257D00(stage);
    DressItem *item = ui->showCursor ? ui->selected : ContestDress_HeldItem(drag);
    DrawHud(ui, item, ov22_02258414(tray), count, stage->unk_00.unk_28, seconds);
    AutoplayTest_UI("contest_dress", ui->confirm ? 2 : ui->dragging, count, seconds);
}
