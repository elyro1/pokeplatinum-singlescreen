#ifndef POKEPLATINUM_PORT_SCREEN_UI_H
#define POKEPLATINUM_PORT_SCREEN_UI_H

#include <nitro.h>

#include "bg_window.h"
#include "palette.h"
#include "string_gf.h"

void ScreenUI_LoadPalette(PaletteData *palette);
void ScreenUI_Print(Window *window, const String *text, int x, int y, int width, int color);
void ScreenUI_Label(Window *window, const char *text, int x, int y, int width, int color);
void ScreenUI_Button(Window *window, int x, int y, int width, int height, BOOL selected);

#endif
