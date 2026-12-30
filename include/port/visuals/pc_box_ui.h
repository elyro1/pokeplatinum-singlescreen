#ifndef POKEPLATINUM_PORT_PC_BOX_UI_H
#define POKEPLATINUM_PORT_PC_BOX_UI_H

#include "applications/pc_boxes/struct_ov19_021DB6F0.h"

void PCCompare_InitFont(void);
void PCCompare_SetBackground(BOOL open);
void PCCompare_ClearTouchButtons(void);
int PCFilter_HitTest(int x, int y);
void PCFilter_Draw(UnkStruct_ov19_021DB6F0 *menu, int selection, BOOL open);

#endif
