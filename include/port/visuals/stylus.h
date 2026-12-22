#ifndef POKEPLATINUM_PORT_STYLUS_H
#define POKEPLATINUM_PORT_STYLUS_H

#include "port/visuals/screen_pointer.h"

#include "char_transfer.h"

typedef struct {
    ScreenPointer pointer;
    StylusTouch previous;
    CharTransferAllocation allocation;
    int x, y, moveFrames, tile, oam;
    BOOL enabled, sub;
} ScreenStylus;

void ScreenStylus_Init(ScreenStylus *stylus, int x, int y, BOOL sub);
void ScreenStylus_InitField(ScreenStylus *stylus, int x, int y);
void ScreenStylus_FreeField(ScreenStylus *stylus);
void ScreenStylus_BeginInput(ScreenStylus *stylus);
void ScreenStylus_EndInput(ScreenStylus *stylus);
void ScreenStylus_VBlank(const ScreenStylus *stylus, BOOL visible);

#endif
