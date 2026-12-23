#ifndef POKEPLATINUM_OVERWORLD_ENCOUNTERS_H
#define POKEPLATINUM_OVERWORLD_ENCOUNTERS_H

#include "constants/overworld_encounters.h"
#include "field/field_system_decl.h"

#include "overworld_pokemon.h"
#include "pokemon.h"

// Keep only the opponents between spawning and contact. Player state and battle
// resources are initialized at contact, so menus/party changes cannot stale them.
typedef struct OverworldEncounterPokemon {
    Pokemon mons[2];
    u32 battleType;
} OverworldEncounterPokemon;

// Whether visible encounters currently replace ordinary step encounters.
BOOL OverworldEncounters_ReplaceRandom(FieldSystem *fieldSystem);
void OverworldEncounters_Update(FieldSystem *fieldSystem);
void OverworldEncounters_Clear(FieldSystem *fieldSystem);
void OverworldEncounters_OnFieldExit(FieldSystem *fieldSystem);
void OverworldEncounters_Free(FieldSystem *fieldSystem);
// The player spoke to this wild Pokemon; it wakes up.
void OverworldEncounters_Disturb(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
BOOL OverworldEncounters_TryContact(FieldSystem *fieldSystem);

#ifdef SDK_PORT
// For the test bridge.
typedef struct OverworldEncounterSnapshot {
    int species, level, x, z;
    u32 personality;
    int state; // enum WildState: idle, asleep, alerted, fleeing, chasing, returning, travelling, drinking
    u32 herd; // 0 for a loner
    u32 track; // 0 unless footprints lead to it
} OverworldEncounterSnapshot;

BOOL OverworldEncounters_GetSnapshot(FieldSystem *fieldSystem, int slot, OverworldEncounterSnapshot *snapshot);
#endif

#endif
