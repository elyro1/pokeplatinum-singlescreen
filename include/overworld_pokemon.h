#ifndef POKEPLATINUM_OVERWORLD_POKEMON_H
#define POKEPLATINUM_OVERWORLD_POKEMON_H

#include "struct_decls/map_object.h"
#include "struct_decls/map_object_manager.h"

#include "field/field_system_decl.h"

#include "overworld_pokemon_assets.h"
#include "port/gameplay/wild_quirks.h"

typedef u32 OverworldPokemonHandle;
#define OVERWORLD_POKEMON_NO_HANDLE  0
#define OVERWORLD_POKEMON_MAX_ACTORS 37

enum OverworldPokemonRole {
    OVERWORLD_POKEMON_WORLD,
    OVERWORLD_POKEMON_TEMPORARY,
    OVERWORLD_POKEMON_PARTY_FOLLOWER,
    OVERWORLD_POKEMON_WILD
};

enum FollowingPokemonSuppression {
    FOLLOWING_POKEMON_SUPPRESS_SCRIPT,
    FOLLOWING_POKEMON_SUPPRESS_FIELD_MOVE,
    FOLLOWING_POKEMON_SUPPRESS_USER,
    FOLLOWING_POKEMON_SUPPRESS_COUNT
};

typedef struct OverworldPokemonSpawn {
    OverworldPokemonAppearance appearance;
    u16 ownerMap;
    u16 ownerID;
    int x, y, z;
    int direction;
    int movementType;
    int rangeX, rangeZ;
    enum OverworldPokemonRole role;
    // Never drawn, not even on the spawn frame.
    BOOL hidden;
} OverworldPokemonSpawn;

// World/temporary actors are runtime objects. Their caller owns reconstruction
// after full map unload or save/load; ordinary battle/menu returns retain them.
OverworldPokemonHandle OverworldPokemon_Spawn(FieldSystem *fieldSystem, const OverworldPokemonSpawn *spawn);
void OverworldPokemon_Despawn(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
// Grows from nothing after spawning, and shrinks away before despawning. A dismissed actor
// no longer collides; its handle stays valid until it is gone.
void OverworldPokemon_Appear(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
void OverworldPokemon_Dismiss(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
// A sleeper stands still on its first frame and breathes.
void OverworldPokemon_SetAsleep(FieldSystem *fieldSystem, OverworldPokemonHandle handle, BOOL asleep);
// Dips its head twice; takes OVERWORLD_POKEMON_SIP_TICKS at 30 Hz with the pause after it.
#define OVERWORLD_POKEMON_SIP_TICKS 50
void OverworldPokemon_Sip(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
// A small silent hop, without starting a jump movement or changing tiles.
void OverworldPokemon_Hop(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
MapObject *OverworldPokemon_GetObject(FieldSystem *fieldSystem, OverworldPokemonHandle handle);
BOOL OverworldPokemon_SetAppearance(FieldSystem *fieldSystem, OverworldPokemonHandle handle, const OverworldPokemonAppearance *appearance);
OverworldPokemonHandle FollowingPokemon_GetHandle(FieldSystem *fieldSystem);
BOOL FollowingPokemon_VisibleAppearance(FieldSystem *fieldSystem, OverworldPokemonAppearance *appearance);
void FollowingPokemon_Glance(FieldSystem *fieldSystem, int direction);
int FollowingPokemon_VisibleSpecies(FieldSystem *fieldSystem);
// Also works while the walking follower is absent (Surf, scripts, map load).
int FollowingPokemon_SelectAppearance(FieldSystem *fieldSystem, OverworldPokemonAppearance *appearance, u32 *personality);
void FollowingPokemon_OnSurfBegin(FieldSystem *fieldSystem);
void FollowingPokemon_WaitForPlayerStep(FieldSystem *fieldSystem);
BOOL FollowingPokemon_Suppress(FieldSystem *fieldSystem, enum FollowingPokemonSuppression reason);
void FollowingPokemon_Resume(FieldSystem *fieldSystem, enum FollowingPokemonSuppression reason);
// Carries the follower on a platform lift covering the given tiles. Returns
// FALSE, leaving it alone, when there is no follower standing on those tiles.
BOOL FollowingPokemon_BoardLift(FieldSystem *fieldSystem, int tileX, int tileZ, int sizeX, int sizeZ);
void FollowingPokemon_SetLiftHeight(FieldSystem *fieldSystem, fx32 y);
void FollowingPokemon_LeaveLift(FieldSystem *fieldSystem);

// Field/map-object engine integration. These never set the story partner flag.
void OverworldPokemon_Init(FieldSystem *fieldSystem);
void OverworldPokemon_Free(FieldSystem *fieldSystem);
void OverworldPokemon_OnObjectDeleted(MapObject *object);
BOOL OverworldPokemon_MakeRoom(FieldSystem *fieldSystem);
void OverworldPokemon_Update(FieldSystem *fieldSystem);
void OverworldPokemon_OnFieldExit(FieldSystem *fieldSystem);
int OverworldPokemon_VisualFacing(MapObject *object);
fx32 OverworldPokemon_GetVisualScale(MapObject *object);
void OverworldPokemon_GetVisualScale3(MapObject *object, VecFx32 *scale);
WildPose OverworldPokemon_GetPose(MapObject *object);
u16 OverworldPokemon_ApplyPlay(MapObject *object, VecFx32 *pos);
BOOL OverworldPokemon_IsAsleep(MapObject *object);
BOOL OverworldPokemon_TryInteract(FieldSystem *fieldSystem, MapObject *object);
// Whether this is a wild Pokemon in the water while the player is on land.
BOOL OverworldPokemon_IsAcrossShore(FieldSystem *fieldSystem, MapObject *object);
BOOL FollowingPokemon_IgnoreCollision(const MapObject *a, const MapObject *b);
void FollowingPokemon_MovementInit(MapObject *object);
void FollowingPokemon_MovementUpdate(MapObject *object);

#endif
