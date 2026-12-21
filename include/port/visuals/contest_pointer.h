#ifndef POKEPLATINUM_PORT_CONTEST_POINTER_H
#define POKEPLATINUM_PORT_CONTEST_POINTER_H

#include <nitro/types.h>

typedef struct {
    int x, y;
    BOOL held, pressed, initialized, mouse;
} ContestPointer;

#ifdef __cplusplus
extern "C" {
#endif

void ContestUI_ReadPointer(ContestPointer *pointer);
void ContestUI_HidePointer(void);

#ifdef __cplusplus
}
#endif

#endif
