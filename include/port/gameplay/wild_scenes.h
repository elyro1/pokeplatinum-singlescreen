#ifndef POKEPLATINUM_PORT_WILD_SCENES_H
#define POKEPLATINUM_PORT_WILD_SCENES_H

#include <nitro/types.h>

#include "constants/scrcmd.h"

#include "field/field_system_decl.h"

#include "port/gameplay/wild_tracks.h"

#include "field_task.h"
#include "overworld_pokemon.h"

// The Living world's one hand-placed scene: a Snorlax asleep on the beach of Route 213, at the end of a line of
// deep footprints. It can be battled once. What became of it is in the run file (run_config.h), and a
// defeated one is back after the League. Its dialogue is in scripts_legendaries.s.

void WildScenes_Update(FieldSystem *field);
// Its bubble lives on the field's heap.
void WildScenes_OnFieldExit(FieldSystem *field);
// The player pressed A in front of this Pokémon; TRUE if it was the sleeper, whose script then runs.
BOOL WildScenes_TryInteract(FieldSystem *field, OverworldPokemonHandle handle, MapObject *object);
// The footprints that lead to it; NULL while it isn't there.
const WildTrail *WildScenes_GetTrail(void);

// For the script
u16 WildScenes_Species(void);
void WildScenes_StartBattle(FieldTask *task);
u32 WildScenes_FinishBattle(void); // HIDDEN_LEGENDARY_*

#endif
