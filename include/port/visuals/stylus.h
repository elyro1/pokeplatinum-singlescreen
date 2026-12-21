#ifndef POKEPLATINUM_PORT_STYLUS_H
#define POKEPLATINUM_PORT_STYLUS_H

#include "port/visuals/screen_pointer.h"

typedef struct {
    u16 x, y, held, pressed;
} StylusTouch;

typedef struct {
    ScreenPointer pointer;
    StylusTouch previous;
    int x, y, moveFrames, tile;
    BOOL enabled, sub;
} ScreenStylus;

void ScreenStylus_Init(ScreenStylus *stylus, int x, int y, BOOL sub);
void ScreenStylus_BeginInput(ScreenStylus *stylus);
void ScreenStylus_EndInput(ScreenStylus *stylus);
void ScreenStylus_VBlank(const ScreenStylus *stylus, BOOL visible);

#endif
