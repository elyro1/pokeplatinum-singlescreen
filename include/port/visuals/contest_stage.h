#ifndef POKEPLATINUM_PORT_CONTEST_STAGE_H
#define POKEPLATINUM_PORT_CONTEST_STAGE_H

#include "overlay017/struct_ov17_0223F88C.h"
#include "overlay017/struct_ov17_022472F8.h"
#include "port/visuals/contest_ui.h"

typedef struct {
    ContestPointer pointer;
    Window grid, description;
    u16 savedTiles[16][22];
    u16 savedPalette[16];
    int selection;
    BOOL enabled, visible;
} ContestActingUI;

int ContestActing_Hit(ContestActingUI *ui, BOOL judges, s8 *row, s8 *column);
void ContestActing_Draw(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view, UnkStruct_ov17_022472F8 *round, BOOL judges, int selection, int disabled);
void ContestActing_Close(ContestActingUI *ui, UnkStruct_ov17_0223F88C *view);

typedef struct {
    ContestPointer pointer;
    Window pads;
    int step, flash, highlight;
    BOOL enabled, visible, accepting;
} ContestDanceUI;

int ContestDance_Hit(const ContestDanceUI *ui);
void ContestDance_Draw(ContestDanceUI *ui, BgConfig *bg, BOOL accepting, BOOL finished);

#endif
