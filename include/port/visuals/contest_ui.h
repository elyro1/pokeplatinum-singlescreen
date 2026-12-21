#ifndef POKEPLATINUM_PORT_CONTEST_UI_H
#define POKEPLATINUM_PORT_CONTEST_UI_H

#include <nitro.h>

#include "overlay022/struct_ov22_02257964.h"
#include "overlay022/struct_ov22_02257F50.h"
#include "overlay022/struct_ov22_02258A48.h"
#include "overlay022/struct_ov22_02259D2C.h"
#include "port/visuals/contest_pointer.h"

#include "bg_window.h"
#include "palette.h"

typedef struct {
    ContestPointer pointer;
    Window hud, counter;
    String *theme;
    UnkStruct_ov22_02259560 *selected, *lastItem;
    int x, y, originX, originY;
    int moveFrames;
    int lastSeconds, lastCount;
    BOOL lastConfirm, lastBackdrop;
    BOOL enabled, placed, dragging, confirm, showCursor;
} ContestDressUI;

void ContestUI_LoadPalette(PaletteData *palette);
void ContestUI_Print(Window *window, const String *text, int x, int y, int width, int color);
void ContestUI_Label(Window *window, const char *text, int x, int y, int width, int color);
void ContestUI_Button(Window *window, int x, int y, int width, int height, BOOL selected);
void ContestDress_ShowControls(ContestDressUI *ui, BgConfig *bg);
void ContestDress_Init(ContestDressUI *ui, BgConfig *bg, int theme);
void ContestDress_VBlank(const ContestDressUI *ui);
void ContestDress_Update(ContestDressUI *ui, UnkStruct_ov22_02257F50 *tray, UnkStruct_ov22_02257964 *stage, UnkStruct_ov22_02258A48 *drag, UnkStruct_ov22_02259D2C *buttons, int seconds);
void ContestDress_Free(ContestDressUI *ui);

#endif
