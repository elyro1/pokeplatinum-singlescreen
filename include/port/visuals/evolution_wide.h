#ifndef POKEPLATINUM_PORT_EVOLUTION_WIDE_H
#define POKEPLATINUM_PORT_EVOLUTION_WIDE_H

#include <nitro.h>

#include "constants/heap.h"

#include "bg_window.h"
#include "palette.h"

// Widescreen evolution and egg hatch scenes (General/WidescreenEvolution). The arc backdrop
// on BG3 is drawn by the renderer as a smooth dome across the whole view, in
// the art's own palette colors, down behind the message box. The 3D layer
// (the Pokémon and the effects) spans the view too, and the letterbox bars
// become a darkening around the Pokémon.
//
// Begin turns the wide view on before the BGs are set up and returns FALSE
// (the 4:3 scene) when the setting is off or the view is 4:3. Setup follows
// once the backdrop palettes and the message box tiles are loaded.
BOOL EvolutionWide_Begin(void);
BOOL EvolutionWide_SetupBackdrop(PaletteData *paletteData);
// Evolution also needs its clamp window and message box corners adjusted.
void EvolutionWide_Setup(BgConfig *bgConfig, PaletteData *paletteData, int messageBoxFrame, enum HeapID heapID);
// Pass the fraction of the letterbox still visible (0 open, 1 closed).
void EvolutionWide_ReplaceLetterbox(float closed);
void EvolutionWide_End(void);

#endif // POKEPLATINUM_PORT_EVOLUTION_WIDE_H
