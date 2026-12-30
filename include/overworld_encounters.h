#ifndef POKEPLATINUM_OVERWORLD_ENCOUNTERS_H
#define POKEPLATINUM_OVERWORLD_ENCOUNTERS_H

#include "constants/overworld_encounters.h"
#include "field/field_system_decl.h"
#ifdef SDK_PORT
#include "port/gameplay/wild_nest.h"
#include "port/gameplay/wild_play.h"
#endif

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
typedef struct OverworldNest {
    WildNest nest;
    VecFx32 builder;
    VecFx32 recipient;
    float handoff;
    int facing;
    u32 personality;
} OverworldNest;

int OverworldEncounters_GetNests(FieldSystem *field, OverworldNest *nests, int limit);
// Pass zero to query the active scene regardless of who is playing.
const WildPlay *OverworldEncounters_GetPlay(const FieldSystem *field, OverworldPokemonHandle handle);

struct WildForage;
const struct WildForage *OverworldEncounters_GetForage(const FieldSystem *field);
void OverworldEncounters_OnThunder(FieldSystem *field);
void OverworldEncounters_OnBoatDeparture(FieldSystem *field);
struct FollowerWorld;
BOOL OverworldEncounters_NoticeFollower(FieldSystem *field, MapObject *follower, int species, struct FollowerWorld *world, BOOL scan);

typedef struct OverworldAccent {
    VecFx32 pos;
    int kind, facing;
    float progress;
} OverworldAccent;

WildPose OverworldEncounters_GetPose(FieldSystem *field, int slot, OverworldPokemonHandle handle);
int OverworldEncounters_GetAccents(FieldSystem *field, OverworldAccent *accents, int limit);

// For the test bridge.
typedef struct OverworldEncounterSnapshot {
    int species, level, x, z;
    u32 personality;
    int state; // enum WildState
    u32 herd; // 0 for a loner
    u32 track; // 0 unless footprints lead to it
    int activity, step, facing; // enum WildActivityKind, current step and direction
    WildPose pose;
    int leg, targetX, targetZ, cry;
    int event, eventX, eventZ, witness; // enum WildEventKind, location and order of response
    BOOL territorial, challenging;
    int left, top, right, bottom, patrolX, patrolZ;
    BOOL hasParent;
    u32 parent;
    int care; // 0 following, 1 tending, 2 protected from the player, 3 protected from a wild Pokemon, 4 feeding
} OverworldEncounterSnapshot;

BOOL OverworldEncounters_GetSnapshot(FieldSystem *fieldSystem, int slot, OverworldEncounterSnapshot *snapshot);
#endif

#endif
