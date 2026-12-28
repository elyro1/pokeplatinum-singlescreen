#ifndef POKEPLATINUM_PORT_INTRO_WIDE_H
#define POKEPLATINUM_PORT_INTRO_WIDE_H

#include <nitro.h>

#include "constants/heap.h"

#include "bg_window.h"

// Widescreen new-game intro in the single-screen layout: Prof. Rowan's speech
// and the TV broadcast after it.

// Rowan's backdrop is plain horizontal bands, so its edges carry on sideways.
void IntroWide_BeginSpeech(void);
void IntroWide_EndSpeech(void);

// The TV's frame moves out to the view's edges and the town on it continues.
// Begin comes before the BGs are set up; when it returns TRUE they need
// 512-dot-wide screens. Setup follows once their graphics and palettes are loaded.
BOOL IntroWide_BeginTv(void);
void IntroWide_SetupTv(BgConfig *bgConfig, enum HeapID heapID);
void IntroWide_EndTv(void);

#endif // POKEPLATINUM_PORT_INTRO_WIDE_H
