#ifndef POKEPLATINUM_PORT_SCREEN_CONTROLS_H
#define POKEPLATINUM_PORT_SCREEN_CONTROLS_H

#include "port/visuals/screen_pointer.h"

#include "sys_task.h"

typedef struct {
    ScreenPointer pointer;
    SysTask *task;
    BOOL visible;
    int selection;
} ScreenControls;

#ifdef __cplusplus
extern "C" {
#endif

struct CompareModeHelper;
void ScreenControls_DrawBadgeSelection(int selection);
void ScreenControls_SetCompareGlyph(u8 ch, const u8 *tiles, u8 width);
void ScreenControls_DrawCompare(const struct CompareModeHelper *compare, BOOL open, BOOL preview, const u8 *names);

#ifdef __cplusplus
}
#endif

#endif
