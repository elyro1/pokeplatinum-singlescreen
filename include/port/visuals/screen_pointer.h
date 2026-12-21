#ifndef POKEPLATINUM_PORT_SCREEN_POINTER_H
#define POKEPLATINUM_PORT_SCREEN_POINTER_H

#include <nitro/types.h>

typedef struct {
    int x, y;
    BOOL held, pressed, initialized, mouse;
} ScreenPointer;

#ifdef __cplusplus
extern "C" {
#endif

void ScreenPointer_Read(ScreenPointer *pointer);
void ScreenPointer_Hide(void);

#ifdef __cplusplus
}
#endif

#endif
