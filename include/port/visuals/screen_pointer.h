#ifndef POKEPLATINUM_PORT_SCREEN_POINTER_H
#define POKEPLATINUM_PORT_SCREEN_POINTER_H

#include <nitro/types.h>

typedef struct {
    int x, y;
    BOOL held, pressed, initialized, mouse;
} ScreenPointer;

typedef struct {
    u16 x, y, held, pressed;
} StylusTouch;

#ifdef __cplusplus
extern "C" {
#endif

void ScreenPointer_Read(ScreenPointer *pointer);
StylusTouch ScreenPointer_BeginTouch(const ScreenPointer *pointer);
void ScreenPointer_EndTouch(StylusTouch previous);
void ScreenPointer_Hide(void);

#ifdef __cplusplus
}
#endif

#endif
