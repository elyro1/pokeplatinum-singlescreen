#include "overworld_encounters.h"

#include <string.h>

#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "constants/field/map_tile_behaviors.h"
#include "constants/overworld_weather.h"
#include "generated/movement_types.h"
#include "generated/species.h"

#include "constants/field/field_effect_renderer.h"
#include "field/field_system.h"
#include "overlay005/field_effect_manager.h"
#include "overlay005/land_data.h"
#include "overlay005/ov5_021F2D20.h"
#include "overlay005/ov5_021F3284.h"
#include "overlay005/ov5_021F348C.h"
#include "overlay006/wild_encounters.h"

#include "field_overworld_state.h"
#include "field_system.h"
#include "heap.h"
#include "inlines.h"
#include "map_header.h"
#include "map_header_data.h"
#include "map_object.h"
#include "map_object_move.h"
#include "map_tile_behavior.h"
#include "math_util.h"
#include "overworld_pokemon.h"
#include "party.h"
#include "player_avatar.h"
#include "pokeradar.h"
#include "special_encounter.h"
#include "system_flags.h"
#include "terrain_collision_manager.h"
#include "unk_02054884.h"
#include "unk_020655F4.h"

#ifdef SDK_PORT
#include "generated/abilities.h"
#include "generated/object_events_gfx.h"
#include "constants/battle/condition.h"
#include "generated/map_headers.h"
#include "overlay005/ov5_021EB1A0.h"

#include "sound_playback.h"
#include "system_data.h"
#include "unk_020559DC.h"

#include "port/debug/debug_field.h"
#include "port/gameplay/follower_world.h"
#include "port/gameplay/nuzlocke.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/wild_activity.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_foraging.h"
#include "port/gameplay/wild_herds.h"
#include "port/gameplay/wild_nest.h"
#include "port/gameplay/wild_quirks.h"
#include "port/gameplay/wild_reactions.h"
#include "port/gameplay/wild_terrain.h"
#include "port/gameplay/wild_territory.h"
#include "port/gameplay/wild_tracks.h"
#include "port/gameplay/wild_visitors.h"
#include "port/gameplay/wild_weather.h"
#include "port/gameplay/world_seed.h"
#include "port/visuals/field_lights.h"
#include "port/visuals/field_shore.h"
#include "port/visuals/field_visual_effects.h"
#include "port/visuals/frame_rate.h"
#endif
#include "port/visuals/widescreen.h"

// Half extents of the visible field in tiles from the player, with slack for
// the perspective camera. Sprites leave only beyond the view plus a margin.
#define VIEW_HALF_HEIGHT 7
#define CULL_MARGIN      2
// Encounter tables of connected zones, so their visible grass is populated
// before the player enters. The player's own zone uses the map header data.
#define ZONE_TABLE_CACHE_SIZE 4

// Living world: distances in tiles, times in 30 Hz ticks.
#define MAX_CHASERS        2
#define CHASE_GIVE_UP      9
#define CHASE_TICKS        (10 * 30)
#define CHASE_LEVEL_MARGIN 10 // a lead this much stronger is left alone
#define FLEE_STEPS         9
#define WAKE_DISTANCE      4
#define AWAKE_TICKS        (20 * 30)
#define IGNORE_TICKS       (4 * 30)
#define BATTLE_GRACE_TICKS (2 * 30)
#define HERD_CULL_MARGIN   4
#define HERD_STRAY         12 // a member this far from its leader is on its own
#define HERD_SCATTER_STEPS 5 // calm ones only make room
#define HERD_TICKS         10
#define RETURN_PATIENCE    8
#define GUARD_WARNING      36
#define CHALLENGE_COOLDOWN (15 * 30)
#define SHORE_RADIUS       6
#define DRINK_TICKS        (6 * 30)
#define SPOOKED_HERDS      32
#define ACROSS_SHORE_ODDS  35 // percent of spawns tried on the side the player isn't on

enum WildState {
    WILD_STATE_IDLE,
    WILD_STATE_ASLEEP,
    WILD_STATE_ALERTED, // stops and faces the player before it flees or chases
    WILD_STATE_FLEEING,
    WILD_STATE_CHASING,
    WILD_STATE_RETURNING, // back to its own patch after a chase
    WILD_STATE_TRAVELLING, // to its target: a new patch, or the water's edge
    WILD_STATE_DRINKING,
    WILD_STATE_SEEKING_SHELTER,
    WILD_STATE_SHELTERED,
    WILD_STATE_FORAGING,
    WILD_STATE_PLAYING,
    WILD_STATE_EXCURSION,
};

// Keep the location of the sound even if its source moves or despawns.
typedef struct WildEvent {
    enum WildEventKind kind;
    int x, y, z;
    int map;
    OverworldPokemonHandle source;
    u32 herd;
    u16 species;
    u8 form;
    BOOL elevated;
    BOOL relay;
} WildEvent;

enum Witness {
    FIRST_WITNESS,
    SECOND_WITNESS,
    INDIRECT_WITNESS,
};

typedef struct WildSprite {
    OverworldPokemonHandle handle;
    OverworldEncounterPokemon encounter;
    int anchorX, anchorZ;
    int wanderTicks;
    int age;
    // The zone whose encounter table generated this sprite. It keeps wandering
    // within that zone after the player crosses into a connected one.
    u16 ownerMap;
    u8 habitat;
    BOOL stepping;
    u16 stepX, stepZ;
    // A Nuzlocke area's first encounter: an invisible actor that stays put
    // and keeps shaking its tile. Its Pokemon is only rolled on contact.
    BOOL placeholder;
    int markerTicks;
    enum WildState state;
    int stateTicks;
    int steps; // taken in this flight
    int awakeTicks; // stays up this long after being woken
    int ignoreTicks; // doesn't notice the player this long
    u8 temper;
    u8 sleepRoll;
    struct FollowerEmote *bubble;
    int bubbleFrame, bubbleTicks;
    u32 herd; // WildHerd_Key, 0 for a loner
    u8 rank; // the herd's lowest leads
    OverworldPokemonHandle parent;
    OverworldPokemonHandle following;
    u16 tendTicks, protectTicks;
    WildNest nest;
    u16 nestTicks;
    int targetX, targetZ;
    int waterDir; // -1, or where the water is from the target
    int tripTicks; // until it moves on
    BOOL thirsty; // prefers the water to fresh grass
    int sipTicks;
    u32 track; // WildTrail key, 0 for one that nobody's footprints lead to
    u16 species;
    u16 habitTicks;
    u16 phase;
    u8 leg, firstTreeFacing;
    BOOL statue;
    BOOL ranInRain;
    u8 playKind;
    WildActivity solo;
    u16 heardX, heardZ, heardSpecies;
    u8 heardForm;
    u16 cry;
    u16 attentionTicks;
    u8 heard, witness;
    u16 weather;
    u16 weatherTicks;
    u8 reaction;
    WildPath path;
    WildTerritory territory;
    u16 challengeTicks;
    u8 patrolRadius;
    BOOL special; // shinies, roamers and trail encounters keep their usual behaviour
} WildSprite;

typedef struct ZoneTable {
    int mapID;
    WildEncounters encounters;
} ZoneTable;

typedef struct OverworldEncounterManager {
    WildSprite sprites[OVERWORLD_ENCOUNTER_CAPACITY];
    int mapID;
    int spawnTicks;
    u32 context;
    ZoneTable tables[ZONE_TABLE_CACHE_SIZE];
    int nextTable;
    u32 nuzlockeVersion;
    int playerX, playerZ;
    int movingTicks, runningTicks; // counts down after the player's last step
    int graceTicks; // no contact or chase, after a battle
    int herdTicks;
    u32 spookedHerds[SPOOKED_HERDS]; // gone until the next time block
    int nextSpooked;
    u32 activitySeed;
    int meetingTicks, callWait;
    WildActivity meeting;
    int raceDir; // Direction plus one while a bank race is active
    OverworldPokemonHandle pair[2]; // handles survive menus, never slot reuse
    OverworldPokemonHandle threat; // A hunter or rival. Zero when protecting against the player.
    WildForage forage;
    int forageSlot, forageTicks;
    WildPlay play;
    int playSlot, playTicks;
    WildEvent pending;
    int quietTicks;
    BOOL alarmed;
} OverworldEncounterManager;

static int FrameTicks(int ticks)
{
#ifdef SDK_PORT
    return FrameRate_Scale(ticks);
#else
    return ticks;
#endif
}

static int Abs(int value)
{
    return value < 0 ? -value : value;
}

static int ViewHalfWidth(void)
{
    // The port widens the field (up to 448 dots) only in the top-only layout.
    if (Widescreen_IsSingleScreen()) {
        return 448 / 32 + 1;
    }
    return 256 / 32 + 1;
}

// Whether visible encounters may exist here.
static BOOL Allowed(FieldSystem *field)
{
#ifdef SDK_PORT
    if (!PortOptions_OverworldEncountersEnabled()) {
        return FALSE;
    }
#endif
    if (field->overworldPokemon == NULL || field->playerAvatar == NULL || field->mapObjMan == NULL
        || !MapObjectMan_IsDrawInitialized(field->mapObjMan)
        || field->mapLoadType != MAP_LOAD_TYPE_OVERWORLD
        || PlayerAvatar_MapDistortionState(field->playerAvatar) != AVATAR_DISTORTION_STATE_NONE
        || SystemFlag_CheckInPalPark(SaveData_GetVarsFlags(field->saveData))) {
        return FALSE;
    }
    return TRUE;
}

// Whether they also move, spawn and start battles, which pauses while the player fishes or
// uses a field move. Each spawn additionally needs its tile's zone to have wild encounters
// (see ZoneEncounters).
static BOOL Active(FieldSystem *field)
{
    if (!Allowed(field)) {
        return FALSE;
    }
    int state = PlayerAvatar_GetPlayerState(field->playerAvatar);
    return state == PLAYER_AVATAR_WALKING || state == PLAYER_AVATAR_CYCLING || state == PLAYER_AVATAR_SURFING;
}

BOOL OverworldEncounters_ReplaceRandom(FieldSystem *field)
{
#ifdef SDK_PORT
    return Active(field) && MapHeader_HasWildEncounters(field->location->mapHeaderID);
#else
    return FALSE;
#endif
}

static BOOL Paused(FieldSystem *field)
{
    return field->processManager->pause || FieldSystem_IsRunningTask(field)
        || field->followingPokemonSuppression[FOLLOWING_POKEMON_SUPPRESS_SCRIPT]
        || field->followingPokemonSuppression[FOLLOWING_POKEMON_SUPPRESS_FIELD_MOVE];
}

static void HideBubble(WildSprite *sprite)
{
#ifdef SDK_PORT
    FollowingPokemon_FreeEmote(sprite->bubble);
#endif
    sprite->bubble = NULL;
}

static void RemoveSprite(FieldSystem *field, WildSprite *sprite)
{
    HideBubble(sprite);
    OverworldPokemon_Despawn(field, sprite->handle);
    memset(sprite, 0, sizeof(*sprite));
}

void OverworldEncounters_Clear(FieldSystem *field)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager != NULL) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            RemoveSprite(field, &manager->sprites[i]);
        }
        manager->spawnTicks = FrameTicks(15);
        manager->meeting = (WildActivity) { 0 };
        manager->pair[0] = manager->pair[1] = 0;
        manager->threat = 0;
        manager->raceDir = 0;
        manager->meetingTicks = FrameTicks(90);
        manager->forageTicks = FrameTicks(75);
        manager->playTicks = FrameTicks(54);
        manager->pending.kind = WILD_EVENT_NONE;
        manager->quietTicks = 0;
    }
}

// Battles, the Bag and other full-screen applications close the field. The wild Pokemon stay
// as they are, like the map's NPCs; a warp deletes them with their map-object manager.
void OverworldEncounters_OnFieldExit(FieldSystem *field)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager != NULL) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            // Bubbles live on the field's heap, which goes away now.
            HideBubble(&manager->sprites[i]);
        }
    }
}

void OverworldEncounters_Free(FieldSystem *field)
{
    // The map-object manager owns object destruction. Its objects may already
    // be gone here; the service owns only these runtime encounter records.
    if (field->overworldEncounters != NULL) {
        Heap_Free(field->overworldEncounters);
        field->overworldEncounters = NULL;
    }
}

// Battle types baked into stored encounters. Surfing is not part of it: each
// sprite keeps its own land/water habitat when the player gets on or off water.
static u32 Context(FieldSystem *field)
{
    return (SystemFlag_CheckHasPartner(SaveData_GetVarsFlags(field->saveData)) ? 1 : 0)
        | (SystemFlag_CheckSafariGameActive(SaveData_GetVarsFlags(field->saveData)) ? 2 : 0);
}

// Never sample an unloaded neighboring zone using another zone's encounter
// table, and keep sprites within the zone that generated them.
static BOOL LoadedTile(FieldSystem *field, int x, int z, u16 mapID)
{
    int localX = x - LandDataManager_GetOffsetTileX(field->landDataMan);
    int localZ = z - LandDataManager_GetOffsetTileZ(field->landDataMan);
    if (x < 0 || z < 0 || x > 0x7FFF || z > 0x7FFF || localX < 0 || localZ < 0
        || localX >= MapMatrix_GetWidth(field->mapMatrix) * MAP_TILES_COUNT_X
        || localZ >= MapMatrix_GetHeight(field->mapMatrix) * MAP_TILES_COUNT_Z
        || !LandDataManager_CanEnterTile(field->landDataMan, x, z)
        || !LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, x, z, NULL)) {
        return FALSE;
    }
    if (MapHeader_IsOnMainMatrix(mapID)) {
        if (MapMatrix_GetMapHeaderIDAtCoords(field->mapMatrix, localX / MAP_TILES_COUNT_X, localZ / MAP_TILES_COUNT_Z) != mapID) {
            return FALSE;
        }
    }
    return TRUE;
}

// The zone a tile belongs to. Off the main matrix zones are not connected, so
// every tile counts as the player's zone.
static u16 TileZone(FieldSystem *field, int x, int z)
{
    int localX = x - LandDataManager_GetOffsetTileX(field->landDataMan);
    int localZ = z - LandDataManager_GetOffsetTileZ(field->landDataMan);
    if (!MapHeader_IsOnMainMatrix(field->location->mapHeaderID) || localX < 0 || localZ < 0
        || localX >= MapMatrix_GetWidth(field->mapMatrix) * MAP_TILES_COUNT_X
        || localZ >= MapMatrix_GetHeight(field->mapMatrix) * MAP_TILES_COUNT_Z) {
        return field->location->mapHeaderID;
    }
    return MapMatrix_GetMapHeaderIDAtCoords(field->mapMatrix, localX / MAP_TILES_COUNT_X, localZ / MAP_TILES_COUNT_Z);
}

// The encounter table of a zone, or NULL when it has no wild encounters (such
// as a town). Neighbor tables are read once and kept in a small cache.
static WildEncounters *ZoneEncounters(FieldSystem *field, OverworldEncounterManager *manager, u16 mapID)
{
    if (mapID == MAP_HEADER_EVERYWHERE || mapID >= MAP_HEADER_COUNT || !MapHeader_HasWildEncounters(mapID)) {
        return NULL;
    }
    if (mapID == field->location->mapHeaderID) {
        return (WildEncounters *)MapHeaderData_GetWildEncounters(field);
    }
    for (int i = 0; i < ZONE_TABLE_CACHE_SIZE; i++) {
        if (manager->tables[i].mapID == mapID) {
            return &manager->tables[i].encounters;
        }
    }
    ZoneTable *table = &manager->tables[manager->nextTable];
    manager->nextTable = (manager->nextTable + 1) % ZONE_TABLE_CACHE_SIZE;
    MapHeaderData_LoadWildEncounters(&table->encounters, mapID);
    table->mapID = mapID;
    return &table->encounters;
}

static BOOL HabitatTile(FieldSystem *field, int x, int z, BOOL water, u16 mapID)
{
    if (!LoadedTile(field, x, z, mapID)) {
        return FALSE;
    }
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    return TileBehavior_HasEncounters(tile) && TileBehavior_IsSurfable(tile) == water
        && !TileBehavior_IsWaterfall(tile) && !TileBehavior_IsBridge(tile) && !TileBehavior_IsBridgeStart(tile);
}

static BOOL Repelled(FieldSystem *field, const WildSprite *sprite)
{
    if (sprite->placeholder || SpecialEncounter_RepelStepsEmpty(SaveData_GetSpecialEncounters(field->saveData))) {
        return FALSE;
    }
    Pokemon *lead = Party_FindFirstEligibleBattler(SaveData_GetParty(field->saveData));
    return Pokemon_GetValue((Pokemon *)&sprite->encounter.mons[0], MON_DATA_LEVEL, NULL)
        < Pokemon_GetValue(lead, MON_DATA_LEVEL, NULL);
}

// Animation commands don't move the map object until the next update. Two
// neighbours deciding on the same tick must already see each other's steps.
static BOOL Reserved(FieldSystem *field, const MapObject *self, int x, int z, int y)
{
#ifdef SDK_PORT
    if (PortOptions_LivingWorld()) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            WildSprite *sprite = &field->overworldEncounters->sprites[i];
            if ((sprite->stepping && sprite->stepX == x && sprite->stepZ == z)
                || (sprite->nest.material && sprite->nest.x == x && sprite->nest.z == z)
                || ((sprite->state == WILD_STATE_SEEKING_SHELTER || sprite->state == WILD_STATE_FORAGING
                        || sprite->state == WILD_STATE_PLAYING || sprite->state == WILD_STATE_EXCURSION)
                    && sprite->path.x == x && sprite->path.z == z)) {
                MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
                if (object != NULL && object != self && Abs(MapObject_GetY(object) - y) < 2) {
                    return TRUE;
                }
            }
        }
    }
#endif
    return FALSE;
}

// self doesn't count as an obstacle; it may be NULL.
static BOOL TileFree(FieldSystem *field, const MapObject *self, int x, int z, int y)
{
    int index = 0;
    MapObject *other;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &other, &index, MAP_OBJ_STATUS_0)) {
        if (other != self && Abs(MapObject_GetY(other) - y) < 2
            && ((MapObject_GetX(other) == x && MapObject_GetZ(other) == z)
                || (MapObject_GetXPrev(other) == x && MapObject_GetZPrev(other) == z))) {
            return FALSE;
        }
    }
    return !Reserved(field, self, x, z, y);
}

// Only a chaser runs into the player. The others walk around, so that a battle is the player's choice.
static BOOL WouldBump(FieldSystem *field, const WildSprite *sprite, MapObject *object, int x, int z)
{
#ifdef SDK_PORT
    if (Reserved(field, object, x, z, MapObject_GetY(object))) {
        return TRUE;
    }
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    return PortOptions_LivingWorld() && sprite->state != WILD_STATE_CHASING
        && ((MapObject_GetX(player) == x && MapObject_GetZ(player) == z)
            || (MapObject_GetXPrev(player) == x && MapObject_GetZPrev(player) == z));
#else
    return FALSE;
#endif
}

static void TakeStep(WildSprite *sprite, MapObject *object, int dir, enum MovementAction north)
{
    sprite->stepX = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
    sprite->stepZ = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    LocalMapObj_SetAnimationCode(object, north + dir);
    sprite->stepping = TRUE;
}

static void Wander(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->stepping) {
        if (!sub_020656AC(object)) {
            return;
        }
        sprite->stepping = FALSE;
    }
    if (MapObject_IsMovementPaused(object) || --sprite->wanderTicks > 0) {
        return;
    }
    sprite->wanderTicks = FrameTicks(30 + LCRNG_RandMod(60));
    int dir = LCRNG_RandMod(4);
    int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
    int z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    BOOL water = TileBehavior_IsSurfable(sprite->habitat);
    if (Abs(x - sprite->anchorX) > 2 || Abs(z - sprite->anchorZ) > 2
        || !HabitatTile(field, x, z, water, sprite->ownerMap)
        || TerrainCollisionManager_GetTileBehavior(field, x, z) != sprite->habitat || WouldBump(field, sprite, object, x, z)
        || sub_02063E94(object, x, MapObject_GetY(object), z, dir) != MAP_OBJ_COLLISION_NONE) {
        MapObject_TryFace(object, dir);
        return;
    }
    TakeStep(sprite, object, dir, MOVEMENT_ACTION_WALK_SLOW_NORTH);
}

#ifdef SDK_PORT
// The placeholder's tile shakes for as long as it lives: a Radar-style grass
// shake, a shallow-water ring on water, a dust puff elsewhere (cave floors, sand).
static void UpdateMarker(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (--sprite->markerTicks > 0) {
        return;
    }
    FieldEffectManager *effects = field->fieldEffMan;
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    if (TileBehavior_IsSurfable(tile)) {
        if (FieldEffectManager_HasRenderer(effects, FIELD_EFFECT_RENDERER_15)) {
            ov5_021F331C(object, 0);
        }
        sprite->markerTicks = FrameTicks(36 + LCRNG_RandMod(24));
    } else if (TileBehavior_IsTallGrass(tile) || TileBehavior_IsVeryTallGrass(tile)) {
        if (FieldEffectManager_HasRenderer(effects, FIELD_EFFECT_RENDERER_13)) {
            RadarPatch_ShakeOnce(field, x, z);
        }
        sprite->markerTicks = FrameTicks(40 + LCRNG_RandMod(20));
    } else {
        if (FieldEffectManager_HasRenderer(effects, FIELD_EFFECT_RENDERER_17)) {
            ov5_021F3638(object);
        }
        sprite->markerTicks = FrameTicks(40 + LCRNG_RandMod(30));
    }
}
#endif

static BOOL Offscreen(FieldSystem *field, MapObject *object, int margin)
{
    int dx = Abs(MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar));
    int dz = Abs(MapObject_GetZ(object) - PlayerAvatar_GetZPos(field->playerAvatar));
    return dx > ViewHalfWidth() + margin || dz > VIEW_HALF_HEIGHT + margin;
}

#ifdef SDK_PORT
static void Rustle(FieldSystem *field, MapObject *object)
{
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    if ((TileBehavior_IsTallGrass(tile) || TileBehavior_IsVeryTallGrass(tile)) && !Offscreen(field, object, 0)
        && FieldEffectManager_HasRenderer(field->fieldEffMan, FIELD_EFFECT_RENDERER_13)) {
        RadarPatch_ShakeOnce(field, x, z);
    }
}

static void ShowBubble(FieldSystem *field, WildSprite *sprite, MapObject *object, enum FollowerEmoteType type, int ticks)
{
    HideBubble(sprite);
    int shown = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *other = &field->overworldEncounters->sprites[i];
        if (other->bubble == NULL) {
            continue;
        }
        shown++;
        // One snore for a huddle, whose bubbles would cover each other.
        MapObject *neighbor = OverworldPokemon_GetObject(field, other->handle);
        if (type == FOLLOWER_EMOTE_ASLEEP && neighbor != NULL
            && Abs(MapObject_GetX(neighbor) - MapObject_GetX(object)) <= 1 && Abs(MapObject_GetZ(neighbor) - MapObject_GetZ(object)) <= 2) {
            return;
        }
    }
    if (shown >= OVERWORLD_ENCOUNTER_MAX_EMOTES || Offscreen(field, object, 0)) {
        return;
    }
    sprite->bubble = FollowingPokemon_CreateEmote(object, type);
    sprite->bubbleFrame = 0;
    sprite->bubbleTicks = FrameTicks(ticks);
}

// Runs in menus and scripts too, so that a bubble never outlives its Pokemon.
static void UpdateBubbles(FieldSystem *field, OverworldEncounterManager *manager)
{
    BOOL paused = !Active(field) || Paused(field);
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (sprite->bubble == NULL) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (object == NULL || (!paused && --sprite->bubbleTicks <= 0)) {
            HideBubble(sprite);
            continue;
        }
        if (!paused) {
            sprite->bubbleFrame++;
        }
        FollowingPokemon_UpdateEmote(sprite->bubble, object, sprite->bubbleFrame / FrameRate_Multiplier());
    }
}

// Slips away into its grass or water. The actor shrinks and despawns by itself.
static void LeaveSprite(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    HideBubble(sprite);
    Rustle(field, object);
    OverworldPokemon_Dismiss(field, sprite->handle);
    memset(sprite, 0, sizeof(*sprite));
}

// The boat moves while the field task keeps swimmers from moving out of its way.
void OverworldEncounters_OnBoatDeparture(FieldSystem *field)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager == NULL) {
        return;
    }
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (sprite->handle != 0 && TileBehavior_IsSurfable(sprite->habitat)) {
            MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
            if (object != NULL) {
                LeaveSprite(field, sprite, object);
            }
        }
    }
}

static void SetState(FieldSystem *field, WildSprite *sprite, enum WildState state, int ticks)
{
    if (state != WILD_STATE_IDLE) {
        WildNest_Recall(&sprite->nest);
    }
    sprite->solo = (WildActivity) { 0 };
    if ((sprite->state == WILD_STATE_ASLEEP) != (state == WILD_STATE_ASLEEP)) {
        OverworldPokemon_SetAsleep(field, sprite->handle, state == WILD_STATE_ASLEEP);
        HideBubble(sprite);
    }
    sprite->state = state;
    sprite->stateTicks = FrameTicks(ticks);
    sprite->steps = 0;
}

static void FallAsleep(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->state == WILD_STATE_SEEKING_SHELTER || sprite->state == WILD_STATE_SHELTERED) {
        // The storm may be over when it wakes, too far from home to wander.
        sprite->anchorX = MapObject_GetX(object);
        sprite->anchorZ = MapObject_GetZ(object);
    }
    if (MapObject_GetFacingDir(object) == DIR_NORTH) {
        MapObject_TryFace(object, DIR_SOUTH);
    }
    SetState(field, sprite, WILD_STATE_ASLEEP, LCRNG_RandMod(60));
}

static void WakeUp(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->state != WILD_STATE_ASLEEP) {
        return;
    }
    SetState(field, sprite, WILD_STATE_IDLE, 0);
    sprite->awakeTicks = FrameTicks(AWAKE_TICKS);
    sprite->wanderTicks = FrameTicks(45);
    ShowBubble(field, sprite, object, FOLLOWER_EMOTE_PUZZLED, 30);
    // The herd stirs with it.
    for (int i = 0; sprite->herd != 0 && i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *mate = &field->overworldEncounters->sprites[i];
        if (mate->herd == sprite->herd && mate->state == WILD_STATE_ASLEEP) {
            SetState(field, mate, WILD_STATE_IDLE, 0);
            mate->awakeTicks = FrameTicks(AWAKE_TICKS);
            mate->wanderTicks = FrameTicks(45 + LCRNG_RandMod(30));
        }
    }
}

static BOOL IsBedtime(FieldSystem *field, const WildSprite *sprite)
{
    return WildBehavior_IsBedtime(sprite->species, FieldSystem_GetTimeOfDay(field), MapHeader_IsCave(sprite->ownerMap), sprite->sleepRoll);
}

static BOOL RockAt(FieldSystem *field, MapObject *object, u16 map, int x, int z)
{
    if (!LoadedTile(field, x, z, map)) {
        return FALSE;
    }
    if (TerrainCollisionManager_CheckCollision(field, x, z)) {
        return WildTerrain_Cover(field, x, z) == WILD_COVER_CLIFF
            || TerrainCollisionManager_GetTileBehavior(field, x, z) == TILE_BEHAVIOR_CAVE_FLOOR;
    }
    MapObject *rock;
    int index = 0;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &rock, &index, MAP_OBJ_STATUS_0)) {
        if (MapObject_GetX(rock) != x || MapObject_GetZ(rock) != z || Abs(MapObject_GetY(rock) - MapObject_GetY(object)) >= 2) {
            continue;
        }
        int gfx = MapObject_GetGraphicsID(rock);
        if (gfx == OBJ_EVENT_GFX_STRENGTH_BOULDER || gfx == OBJ_EVENT_GFX_ROCK_SMASH || gfx == OBJ_EVENT_GFX_MOSS_ROCK || gfx == OBJ_EVENT_GFX_ICE_ROCK) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL RockyGround(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->habitat == TILE_BEHAVIOR_CAVE_FLOOR || sprite->habitat == TILE_BEHAVIOR_MOUNTAIN_FLOOR) {
        return TRUE;
    }
    for (int dz = -2; dz <= 2; dz++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (Abs(dx) + Abs(dz) <= 2 && RockAt(field, object, sprite->ownerMap, MapObject_GetX(object) + dx, MapObject_GetZ(object) + dz)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static BOOL KeepingStill(const WildSprite *sprite)
{
    return sprite->statue && sprite->state == WILD_STATE_IDLE && !sprite->awakeTicks && !sprite->stepping
        && PortOptions_WildQuirks() && PortOptions_WildHabits();
}

static void BeginLife(FieldSystem *field, WildSprite *sprite)
{
    Pokemon *mon = &sprite->encounter.mons[0];
    MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
    int ability = Pokemon_GetValue(mon, MON_DATA_ABILITY, NULL);
    BOOL roamer = (sprite->encounter.battleType & BATTLE_TYPE_ROAMER) != 0;
    u32 personality = Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL);
    sprite->species = Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL);
    sprite->playKind = WildPlay_Choose(sprite->species, Pokemon_GetValue(mon, MON_DATA_TYPE_1, NULL), Pokemon_GetValue(mon, MON_DATA_TYPE_2, NULL));
    sprite->habitTicks = FrameTicks(15 + personality % 135);
    sprite->nestTicks = FrameTicks(150);
    BOOL shiny = Pokemon_IsShiny(mon);
    sprite->special = roamer || shiny || sprite->track != 0;
    sprite->phase = personality % 360;
    sprite->statue = !sprite->special && !TileBehavior_IsSurfable(sprite->habitat)
        && (sprite->species == SPECIES_SUDOWOODO || (sprite->species == SPECIES_GEODUDE && object && RockyGround(field, sprite, object)));
    if (!sprite->special && sprite->rank == 0) {
        sprite->patrolRadius = WildTerritory_Radius(sprite->species);
    }
    sprite->temper = WildBehavior_Get(sprite->species).temper;
    if (roamer || shiny || (sprite->track != 0 && sprite->temper == WILD_TEMPER_TIMID)) {
        // Never lose a rare find to its own nerves.
        sprite->temper = WILD_TEMPER_CALM;
    }
    sprite->sleepRoll = roamer || ability == ABILITY_INSOMNIA || ability == ABILITY_VITAL_SPIRIT
        ? 100
        : sprite->herd != 0 ? WildHerd_SleepRoll(sprite->herd)
                            : personality % 100;
    sprite->tripTicks = FrameTicks(5 * 30 + LCRNG_RandMod(15 * 30));
    if (!PortOptions_LivingWorld() || object == NULL) {
        return;
    }
    if (IsBedtime(field, sprite)) {
        FallAsleep(field, sprite, object);
    }
    if (!Offscreen(field, object, 0)) {
        Rustle(field, object);
        OverworldPokemon_Appear(field, sprite->handle);
    }
}

static void TrackPlayer(FieldSystem *field, OverworldEncounterManager *manager)
{
    // Longer than a walking step, so a steady walk counts as moving throughout.
    static const int linger = 10;
    int x = PlayerAvatar_GetXPos(field->playerAvatar), z = PlayerAvatar_GetZPos(field->playerAvatar);
    if (manager->movingTicks > 0) {
        manager->movingTicks--;
    }
    if (manager->runningTicks > 0) {
        manager->runningTicks--;
    }
    if (x != manager->playerX || z != manager->playerZ) {
        u32 action = PlayerAvatar_GetMovementAction(field->playerAvatar);
        manager->movingTicks = FrameTicks(linger);
        manager->runningTicks = (action >= MOVEMENT_ACTION_RUN_NORTH && action <= MOVEMENT_ACTION_RUN_EAST)
                || PlayerAvatar_GetPlayerState(field->playerAvatar) == PLAYER_AVATAR_CYCLING
            ? FrameTicks(linger)
            : 0;
        manager->playerX = x;
        manager->playerZ = z;
    }
}

static int PlayerDistance(FieldSystem *field, MapObject *object)
{
    return Abs(MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar))
        + Abs(MapObject_GetZ(object) - PlayerAvatar_GetZPos(field->playerAvatar));
}

static int PlayerDirection(FieldSystem *field, MapObject *object)
{
    return GetDirectionBetweenPoints(MapObject_GetX(object), MapObject_GetZ(object),
        PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar));
}

static BOOL SameLevel(FieldSystem *field, MapObject *object)
{
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    return Abs(MapObject_GetY(player) - MapObject_GetY(object)) < 2
        && MapObject_IsStatusOnElevatedBridge(player) == MapObject_IsStatusOnElevatedBridge(object);
}

static BOOL CanChase(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    if (sprite->territory.turn && (!WildTerritory_Contains(&sprite->territory, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar))
        || !WildTerritory_Contains(&sprite->territory, MapObject_GetX(object), MapObject_GetZ(object)))) {
        return FALSE;
    }
    if (!PortOptions_WildChase() || manager->graceTicks > 0 || WildBehavior_IsPeacefulMap(sprite->ownerMap)
        || sprite->ownerMap != field->location->mapHeaderID || !SameLevel(field, object)
        || TileBehavior_IsSurfable(sprite->habitat) != (PlayerAvatar_GetPlayerState(field->playerAvatar) == PLAYER_AVATAR_SURFING)
        || SystemFlag_CheckSafariGameActive(SaveData_GetVarsFlags(field->saveData))
        || !SpecialEncounter_RepelStepsEmpty(SaveData_GetSpecialEncounters(field->saveData))) {
        return FALSE;
    }
    Pokemon *lead = Party_FindFirstEligibleBattler(SaveData_GetParty(field->saveData));
    return (int)Pokemon_GetValue(lead, MON_DATA_LEVEL, NULL)
        < (int)Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_LEVEL, NULL) + CHASE_LEVEL_MARGIN;
}

static BOOL TooManyChasers(OverworldEncounterManager *manager)
{
    int count = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        count += sprite->state == WILD_STATE_CHASING || (sprite->state == WILD_STATE_ALERTED && sprite->temper == WILD_TEMPER_AGGRESSIVE);
    }
    return count >= MAX_CHASERS;
}

// Outside its patch a wild Pokemon crosses any open ground of its zone, but stays on land or in
// the water, off ledges, bridges and ice, and away from doors.
static BOOL CanCross(FieldSystem *field, const WildSprite *sprite, MapObject *object, int dir)
{
    int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
    int z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    if (!LoadedTile(field, x, z, sprite->ownerMap) || WouldBump(field, sprite, object, x, z)) {
        return FALSE;
    }
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    return TileBehavior_IsSurfable(tile) == TileBehavior_IsSurfable(sprite->habitat)
        && !TileBehavior_IsWaterfall(tile) && !TileBehavior_IsBridge(tile) && !TileBehavior_IsBridgeStart(tile)
        && !TileBehavior_IsIce(tile) && !TileBehavior_IsDoor(tile) && !TileBehavior_IsWarpPanel(tile)
        && !TileBehavior_IsWarpNorth(tile) && !TileBehavior_IsWarpSouth(tile)
        && !TileBehavior_IsWarpEast(tile) && !TileBehavior_IsWarpWest(tile)
        && !TileBehavior_IsWarpEntranceNorth(tile) && !TileBehavior_IsWarpEntranceSouth(tile)
        && !TileBehavior_IsWarpEntranceEast(tile) && !TileBehavior_IsWarpEntranceWest(tile)
        && !TileBehavior_IsWarpStairsEast(tile) && !TileBehavior_IsWarpStairsWest(tile)
        && !TileBehavior_IsJumpNorth(tile) && !TileBehavior_IsJumpSouth(tile)
        && !TileBehavior_IsJumpEast(tile) && !TileBehavior_IsJumpWest(tile)
        && sub_02063E94(object, x, MapObject_GetY(object), z, dir) == MAP_OBJ_COLLISION_NONE;
}

static BOOL StepToward(FieldSystem *field, WildSprite *sprite, MapObject *object, int x, int z, enum MovementAction pace)
{
    int dx = x - MapObject_GetX(object), dz = z - MapObject_GetZ(object);
    int dirs[2] = { dx < 0 ? DIR_WEST : DIR_EAST, dz < 0 ? DIR_NORTH : DIR_SOUTH };
    int first = Abs(dz) > Abs(dx);
    for (int i = 0; i < 2; i++) {
        int axis = first ^ i;
        if ((axis == 0 ? dx : dz) != 0 && CanCross(field, sprite, object, dirs[axis])) {
            TakeStep(sprite, object, dirs[axis], pace);
            return TRUE;
        }
    }
    return FALSE;
}

// Sideways of its target, past whoever stands in the way.
static void StepAround(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    BOOL alongX = Abs(sprite->targetX - MapObject_GetX(object)) >= Abs(sprite->targetZ - MapObject_GetZ(object));
    int dir = (alongX ? DIR_NORTH : DIR_WEST) + LCRNG_RandMod(2);
    if (CanCross(field, sprite, object, dir)) {
        TakeStep(sprite, object, dir, MOVEMENT_ACTION_WALK_SLOW_NORTH);
    }
}

static BOOL StepAway(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    int px = PlayerAvatar_GetXPos(field->playerAvatar), pz = PlayerAvatar_GetZPos(field->playerAvatar);
    int best = -1, bestScore = PlayerDistance(field, object) * 4;
    for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
        int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
        int z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
        // Farther is better, then straight on over a turn.
        int score = (Abs(x - px) + Abs(z - pz)) * 4 + 2 * (dir == MapObject_GetFacingDir(object)) + LCRNG_RandMod(2);
        if (score > bestScore && CanCross(field, sprite, object, dir)) {
            best = dir;
            bestScore = score;
        }
    }
    if (best < 0) {
        return FALSE;
    }
    TakeStep(sprite, object, best, MOVEMENT_ACTION_WALK_FAST_NORTH);
    return TRUE;
}

static BOOL NoticesPlayer(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object, int distance)
{
    // Let the parent give its warning before the young scatter.
    if (manager->meeting.kind == WILD_ACTIVITY_PROTECT && !manager->threat
        && (sprite->handle == manager->pair[0] || sprite->parent == manager->pair[0])) {
        return FALSE;
    }
    int range = WildBehavior_NoticeRange(sprite->temper, manager->movingTicks > 0, manager->runningTicks > 0,
        MapObject_GetFacingDir(object) == PlayerDirection(field, object));
    if (distance > range || sprite->ignoreTicks > 0 || !SameLevel(field, object)) {
        return FALSE;
    }
    return sprite->temper == WILD_TEMPER_TIMID || (!TooManyChasers(manager) && CanChase(field, manager, sprite, object));
}

static WildSprite *HerdLeader(OverworldEncounterManager *manager, u32 herd)
{
    if (herd == 0) {
        return NULL; // Loners have no leader in common.
    }
    WildSprite *leader = NULL;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (sprite->handle != 0 && sprite->herd == herd && (leader == NULL || sprite->rank < leader->rank)) {
            leader = sprite;
        }
    }
    return leader;
}

static void SpookHerd(OverworldEncounterManager *manager, u32 herd)
{
    if (herd != 0) {
        manager->spookedHerds[manager->nextSpooked] = herd;
        manager->nextSpooked = (manager->nextSpooked + 1) % SPOOKED_HERDS;
    }
}

// One of them ran or was attacked: the whole herd runs. Bold ones stand their ground and a shiny
// one stays where the player can find it.
static void ScatterHerd(FieldSystem *field, OverworldEncounterManager *manager, u32 herd, int delay)
{
    SpookHerd(manager, herd);
    for (int i = 0; herd != 0 && i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        MapObject *object = sprite->herd == herd ? OverworldPokemon_GetObject(field, sprite->handle) : NULL;
        if (object == NULL || sprite->temper == WILD_TEMPER_AGGRESSIVE || Pokemon_IsShiny(&sprite->encounter.mons[0])
            || sprite->state == WILD_STATE_ALERTED || sprite->state == WILD_STATE_FLEEING) {
            continue;
        }
        if (!sprite->stepping) {
            MapObject_TryFace(object, PlayerDirection(field, object));
        }
        SetState(field, sprite, WILD_STATE_ALERTED, delay + LCRNG_RandMod(8));
    }
}

static BOOL FreshWater(u8 tile, u16 zone)
{
    // The game's name notwithstanding, wide rivers use the sea tile too.
    return tile == TILE_BEHAVIOR_WATER_RIVER || (tile == TILE_BEHAVIOR_WATER_SEA && !FieldShore_IsCoast(zone));
}

// The nearest free tile beside water that isn't the sea.
static BOOL FindShore(FieldSystem *field, MapObject *object, u16 zone, int centerX, int centerZ, int radius, int *shoreX, int *shoreZ, int *waterDir)
{
    int best = 0x7FFF;
    for (int dz = -radius; dz <= radius; dz++) {
        for (int dx = -radius; dx <= radius; dx++) {
            int x = centerX + dx, z = centerZ + dz;
            int distance = Abs(x - MapObject_GetX(object)) + Abs(z - MapObject_GetZ(object));
            if (distance >= best || !LoadedTile(field, x, z, zone)
                || TileBehavior_IsSurfable(TerrainCollisionManager_GetTileBehavior(field, x, z))
                || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)
                || !TileFree(field, object, x, z, MapObject_GetY(object))) {
                continue;
            }
            for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
                int waterX = x + MapObject_GetDxFromDir(dir), waterZ = z + MapObject_GetDzFromDir(dir);
                if (LoadedTile(field, waterX, waterZ, zone) && FreshWater(TerrainCollisionManager_GetTileBehavior(field, waterX, waterZ), zone)
                    && !TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), waterX, waterZ, NULL)) {
                    *shoreX = x;
                    *shoreZ = z;
                    *waterDir = dir;
                    best = distance;
                    break;
                }
            }
        }
    }
    return best != 0x7FFF;
}

static void Travel(FieldSystem *field, WildSprite *sprite, int x, int z, int waterDir)
{
    sprite->targetX = x;
    sprite->targetZ = z;
    sprite->waterDir = waterDir;
    SetState(field, sprite, WILD_STATE_TRAVELLING, 15 * 30);
}

static BOOL GoDrink(FieldSystem *field, WildSprite *sprite, MapObject *object, int centerX, int centerZ, int radius)
{
    int x, z, dir;
    if (TileBehavior_IsSurfable(sprite->habitat) || !FindShore(field, object, sprite->ownerMap, centerX, centerZ, radius, &x, &z, &dir)) {
        return FALSE;
    }
    Travel(field, sprite, x, z, dir);
    return TRUE;
}

// Loners and herd leaders go for a drink now and then; leaders also look for fresh grass.
static BOOL TakeTrip(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->track != 0) {
        return FALSE; // It stays where its tracks end.
    }
    if (sprite->tripTicks > 0) {
        sprite->tripTicks--;
        return FALSE;
    }
    sprite->tripTicks = FrameTicks(20 * 30 + LCRNG_RandMod(20 * 30));
    if ((sprite->thirsty || LCRNG_RandMod(2) == 0) && GoDrink(field, sprite, object, sprite->anchorX, sprite->anchorZ, SHORE_RADIUS)) {
        return TRUE;
    }
    for (int attempt = 0; sprite->herd != 0 && !sprite->territory.turn && !sprite->nest.material && attempt < 12; attempt++) {
        int dx = (int)LCRNG_RandMod(13) - 6, dz = (int)LCRNG_RandMod(9) - 4;
        int x = MapObject_GetX(object) + dx, z = MapObject_GetZ(object) + dz;
        if (Abs(dx) + Abs(dz) >= 3 && HabitatTile(field, x, z, TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap)
            && !TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)) {
            Travel(field, sprite, x, z, -1);
            return TRUE;
        }
    }
    return FALSE;
}

static void FaceObject(MapObject *object, MapObject *target)
{
    int direction = GetDirectionBetweenPoints(MapObject_GetX(object), MapObject_GetZ(object), MapObject_GetX(target), MapObject_GetZ(target));
    MapObject_TryFace(object, direction);
}

static BOOL WaitForYoung(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *adult, MapObject *object)
{
    // Alternate waiting and moving so a blocked path can't strand the whole herd.
    if (!adult->herd || adult->rank || adult->nest.layers || !PortOptions_WildFamilies() || adult->age % FrameTicks(120) >= FrameTicks(60)) {
        return FALSE;
    }
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *young = &manager->sprites[i];
        if (young->parent != adult->handle || young->herd != adult->herd || young->state != WILD_STATE_IDLE) {
            continue;
        }
        MapObject *child = OverworldPokemon_GetObject(field, young->handle);
        if (child && Abs(MapObject_GetX(child) - MapObject_GetX(object)) + Abs(MapObject_GetZ(child) - MapObject_GetZ(object)) >= 4) {
            FaceObject(object, child);
            return TRUE;
        }
    }
    return FALSE;
}

// Keeps up with the leader and drinks where it drinks. Returns whether that takes this tick.
static BOOL FollowHerd(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    if (sprite->reaction == WILD_ACTIVITY_BRACE && MapObject_GetCurrTileBehavior(object) == sprite->habitat) {
        return FALSE; // No new trips until the storm lets up.
    }
    WildSprite *leader = HerdLeader(manager, sprite->herd);
    if (leader == NULL || leader == sprite) {
        return WaitForYoung(field, manager, sprite, object) || (sprite->reaction != WILD_ACTIVITY_BRACE && TakeTrip(field, sprite, object));
    }
    MapObject *front = OverworldPokemon_GetObject(field, leader->handle);
    BOOL young = sprite->parent == leader->handle && PortOptions_WildFamilies();
    BOOL atNest = young && leader->nest.layers && PortOptions_WildNesting();
    int x = atNest ? leader->nest.x : front ? MapObject_GetX(front) : 0;
    int z = atNest ? leader->nest.z : front ? MapObject_GetZ(front) : 0;
    int distance = front == NULL ? HERD_STRAY + 1 : Abs(x - MapObject_GetX(object)) + Abs(z - MapObject_GetZ(object));
    if (distance > HERD_STRAY) {
        sprite->herd = 0;
        sprite->parent = 0;
        sprite->anchorX = MapObject_GetX(object);
        sprite->anchorZ = MapObject_GetZ(object);
        if (!HabitatTile(field, sprite->anchorX, sprite->anchorZ, TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap)) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
        return TRUE;
    }
    if (atNest || (leader->state != WILD_STATE_FLEEING && leader->state != WILD_STATE_CHASING && leader->state != WILD_STATE_FORAGING
        && leader->state != WILD_STATE_PLAYING && leader->state != WILD_STATE_EXCURSION
        && leader->state != WILD_STATE_SEEKING_SHELTER && leader->state != WILD_STATE_SHELTERED)) {
        sprite->anchorX = x;
        sprite->anchorZ = z;
        if (sprite->tripTicks > 0) {
            sprite->tripTicks--;
        } else if (!atNest && ((leader->state == WILD_STATE_DRINKING && leader->stateTicks > FrameTicks(60))
            || (leader->state == WILD_STATE_TRAVELLING && leader->waterDir >= 0))) {
            sprite->tripTicks = FrameTicks(DRINK_TICKS);
            if (GoDrink(field, sprite, object, leader->targetX, leader->targetZ, 3)) {
                return TRUE;
            }
        }
        if (distance > 2 && (young || --sprite->wanderTicks < FrameTicks(60))) {
            enum MovementAction pace = young || distance > 4 ? MOVEMENT_ACTION_WALK_NORMAL_NORTH : MOVEMENT_ACTION_WALK_SLOW_NORTH;
            return StepToward(field, sprite, object, x, z, pace);
        }
    }
    return FALSE;
}

// Keep the activity timers and choice of partners off the encounter RNG.
static int ActivityRoll(OverworldEncounterManager *manager, int count)
{
    manager->activitySeed = ARNG_Next(manager->activitySeed);
    return (manager->activitySeed >> 16) % count;
}

static BOOL InMeeting(const OverworldEncounterManager *manager, const WildSprite *sprite)
{
    return sprite->handle != 0 && (manager->pair[0] == sprite->handle || manager->pair[1] == sprite->handle || manager->threat == sprite->handle);
}

static BOOL IsAlarm(enum WildEventKind kind)
{
    return kind == WILD_EVENT_ALARM || kind == WILD_EVENT_BATTLE;
}

// Dispatch after everyone has moved. An alarm can interrupt a quiet spell.
static void Signal(FieldSystem *field, WildSprite *source, enum WildEventKind kind, int x, int z, BOOL relay)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (!PortOptions_WildChainReactions() || manager == NULL || manager->mapID != field->location->mapHeaderID
        || (source && (source->ownerMap != manager->mapID || source->special || source->placeholder))) {
        return;
    }
    if (kind != WILD_EVENT_BATTLE) {
        if (manager->pending.kind && (!IsAlarm(kind) || IsAlarm(manager->pending.kind))) {
            return;
        }
        if (!relay && manager->quietTicks && (!IsAlarm(kind) || manager->alarmed)) {
            return;
        }
    }
    MapObject *object = source ? OverworldPokemon_GetObject(field, source->handle) : PlayerAvatar_GetMapObject(field->playerAvatar);
    if (object == NULL || (source && Offscreen(field, object, 0))) {
        return;
    }
    BOOL copied = kind == WILD_EVENT_CALL && relay && source && source->species == SPECIES_CHATOT
        && PortOptions_WildQuirks() && PortOptions_WildInteractions();
    manager->pending = (WildEvent) {
        .kind = kind,
        .x = x,
        .y = MapObject_GetY(object),
        .z = z,
        .map = manager->mapID,
        .source = source ? source->handle : 0,
        .species = copied ? source->heardSpecies : source ? source->species : SPECIES_NONE,
        .form = copied ? source->heardForm : kind == WILD_EVENT_CALL && source ? Pokemon_GetValue(&source->encounter.mons[0], MON_DATA_FORM, NULL) : 0,
        .herd = source ? source->herd : 0,
        .elevated = MapObject_IsStatusOnElevatedBridge(object),
        .relay = relay,
    };
}

void OverworldEncounters_OnThunder(FieldSystem *field)
{
    if (field->overworldEncounters && PortOptions_WildWeather() && Active(field) && !Paused(field)) {
        Signal(field, NULL, WILD_EVENT_THUNDER, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar), FALSE);
    }
}

// Abra blinks a few tiles away when startled. Keep the same encounter and stay in
// connected grass, so it can't end up beyond a ledge or on the other side of a wall.
static BOOL TryTeleport(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->species != SPECIES_ABRA || sprite->special || !PortOptions_WildHabits()) {
        return FALSE;
    }

    int px = PlayerAvatar_GetXPos(field->playerAvatar), pz = PlayerAvatar_GetZPos(field->playerAvatar);
    int best = PlayerDistance(field, object) + 1;
    int targetX = -1, targetZ = -1;
    for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
        int x = MapObject_GetX(object), z = MapObject_GetZ(object);
        for (int step = 1; step <= 4; step++) {
            x += MapObject_GetDxFromDir(dir);
            z += MapObject_GetDzFromDir(dir);
            if (!HabitatTile(field, x, z, FALSE, sprite->ownerMap)
                || TerrainCollisionManager_GetTileBehavior(field, x, z) != sprite->habitat
                || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)) {
                break;
            }
            int distance = Abs(x - px) + Abs(z - pz);
            if (distance > best && Abs(x - px) < ViewHalfWidth() && Abs(z - pz) < VIEW_HALF_HEIGHT
                && TileFree(field, object, x, z, MapObject_GetY(object))) {
                best = distance;
                targetX = x;
                targetZ = z;
            }
        }
    }
    if (targetX < 0) {
        return FALSE;
    }
    HideBubble(sprite);
    Rustle(field, object);
    VecFx32 pos = *MapObject_GetPos(object);
    VecFx32_SetPosFromMapCoords(targetX, targetZ, &pos);
    MapObject_SetPosDirFromVec(object, &pos, GetDirectionBetweenPoints(targetX, targetZ, px, pz));
    MapObject_RecalculateObjectHeight(object);
    sprite->anchorX = targetX;
    sprite->anchorZ = targetZ;
    SetState(field, sprite, WILD_STATE_IDLE, 0);
    sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
    sprite->wanderTicks = FrameTicks(45);
    Rustle(field, object);
    OverworldPokemon_Appear(field, sprite->handle);
    return TRUE;
}

// Play stays in the same patch as ordinary wandering. Don't run under the player's feet.
static BOOL CanStepInPatch(FieldSystem *field, WildSprite *sprite, MapObject *object, int dir, int playerGap)
{
    int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
    int z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    BOOL inside = sprite->territory.turn
        ? WildTerritory_Contains(&sprite->territory, x, z)
        : Abs(x - sprite->anchorX) <= 2 && Abs(z - sprite->anchorZ) <= 2;
    return inside && Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) >= playerGap
        && CanCross(field, sprite, object, dir) && TerrainCollisionManager_GetTileBehavior(field, x, z) == sprite->habitat
        && TileFree(field, object, x, z, MapObject_GetY(object));
}

static BOOL PlayStep(FieldSystem *field, WildSprite *sprite, MapObject *object, int dir, enum MovementAction pace)
{
    if (!CanStepInPatch(field, sprite, object, dir, 2)) {
        return FALSE;
    }
    TakeStep(sprite, object, dir, pace);
    return TRUE;
}

typedef struct PatrolSearch {
    FieldSystem *field;
    WildSprite *sprite;
    MapObject *object;
} PatrolSearch;

static BOOL PatrolTile(void *user, int x, int z)
{
    PatrolSearch *search = user;
    return LoadedTile(search->field, x, z, search->sprite->ownerMap)
        && TerrainCollisionManager_GetTileBehavior(search->field, x, z) == search->sprite->habitat
        && !TerrainCollisionManager_WillMapObjectCollide(search->field, MapObject_GetPos(search->object), x, z, NULL);
}

static void UpdateTerritory(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (!sprite->patrolRadius) {
        return;
    }
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    if (!PortOptions_WildTerritories()) {
        // A sleeping guard can wake up beyond the ordinary wandering range.
        if (WildTerritory_Contains(&sprite->territory, x, z)
            && (Abs(x - sprite->anchorX) > 2 || Abs(z - sprite->anchorZ) > 2)) {
            sprite->anchorX = x;
            sprite->anchorZ = z;
        }
        sprite->territory.turn = 0;
        return;
    }
    if (sprite->state != WILD_STATE_IDLE || WildTerritory_Contains(&sprite->territory, x, z)) {
        return;
    }
    sprite->territory.turn = 0;
    if (sprite->challengeTicks || sprite->ownerMap != field->location->mapHeaderID || Offscreen(field, object, 0)
        || MapObject_GetCurrTileBehavior(object) != sprite->habitat) {
        return;
    }
    PatrolSearch search = { field, sprite, object };
    u32 personality = Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_PERSONALITY, NULL);
    sprite->territory = WildTerritory_Plan(x, z, sprite->patrolRadius, personality, PatrolTile, &search);
    if (!sprite->territory.turn) {
        sprite->challengeTicks = FrameTicks(90); // The patch may be too small.
    } else {
        sprite->anchorX = x;
        sprite->anchorZ = z;
    }
}

static void Patrol(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (--sprite->wanderTicks > 0) {
        return;
    }
    int x, z;
    WildTerritory_Target(&sprite->territory, &x, &z);
    int dx = x - MapObject_GetX(object), dz = z - MapObject_GetZ(object);
    int dirs[] = { dx < 0 ? DIR_WEST : DIR_EAST, dz < 0 ? DIR_NORTH : DIR_SOUTH };
    int first = Abs(dz) > Abs(dx);
    for (int i = 0; i < 2; i++) {
        int axis = first ^ i;
        if ((axis ? dz : dx) && PlayStep(field, sprite, object, dirs[axis], MOVEMENT_ACTION_WALK_NORMAL_NORTH)) {
            sprite->wanderTicks = FrameTicks(6);
            return;
        }
    }
    // Pause on lookout at each corner. Skip a blocked corner instead of pushing through.
    WildTerritory_Advance(&sprite->territory);
    sprite->wanderTicks = FrameTicks(22);
}

static void TakeCover(FieldSystem *field, WildSprite *sprite, WildSprite *other, MapObject *object)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    MapObject *danger = manager->threat ? OverworldPokemon_GetObject(field, manager->threat) : PlayerAvatar_GetMapObject(field->playerAvatar);
    MapObject *partner = OverworldPokemon_GetObject(field, other->handle);
    BOOL adult = sprite->handle == manager->pair[0];
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    int dx = MapObject_GetX(danger) - x, dz = MapObject_GetZ(danger) - z;
    int px = MapObject_GetX(partner) - x, pz = MapObject_GetZ(partner) - z;
    int best = WildHerd_ProtectionScore(adult, Abs(px) + Abs(pz), Abs(dx) + Abs(dz));
    int chosen = -1;
    for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
        int sx = MapObject_GetDxFromDir(dir), sz = MapObject_GetDzFromDir(dir);
        int score = WildHerd_ProtectionScore(adult, Abs(px - sx) + Abs(pz - sz), Abs(dx - sx) + Abs(dz - sz));
        if (score > best && CanStepInPatch(field, sprite, object, dir, adult && !manager->threat ? 1 : 2)) {
            chosen = dir;
            best = score;
        }
    }
    if (chosen >= 0) {
        TakeStep(sprite, object, chosen, MOVEMENT_ACTION_WALK_FAST_NORTH);
    }
}

static int GestureDirection(int dx, int dz)
{
    return Abs(dx) > Abs(dz) ? (dx < 0 ? DIR_WEST : DIR_EAST) : (dz < 0 ? DIR_NORTH : DIR_SOUTH);
}

static void Gesture(FieldSystem *field, WildSprite *sprite, WildSprite *other, enum WildGesture gesture, enum WildEventKind event)
{
    static const int clockwise[] = {
        [DIR_NORTH] = DIR_EAST, [DIR_EAST] = DIR_SOUTH, [DIR_SOUTH] = DIR_WEST, [DIR_WEST] = DIR_NORTH
    };
    MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
    BOOL reply = WildActivity_IsResponse(sprite->solo.kind);
    if (event != WILD_EVENT_NONE && (!reply || sprite->witness == FIRST_WITNESS)
        && (event != WILD_EVENT_CALL || !Sound_IsPokemonCryPlaying())) {
        Signal(field, sprite, event, MapObject_GetX(object), MapObject_GetZ(object), reply);
    }
    int dir = MapObject_GetFacingDir(object);
    switch (gesture) {
    case WILD_GESTURE_COVER:
        TakeCover(field, sprite, other, object);
        break;
    case WILD_GESTURE_WAIT:
        break;
    case WILD_GESTURE_NORTH:
        MapObject_TryFace(object, DIR_NORTH);
        break;
    case WILD_GESTURE_STEP:
        PlayStep(field, sprite, object, dir, MOVEMENT_ACTION_WALK_SLOW_NORTH);
        break;
    case WILD_GESTURE_LEFT:
        MapObject_TryFace(object, Direction_GetOpposite(clockwise[dir]));
        break;
    case WILD_GESTURE_RACE:
        // Both lanes are checked together in UpdateMeeting.
        break;
    case WILD_GESTURE_TURN:
        MapObject_TryFace(object, clockwise[dir]);
        break;
    case WILD_GESTURE_REVERSE:
        MapObject_TryFace(object, Direction_GetOpposite(dir));
        break;
    case WILD_GESTURE_BOW:
        OverworldPokemon_Sip(field, sprite->handle);
        break;
    case WILD_GESTURE_RUSTLE:
        Rustle(field, object);
        break;
    case WILD_GESTURE_DIG:
        if (FieldEffectManager_HasRenderer(field->fieldEffMan, FIELD_EFFECT_RENDERER_17)) {
            ov5_021F3638(object);
        }
        break;
    case WILD_GESTURE_RIPPLE:
        if (FieldEffectManager_HasRenderer(field->fieldEffMan, FIELD_EFFECT_RENDERER_15)) {
            ov5_021F331C(object, 0);
        }
        break;
    case WILD_GESTURE_PUZZLED:
        if (sprite->solo.kind == WILD_ACTIVITY_HEADACHE && PortOptions_WildQuirks()) {
            MapObject_TryFace(object, DIR_SOUTH);
        }
        ShowBubble(field, sprite, object, FOLLOWER_EMOTE_PUZZLED, 36);
        break;
    case WILD_GESTURE_WARN:
        ShowBubble(field, sprite, object, FOLLOWER_EMOTE_ALERT, 22);
        // fall through
    case WILD_GESTURE_CALL:
    case WILD_GESTURE_COPY:
        OverworldPokemon_Hop(field, sprite->handle);
        if (!Sound_IsPokemonCryPlaying()) {
            WildSprite *voice = gesture == WILD_GESTURE_COPY ? other : sprite;
            int pan = (MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar)) * 6;
            BOOL echo = reply && sprite->species == SPECIES_CHATOT && sprite->heard == WILD_EVENT_CALL
                && PortOptions_WildQuirks() && PortOptions_WildInteractions();
            int species = echo ? sprite->heardSpecies : voice->species;
            int form = echo ? sprite->heardForm : Pokemon_GetValue(&voice->encounter.mons[0], MON_DATA_FORM, NULL);
            if (Sound_PlayPokemonCryEx(POKECRY_NORMAL, species, pan, 55, HEAP_ID_FIELD3, form)) {
                sprite->cry = species;
            }
        }
        break;
    case WILD_GESTURE_DASH:
        if (!PlayStep(field, sprite, object, dir, MOVEMENT_ACTION_WALK_FAST_NORTH)) {
            MapObject_TryFace(object, Direction_GetOpposite(dir));
        }
        break;
    case WILD_GESTURE_HOP:
        if (sprite->solo.kind == WILD_ACTIVITY_FOLLOWER_PLAY && sprite->solo.step == 2) {
            ShowBubble(field, sprite, object, FOLLOWER_EMOTE_HAPPY, 30);
        }
        OverworldPokemon_Hop(field, sprite->handle);
        if (other == NULL) {
            break;
        }
        // fall through
    case WILD_GESTURE_FACE:
    case WILD_GESTURE_APPROACH:
    case WILD_GESTURE_PURSUE:
    case WILD_GESTURE_YIELD:
    case WILD_GESTURE_RETREAT: {
        MapObject *partner = other ? OverworldPokemon_GetObject(field, other->handle) : NULL;
        int dx = (partner ? MapObject_GetX(partner) : sprite->heardX) - MapObject_GetX(object);
        int dz = (partner ? MapObject_GetZ(partner) : sprite->heardZ) - MapObject_GetZ(object);
        if (!dx && !dz) {
            break;
        }
        dir = GestureDirection(dx, dz);
        MapObject_TryFace(object, dir);
        if (gesture == WILD_GESTURE_RETREAT || gesture == WILD_GESTURE_YIELD) {
            if (gesture == WILD_GESTURE_YIELD && !sprite->bubble) {
                ShowBubble(field, sprite, object, FOLLOWER_EMOTE_SWEAT, 28);
            }
            int away = Direction_GetOpposite(dir);
            if (!PlayStep(field, sprite, object, away, MOVEMENT_ACTION_WALK_FAST_NORTH)) {
                int side = clockwise[away];
                // Dodging sideways mustn't take a startled witness closer to the alarm.
                if ((reply || gesture == WILD_GESTURE_YIELD) && dx * MapObject_GetDxFromDir(side) + dz * MapObject_GetDzFromDir(side) > 0) {
                    side = Direction_GetOpposite(side);
                }
                PlayStep(field, sprite, object, side, MOVEMENT_ACTION_WALK_FAST_NORTH);
            }
        } else if ((gesture == WILD_GESTURE_APPROACH || gesture == WILD_GESTURE_PURSUE) && Abs(dx) + Abs(dz) > 1) {
            PlayStep(field, sprite, object, dir, gesture == WILD_GESTURE_APPROACH ? MOVEMENT_ACTION_WALK_SLOW_NORTH : MOVEMENT_ACTION_WALK_FAST_NORTH);
        }
        break;
    }
    }
}

static BOOL CanObserve(FieldSystem *field, const WildSprite *sprite, MapObject *object)
{
    return !sprite->placeholder && !sprite->special && !KeepingStill(sprite) && sprite->age >= FrameTicks(30) && !MapObject_IsMovementPaused(object)
        && !Offscreen(field, object, 0) && PlayerDistance(field, object) > 1;
}

static BOOL CanParticipate(FieldSystem *field, const WildSprite *sprite, MapObject *object)
{
    return sprite->state == WILD_STATE_IDLE && sprite->ignoreTicks == 0
        && (!WildNest_Busy(&sprite->nest) || sprite->reaction == WILD_ACTIVITY_BRACE) && CanObserve(field, sprite, object);
}

// Look only at the real, visible inhabitants of this patch. A cry lasts one
// update, so listen between the less frequent searches for idle neighbours.
BOOL OverworldEncounters_NoticeFollower(FieldSystem *field, MapObject *follower, int species, FollowerWorld *world, BOOL scan)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (!manager || manager->mapID != field->location->mapHeaderID || manager->graceTicks || Paused(field)) {
        return FALSE;
    }

    WildSprite *best = NULL;
    int score = 100;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (!sprite->handle || (!scan && !sprite->cry) || sprite->placeholder || sprite->special
            || sprite->ownerMap != manager->mapID || sprite->handle == world->last) {
            continue;
        }
        MapObject *other = OverworldPokemon_GetObject(field, sprite->handle);
        if (!other || !CanObserve(field, sprite, other) || Abs(MapObject_GetY(other) - MapObject_GetY(follower)) >= 2
            || MapObject_IsStatusOnElevatedBridge(other) != MapObject_IsStatusOnElevatedBridge(follower)) {
            continue;
        }
        int distance = Abs(MapObject_GetX(follower) - MapObject_GetX(other)) + Abs(MapObject_GetZ(follower) - MapObject_GetZ(other));
        if (!distance || distance > 7) {
            continue;
        }
        BOOL alarmed = sprite->state == WILD_STATE_CHASING || sprite->state == WILD_STATE_ALERTED;
        enum FollowerInterest kind;
        int priority;
        if (sprite->cry) {
            kind = FOLLOWER_LISTEN;
            priority = 0;
        } else {
            if (!alarmed && (sprite->stepping || sprite->solo.kind || InMeeting(manager, sprite)
                    || sprite->reaction == WILD_ACTIVITY_BRACE || !CanParticipate(field, sprite, other))) {
                continue;
            }
            kind = FollowerWorld_Meeting(species, sprite->species, distance, alarmed);
            if (!kind) {
                continue;
            }
            priority = kind == FOLLOWER_CAUTION ? 0 : kind == FOLLOWER_GREET ? 2 : 1;
        }
        if (priority * 8 + distance < score) {
            score = priority * 8 + distance;
            best = sprite;
            world->kind = kind;
        }
    }
    if (!best) {
        return FALSE;
    }
    world->target = best->handle;
    if (world->kind == FOLLOWER_KIN || world->kind == FOLLOWER_PLAY || world->kind == FOLLOWER_GREET) {
        best->following = MapObject_GetPokemonActorHandle(follower);
        best->solo = (WildActivity) {
            .kind = world->kind == FOLLOWER_KIN ? WILD_ACTIVITY_TRAIL_KIN
                : world->kind == FOLLOWER_PLAY ? WILD_ACTIVITY_FOLLOWER_PLAY : WILD_ACTIVITY_FOLLOWER_GREET,
        };
    }
    return TRUE;
}

static void DispatchEvent(FieldSystem *field, OverworldEncounterManager *manager)
{
    WildEvent event = manager->pending;
    manager->pending.kind = WILD_EVENT_NONE;
    if (manager->quietTicks > 0) {
        manager->quietTicks--;
    }
    if (!PortOptions_WildChainReactions()) {
        manager->quietTicks = 0;
        return;
    }
    if (event.kind == WILD_EVENT_NONE || event.map != manager->mapID) {
        return;
    }

    // Let the closest interested neighbours lead. Only one can pass it on.
    typedef struct Listener {
        WildSprite *sprite;
        int activity, distance, score;
    } Listener;
    Listener best[2] = { 0 };
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (!sprite->handle || sprite->ownerMap != event.map) {
            continue;
        }
        if (sprite->handle == event.source) {
            sprite->attentionTicks = FrameTicks(150);
            continue;
        }
        BOOL thunder = event.kind == WILD_EVENT_THUNDER;
        BOOL sheltered = thunder && sprite->state == WILD_STATE_SHELTERED;
        // A wanderer finishes its current step before the delay begins.
        if (sprite->attentionTicks || InMeeting(manager, sprite) || sprite->solo.kind != WILD_ACTIVITY_NONE || (!sheltered && WildNest_Busy(&sprite->nest))
            || (sprite->ignoreTicks && event.kind != WILD_EVENT_BATTLE)
            || (!sheltered && (sprite->state != WILD_STATE_IDLE || sprite->reaction == WILD_ACTIVITY_BRACE))
            || (thunder && sprite->reaction == WILD_ACTIVITY_CHARGE)) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (!object || !CanObserve(field, sprite, object) || Abs(MapObject_GetY(object) - event.y) >= 2
            || MapObject_IsStatusOnElevatedBridge(object) != event.elevated) {
            continue;
        }
        int distance = Abs(MapObject_GetX(object) - event.x) + Abs(MapObject_GetZ(object) - event.z);
        if (!distance || (event.relay && distance > 4)) {
            continue;
        }
        BOOL sameHerd = event.herd && event.herd == sprite->herd;
        int activity = WildReactions_Choose(event.kind, event.species, sprite->species, sameHerd,
            TileBehavior_IsSurfable(sprite->habitat), distance);
        if (activity == WILD_ACTIVITY_NONE) {
            continue;
        }
        int score = distance + (activity == WILD_ACTIVITY_WATCH ? 8 : 0);
        Listener listener = { sprite, activity, distance, score };
        if (!best[0].sprite || score < best[0].score) {
            best[1] = best[0];
            best[0] = listener;
        } else if (!best[1].sprite || score < best[1].score) {
            best[1] = listener;
        }
    }
    for (int i = 0; i < (event.relay ? 1 : 2) && best[i].sprite; i++) {
        WildSprite *sprite = best[i].sprite;
        sprite->heardX = event.x;
        sprite->heardZ = event.z;
        sprite->heard = event.kind;
        sprite->heardSpecies = event.species;
        sprite->heardForm = event.form;
        sprite->witness = event.relay ? INDIRECT_WITNESS : i;
        sprite->attentionTicks = FrameTicks(150);
        sprite->solo = (WildActivity) {
            .kind = best[i].activity,
            .ticks = FrameTicks(2 + best[i].distance * 2 + i * 6),
        };
    }
    if (best[0].sprite && !event.relay) {
        manager->quietTicks = FrameTicks(75);
        manager->alarmed = IsAlarm(event.kind);
    }
}

static BOOL AdvanceSolo(FieldSystem *field, WildSprite *sprite)
{
    const WildActivityStep *step = WildActivity_Advance(&sprite->solo, FrameRate_Multiplier());
    if (step != NULL) {
        Gesture(field, sprite, NULL, step->first, step->firstEvent);
    }
    return sprite->solo.kind != WILD_ACTIVITY_NONE;
}

static BOOL UpdateResponse(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (!PortOptions_WildChainReactions() || sprite->ownerMap != field->location->mapHeaderID || !CanObserve(field, sprite, object)
        || (sprite->heard == WILD_EVENT_THUNDER && sprite->weather != OVERWORLD_WEATHER_THUNDERSTORM)
        || (sprite->reaction == WILD_ACTIVITY_BRACE && sprite->state != WILD_STATE_SHELTERED)) {
        sprite->solo = (WildActivity) { 0 };
        return FALSE;
    }
    return AdvanceSolo(field, sprite);
}

static void UpdateWeather(OverworldEncounterManager *manager, WildSprite *sprite, int weather)
{
    if (sprite->weather != weather) {
        sprite->weather = weather;
        int reaction = WILD_ACTIVITY_NONE;
        if (weather != OVERWORLD_WEATHER_CLEAR && !sprite->special && MapHeader_IsOutdoors(sprite->ownerMap)) {
            Pokemon *mon = &sprite->encounter.mons[0];
            reaction = WildWeather_Reaction(weather, Pokemon_GetValue(mon, MON_DATA_TYPE_1, NULL),
                Pokemon_GetValue(mon, MON_DATA_TYPE_2, NULL), Pokemon_GetValue(mon, MON_DATA_ABILITY, NULL),
                sprite->temper == WILD_TEMPER_TIMID, TileBehavior_IsSurfable(sprite->habitat));
        }
        if (sprite->reaction != reaction) {
            if (reaction == WILD_ACTIVITY_BRACE) {
                WildNest_Recall(&sprite->nest);
            }
            if (sprite->solo.kind >= WILD_ACTIVITY_RAIN_PLAY && sprite->solo.kind <= WILD_ACTIVITY_BRACE) {
                sprite->solo = (WildActivity) { 0 };
            }
            sprite->reaction = reaction;
            int delay = sprite->age < FrameTicks(30) ? 30 : 10;
            sprite->weatherTicks = reaction == WILD_ACTIVITY_NONE ? 0 : FrameTicks(delay + ActivityRoll(manager, 36));
        }
    }
    if (sprite->weatherTicks > 0) {
        sprite->weatherTicks--;
    }
}

enum PathGoal {
    GOAL_SHELTER,
    GOAL_BERRY,
    GOAL_TREE,
    GOAL_NEST,
    GOAL_PUDDLE,
    GOAL_CLIMB,
    GOAL_TREE_RUN,
    GOAL_ROCK,
    GOAL_GATHER,
    GOAL_RIVER,
    GOAL_SWIM,
};

typedef struct PathSearch {
    FieldSystem *field;
    WildSprite *sprite;
    MapObject *object;
    enum PathGoal goal;
    int berry;
    int targetX, targetZ, radius;
} PathSearch;

static BOOL PlayPuddle(FieldSystem *field, int x, int z, u8 tile)
{
    return tile == TILE_BEHAVIOR_PUDDLE || TileBehavior_IsShallowWater(tile)
        || ((tile == TILE_BEHAVIOR_NONE || TileBehavior_IsSand(tile)) && FieldVisualEffects_IsRainPuddle(field, x, z));
}

static BOOL InPlayArea(FieldSystem *field, int x, int z)
{
    // Leave room at the edge for the jump or climb, even in a narrow window.
    int halfWidth = field->npcSceneViewWidth / 32;
    return Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) < halfWidth
        && Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) <= VIEW_HALF_HEIGHT - 2;
}

static enum WildPathTile ProbePath(void *user, int x, int z)
{
    PathSearch *search = user;
    FieldSystem *field = search->field;
    WildSprite *sprite = search->sprite;
    MapObject *object = search->object;
    if (!LoadedTile(field, x, z, sprite->ownerMap)) {
        return WILD_TILE_BLOCKED;
    }
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    BOOL playing = search->goal == GOAL_PUDDLE || search->goal == GOAL_CLIMB || search->goal == GOAL_TREE_RUN
        || search->goal == GOAL_ROCK || search->goal == GOAL_RIVER;
    if (search->goal == GOAL_GATHER) {
        if (tile != sprite->habitat || Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) < 2
            || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)) {
            return WILD_TILE_BLOCKED;
        }
        return TileFree(field, object, x, z, MapObject_GetY(object)) ? WILD_TILE_OPEN : WILD_TILE_BLOCKED;
    }
    if (search->goal == GOAL_SWIM) {
        if (!FreshWater(tile, sprite->ownerMap) || !InPlayArea(field, x, z)
            || Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) < 2
            || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)
            || !TileFree(field, object, x, z, MapObject_GetY(object))) {
            return WILD_TILE_BLOCKED;
        }
        return x == search->targetX && z == search->targetZ ? WILD_TILE_TARGET : WILD_TILE_OPEN;
    }
    if (search->goal == GOAL_RIVER && FreshWater(tile, sprite->ownerMap)
        && Abs(x - search->targetX) + Abs(z - search->targetZ) <= 3) {
        return WILD_TILE_TARGET;
    }
    if (search->goal == GOAL_ROCK && RockAt(field, object, sprite->ownerMap, x, z)) {
        return WILD_TILE_TARGET;
    }
    if (playing && !InPlayArea(field, x, z)) {
        return WILD_TILE_BLOCKED;
    }
    if (search->goal == GOAL_NEST) {
        // A Berry trip can cross the bare ground between a patch and the grass.
        if ((tile != sprite->habitat && !(sprite->nest.berry && tile == TILE_BEHAVIOR_NONE))
            || (!sprite->nest.berry && sprite->territory.turn && !WildTerritory_Contains(&sprite->territory, x, z))
            || Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) < 2
            || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)
            || !TileFree(field, object, x, z, MapObject_GetY(object))) {
            return WILD_TILE_BLOCKED;
        }
        return x == sprite->nest.x && z == sprite->nest.z ? WILD_TILE_TARGET : WILD_TILE_OPEN;
    }
    if (tile == TILE_BEHAVIOR_BERRY_PATCH) {
        if (search->goal == GOAL_BERRY) {
            const BerryPatch *patch = WildForaging_FindRipePatch(field, x, z, MapObject_GetY(object), 0);
            if (patch != NULL) {
                search->berry = patch->berryID;
                return WILD_TILE_TARGET;
            }
        }
        return WILD_TILE_BLOCKED;
    }
    if (TerrainCollisionManager_CheckCollision(field, x, z)) {
        if (search->goal == GOAL_TREE_RUN && search->radius && Abs(x - search->targetX) + Abs(z - search->targetZ) < search->radius) {
            return WILD_TILE_BLOCKED;
        }
        if (search->goal != GOAL_BERRY && search->goal != GOAL_PUDDLE && search->goal != GOAL_ROCK && search->goal != GOAL_RIVER) {
            enum WildCover cover = WildTerrain_Cover(field, x, z);
            if (cover == WILD_COVER_TREE || (cover == WILD_COVER_CLIFF && search->goal == GOAL_SHELTER)) {
                return WILD_TILE_TARGET;
            }
        }
        return WILD_TILE_BLOCKED;
    }
    BOOL puddle = search->goal == GOAL_PUDDLE && PlayPuddle(field, x, z, tile);
    if ((tile != sprite->habitat && !puddle && !((search->goal == GOAL_BERRY || playing) && tile == TILE_BEHAVIOR_NONE))
        || (playing && Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) < 2)
        || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)
        || !TileFree(field, object, x, z, MapObject_GetY(object))) {
        return WILD_TILE_BLOCKED;
    }
    return puddle ? WILD_TILE_TARGET : WILD_TILE_OPEN;
}

static BOOL StartForage(FieldSystem *field, WildSprite *sprite, MapObject *object, enum PathGoal goal, BOOL forYoung)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    // Most patches of grass have no fruit in reach. Skip the path search there.
    if (goal == GOAL_BERRY && !WildForaging_FindRipePatch(field, x, z, MapObject_GetY(object), WILD_PATH_STEPS + 1)) {
        return FALSE;
    }
    PathSearch search = { field, sprite, object, goal };
    WildPath *path = &sprite->path;
    if (!WildTerrain_Find(x, z, ProbePath, &search, path)) {
        return FALSE;
    }
    manager->forageSlot = sprite - manager->sprites;
    manager->forageTicks = FrameTicks(210 + ActivityRoll(manager, 180));
    manager->forage = (WildForage) {
        .x = path->x + MapObject_GetDxFromDir(path->facing),
        .z = path->z + MapObject_GetDzFromDir(path->facing),
        .facing = path->facing,
        .berry = search.berry,
        .forYoung = forYoung,
        .age = -1,
    };
    sprite->anchorX = x;
    sprite->anchorZ = z;
    SetState(field, sprite, WILD_STATE_FORAGING, 0);
    return TRUE;
}

static BOOL YoungAtNest(FieldSystem *field, WildSprite *adult)
{
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *young = &field->overworldEncounters->sprites[i];
        if (young->parent == adult->handle && young->state == WILD_STATE_IDLE) {
            MapObject *child = OverworldPokemon_GetObject(field, young->handle);
            if (child && WildNest_Near(&adult->nest, MapObject_GetX(child), MapObject_GetZ(child))) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static BOOL NestExcursion(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    int start = (sprite->nest.layers + sprite->handle) % 4;
    for (int i = 0; i < 4; i++) {
        if (PlayStep(field, sprite, object, (start + i) % 4, MOVEMENT_ACTION_WALK_NORMAL_NORTH)) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL StartNest(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    int material = WildNest_Material(sprite->species, FALSE);
    if (!material && (!sprite->herd || !PortOptions_WildFamilies())) {
        return FALSE;
    }
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    if (!MapHeader_IsOutdoors(sprite->ownerMap) || MapObject_GetCurrTileBehavior(object) != sprite->habitat
        || !(TileBehavior_IsTallGrass(sprite->habitat) || TileBehavior_IsVeryTallGrass(sprite->habitat))
        || !TileFree(field, object, x, z, MapObject_GetY(object))) {
        return FALSE;
    }
    int count = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *other = &field->overworldEncounters->sprites[i];
        if (!other->handle || other->ownerMap != sprite->ownerMap) {
            continue;
        }
        if (!material && other->parent == sprite->handle) {
            material = WildNest_Material(sprite->species, TRUE);
        }
        if (other->nest.material && (++count >= WILD_NEST_LIMIT || Abs(other->nest.x - x) + Abs(other->nest.z - z) < 5)) {
            return FALSE;
        }
    }
    if (!material || !NestExcursion(field, sprite, object)) {
        return FALSE;
    }
    sprite->anchorX = x;
    sprite->anchorZ = z;
    sprite->nest = (WildNest) { .x = x, .z = z, .ground = MapObject_GetPos(object)->y, .material = material };
    return TRUE;
}

// Recheck the next step every time. A sibling may have moved into the way.
static BOOL StepToNest(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    PathSearch search = { field, sprite, object, GOAL_NEST };
    WildPath route;
    if (!WildTerrain_Find(MapObject_GetX(object), MapObject_GetZ(object), ProbePath, &search, &route)) {
        return FALSE;
    }
    int dir = route.length ? route.directions[0] : route.facing;
    if (!CanCross(field, sprite, object, dir)) {
        return FALSE;
    }
    TakeStep(sprite, object, dir, MOVEMENT_ACTION_WALK_NORMAL_NORTH);
    return TRUE;
}

static BOOL UpdateNest(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    if (sprite->rank || sprite->special || sprite->nestTicks || !PortOptions_WildNesting() || sprite->solo.kind
        || sprite->reaction == WILD_ACTIVITY_BRACE) {
        return FALSE;
    }
    WildNest *nest = &sprite->nest;
    if (sprite->ownerMap != field->location->mapHeaderID || sprite->ignoreTicks || !CanObserve(field, sprite, object)) {
        return WildNest_Busy(nest);
    }
    if (!nest->material) {
        if (StartNest(field, sprite, object)) {
            return TRUE;
        }
        sprite->nestTicks = FrameTicks(90);
        return FALSE;
    }
    BOOL home = MapObject_GetX(object) == nest->x && MapObject_GetZ(object) == nest->z;
    enum WildNestAction action = WildNest_Advance(nest, home, FrameRate_Multiplier());
    switch (action) {
    case NEST_FREE:
        return FALSE;
    case NEST_STEP_OUT:
        if (home && nest->phase == WILD_NEST_AWAY && !nest->feedTicks && sprite->herd && PortOptions_WildFeeding()
            && !OverworldEncounters_GetForage(field) && YoungAtNest(field, sprite)
            && StartForage(field, sprite, object, GOAL_BERRY, TRUE)) {
            nest->feedTicks = FrameTicks(8 * 30);
            break;
        }
        // fall through
    case NEST_STEP_HOME:
        if (action == NEST_STEP_OUT ? NestExcursion(field, sprite, object) : StepToNest(field, sprite, object)) {
            nest->blocked = 0;
        } else if (++nest->blocked >= 5) {
            // A player or another actor can be standing in the way. Keep a
            // built nest and try again after a little ordinary wandering.
            if (nest->layers && Abs(nest->x - MapObject_GetX(object)) + Abs(nest->z - MapObject_GetZ(object)) <= WILD_PATH_STEPS) {
                nest->phase = WILD_NEST_AWAY;
                nest->ticks = FrameTicks(60);
                nest->blocked = 0;
            } else {
                *nest = (WildNest) { 0 };
                sprite->nestTicks = FrameTicks(120);
            }
        } else {
            nest->ticks = FrameTicks(15);
        }
        break;
    case NEST_COLLECT:
        Rustle(field, object);
        Signal(field, sprite, WILD_EVENT_RUSTLE, MapObject_GetX(object), MapObject_GetZ(object), FALSE);
        OverworldPokemon_Sip(field, sprite->handle);
        break;
    case NEST_PLACE:
        OverworldPokemon_Sip(field, sprite->handle);
        break;
    case NEST_SETTLE:
        sprite->anchorX = nest->x;
        sprite->anchorZ = nest->z;
        OverworldPokemon_Hop(field, sprite->handle);
        break;
    case NEST_WAIT:
        break;
    }
    return TRUE;
}

static BOOL TryPathStep(PathSearch *search)
{
    WildSprite *sprite = search->sprite;
    MapObject *object = search->object;
    int dir = sprite->path.directions[sprite->steps];
    int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir);
    int z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    BOOL landing = (search->goal == GOAL_PUDDLE || search->goal == GOAL_SWIM) && sprite->steps + 1 == sprite->path.length;
    if (!CanCross(search->field, sprite, object, dir) || ProbePath(search, x, z) != (landing ? WILD_TILE_TARGET : WILD_TILE_OPEN)) {
        return FALSE;
    }
    TakeStep(sprite, object, dir, search->goal == GOAL_TREE_RUN ? MOVEMENT_ACTION_WALK_FAST_NORTH : MOVEMENT_ACTION_WALK_NORMAL_NORTH);
    sprite->steps++;
    return TRUE;
}

static void UpdateShelter(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    if (sprite->reaction != WILD_ACTIVITY_BRACE) {
        SetState(field, sprite, WILD_STATE_RETURNING, ActivityRoll(manager, 24));
        return;
    }
    if (sprite->solo.kind == WILD_ACTIVITY_FLINCH && UpdateResponse(field, sprite, object)) {
        return;
    }
    if (sprite->stateTicks > 0) {
        return;
    }
    WildPath *shelter = &sprite->path;
    if (sprite->state == WILD_STATE_SHELTERED) {
        OverworldPokemon_Sip(field, sprite->handle);
        sprite->stateTicks = FrameTicks(90 + ActivityRoll(manager, 120));
    } else if (MapObject_GetX(object) == shelter->x && MapObject_GetZ(object) == shelter->z) {
        MapObject_TryFace(object, Direction_GetOpposite(shelter->facing));
        SetState(field, sprite, WILD_STATE_SHELTERED, 8);
    } else if (sprite->steps < shelter->length) {
        PathSearch search = { field, sprite, object, GOAL_SHELTER };
        if (TryPathStep(&search)) {
            return;
        }
        // Someone crossed its path. Release the spot and try again later.
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        sprite->weatherTicks = FrameTicks(30 + ActivityRoll(manager, 30));
    } else {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
    }
}

int OverworldEncounters_GetNests(FieldSystem *field, OverworldNest *nests, int limit)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (!manager || !PortOptions_WildNesting()) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY && count < limit; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (!sprite->nest.material || sprite->ownerMap != field->location->mapHeaderID) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (object && LoadedTile(field, sprite->nest.x, sprite->nest.z, sprite->ownerMap)) {
            OverworldNest *view = &nests[count++];
            *view = (OverworldNest) {
                .nest = sprite->nest,
                .builder = *MapObject_GetPos(object),
                .facing = MapObject_GetFacingDir(object),
                .personality = Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_PERSONALITY, NULL),
            };
            if (manager->meeting.kind == WILD_ACTIVITY_FEED && manager->pair[0] == sprite->handle && manager->meeting.step == 4) {
                MapObject *child = OverworldPokemon_GetObject(field, manager->pair[1]);
                if (child) {
                    view->recipient = *MapObject_GetPos(child);
                    view->handoff = 1 - manager->meeting.ticks / (float)FrameTicks(WILD_FEED_OFFER_TICKS);
                }
            }
        }
    }
    return count;
}

const WildForage *OverworldEncounters_GetForage(const FieldSystem *field)
{
    const OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager == NULL || manager->sprites[manager->forageSlot].state != WILD_STATE_FORAGING || !PortOptions_WildForaging()) {
        return NULL;
    }
    return &manager->forage;
}

const WildPlay *OverworldEncounters_GetPlay(const FieldSystem *field, OverworldPokemonHandle handle)
{
    const OverworldEncounterManager *manager = field->overworldEncounters;
    if (!manager || !PortOptions_WildEnvironmentalPlay()) {
        return NULL;
    }
    const WildSprite *sprite = &manager->sprites[manager->playSlot];
    if (sprite->state != WILD_STATE_PLAYING || (handle && handle != sprite->handle) || sprite->ownerMap != field->location->mapHeaderID) {
        return NULL;
    }
    return &manager->play;
}

// One scene at a time. Resume the search after the last participant.
static void FindPlay(FieldSystem *field, OverworldEncounterManager *manager)
{
    if (!PortOptions_WildEnvironmentalPlay() || manager->sprites[manager->playSlot].state == WILD_STATE_PLAYING || --manager->playTicks > 0) {
        return;
    }
    manager->playTicks = FrameTicks(60);
    // Eterna Forest has a cave map header.
    if (!MapHeader_IsOutdoors(manager->mapID) && MapHeader_GetBattleBG(manager->mapID) != BACKGROUND_FOREST) {
        return;
    }
    for (int i = 1; i <= OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        int slot = (manager->playSlot + i) % OVERWORLD_ENCOUNTER_CAPACITY;
        WildSprite *sprite = &manager->sprites[slot];
        if (!sprite->handle || !sprite->playKind || sprite->ownerMap != manager->mapID || sprite->stepping || sprite->solo.kind
            || sprite->reaction == WILD_ACTIVITY_BRACE || InMeeting(manager, sprite) || TileBehavior_IsSurfable(sprite->habitat)) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (!object || !CanParticipate(field, sprite, object) || MapObject_GetCurrTileBehavior(object) != sprite->habitat
            || IsBedtime(field, sprite)) {
            continue;
        }
        int x = MapObject_GetX(object), z = MapObject_GetZ(object);
        WildPath path = { .x = x, .z = z, .facing = MapObject_GetFacingDir(object) };
        int kind = sprite->playKind;
        int tx = x, tz = z;
        if (kind == WILD_PLAY_ROLL) {
            if (!InPlayArea(field, x, z) || (!TileBehavior_IsTallGrass(sprite->habitat) && !TileBehavior_IsVeryTallGrass(sprite->habitat))) {
                continue;
            }
            path.facing = sprite->handle & 1 ? DIR_WEST : DIR_EAST;
        } else {
            PathSearch search = { field, sprite, object, kind == WILD_PLAY_PUDDLE ? GOAL_PUDDLE : GOAL_CLIMB };
            if (!WildTerrain_Find(x, z, ProbePath, &search, &path)) {
                continue;
            }
            tx = path.x + MapObject_GetDxFromDir(path.facing);
            tz = path.z + MapObject_GetDzFromDir(path.facing);
            if (kind == WILD_PLAY_PUDDLE) {
                // Enter the target itself, unlike a tree or a Berry plant.
                if (path.length == WILD_PATH_STEPS) {
                    continue;
                }
                path.directions[path.length++] = path.facing;
                path.x = tx;
                path.z = tz;
            }
        }
        manager->playSlot = slot;
        manager->playTicks = FrameTicks(150 + sprite->handle % 90);
        manager->play = (WildPlay) { .kind = kind, .x = tx, .z = tz, .facing = path.facing, .age = -1 };
        sprite->path = path;
        if (path.length) {
            sprite->anchorX = x;
            sprite->anchorZ = z;
        }
        SetState(field, sprite, WILD_STATE_PLAYING, 0);
        return;
    }
}

static void UpdatePlay(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    WildPlay *play = &manager->play;
    PathSearch search = { field, sprite, object, play->kind == WILD_PLAY_PUDDLE ? GOAL_PUDDLE : GOAL_CLIMB };
    if (!PortOptions_WildEnvironmentalPlay() || sprite->reaction == WILD_ACTIVITY_BRACE || sprite->ownerMap != manager->mapID
        || IsBedtime(field, sprite) || Offscreen(field, object, 1)
        || (play->kind != WILD_PLAY_ROLL && ProbePath(&search, play->x, play->z) != WILD_TILE_TARGET)) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        return;
    }
    if (sprite->steps < sprite->path.length) {
        if (!TryPathStep(&search)) {
            manager->playTicks = FrameTicks(45);
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
        return;
    }
    if (MapObject_GetX(object) != sprite->path.x || MapObject_GetZ(object) != sprite->path.z) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        return;
    }
    if (play->age < 0) {
        play->ground = MapObject_GetPos(object)->y;
        play->age = 0;
        MapObject_TryFace(object, play->facing);
    }
    switch (WildPlay_Advance(play, FrameRate_Is60Fps() ? 1 : 2)) {
    case PLAY_HOP:
        OverworldPokemon_Hop(field, sprite->handle);
        break;
    case PLAY_SPLASH:
        Gesture(field, sprite, NULL, WILD_GESTURE_RIPPLE, WILD_EVENT_SPLASH);
        break;
    case PLAY_RUSTLE:
        Rustle(field, object);
        Signal(field, sprite, WILD_EVENT_RUSTLE, play->x, play->z, FALSE);
        break;
    case PLAY_DONE:
        SetState(field, sprite, sprite->path.length ? WILD_STATE_RETURNING : WILD_STATE_IDLE, 0);
        break;
    case PLAY_WAIT:
        break;
    }
}

// One visitor at a time. Look for fruit before trying the surrounding trees.
static void FindForager(FieldSystem *field, OverworldEncounterManager *manager)
{
    if (!PortOptions_WildForaging() || manager->sprites[manager->forageSlot].state == WILD_STATE_FORAGING
        || --manager->forageTicks > 0) {
        return;
    }
    manager->forageTicks = FrameTicks(60);
    if (!MapHeader_IsOutdoors(manager->mapID)) {
        return;
    }
    for (int goal = GOAL_BERRY; goal <= GOAL_TREE; goal++) {
        for (int i = 1; i <= OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            int slot = (manager->forageSlot + i) % OVERWORLD_ENCOUNTER_CAPACITY;
            WildSprite *sprite = &manager->sprites[slot];
            if (sprite->handle == 0 || sprite->ownerMap != manager->mapID || sprite->stepping || sprite->special || sprite->placeholder
                || sprite->state != WILD_STATE_IDLE || sprite->solo.kind != WILD_ACTIVITY_NONE || InMeeting(manager, sprite)
                || sprite->reaction == WILD_ACTIVITY_BRACE || TileBehavior_IsSurfable(sprite->habitat)) {
                continue;
            }
            enum WildForager interest = WildForaging_Interest(sprite->species);
            if (interest == WILD_FORAGER_NONE || (goal == GOAL_TREE && interest != WILD_FORAGER_TREES)) {
                continue;
            }
            MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
            if (object == NULL || !CanParticipate(field, sprite, object) || MapObject_GetCurrTileBehavior(object) != sprite->habitat) {
                continue;
            }
            if (StartForage(field, sprite, object, goal, FALSE)) {
                return;
            }
        }
    }
}

static void UpdateForager(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    WildForage *visit = &manager->forage;
    WildPath *path = &sprite->path;
    PathSearch search = { field, sprite, object, visit->berry ? GOAL_BERRY : GOAL_TREE };
    if (!PortOptions_WildForaging() || sprite->reaction == WILD_ACTIVITY_BRACE || sprite->ownerMap != manager->mapID
        || (visit->forYoung && (!PortOptions_WildFeeding() || sprite->nest.layers != WILD_NEST_LAYERS))
        || ProbePath(&search, visit->x, visit->z) != WILD_TILE_TARGET || search.berry != visit->berry) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        return;
    }
    if (sprite->steps < path->length) {
        if (!TryPathStep(&search)) {
            manager->forageTicks = FrameTicks(45);
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
        return;
    }
    if (MapObject_GetX(object) != path->x || MapObject_GetZ(object) != path->z) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        return;
    }
    if (visit->age < 0) {
        visit->ground = MapObject_GetPos(object)->y;
        visit->age = 0;
        MapObject_TryFace(object, visit->facing);
    }
    int before = visit->age;
    visit->age += FrameRate_Is60Fps() ? 1 : 2;
    if (before < WILD_FORAGE_IMPACT - 12 && visit->age >= WILD_FORAGE_IMPACT - 12) {
        OverworldPokemon_Hop(field, sprite->handle);
    } else if (before < WILD_FORAGE_IMPACT && visit->age >= WILD_FORAGE_IMPACT) {
        Signal(field, sprite, visit->berry ? WILD_EVENT_BERRY : WILD_EVENT_TREE, visit->x, visit->z, FALSE);
    } else if (before < WILD_FORAGE_EAT && visit->age >= WILD_FORAGE_EAT) {
        OverworldPokemon_Sip(field, sprite->handle);
    } else if (visit->forYoung && visit->age >= WILD_FORAGE_PICKUP) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
        sprite->nest.berry = visit->berry;
    } else if (visit->age >= WILD_FORAGE_END) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
    }
}

// Pick a single point for everyone in range, so two neighbours never spend
// the whole gathering trying to trade places.
static BOOL GatheringPoint(PathSearch *search)
{
    WildSprite *sprite = search->sprite;
    FieldSystem *field = search->field;
    int x = MapObject_GetX(search->object), z = MapObject_GetZ(search->object);
    BOOL magnet = sprite->species == SPECIES_MAGNEMITE;
    if (magnet) {
        int distance = 14;
        // The turbine by the Windworks grass and the east wall of the factory.
        if (sprite->ownerMap == MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE || sprite->ownerMap == MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE) {
            BOOL wind = sprite->ownerMap == MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE;
            search->targetX = wind ? 234 : 176;
            search->targetZ = wind ? 651 : 587;
            distance = Abs(search->targetX - x) + Abs(search->targetZ - z);
        }
        const FieldLamp *lamps;
        int count = FieldLights_Lamps(&lamps);
        for (int i = 0; i < count; i++) {
            if (lamps[i].map != sprite->ownerMap || (lamps[i].kind != FIELD_LIGHT_STREET && lamps[i].kind != FIELD_LIGHT_DOWNLIGHT)) {
                continue;
            }
            int lx = lamps[i].x / 16, lz = lamps[i].z / 16;
            int d = Abs(x - lx) + Abs(z - lz);
            if (d < distance) {
                distance = d;
                search->targetX = lx;
                search->targetZ = lz;
            }
        }
        if (distance < 14) {
            return TRUE;
        }
        if (sprite->weather != OVERWORLD_WEATHER_THUNDERSTORM) {
            return FALSE;
        }
    } else if (!WildQuirks_Moonlit(sprite->ownerMap, sprite->weather, FieldSystem_GetTimeOfDay(field))) {
        return FALSE;
    }

    WildSprite *center = sprite;
    BOOL companion = FALSE;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *other = &field->overworldEncounters->sprites[i];
        if (other == sprite || !other->handle || other->special || other->species != sprite->species || other->ownerMap != sprite->ownerMap
            || other->habitat != sprite->habitat || (other->state != WILD_STATE_IDLE && other->state != WILD_STATE_EXCURSION)) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, other->handle);
        if (object && Abs(MapObject_GetY(object) - MapObject_GetY(search->object)) < 2
            && Abs(MapObject_GetX(object) - x) + Abs(MapObject_GetZ(object) - z) <= WILD_PATH_STEPS + 1) {
            companion = TRUE;
            if (other->handle < center->handle) {
                center = other;
            }
        }
    }
    if (!companion) {
        return FALSE;
    }
    MapObject *object = OverworldPokemon_GetObject(field, center->handle);
    search->targetX = MapObject_GetX(object);
    search->targetZ = MapObject_GetZ(object);
    return TRUE;
}

static BOOL StartExcursion(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    PathSearch search = { field, sprite, object };
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    int kind;
    switch (sprite->species) {
    case SPECIES_PACHIRISU:
        search.goal = GOAL_TREE_RUN;
        kind = WILD_ACTIVITY_TREE_RUN;
        break;
    case SPECIES_MACHOP:
        search.goal = GOAL_ROCK;
        kind = WILD_ACTIVITY_ROCK_DRILL;
        break;
    case SPECIES_MAGNEMITE:
    case SPECIES_CLEFAIRY:
        if (!PortOptions_WildInteractions() || !GatheringPoint(&search)) {
            return FALSE;
        }
        search.goal = GOAL_GATHER;
        kind = sprite->species == SPECIES_MAGNEMITE ? WILD_ACTIVITY_MAGNET : WILD_ACTIVITY_MOON_DANCE;
        break;
    default:
        return FALSE;
    }
    if (search.goal == GOAL_GATHER) {
        if (!WildTerrain_Approach(x, z, search.targetX, search.targetZ, ProbePath, &search, &sprite->path)) {
            return FALSE;
        }
    } else if (!WildTerrain_Find(x, z, ProbePath, &search, &sprite->path)) {
        return FALSE;
    }
    SetState(field, sprite, WILD_STATE_EXCURSION, 0);
    sprite->solo.kind = kind;
    sprite->leg = 0;
    return TRUE;
}

static BOOL NextTree(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    WildPath *path = &sprite->path;
    if (sprite->leg == 0) {
        PathSearch search = { field, sprite, object, GOAL_TREE_RUN };
        search.targetX = path->x + MapObject_GetDxFromDir(path->facing);
        search.targetZ = path->z + MapObject_GetDzFromDir(path->facing);
        search.radius = 3;
        sprite->targetX = path->x;
        sprite->targetZ = path->z;
        sprite->firstTreeFacing = path->facing;
        if (!WildTerrain_Find(path->x, path->z, ProbePath, &search, path)) {
            return FALSE;
        }
    } else if (sprite->leg == 1 && ActivityRoll(field->overworldEncounters, 2) == 0) {
        WildPath back = { .x = sprite->targetX, .z = sprite->targetZ, .facing = sprite->firstTreeFacing, .length = path->length };
        for (int i = 0; i < path->length; i++) {
            back.directions[i] = Direction_GetOpposite(path->directions[path->length - 1 - i]);
        }
        *path = back;
    } else {
        return FALSE;
    }
    sprite->leg++;
    sprite->steps = 0;
    sprite->solo = (WildActivity) { .kind = WILD_ACTIVITY_TREE_RUN };
    return TRUE;
}

static void UpdateExcursion(FieldSystem *field, WildSprite *sprite, MapObject *object)
{
    BOOL tree = sprite->solo.kind == WILD_ACTIVITY_TREE_RUN;
    BOOL rock = sprite->solo.kind == WILD_ACTIVITY_ROCK_DRILL;
    BOOL gathering = !tree && !rock;
    PathSearch search = { field, sprite, object, tree ? GOAL_TREE_RUN : rock ? GOAL_ROCK : GOAL_GATHER };
    if (!PortOptions_WildQuirks() || !PortOptions_WildHabits() || !CanObserve(field, sprite, object)
        || (gathering && !PortOptions_WildInteractions()) || sprite->ownerMap != field->location->mapHeaderID
        || sprite->reaction == WILD_ACTIVITY_BRACE || (sprite->awakeTicks == 0 && IsBedtime(field, sprite))) {
        SetState(field, sprite, WILD_STATE_RETURNING, 0);
    } else if (sprite->steps < sprite->path.length) {
        if (!TryPathStep(&search)) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
    } else {
        if (!sprite->solo.step) {
            int dir = sprite->path.facing;
            int x = MapObject_GetX(object), z = MapObject_GetZ(object);
            if (x != sprite->path.x || z != sprite->path.z
                || (!gathering && ProbePath(&search, x + MapObject_GetDxFromDir(dir), z + MapObject_GetDzFromDir(dir)) != WILD_TILE_TARGET)) {
                SetState(field, sprite, WILD_STATE_RETURNING, 0);
                return;
            }
            MapObject_TryFace(object, dir);
        }
        if (AdvanceSolo(field, sprite) || (tree && NextTree(field, sprite, object))) {
            return;
        }
        if (gathering) {
            sprite->anchorX = MapObject_GetX(object);
            sprite->anchorZ = MapObject_GetZ(object);
            sprite->wanderTicks = FrameTicks(90);
            SetState(field, sprite, WILD_STATE_IDLE, 0);
        } else {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
    }
}

static BOOL UpdateSoloActivity(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    if (sprite->solo.kind >= WILD_ACTIVITY_FOLLOWER_GREET && sprite->solo.kind <= WILD_ACTIVITY_TRAIL_KIN) {
        const FollowerWorld *world = FollowingPokemon_GetWorld(field);
        MapObject *follower = OverworldPokemon_GetObject(field, sprite->following);
        // A youngster can follow the departing adult for the rest of its two
        // steps. PlayStep still enforces the patch boundary and player gap.
        BOOL trailing = sprite->solo.kind == WILD_ACTIVITY_TRAIL_KIN && manager->movingTicks && !manager->runningTicks;
        if (!world || !follower || sprite->following != FollowingPokemon_GetHandle(field)
            || (world->target != sprite->handle && !trailing) || !SIM_Config_prj_GetConfig()->followerWorld
            || sprite->ownerMap != manager->mapID || !CanParticipate(field, sprite, object)
            || sprite->reaction == WILD_ACTIVITY_BRACE || Abs(MapObject_GetY(object) - MapObject_GetY(follower)) >= 2
            || MapObject_IsStatusOnElevatedBridge(object) != MapObject_IsStatusOnElevatedBridge(follower)) {
            sprite->solo = (WildActivity) { 0 };
            return FALSE;
        }
        sprite->heardX = MapObject_GetX(follower);
        sprite->heardZ = MapObject_GetZ(follower);
        return AdvanceSolo(field, sprite);
    }
    if (WildActivity_IsResponse(sprite->solo.kind) && UpdateResponse(field, sprite, object)) {
        return TRUE;
    }
    if (!CanParticipate(field, sprite, object)) {
        sprite->solo = (WildActivity) { 0 };
        return FALSE;
    }
    if (sprite->reaction != WILD_ACTIVITY_NONE && sprite->weatherTicks == 0) {
        sprite->weatherTicks = FrameTicks(180 + ActivityRoll(manager, 150));
        // Let the storm bring them together before the ordinary charge scatters them.
        if (sprite->reaction == WILD_ACTIVITY_CHARGE && sprite->species == SPECIES_MAGNEMITE
            && PortOptions_WildQuirks() && PortOptions_WildHabits() && sprite->ownerMap == manager->mapID
            && !TileBehavior_IsSurfable(sprite->habitat) && StartExcursion(field, sprite, object)) {
            sprite->habitTicks = sprite->weatherTicks;
            return TRUE;
        }
        PathSearch search = { field, sprite, object, GOAL_SHELTER };
        if (sprite->reaction == WILD_ACTIVITY_BRACE
            && WildTerrain_Find(MapObject_GetX(object), MapObject_GetZ(object), ProbePath, &search, &sprite->path)) {
            // Return to individual spots instead of crowding the leader's tile.
            sprite->anchorX = MapObject_GetX(object);
            sprite->anchorZ = MapObject_GetZ(object);
            SetState(field, sprite, WILD_STATE_SEEKING_SHELTER, 10);
            Rustle(field, object);
            return TRUE;
        }
        sprite->solo = (WildActivity) { .kind = sprite->reaction };
    } else if ((!PortOptions_WildHabits() && sprite->solo.kind < WILD_ACTIVITY_RAIN_PLAY)
        || (sprite->solo.kind >= WILD_ACTIVITY_TREE_RUN && (!PortOptions_WildQuirks() || !PortOptions_WildHabits()))) {
        sprite->solo = (WildActivity) { 0 };
        return FALSE;
    } else if (sprite->solo.kind == WILD_ACTIVITY_NONE) {
        if (sprite->habitTicks > 0) {
            sprite->habitTicks--;
            return FALSE;
        }
        sprite->habitTicks = FrameTicks(240 + ActivityRoll(manager, 270));
        BOOL water = TileBehavior_IsSurfable(sprite->habitat);
        if (PortOptions_WildQuirks() && sprite->ownerMap == manager->mapID && sprite->reaction != WILD_ACTIVITY_BRACE) {
            if (!water && StartExcursion(field, sprite, object)) {
                return TRUE;
            }
            BOOL snow = WildQuirks_Snow(sprite->ownerMap, sprite->weather) || TileBehavior_IsSnow(sprite->habitat) || TileBehavior_IsSnowWithShadows(sprite->habitat);
            sprite->solo.kind = WildQuirks_Habit(sprite->species, water, FieldSystem_GetTimeOfDay(field), snow);
        }
        if (!sprite->solo.kind) {
            sprite->solo.kind = WildActivity_Habit(sprite->species, water);
        }
        if (sprite->solo.kind == WILD_ACTIVITY_NONE) {
            return FALSE;
        }
    }
    return AdvanceSolo(field, sprite);
}

static void EndMeeting(FieldSystem *field, OverworldEncounterManager *manager)
{
    if (manager->raceDir) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            WildSprite *sprite = &manager->sprites[i];
            if (InMeeting(manager, sprite) && sprite->state == WILD_STATE_IDLE) {
                SetState(field, sprite, WILD_STATE_RETURNING, 0);
            }
        }
        manager->raceDir = 0;
    }
    manager->pair[0] = manager->pair[1] = 0;
    manager->threat = 0;
    manager->meeting = (WildActivity) { 0 };
    manager->callWait = 0;
    manager->meetingTicks = FrameTicks(180 + ActivityRoll(manager, 210));
}

// Next to each other or one unobstructed step apart, including diagonals.
static BOOL WithinReach(FieldSystem *field, WildSprite *sprite, MapObject *object, MapObject *other)
{
    int dx = MapObject_GetX(other) - MapObject_GetX(object);
    int dz = MapObject_GetZ(other) - MapObject_GetZ(object);
    int distance = Abs(dx) + Abs(dz);
    return distance == 1 || (distance == 2
        && ((dx != 0 && CanCross(field, sprite, object, dx < 0 ? DIR_WEST : DIR_EAST))
            || (dz != 0 && CanCross(field, sprite, object, dz < 0 ? DIR_NORTH : DIR_SOUTH))));
}

static enum WildActivityKind Challenge(FieldSystem *field, WildSprite *guard, WildSprite *guest, MapObject *intruder)
{
    if (!guard->territory.turn || guard->challengeTicks || guest->challengeTicks || guard->ownerMap != field->location->mapHeaderID
        || guard->reaction == WILD_ACTIVITY_BRACE || guest->reaction == WILD_ACTIVITY_BRACE
        || !WildTerritory_Contains(&guard->territory, MapObject_GetX(intruder), MapObject_GetZ(intruder))) {
        return WILD_ACTIVITY_NONE;
    }
    return WildTerritory_Challenge(guard->species, guest->species, Pokemon_GetValue(&guard->encounter.mons[0], MON_DATA_LEVEL, NULL),
        Pokemon_GetValue(&guest->encounter.mons[0], MON_DATA_LEVEL, NULL), guard->herd && guard->herd == guest->herd);
}

static WildSprite *FamilyParent(OverworldEncounterManager *manager, WildSprite *young)
{
    if (!young->parent || !young->herd) {
        return NULL;
    }
    WildSprite *leader = HerdLeader(manager, young->herd);
    return leader && leader->handle == young->parent ? leader : NULL;
}

static BOOL FamilyReady(FieldSystem *field, WildSprite *sprite, MapObject *object, BOOL player)
{
    return object && sprite->ownerMap == field->location->mapHeaderID && sprite->state == WILD_STATE_IDLE
        && !sprite->ignoreTicks && sprite->reaction != WILD_ACTIVITY_BRACE && sprite->age >= FrameTicks(30)
        && !MapObject_IsMovementPaused(object) && !Offscreen(field, object, 0)
        && (player ? SameLevel(field, object) : PlayerDistance(field, object) > 1);
}

// Intercept a hunt or territorial challenge before the youngster has to flee.
static WildSprite *FamilyThreat(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *young, MapObject *child, const WildNest *nest)
{
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *other = &manager->sprites[i];
        if (!other->handle || other->herd == young->herd || other->ownerMap != young->ownerMap
            || other->stepping || other->solo.kind || other->challengeTicks || other->reaction == WILD_ACTIVITY_BRACE
            || TileBehavior_IsSurfable(other->habitat) != TileBehavior_IsSurfable(young->habitat)) {
            continue;
        }
        MapObject *object = OverworldPokemon_GetObject(field, other->handle);
        if (!object || !CanParticipate(field, other, object) || Abs(MapObject_GetY(object) - MapObject_GetY(child)) >= 2
            || MapObject_IsStatusOnElevatedBridge(object) != MapObject_IsStatusOnElevatedBridge(child)) {
            continue;
        }
        BOOL hunter = WildActivity_Hunts(other->species, young->species);
        if (nest && (hunter || other->temper == WILD_TEMPER_AGGRESSIVE) && WildNest_Near(nest, MapObject_GetX(object), MapObject_GetZ(object))) {
            return other;
        }
        if ((hunter || Challenge(field, other, young, child)) && WithinReach(field, other, object, child)) {
            return other;
        }
    }
    return NULL;
}

// A close approach takes priority over a reunion. Check the player before any
// herd member moves, so protection doesn't depend on which slot updates first.
static void FindFamily(FieldSystem *field, OverworldEncounterManager *manager, BOOL player)
{
    WildSprite *adult = NULL, *young = NULL, *threat = NULL;
    int farthest = 0, feedPriority = 0;
    int nearest = WildBehavior_NoticeRange(WILD_TEMPER_TIMID, TRUE, manager->runningTicks > 0, FALSE) + 1;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *member = &manager->sprites[i];
        WildSprite *leader = FamilyParent(manager, member);
        if (!leader || (leader->protectTicks && (player || !leader->nest.berry)) || (!player && (leader->stepping || member->stepping))) {
            continue;
        }
        MapObject *front = OverworldPokemon_GetObject(field, leader->handle);
        MapObject *child = OverworldPokemon_GetObject(field, member->handle);
        if (!FamilyReady(field, leader, front, player) || !FamilyReady(field, member, child, player)
            || Abs(MapObject_GetY(front) - MapObject_GetY(child)) >= 2
            || MapObject_IsStatusOnElevatedBridge(front) != MapObject_IsStatusOnElevatedBridge(child)) {
            continue;
        }
        int distance = Abs(MapObject_GetX(child) - MapObject_GetX(front)) + Abs(MapObject_GetZ(child) - MapObject_GetZ(front));
        BOOL atNest = PortOptions_WildNesting() && WildNest_Near(&leader->nest, MapObject_GetX(child), MapObject_GetZ(child));
        if (distance > (atNest ? WILD_PATH_STEPS : 4)) {
            continue;
        }
        if (player) {
            int range = PlayerDistance(field, child);
            if (atNest && range > 2 && WildNest_Near(&leader->nest, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar))) {
                range = 2;
            }
            if (range >= nearest
                || TileBehavior_IsSurfable(member->habitat) != (PlayerAvatar_GetPlayerState(field->playerAvatar) == PLAYER_AVATAR_SURFING)) {
                continue;
            }
            nearest = range;
        } else {
            threat = leader->protectTicks ? NULL : FamilyThreat(field, manager, member, child, atNest ? &leader->nest : NULL);
            if (!threat) {
                if (leader->solo.kind || member->solo.kind) {
                    continue;
                }
                int priority = WildNest_FeedPriority(&leader->nest, member->rank, MapObject_GetX(child), MapObject_GetZ(child));
                if (priority > feedPriority) {
                    // The call gives the youngster one step. Skip a blocked sibling.
                    int dir = GestureDirection(leader->nest.x - MapObject_GetX(child), leader->nest.z - MapObject_GetZ(child));
                    if (distance == 2 && !CanStepInPatch(field, member, child, dir, 2)) {
                        continue;
                    }
                    feedPriority = priority;
                } else if (!feedPriority && !leader->tendTicks && !member->tendTicks && !WildNest_Busy(&leader->nest) && distance > farthest) {
                    farthest = distance;
                } else {
                    continue;
                }
            }
        }
        adult = leader;
        young = member;
        if (threat) {
            break;
        }
    }
    if (!adult) {
        return;
    }
    if (manager->meeting.kind) {
        EndMeeting(field, manager);
    }
    adult->solo = young->solo = (WildActivity) { 0 };
    manager->pair[0] = adult->handle;
    manager->pair[1] = young->handle;
    if (player || threat) {
        manager->meeting.kind = WILD_ACTIVITY_PROTECT;
        WildNest_Recall(&adult->nest);
        adult->protectTicks = FrameTicks(8 * 30);
        if (threat) {
            manager->threat = threat->handle;
            threat->challengeTicks = young->challengeTicks = FrameTicks(CHALLENGE_COOLDOWN);
        }
    } else if (feedPriority) {
        manager->meeting.kind = WILD_ACTIVITY_FEED;
    } else {
        manager->meeting.kind = WILD_ACTIVITY_TEND;
        adult->tendTicks = FrameTicks(12 * 30);
        young->tendTicks = FrameTicks(24 * 30);
    }
}

// A race needs two parallel lanes. Recheck both before committing either step.
static BOOL RaceTile(FieldSystem *field, WildSprite *sprite, MapObject *object, int x, int z, BOOL water)
{
    if (!LoadedTile(field, x, z, sprite->ownerMap) || !InPlayArea(field, x, z)
        || Abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) + Abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) < 2
        || !TileFree(field, object, x, z, MapObject_GetY(object))
        || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(object), x, z, NULL)) {
        return FALSE;
    }
    u8 tile = TerrainCollisionManager_GetTileBehavior(field, x, z);
    return water ? FreshWater(tile, sprite->ownerMap) : tile == sprite->habitat || tile == TILE_BEHAVIOR_NONE || TileBehavior_IsSand(tile);
}

typedef struct RacePlan {
    WildPath land, water;
} RacePlan;

static int PlanRace(FieldSystem *field, WildSprite *runner, MapObject *land, WildSprite *swimmer, MapObject *water, RacePlan *plan)
{
    WildPath *path = &plan->land;
    int x = MapObject_GetX(water), z = MapObject_GetZ(water);
    if (runner->species != SPECIES_BUIZEL || swimmer->territory.turn || runner->ownerMap != field->location->mapHeaderID
        || Abs(x - MapObject_GetX(land)) + Abs(z - MapObject_GetZ(land)) > WILD_PATH_STEPS + 1
        || !FreshWater(swimmer->habitat, swimmer->ownerMap)) {
        return 0;
    }
    PathSearch search = { field, runner, land, GOAL_RIVER, .targetX = x, .targetZ = z };
    if (!WildTerrain_Find(MapObject_GetX(land), MapObject_GetZ(land), ProbePath, &search, path)) {
        return 0;
    }
    int startX = path->x + MapObject_GetDxFromDir(path->facing);
    int startZ = path->z + MapObject_GetDzFromDir(path->facing);
    WildPath *approach = &plan->water;
    if (x != startX || z != startZ) {
        PathSearch swim = { field, swimmer, water, GOAL_SWIM, .targetX = startX, .targetZ = startZ };
        if (!WildTerrain_Find(x, z, ProbePath, &swim, approach) || approach->length >= 3) {
            return 0;
        }
        approach->directions[approach->length++] = approach->facing;
    }
    approach->x = startX;
    approach->z = startZ;
    int best = 1, direction = 0;
    int first = path->facing == DIR_NORTH || path->facing == DIR_SOUTH ? DIR_WEST : DIR_NORTH;
    for (int dir = first; dir < first + 2; dir++) {
        for (int n = 1; n <= 4; n++) {
            int dx = MapObject_GetDxFromDir(dir) * n, dz = MapObject_GetDzFromDir(dir) * n;
            if (!RaceTile(field, runner, land, path->x + dx, path->z + dz, FALSE)
                || !RaceTile(field, swimmer, water, startX + dx, startZ + dz, TRUE)) {
                break;
            }
            if (n > best) {
                best = n;
                direction = dir + 1;
            }
        }
    }
    return direction;
}

static BOOL RaceStep(FieldSystem *field, WildSprite **pair, MapObject **objects, int dir)
{
    for (int i = 0; i < 2; i++) {
        int x = MapObject_GetX(objects[i]) + MapObject_GetDxFromDir(dir);
        int z = MapObject_GetZ(objects[i]) + MapObject_GetDzFromDir(dir);
        if (!CanCross(field, pair[i], objects[i], dir) || !RaceTile(field, pair[i], objects[i], x, z, i == 1)) {
            return FALSE;
        }
    }
    for (int i = 0; i < 2; i++) {
        TakeStep(pair[i], objects[i], dir, MOVEMENT_ACTION_WALK_FAST_NORTH);
    }
    return TRUE;
}

// Sample equally within each priority. An intrusion takes precedence.
static void FindMeeting(FieldSystem *field, OverworldEncounterManager *manager, BOOL challengesOnly)
{
    MapObject *ready[OVERWORLD_ENCOUNTER_CAPACITY] = { 0 };
    int choices = 0, priority = challengesOnly ? 3 : 0;
    BOOL quirks = PortOptions_WildQuirks();
    enum TimeOfDay time = FieldSystem_GetTimeOfDay(field);
    RacePlan route = { 0 };
    WildSprite *racers[2];
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *a = &manager->sprites[i];
        MapObject *object = OverworldPokemon_GetObject(field, a->handle);
        if (object == NULL || a->stepping || a->solo.kind != WILD_ACTIVITY_NONE || !CanParticipate(field, a, object)) {
            continue;
        }
        ready[i] = object;
        for (int j = 0; j < i; j++) {
            WildSprite *b = &manager->sprites[j];
            MapObject *other = ready[j];
            if (other == NULL || (priority == 3 && !a->territory.turn && !b->territory.turn)
                || a->ownerMap != b->ownerMap || Abs(MapObject_GetY(object) - MapObject_GetY(other)) >= 2) {
                continue;
            }

            BOOL swap = FALSE;
            int rank = 0, race = 0;
            RacePlan path = { 0 };
            enum WildActivityKind kind;
            if (TileBehavior_IsSurfable(a->habitat) != TileBehavior_IsSurfable(b->habitat)) {
                if (!quirks || priority > 2) {
                    continue;
                }
                swap = TileBehavior_IsSurfable(a->habitat);
                race = swap ? PlanRace(field, b, other, a, object, &path) : PlanRace(field, a, object, b, other, &path);
                if (!race) {
                    continue;
                }
                rank = 2;
                kind = WILD_ACTIVITY_RACE;
            } else {
                BOOL near = WithinReach(field, a, object, other);
                kind = near ? Challenge(field, a, b, other) : WILD_ACTIVITY_NONE;
                if (near && !kind) {
                    kind = Challenge(field, b, a, object);
                    swap = kind != WILD_ACTIVITY_NONE;
                }
                if (kind) {
                    rank = 3;
                } else {
                    kind = WildActivity_Meeting(a->species, b->species, time, &swap);
                    BOOL voice = kind == WILD_ACTIVITY_MIMIC || (kind == WILD_ACTIVITY_DUET && time == TIMEOFDAY_TWILIGHT);
                    if (!near && (!quirks || !voice || Abs(MapObject_GetX(object) - MapObject_GetX(other))
                            + Abs(MapObject_GetZ(object) - MapObject_GetZ(other)) > 6)) {
                        continue;
                    }
                    if (quirks && (voice || (a->species == SPECIES_MACHOP && b->species == SPECIES_MACHOP))) {
                        rank = 1;
                    }
                }
            }
            if (rank < priority) {
                continue;
            }
            if (rank > priority) {
                priority = rank;
                choices = 0;
            }
            if (ActivityRoll(manager, ++choices) != 0) {
                continue;
            }
            manager->meeting.kind = kind;
            manager->pair[0] = swap ? b->handle : a->handle;
            manager->pair[1] = swap ? a->handle : b->handle;
            manager->raceDir = race;
            if (race) {
                racers[0] = swap ? b : a;
                racers[1] = swap ? a : b;
                route = path;
            }
        }
    }
    if (manager->raceDir) {
        racers[0]->path = route.land;
        racers[1]->path = route.water;
        racers[0]->steps = racers[1]->steps = 0;
    }
}

// Everyone has had a chance to notice the player or follow their herd before the meeting advances.
static void UpdateMeeting(FieldSystem *field, OverworldEncounterManager *manager)
{
    BOOL challenge = WildActivity_IsChallenge(manager->meeting.kind);
    BOOL protect = manager->meeting.kind == WILD_ACTIVITY_PROTECT;
    BOOL feeding = manager->meeting.kind == WILD_ACTIVITY_FEED;
    BOOL family = protect || feeding || manager->meeting.kind == WILD_ACTIVITY_TEND;
    BOOL player = protect && !manager->threat;
    if ((!player && !PortOptions_WildInteractions()) || (challenge && !PortOptions_WildTerritories())
        || (manager->raceDir && !PortOptions_WildQuirks())
        || (family && !PortOptions_WildFamilies()) || (feeding && !PortOptions_WildFeeding())) {
        if (manager->meeting.kind != WILD_ACTIVITY_NONE) {
            EndMeeting(field, manager);
        }
        return;
    }
    if (manager->meeting.kind == WILD_ACTIVITY_NONE) {
        manager->meetingTicks--;
        if (manager->meetingTicks % FrameTicks(15) == 0 && PortOptions_WildFamilies()) {
            FindFamily(field, manager, FALSE);
            if (manager->meeting.kind) {
                return;
            }
        }
        if (manager->meetingTicks <= 0) {
            FindMeeting(field, manager, FALSE);
            manager->meetingTicks = FrameTicks(30);
        } else if (PortOptions_WildTerritories() && manager->meetingTicks % FrameTicks(15) == 0) {
            // Guards need to notice a passing intruder even between social encounters.
            for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
                WildSprite *guard = &manager->sprites[i];
                if (guard->territory.turn && !guard->challengeTicks) {
                    FindMeeting(field, manager, TRUE);
                    break;
                }
            }
        }
        return;
    }

    WildSprite *pair[2] = { NULL, NULL };
    MapObject *objects[2];
    WildSprite *threat = NULL;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (manager->threat && sprite->handle == manager->threat) {
            threat = sprite;
        } else if (InMeeting(manager, sprite)) {
            int role = sprite->handle == manager->pair[0] ? 0 : 1;
            pair[role] = sprite;
        }
    }
    for (int i = 0; i < 2; i++) {
        WildSprite *sprite = pair[i];
        MapObject *object = sprite ? OverworldPokemon_GetObject(field, sprite->handle) : NULL;
        objects[i] = object;
        if (!object || (family ? !FamilyReady(field, sprite, object, player) : !CanParticipate(field, sprite, object))
            || (sprite->reaction == WILD_ACTIVITY_BRACE && (challenge || sprite->weatherTicks == 0))
            || (challenge && sprite->ownerMap != manager->mapID)
            || (challenge && !WildTerritory_Contains(&pair[0]->territory, MapObject_GetX(object), MapObject_GetZ(object)))) {
            EndMeeting(field, manager);
            return;
        }
    }
    MapObject *intruder = threat ? OverworldPokemon_GetObject(field, threat->handle) : NULL;
    if ((manager->threat && (!threat || !FamilyReady(field, threat, intruder, FALSE)))
        || (family && FamilyParent(manager, pair[1]) != pair[0]) || (player && PlayerDistance(field, objects[1]) > 6)) {
        EndMeeting(field, manager);
        return;
    }
    if (pair[0]->stepping || pair[1]->stepping || (threat && threat->stepping)) {
        return;
    }
    if (manager->raceDir && !manager->meeting.step) {
        for (int i = 0; i < 2; i++) {
            WildPath *path = &pair[i]->path;
            if (pair[i]->steps < path->length) {
                PathSearch search = { field, pair[i], objects[i], i ? GOAL_SWIM : GOAL_RIVER, .targetX = path->x, .targetZ = path->z };
                if (!TryPathStep(&search)) {
                    EndMeeting(field, manager);
                    return;
                }
            }
        }
        if (pair[0]->stepping || pair[1]->stepping) {
            return;
        }
        if (Abs(MapObject_GetX(objects[0]) - MapObject_GetX(objects[1])) + Abs(MapObject_GetZ(objects[0]) - MapObject_GetZ(objects[1])) != 1) {
            EndMeeting(field, manager);
            return;
        }
    }
    if (feeding) {
        WildNest *nest = &pair[0]->nest;
        if (nest->phase != WILD_NEST_REST || MapObject_GetX(objects[0]) != nest->x || MapObject_GetZ(objects[0]) != nest->z
            || (manager->meeting.step >= 2 && Abs(nest->x - MapObject_GetX(objects[1])) + Abs(nest->z - MapObject_GetZ(objects[1])) != 1)) {
            EndMeeting(field, manager);
            return;
        }
        if (!pair[0]->protectTicks && FamilyThreat(field, manager, pair[1], objects[1], nest)) {
            EndMeeting(field, manager);
            FindFamily(field, manager, FALSE);
            return;
        }
    }
    // A long cry or an answering neighbour may still have the sound channel.
    if (PortOptions_WildQuirks() && WildActivity_AwaitingCall(&manager->meeting) && Sound_IsPokemonCryPlaying()
        && manager->callWait++ < FrameTicks(45)) {
        return;
    }
    manager->callWait = 0;
    const WildActivityStep *step = WildActivity_Advance(&manager->meeting, FrameRate_Multiplier());
    if (step != NULL) {
        if (step->first == WILD_GESTURE_RACE) {
            if (!RaceStep(field, pair, objects, manager->raceDir - 1)) {
                EndMeeting(field, manager);
            }
            return;
        }
        if (feeding && step->second == WILD_GESTURE_HOP) {
            WildNest_Fed(&pair[0]->nest, pair[1]->rank, FrameRate_Multiplier());
        }
        if (manager->meeting.kind == WILD_ACTIVITY_SPAR && manager->meeting.step == 1 && PortOptions_WildQuirks()
            && pair[0]->species == SPECIES_MACHOP && pair[1]->species == SPECIES_MACHOP) {
            ShowBubble(field, pair[0], objects[0], FOLLOWER_EMOTE_ALERT, 22);
        }
        if (challenge && manager->meeting.step == 1) {
            pair[0]->challengeTicks = pair[1]->challengeTicks = FrameTicks(CHALLENGE_COOLDOWN);
        }
        if (protect && threat && manager->meeting.step == 1) {
            Gesture(field, threat, pair[1], WILD_GESTURE_FACE, WILD_EVENT_NONE);
        }
        if (protect && step->first == WILD_GESTURE_WARN) {
            MapObject *danger = player ? PlayerAvatar_GetMapObject(field->playerAvatar) : intruder;
            FaceObject(objects[0], danger);
            if (threat) {
                Gesture(field, threat, pair[0], WILD_GESTURE_YIELD, WILD_EVENT_NONE);
            }
        }
        Gesture(field, pair[0], pair[1], step->first, step->firstEvent);
        Gesture(field, pair[1], pair[0], step->second, step->secondEvent);
    } else if (manager->meeting.kind == WILD_ACTIVITY_NONE) {
        EndMeeting(field, manager);
    }
}

static void Alert(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    BOOL bold = sprite->temper == WILD_TEMPER_AGGRESSIVE;
    MapObject_TryFace(object, PlayerDirection(field, object));
    int warning = sprite->territory.turn ? GUARD_WARNING : 20;
    ShowBubble(field, sprite, object, FOLLOWER_EMOTE_ALERT, sprite->territory.turn ? warning : 24);
    if (bold) {
        Sound_PlayPokemonCry(Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_SPECIES, NULL),
            Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_FORM, NULL));
    }
    SetState(field, sprite, WILD_STATE_ALERTED, bold ? warning : 10);
    Signal(field, sprite, WILD_EVENT_ALARM, MapObject_GetX(object), MapObject_GetZ(object), FALSE);
    if (!bold) {
        ScatterHerd(field, manager, sprite->herd, 12);
    }
}

static BOOL UpdateStatue(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object, int distance)
{
    if (!sprite->statue || !PortOptions_WildQuirks() || !PortOptions_WildHabits()) {
        return FALSE;
    }
    if (sprite->species == SPECIES_SUDOWOODO && WildQuirks_Raining(sprite->weather) && MapHeader_IsOutdoors(sprite->ownerMap)) {
        if (!sprite->ranInRain && !sprite->ignoreTicks && sprite->age >= FrameTicks(30) && !Offscreen(field, object, 0)) {
            sprite->ranInRain = TRUE;
            Alert(field, manager, sprite, object);
            return TRUE;
        }
    } else {
        sprite->ranInRain = FALSE;
    }
    if (!KeepingStill(sprite)) {
        return FALSE;
    }
    if (manager->movingTicks && !manager->graceTicks && !sprite->ignoreTicks
        && distance <= (manager->runningTicks ? 4 : 2) && SameLevel(field, object)) {
        sprite->awakeTicks = FrameTicks(300);
        sprite->wanderTicks = FrameTicks(20);
        MapObject_TryFace(object, PlayerDirection(field, object));
        OverworldPokemon_Hop(field, sprite->handle);
        ShowBubble(field, sprite, object, FOLLOWER_EMOTE_ALERT, 24);
    }
    return TRUE;
}

static void UpdateLife(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object, int weather)
{
    sprite->cry = SPECIES_NONE;
    sprite->phase = (sprite->phase + 2 / FrameRate_Multiplier()) % 360;
    if (sprite->nestTicks > 0) {
        sprite->nestTicks--;
    }
    if (sprite->nest.feedTicks > 0) {
        sprite->nest.feedTicks--;
    }
    if (sprite->nest.berry && (!PortOptions_WildFeeding() || sprite->ownerMap != manager->mapID)) {
        sprite->nest.berry = 0;
    }
    if (sprite->tendTicks > 0) {
        sprite->tendTicks--;
    }
    if (sprite->protectTicks > 0) {
        sprite->protectTicks--;
    }
    if (sprite->challengeTicks > 0) {
        sprite->challengeTicks--;
    }
    if (sprite->attentionTicks > 0) {
        sprite->attentionTicks--;
    }
    if (sprite->stepping) {
        if (!sub_020656AC(object)) {
            return;
        }
        sprite->stepping = FALSE;
    }
    if (MapObject_IsMovementPaused(object)) {
        return;
    }
    if (sprite->awakeTicks > 0 && (!sprite->statue || (!sprite->solo.kind && !InMeeting(manager, sprite)))) {
        sprite->awakeTicks--;
    }
    if (sprite->ignoreTicks > 0) {
        sprite->ignoreTicks--;
    }
    if (sprite->stateTicks > 0) {
        sprite->stateTicks--;
    }
    UpdateWeather(manager, sprite, weather);
    UpdateTerritory(field, sprite, object);
    int distance = PlayerDistance(field, object);
    switch (sprite->state) {
    case WILD_STATE_ASLEEP:
        if (!IsBedtime(field, sprite)
            || (manager->runningTicks > 0 && distance <= WAKE_DISTANCE && LCRNG_RandMod(FrameTicks(20)) == 0)) {
            WakeUp(field, sprite, object);
        } else if (sprite->stateTicks == 0) {
            ShowBubble(field, sprite, object, FOLLOWER_EMOTE_ASLEEP, 75);
            sprite->stateTicks = FrameTicks(120 + LCRNG_RandMod(60));
        }
        break;
    case WILD_STATE_IDLE:
    case WILD_STATE_SEEKING_SHELTER:
    case WILD_STATE_SHELTERED:
    case WILD_STATE_FORAGING:
    case WILD_STATE_PLAYING:
    case WILD_STATE_EXCURSION:
        if (sprite->state == WILD_STATE_IDLE && UpdateStatue(field, manager, sprite, object, distance)) {
            break;
        }
        if (NoticesPlayer(field, manager, sprite, object, distance)) {
            Alert(field, manager, sprite, object);
        } else if (sprite->state == WILD_STATE_EXCURSION) {
            UpdateExcursion(field, sprite, object);
        } else if (sprite->state == WILD_STATE_PLAYING) {
            UpdatePlay(field, manager, sprite, object);
        } else if (sprite->state == WILD_STATE_FORAGING) {
            UpdateForager(field, manager, sprite, object);
        } else if (sprite->awakeTicks == 0 && distance > WAKE_DISTANCE && IsBedtime(field, sprite)) {
            if (sprite->state == WILD_STATE_IDLE && sprite->nest.layers && sprite->reaction != WILD_ACTIVITY_BRACE
                && (MapObject_GetX(object) != sprite->nest.x || MapObject_GetZ(object) != sprite->nest.z)
                && StepToNest(field, sprite, object)) {
                WildNest_Recall(&sprite->nest);
                break;
            }
            FallAsleep(field, sprite, object);
        } else if (sprite->state != WILD_STATE_IDLE) {
            UpdateShelter(field, manager, sprite, object);
        } else if (!InMeeting(manager, sprite) && !UpdateNest(field, sprite, object) && !UpdateSoloActivity(field, manager, sprite, object)
            && !FollowHerd(field, manager, sprite, object)) {
            if (!sprite->territory.turn) {
                Wander(field, sprite, object);
            } else if (sprite->reaction != WILD_ACTIVITY_BRACE) {
                Patrol(field, sprite, object);
            }
        }
        break;
    case WILD_STATE_TRAVELLING:
        if (NoticesPlayer(field, manager, sprite, object, distance)) {
            Alert(field, manager, sprite, object);
        } else if (sprite->reaction == WILD_ACTIVITY_BRACE && sprite->weatherTicks == 0) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        } else if (MapObject_GetX(object) == sprite->targetX && MapObject_GetZ(object) == sprite->targetZ) {
            if (sprite->waterDir >= 0) {
                MapObject_TryFace(object, sprite->waterDir);
                SetState(field, sprite, WILD_STATE_DRINKING, DRINK_TICKS + LCRNG_RandMod(DRINK_TICKS));
                sprite->sipTicks = FrameTicks(20 + LCRNG_RandMod(20));
            } else {
                sprite->anchorX = sprite->targetX;
                sprite->anchorZ = sprite->targetZ;
                sprite->habitat = TerrainCollisionManager_GetTileBehavior(field, sprite->anchorX, sprite->anchorZ);
                SetState(field, sprite, WILD_STATE_IDLE, 0);
            }
        } else if (sprite->wanderTicks > 0) {
            sprite->wanderTicks--;
        } else if (sprite->stateTicks == 0) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        } else if (!StepToward(field, sprite, object, sprite->targetX, sprite->targetZ, MOVEMENT_ACTION_WALK_SLOW_NORTH)) {
            // Waits for the way to clear, but not for long.
            int left = sprite->stateTicks > FrameTicks(80) ? sprite->stateTicks - FrameTicks(80) : 0;
            sprite->wanderTicks = FrameTicks(10);
            if (left > 0 && sprite->waterDir >= 0) {
                GoDrink(field, sprite, object, sprite->targetX, sprite->targetZ, 3); // maybe its spot was taken
            }
            sprite->stateTicks = left;
            StepAround(field, sprite, object);
        }
        break;
    case WILD_STATE_DRINKING:
        if (NoticesPlayer(field, manager, sprite, object, distance)) {
            Alert(field, manager, sprite, object);
        } else if (sprite->reaction == WILD_ACTIVITY_BRACE && sprite->weatherTicks == 0) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        } else if (sprite->stateTicks == 0) {
            SetState(field, sprite, sprite->herd != 0 && HerdLeader(manager, sprite->herd) != sprite ? WILD_STATE_IDLE : WILD_STATE_RETURNING, 0);
        } else if (--sprite->sipTicks <= 0) {
            sprite->sipTicks = FrameTicks(OVERWORLD_POKEMON_SIP_TICKS);
            OverworldPokemon_Sip(field, sprite->handle);
            if (!Offscreen(field, object, 0) && FieldEffectManager_HasRenderer(field->fieldEffMan, FIELD_EFFECT_RENDERER_15)) {
                ov5_021F331C(object, WATER_RING_AHEAD + sprite->waterDir);
            }
        }
        break;
    case WILD_STATE_ALERTED:
        if (sprite->territory.turn && !CanChase(field, manager, sprite, object)) {
            HideBubble(sprite);
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
            sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
            break;
        }
        if (sprite->stateTicks > 0) {
            break;
        }
        if (sprite->temper == WILD_TEMPER_AGGRESSIVE) {
            SetState(field, sprite, WILD_STATE_CHASING, CHASE_TICKS);
        } else if (!TryTeleport(field, sprite, object)) {
            SetState(field, sprite, WILD_STATE_FLEEING, 0);
        }
        break;
    case WILD_STATE_FLEEING:
        if (sprite->temper != WILD_TEMPER_TIMID && sprite->steps >= HERD_SCATTER_STEPS) {
            SetState(field, sprite, WILD_STATE_IDLE, 0);
            sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
            if (HabitatTile(field, MapObject_GetX(object), MapObject_GetZ(object), TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap)) {
                sprite->anchorX = MapObject_GetX(object);
                sprite->anchorZ = MapObject_GetZ(object);
                sprite->habitat = TerrainCollisionManager_GetTileBehavior(field, sprite->anchorX, sprite->anchorZ);
            } else {
                SetState(field, sprite, WILD_STATE_RETURNING, 0);
            }
        } else if (sprite->steps >= FLEE_STEPS
            || (sprite->steps >= FLEE_STEPS / 2 && HabitatTile(field, MapObject_GetX(object), MapObject_GetZ(object), TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap))) {
            LeaveSprite(field, sprite, object);
        } else if (StepAway(field, sprite, object)) {
            sprite->steps++;
        } else {
            // Cornered. It gives in, and the player can catch up with it.
            ShowBubble(field, sprite, object, FOLLOWER_EMOTE_SWEAT, 60);
            MapObject_TryFace(object, PlayerDirection(field, object));
            SetState(field, sprite, WILD_STATE_RETURNING, 60);
            sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
        }
        break;
    case WILD_STATE_CHASING:
        if (sprite->stateTicks == 0 || distance > CHASE_GIVE_UP || !CanChase(field, manager, sprite, object)) {
            ShowBubble(field, sprite, object, FOLLOWER_EMOTE_SILENT, 45);
            SetState(field, sprite, WILD_STATE_RETURNING, 45);
            sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
        } else if (distance > 0 && !StepToward(field, sprite, object, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar), MOVEMENT_ACTION_WALK_NORMAL_NORTH)) {
            // Something is in the way: it loses interest five times as fast.
            sprite->stateTicks = sprite->stateTicks > 4 ? sprite->stateTicks - 4 : 0;
        }
        break;
    case WILD_STATE_RETURNING:
        if (sprite->stateTicks > 0) {
            break;
        }
        if (MapObject_GetX(object) == sprite->anchorX && MapObject_GetZ(object) == sprite->anchorZ) {
            SetState(field, sprite, WILD_STATE_IDLE, 0);
        } else if (sprite->nest.berry ? StepToNest(field, sprite, object)
                                      : StepToward(field, sprite, object, sprite->anchorX, sprite->anchorZ, MOVEMENT_ACTION_WALK_NORMAL_NORTH)) {
            sprite->steps = 0;
        } else if (sprite->steps < RETURN_PATIENCE) {
            // Maybe another one is only passing by.
            sprite->steps++;
            sprite->stateTicks = FrameTicks(15);
        } else if (sprite->nest.berry) {
            // Give up the delivery and use the ordinary route back to the patch.
            sprite->nest.berry = 0;
            sprite->steps = 0;
        } else {
            if (HabitatTile(field, MapObject_GetX(object), MapObject_GetZ(object), TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap)) {
                // This patch is as good as the old one.
                sprite->anchorX = MapObject_GetX(object);
                sprite->anchorZ = MapObject_GetZ(object);
                sprite->habitat = TerrainCollisionManager_GetTileBehavior(field, sprite->anchorX, sprite->anchorZ);
            } else if (!Pokemon_IsShiny(&sprite->encounter.mons[0]) && sprite->track == 0) {
                LeaveSprite(field, sprite, object);
            }
        }
        break;
    }
}
#endif

static BOOL ShowWild(FieldSystem *field, WildSprite *sprite, int slot, u16 zone, int x, int y, int z);

#ifdef SDK_PORT
static BOOL PlaceVisitor(FieldSystem *field, WildSprite *sprite, int slot, u16 zone, WildEncounters *table, int x, int z, u16 species, u8 level)
{
    BOOL water = TileBehavior_IsSurfable(TerrainCollisionManager_GetTileBehavior(field, x, z));
    return WildEncounters_GenerateSpecies(field, table, species, WildVisitors_Level(field, table, water, species, level), &sprite->encounter)
        && ShowWild(field, sprite, slot, zone, x, MapObject_GetY(PlayerAvatar_GetMapObject(field->playerAvatar)), z);
}

// One of the visitors, by their odds against the table's; SPECIES_NONE for the table.
static u16 RollVisitor(const WildVisitors *visitors)
{
    int total = 100;
    for (int i = 0; i < visitors->count; i++) {
        total += visitors->odds[i];
    }
    int roll = LCRNG_RandMod(total);
    BOOL only = visitors->count != 0 && visitors->odds[0] == 255; // PLATINUM_DEBUG_VISITORS
    if (only) {
        return visitors->species[roll % visitors->count];
    }
    for (int i = 0; i < visitors->count; i++) {
        roll -= visitors->odds[i];
        if (roll < 0) {
            return visitors->species[i];
        }
    }
    return SPECIES_NONE;
}
#endif

// A new wild Pokemon of this tile and zone; species as in WildEncounters_GenerateVisiblePokemon.
static BOOL PlaceWild(FieldSystem *field, WildSprite *sprite, int slot, u16 zone, WildEncounters *table, int x, int z, u16 species)
{
    if (!WildEncounters_GenerateVisiblePokemon(field, x, z, zone, table, species, &sprite->encounter)) {
        return FALSE;
    }
    // A roamer is a single persistent Pokemon, never multiple copies of it.
    if (sprite->encounter.battleType & BATTLE_TYPE_ROAMER) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            WildSprite *other = &field->overworldEncounters->sprites[i];
            if (other->handle != 0 && (other->encounter.battleType & BATTLE_TYPE_ROAMER)) {
                return FALSE;
            }
        }
    }
#ifdef SDK_PORT
    DEBUG_OverrideVisibleWild(&sprite->encounter.mons[0], slot);
#endif
    return ShowWild(field, sprite, slot, zone, x, MapObject_GetY(PlayerAvatar_GetMapObject(field->playerAvatar)), z);
}

static BOOL ShowWild(FieldSystem *field, WildSprite *sprite, int slot, u16 zone, int x, int y, int z)
{
    Pokemon *mon = &sprite->encounter.mons[0];
    OverworldPokemonSpawn spawn = {
        .appearance = {
            .species = Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL),
            .form = Pokemon_GetValue(mon, MON_DATA_FORM, NULL),
            .gender = Pokemon_GetGender(mon),
            .shiny = Pokemon_IsShiny(mon),
        },
        .ownerMap = zone,
        .ownerID = slot,
        .x = x,
        .y = y,
        .z = z,
        .direction = LCRNG_RandMod(4),
        .movementType = MOVEMENT_TYPE_NONE,
        // The behaviour below keeps it in its patch.
        .rangeX = -1,
        .rangeZ = -1,
        .role = OVERWORLD_POKEMON_WILD,
    };
    sprite->handle = OverworldPokemon_Spawn(field, &spawn);
    if (sprite->handle == 0) {
        return FALSE;
    }
    sprite->anchorX = x;
    sprite->anchorZ = z;
    sprite->ownerMap = zone;
    sprite->habitat = TerrainCollisionManager_GetTileBehavior(field, x, z);
    sprite->wanderTicks = FrameTicks(30 + LCRNG_RandMod(60));
#ifdef SDK_PORT
    BeginLife(field, sprite);
#endif
    return TRUE;
}

#ifdef SDK_PORT
static int AcrossShoreLimit(void)
{
    int limit = PortOptions_OverworldEncounterLimit() / 4;
    return limit < 2 ? 2 : limit;
}

static int CountAcrossShore(const OverworldEncounterManager *manager, BOOL surfing)
{
    int count = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        count += manager->sprites[i].handle != 0 && TileBehavior_IsSurfable(manager->sprites[i].habitat) != surfing;
    }
    return count;
}
#endif

static BOOL Spawn(FieldSystem *field, WildSprite *sprite, int slot)
{
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    BOOL surfing = PlayerAvatar_GetPlayerState(field->playerAvatar) == PLAYER_AVATAR_SURFING;
    BOOL water = surfing;
    if (MapObject_IsStatusOnElevatedBridge(player)) {
        return FALSE;
    }
#ifdef SDK_PORT
    if (PortOptions_LivingWorld() && LCRNG_RandMod(100) < ACROSS_SHORE_ODDS && CountAcrossShore(field->overworldEncounters, surfing) < AcrossShoreLimit()) {
        water = !surfing;
    }
#endif
    for (int attempt = 0; attempt < 12; attempt++) {
        int dx = (int)LCRNG_RandMod(15) - 7;
        int dz = (int)LCRNG_RandMod(9) - 4;
        int facing = PlayerAvatar_GetFacingDir(field->playerAvatar);
        int close = surfing ? 3 : 1;
        // Avoid materializing a battle directly in the player's running line.
        if ((Abs(dx) <= close && Abs(dz) <= close)
            || (dx == 0 && dz * MapObject_GetDzFromDir(facing) > 0)
            || (dz == 0 && dx * MapObject_GetDxFromDir(facing) > 0)) {
            continue;
        }
        int x = MapObject_GetX(player) + dx, z = MapObject_GetZ(player) + dz;
        // Tiles across a zone border spawn from that zone's table, so grass
        // in sight is populated whichever zone the player stands in.
        u16 zone = TileZone(field, x, z);
        WildEncounters *table = ZoneEncounters(field, field->overworldEncounters, zone);
        if (table == NULL || !HabitatTile(field, x, z, water, zone)
            || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(player), x, z, NULL)
            || sub_02063F00(player, x, MapObject_GetY(player), z)) {
            continue;
        }
        // Player collision exempts followers and wild sprites.
        if (!TileFree(field, NULL, x, z, MapObject_GetY(player))) {
            continue;
        }
#ifdef SDK_PORT
        sprite->placeholder = Nuzlocke_IsActive() && Nuzlocke_MapCounts(zone);
        if (sprite->placeholder) {
            // Any species of the table loads the actor; it is never shown.
            memset(&sprite->encounter, 0, sizeof(sprite->encounter));
            u16 species = water ? table->surfEncounters.encounters[0].species : table->grassEncounters.encounters[0].species;
            OverworldPokemonSpawn spawn = {
                .appearance = { .species = species != 0 ? species : SPECIES_BIDOOF },
                .ownerMap = zone,
                .ownerID = slot,
                .x = x,
                .y = MapObject_GetY(player),
                .z = z,
                .direction = LCRNG_RandMod(4),
                .movementType = MOVEMENT_TYPE_NONE,
                .rangeX = 2,
                .rangeZ = 2,
                .role = OVERWORLD_POKEMON_WILD,
                .hidden = TRUE,
            };
            sprite->handle = OverworldPokemon_Spawn(field, &spawn);
            if (OverworldPokemon_GetObject(field, sprite->handle) == NULL) {
                memset(sprite, 0, sizeof(*sprite));
                return FALSE;
            }
            sprite->anchorX = x;
            sprite->anchorZ = z;
            sprite->ownerMap = zone;
            sprite->habitat = TerrainCollisionManager_GetTileBehavior(field, x, z);
            sprite->markerTicks = 1;
            return TRUE;
        }
#endif
#ifdef SDK_PORT
        if (field->overworldEncounters->context == 0) {
            WildVisitors visitors;
            WildVisitors_Now(field, zone, table, water, &visitors);
            u16 visitor = RollVisitor(&visitors);
            if (visitor != SPECIES_NONE) {
                return PlaceVisitor(field, sprite, slot, zone, table, x, z, visitor, visitors.level);
            }
        }
#endif
        return PlaceWild(field, sprite, slot, zone, table, x, z, SPECIES_NONE);
    }
    return FALSE;
}

// At the spawn limit, new spawns get room by retiring the farthest offscreen
// sprite of another zone (left behind, or populating a neighbor's grass).
static int FindForeignSprite(FieldSystem *field, OverworldEncounterManager *manager)
{
    int best = -1, bestDistance = -1;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (object == NULL || sprite->ownerMap == field->location->mapHeaderID || !Offscreen(field, object, 0)) {
            continue;
        }
        int distance = Abs(MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar))
            + Abs(MapObject_GetZ(object) - PlayerAvatar_GetZPos(field->playerAvatar));
        if (distance > bestDistance) {
            best = i;
            bestDistance = distance;
        }
    }
    return best;
}

static BOOL LeftBehind(FieldSystem *field, OverworldEncounterManager *manager, const WildSprite *sprite, MapObject *object)
{
    if (sprite->herd == 0) {
        return Offscreen(field, object, CULL_MARGIN);
    }
    // A herd goes as a whole, or it would be incomplete when the player turns around.
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY && !Offscreen(field, object, 2 * HERD_CULL_MARGIN); i++) {
        MapObject *mate = manager->sprites[i].herd == sprite->herd ? OverworldPokemon_GetObject(field, manager->sprites[i].handle) : NULL;
        if (mate != NULL && !Offscreen(field, mate, HERD_CULL_MARGIN)) {
            return FALSE;
        }
    }
    return Offscreen(field, object, HERD_CULL_MARGIN);
}

#ifdef SDK_PORT
static BOOL HerdIsHere(OverworldEncounterManager *manager, u32 herd)
{
    for (int i = 0; i < SPOOKED_HERDS; i++) {
        if (manager->spookedHerds[i] == herd) {
            return TRUE;
        }
    }
    return HerdLeader(manager, herd) != NULL;
}

static u32 HerdKey(FieldSystem *field, int cellX, int cellZ)
{
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    int map = field->location->mapHeaderID;
    return WildHerd_Key(WorldSeed_Current(field->saveData), MapHeader_IsOnMainMatrix(map) ? 0 : map, cellX, cellZ,
        WildHerd_TimeBlock(RTC_ConvertDateToDay(&now->date), now->time.hour));
}

// Herds leave room for loners and swimmers: at most five eighths of the limit are in one. A herd
// that is out of sight gives way to the next.
static BOOL HerdFits(FieldSystem *field, OverworldEncounterManager *manager, int size, int limit)
{
    int members = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        members += manager->sprites[i].handle != 0 && manager->sprites[i].herd != 0;
    }
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY && members + size > limit * 5 / 8; i++) {
        u32 herd = manager->sprites[i].handle != 0 ? manager->sprites[i].herd : 0;
        BOOL seen = FALSE;
        for (int j = 0; herd != 0 && j < OVERWORLD_ENCOUNTER_CAPACITY; j++) {
            WildSprite *mate = &manager->sprites[j];
            MapObject *object = mate->herd == herd ? OverworldPokemon_GetObject(field, mate->handle) : NULL;
            seen |= object != NULL && (!Offscreen(field, object, 0) || Pokemon_IsShiny(&mate->encounter.mons[0]));
        }
        for (int j = 0; herd != 0 && !seen && j < OVERWORLD_ENCOUNTER_CAPACITY; j++) {
            if (manager->sprites[j].handle != 0 && manager->sprites[j].herd == herd) {
                RemoveSprite(field, &manager->sprites[j]);
                members--;
            }
        }
    }
    return members + size <= limit * 5 / 8;
}

// Makes room for a herd: loners offscreen first, then ones that have been around a while.
static int MakeRoom(FieldSystem *field, OverworldEncounterManager *manager, int size, int limit)
{
    for (int pass = 0; pass < 3; pass++) {
        int count = 0;
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            count += manager->sprites[i].handle != 0;
        }
        for (int i = 0; pass < 2 && i < OVERWORLD_ENCOUNTER_CAPACITY && count + size > limit; i++) {
            WildSprite *sprite = &manager->sprites[i];
            MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
            if (object == NULL || sprite->placeholder || sprite->herd != 0 || sprite->track != 0 || (sprite->encounter.battleType & BATTLE_TYPE_ROAMER)
                || Pokemon_IsShiny(&sprite->encounter.mons[0]) || PlayerDistance(field, object) <= 2) {
                continue;
            }
            if (pass == 0 && Offscreen(field, object, 0)) {
                RemoveSprite(field, sprite);
                count--;
            } else if (pass == 1 && sprite->state == WILD_STATE_IDLE && !sprite->stepping && sprite->age > FrameTicks(10 * 30)) {
                LeaveSprite(field, sprite, object);
                count--;
            }
        }
        if (count + size <= limit) {
            return size;
        }
        size = pass == 2 ? limit - count : size;
    }
    return size;
}

static WildSprite *FreeSprite(OverworldEncounterManager *manager, int *slot)
{
    for (*slot = 0; *slot < OVERWORLD_ENCOUNTER_CAPACITY; (*slot)++) {
        if (manager->sprites[*slot].handle == 0) {
            return &manager->sprites[*slot];
        }
    }
    return NULL;
}

static BOOL PlaceHerd(FieldSystem *field, OverworldEncounterManager *manager, u32 key, u16 zone, WildEncounters *table, int homeX, int homeZ, int limit)
{
    u16 species[MAX_GRASS_ENCOUNTERS + WILD_VISITOR_MAX], leader, member;
    u8 odds[MAX_GRASS_ENCOUNTERS + WILD_VISITOR_MAX];
    BOOL water = TileBehavior_IsSurfable(TerrainCollisionManager_GetTileBehavior(field, homeX, homeZ));
    int count = WildEncounters_ListVisible(field, zone, table, water, species, odds);
    WildVisitors visitors;
    WildVisitors_Now(field, zone, table, water, &visitors);
    if (visitors.count != 0 && visitors.odds[0] == 255) {
        count = 0; // PLATINUM_DEBUG_VISITORS
    }
    for (int i = 0; i < visitors.count; i++) {
        species[count + i] = visitors.species[i];
        odds[count + i] = visitors.odds[i];
    }
    count += visitors.count;
    // At most half of what may be visible.
    int size = WildHerd_Size(key, limit / 2);
    if (size == 0 || !WildHerd_ChooseSpecies(key, species, odds, count, &leader, &member)) {
        return FALSE;
    }
    if (!HerdFits(field, manager, size, limit)) {
        return FALSE;
    }
    size = MakeRoom(field, manager, size, limit);
    if (size < WILD_HERD_MIN) {
        return FALSE;
    }
    BOOL visiting = FALSE;
    for (int i = 0; i < visitors.count; i++) {
        visiting |= visitors.species[i] == member;
    }
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    WildSprite *adult = NULL;
    int placed = 0;
    // Around the home, nearest first.
    for (int ring = 0; ring <= 4 && placed < size; ring++) {
        for (int dz = -ring; dz <= ring && placed < size; dz++) {
            for (int dx = -ring; dx <= ring && placed < size; dx++) {
                int x = homeX + dx, z = homeZ + dz, slot;
                WildSprite *sprite = FreeSprite(manager, &slot);
                if (Abs(dx) + Abs(dz) != ring || sprite == NULL || !HabitatTile(field, x, z, water, zone)
                    || (Abs(x - MapObject_GetX(player)) <= 2 && Abs(z - MapObject_GetZ(player)) <= 2)
                    || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(player), x, z, NULL)
                    || !TileFree(field, NULL, x, z, MapObject_GetY(player))) {
                    continue;
                }
                sprite->herd = key;
                sprite->rank = placed;
                if (visiting ? !PlaceVisitor(field, sprite, slot, zone, table, x, z, member, visitors.level)
                             : !PlaceWild(field, sprite, slot, zone, table, x, z, placed == 0 ? leader : member)) {
                    memset(sprite, 0, sizeof(*sprite));
                    continue;
                }
                sprite->thirsty = WildHerd_Drinks(key);
                if (placed != 0) {
                    if (!adult->special && !sprite->special && WildHerd_IsYoung(adult->species, sprite->species)) {
                        sprite->parent = adult->handle;
                    }
                    sprite->tripTicks = 0; // joins the leader's next drink at once
                } else {
                    adult = sprite;
                    if (sprite->thirsty) {
                        sprite->tripTicks = FrameTicks(30); // once all of them stand
                    }
                }
                placed++;
            }
        }
    }
    return placed != 0;
}

// Whoever left the footprints waits at their end.
static void SpawnTracked(FieldSystem *field, OverworldEncounterManager *manager, int limit)
{
    if (limit == 0 || manager->context != 0) {
        return;
    }
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    for (int i = 0; i < WILD_TRACK_TRAILS; i++) {
        const WildTrail *trail = WildTracks_Get(i);
        if (trail == NULL || WildTracks_IsFound(trail->key)
            || Abs(trail->endX - MapObject_GetX(player)) > ViewHalfWidth() + 1 || Abs(trail->endZ - MapObject_GetZ(player)) > VIEW_HALF_HEIGHT + 1
            || !LoadedTile(field, trail->endX, trail->endZ, trail->map)) {
            continue;
        }
        BOOL here = FALSE;
        for (int j = 0; j < OVERWORLD_ENCOUNTER_CAPACITY; j++) {
            here |= manager->sprites[j].track == trail->key;
        }
        int slot, y = (int)(trail->prints[trail->count - 1].y / 8);
        if (here || (Nuzlocke_IsActive() && Nuzlocke_MapCounts(trail->map)) || !TileFree(field, NULL, trail->endX, trail->endZ, y)) {
            continue;
        }
        // It comes even if the herds leave no room: nobody should follow tracks to nothing.
        MakeRoom(field, manager, 1, limit);
        WildEncounters *table = ZoneEncounters(field, manager, trail->map);
        WildSprite *sprite = FreeSprite(manager, &slot);
        if (table == NULL || sprite == NULL || !WildEncounters_GenerateSpecies(field, table, trail->species, trail->level, &sprite->encounter)) {
            continue;
        }
        sprite->track = trail->key;
        if (!ShowWild(field, sprite, slot, trail->map, trail->endX, y, trail->endZ)) {
            memset(sprite, 0, sizeof(*sprite));
        }
    }
}

// A cheap look around for FindShore, which searches once the herd is there.
static BOOL NearFreshWater(FieldSystem *field, int x, int z, u16 zone)
{
    for (int distance = 1; distance < SHORE_RADIUS; distance++) {
        for (int dir = 0; dir < 9; dir++) {
            int waterX = x + (dir % 3 - 1) * distance, waterZ = z + (dir / 3 - 1) * distance;
            if (LoadedTile(field, waterX, waterZ, zone) && FreshWater(TerrainCollisionManager_GetTileBehavior(field, waterX, waterZ), zone)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static void SpawnHerds(FieldSystem *field, OverworldEncounterManager *manager, int limit)
{
    if (manager->herdTicks > 0) {
        manager->herdTicks--;
        return;
    }
    manager->herdTicks = FrameTicks(HERD_TICKS);
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    // Caves are too narrow for a crowd.
    if (limit / 2 < WILD_HERD_MIN || manager->context != 0 || MapHeader_IsCave(field->location->mapHeaderID)
        || MapObject_IsStatusOnElevatedBridge(player)) {
        return;
    }
    int playerX = MapObject_GetX(player), playerZ = MapObject_GetZ(player);
    int rangeX = ViewHalfWidth() + 1, rangeZ = VIEW_HALF_HEIGHT + 1;
    for (int cellZ = (playerZ - rangeZ) >> 4; cellZ <= (playerZ + rangeZ) >> 4; cellZ++) {
        for (int cellX = (playerX - rangeX) >> 4; cellX <= (playerX + rangeX) >> 4; cellX++) {
            u32 key = HerdKey(field, cellX, cellZ);
            if (key == 0 || HerdIsHere(manager, key)) {
                continue;
            }
            // Herds that drink live by the water if the cell has any: the first round only takes such homes.
            int rounds = WildHerd_Drinks(key) ? 2 : 1;
            for (int attempt = 0; attempt < WILD_HERD_HOME_TRIES * rounds; attempt++) {
                BOOL thirsty = rounds == 2 && attempt < WILD_HERD_HOME_TRIES;
                int x, z;
                WildHerd_HomeTile(key, cellX, cellZ, attempt % WILD_HERD_HOME_TRIES, &x, &z);
                if (x < 0 || z < 0 || x > 0x7FFF || z > 0x7FFF
                    || !LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, x, z, NULL)) {
                    break; // its home may be there; wait until it is loaded
                }
                u16 zone = TileZone(field, x, z);
                WildEncounters *table = ZoneEncounters(field, manager, zone);
                if (table == NULL || (!HabitatTile(field, x, z, FALSE, zone) && (thirsty || !HabitatTile(field, x, z, TRUE, zone)))
                    || (thirsty && !NearFreshWater(field, x, z, zone))) {
                    continue;
                }
                int dx = Abs(x - playerX), dz = Abs(z - playerZ);
                if (dx > rangeX || dz > rangeZ || (dx <= 3 && dz <= 3) || (Nuzlocke_IsActive() && Nuzlocke_MapCounts(zone))
                    || TerrainCollisionManager_WillMapObjectCollide(field, MapObject_GetPos(player), x, z, NULL)) {
                    break;
                }
                if (PlaceHerd(field, manager, key, zone, table, x, z, limit)) {
                    return;
                }
                break;
            }
        }
    }
}
#endif

void OverworldEncounters_Update(FieldSystem *field)
{
    if (!Allowed(field)) {
        OverworldEncounters_Clear(field);
        return;
    }
    // Radar continues to use its original shaking-patch encounters. Clear
    // ordinary sprites while it is active so they cannot interrupt a chain.
    if (GetRadarChainActive(field->chain)) {
        OverworldEncounters_Clear(field);
        return;
    }
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager == NULL) {
        manager = Heap_Alloc(HEAP_ID_FIELD2, sizeof(*manager));
        if (manager == NULL) {
            return;
        }
        memset(manager, 0, sizeof(*manager));
        field->overworldEncounters = manager;
        manager->mapID = -1;
        manager->activitySeed = LCRNG_GetSeed();
        manager->meetingTicks = FrameTicks(90);
        manager->forageTicks = FrameTicks(75);
        manager->playTicks = FrameTicks(54);
        for (int i = 0; i < ZONE_TABLE_CACHE_SIZE; i++) {
            manager->tables[i].mapID = -1;
        }
        manager->context = Context(field);
        manager->graceTicks = FrameTicks(BATTLE_GRACE_TICKS);
    }
    if (manager->context != Context(field)) {
        OverworldEncounters_Clear(field);
        manager->context = Context(field);
    }
#ifdef SDK_PORT
    // An area's first encounter happened (or the first balls arrived): its
    // spawns come back as real Pokemon, or as placeholders.
    if (manager->nuzlockeVersion != Nuzlocke_AreaVersion()) {
        OverworldEncounters_Clear(field);
        manager->nuzlockeVersion = Nuzlocke_AreaVersion();
    }
#endif
    if (manager->mapID != field->location->mapHeaderID) {
        // Zone ownership of tiles is only known on the main matrix; elsewhere
        // a zone change still starts over.
        if (!MapHeader_IsOnMainMatrix(field->location->mapHeaderID)) {
            OverworldEncounters_Clear(field);
        }
        // Roamers relocate on every zone change, so a sprite left behind no
        // longer matches the roamer's saved route. Ordinary sprites remain.
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            WildSprite *sprite = &manager->sprites[i];
            if (sprite->handle != 0 && (sprite->encounter.battleType & BATTLE_TYPE_ROAMER)) {
                RemoveSprite(field, sprite);
            }
        }
        manager->mapID = field->location->mapHeaderID;
    }
#ifdef SDK_PORT
    UpdateBubbles(field, manager);
#endif
    if (!Active(field) || Paused(field)) {
        return;
    }
    if (manager->graceTicks > 0) {
        manager->graceTicks--;
    }
#ifdef SDK_PORT
    TrackPlayer(field, manager);
    if (!PortOptions_WildNesting()) {
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            manager->sprites[i].nest = (WildNest) { 0 };
        }
    }
    if (PortOptions_WildFamilies() && manager->movingTicks && !manager->graceTicks && manager->meeting.kind != WILD_ACTIVITY_PROTECT
        && SpecialEncounter_RepelStepsEmpty(SaveData_GetSpecialEncounters(field->saveData))) {
        FindFamily(field, manager, TRUE);
    }
    int weather = PortOptions_WildWeather() ? FieldOverworldState_GetWeather(SaveData_GetFieldOverworldState(field->saveData))
                                            : OVERWORLD_WEATHER_CLEAR;
#endif
    int count = 0, freeSlot = -1;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        if (object != NULL) {
            int dx = Abs(MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar));
            int dz = Abs(MapObject_GetZ(object) - PlayerAvatar_GetZPos(field->playerAvatar));
            sprite->age++;
            BOOL expired = sprite->age > FrameTicks(45 * 30)
                && sprite->herd == 0 && sprite->track == 0 && (sprite->placeholder || !Pokemon_IsShiny(&sprite->encounter.mons[0])) && dx + dz > 2;
#ifdef SDK_PORT
            if (expired && !sprite->placeholder && PortOptions_LivingWorld() && !Offscreen(field, object, 0)) {
                // In plain view it leaves through the grass, once it is done with what it is doing.
                expired = FALSE;
                if ((sprite->state == WILD_STATE_IDLE || sprite->state == WILD_STATE_SHELTERED)
                    && !sprite->stepping && !InMeeting(manager, sprite) && sprite->solo.kind == WILD_ACTIVITY_NONE) {
                    LeaveSprite(field, sprite, object);
                    continue;
                }
            }
#endif
            if (expired || LeftBehind(field, manager, sprite, object)
                || !LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, MapObject_GetX(object), MapObject_GetZ(object), NULL)) {
                RemoveSprite(field, sprite);
                object = NULL;
            }
        }
        if (object == NULL) {
            // Includes actors reclaimed by authored map events.
            HideBubble(sprite);
            memset(sprite, 0, sizeof(*sprite));
            freeSlot = i;
        } else {
            count++;
#ifdef SDK_PORT
            if (sprite->placeholder) {
                UpdateMarker(field, sprite, object);
                continue;
            }
            // A visitor may be several tiles outside its grass when the setting changes.
            if ((sprite->state == WILD_STATE_FORAGING || sprite->state == WILD_STATE_PLAYING || sprite->state == WILD_STATE_EXCURSION)
                && !PortOptions_LivingWorld()) {
                SetState(field, sprite, WILD_STATE_RETURNING, 0);
            }
            if (PortOptions_LivingWorld() || sprite->state == WILD_STATE_RETURNING) {
                UpdateLife(field, manager, sprite, object, weather);
                continue;
            }
            UpdateTerritory(field, sprite, object);
            if (sprite->state == WILD_STATE_SEEKING_SHELTER || sprite->state == WILD_STATE_SHELTERED) {
                sprite->anchorX = MapObject_GetX(object);
                sprite->anchorZ = MapObject_GetZ(object);
            }
            sprite->weather = OVERWORLD_WEATHER_CLEAR;
            sprite->weatherTicks = 0;
            sprite->reaction = WILD_ACTIVITY_NONE;
            if (sprite->state != WILD_STATE_IDLE || sprite->solo.kind != WILD_ACTIVITY_NONE) {
                SetState(field, sprite, WILD_STATE_IDLE, 0); // the setting was turned off
            }
#endif
            Wander(field, sprite, object);
        }
    }
    int spawnLimit = OVERWORLD_ENCOUNTER_DEFAULT_COUNT;
#ifdef SDK_PORT
    FindPlay(field, manager);
    FindForager(field, manager);
    UpdateMeeting(field, manager);
    DispatchEvent(field, manager);
    spawnLimit = PortOptions_OverworldEncounterLimit();
    if (PortOptions_LivingWorld()) {
        WildTracks_Update(field, ViewHalfWidth() + 2, VIEW_HALF_HEIGHT + 3);
        SpawnTracked(field, manager, spawnLimit);
        SpawnHerds(field, manager, spawnLimit);
        count = 0;
        freeSlot = -1;
        for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
            if (manager->sprites[i].handle != 0) {
                count++;
            } else {
                freeSlot = i;
            }
        }
    }
#endif
    // At the limit, a new spawn takes over an offscreen sprite of another zone.
    // Above it (the limit was lowered) or at 0, nothing new appears.
    int retire = -1;
    if (count >= spawnLimit) {
        retire = spawnLimit > 0 && count == spawnLimit ? FindForeignSprite(field, manager) : -1;
        if (retire < 0) {
            return;
        }
    }
    if (--manager->spawnTicks > 0) {
        return;
    }
    if (freeSlot < 0) {
        if (retire < 0) {
            return;
        }
        RemoveSprite(field, &manager->sprites[retire]);
        freeSlot = retire;
        retire = -1;
    }
    // Retire only once the replacement exists, so failed spawn attempts do not
    // drain the sprites the player may walk back to.
    if (Spawn(field, &manager->sprites[freeSlot], freeSlot) && retire >= 0) {
        RemoveSprite(field, &manager->sprites[retire]);
    }
    manager->spawnTicks = FrameTicks(count < spawnLimit - 2 ? 15 : 90);
}

// The others stay where they are. Sprites of a roamer would be stale: it moves on or was caught.
static void CalmAfterBattle(FieldSystem *field, OverworldEncounterManager *manager)
{
#ifdef SDK_PORT
    EndMeeting(field, manager);
    // Field updates pause during the battle. The witnesses react on our return.
    Signal(field, NULL, WILD_EVENT_BATTLE, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar), FALSE);
#endif
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (sprite->handle == 0) {
            continue;
        }
        if (sprite->encounter.battleType & BATTLE_TYPE_ROAMER) {
            RemoveSprite(field, sprite);
            continue;
        }
#ifdef SDK_PORT
        if (sprite->state == WILD_STATE_CHASING || sprite->state == WILD_STATE_ALERTED) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
        if (WildActivity_IsResponse(sprite->solo.kind)) {
            sprite->solo = (WildActivity) { 0 };
        }
        sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
#endif
    }
    manager->graceTicks = FrameTicks(BATTLE_GRACE_TICKS);
}

BOOL OverworldEncounters_TryContact(FieldSystem *field)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager == NULL || manager->graceTicks > 0 || !Active(field) || Paused(field) || GetRadarChainActive(field->chain)
        || manager->mapID != field->location->mapHeaderID || manager->context != Context(field)) {
        return FALSE;
    }
    int moveState = PlayerAvatar_GetPlayerMoveState(field->playerAvatar);
    if (moveState != PLAYER_MOVE_STATE_NONE && moveState != PLAYER_MOVE_STATE_END) {
        return FALSE;
    }
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
        // Sprites only walk within their own zone, so contact always happens
        // there; this keeps battle backgrounds and met locations correct.
        if (object == NULL || sprite->ownerMap != field->location->mapHeaderID || Repelled(field, sprite)
            || MapObject_IsStatusOnElevatedBridge(player) != MapObject_IsStatusOnElevatedBridge(object)
            || Abs(MapObject_GetY(player) - MapObject_GetY(object)) >= 2) {
            continue;
        }
        int x = MapObject_GetX(player), z = MapObject_GetZ(player);
        // A chaser bumps into a waiting player when its step ends, not when it begins.
        if (sprite->state == WILD_STATE_CHASING && sprite->stepping && MapObject_GetX(object) == x && MapObject_GetZ(object) == z) {
            continue;
        }
        if ((MapObject_GetX(object) == x && MapObject_GetZ(object) == z)
            || (sprite->stepping && MapObject_GetXPrev(object) == x && MapObject_GetZPrev(object) == z)) {
#ifdef SDK_PORT
            if (sprite->placeholder) {
                // Rolled now, so the dupes clause sees the latest catches.
                WildEncounters *table = ZoneEncounters(field, manager, sprite->ownerMap);
                if (table == NULL || !WildEncounters_GenerateVisiblePokemon(field, MapObject_GetX(object), MapObject_GetZ(object), sprite->ownerMap, table, SPECIES_NONE, &sprite->encounter)) {
                    RemoveSprite(field, sprite);
                    continue;
                }
                sprite->placeholder = FALSE;
                if (Repelled(field, sprite)) {
                    RemoveSprite(field, sprite);
                    continue;
                }
            }
#endif
#ifdef SDK_PORT
            if (sprite->state == WILD_STATE_ASLEEP && manager->runningTicks == 0) {
                // Crept up on: it is still asleep for two to four turns.
                u32 sleep = 2 + LCRNG_RandMod(3);
                Pokemon_SetValue(&sprite->encounter.mons[0], MON_DATA_STATUS, &sleep);
            }
#endif
            // The battle function copies opponents before this record is
            // cleared.
            WildEncounters_StartVisibleBattle(field, &sprite->encounter);
#ifdef SDK_PORT
            u32 herd = sprite->herd;
            if (sprite->track != 0) {
                WildTracks_SetFound(sprite->track);
            }
#endif
            RemoveSprite(field, sprite);
            CalmAfterBattle(field, manager);
#ifdef SDK_PORT
            // They run once the field is back.
            ScatterHerd(field, manager, herd, 15);
#endif
            return TRUE;
        }
    }
    return FALSE;
}

void OverworldEncounters_Disturb(FieldSystem *field, OverworldPokemonHandle handle)
{
#ifdef SDK_PORT
    OverworldEncounterManager *manager = field->overworldEncounters;
    for (int i = 0; manager != NULL && i < OVERWORLD_ENCOUNTER_CAPACITY; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if (sprite->handle == handle) {
            if (InMeeting(manager, sprite)) {
                EndMeeting(field, manager);
            }
            sprite->solo = (WildActivity) { 0 };
            if (sprite->state == WILD_STATE_ASLEEP) {
                WakeUp(field, sprite, OverworldPokemon_GetObject(field, handle));
            } else if (KeepingStill(sprite)) {
                sprite->awakeTicks = FrameTicks(300);
                sprite->wanderTicks = FrameTicks(20);
                OverworldPokemon_Hop(field, sprite->handle);
            } else if (sprite->state == WILD_STATE_FORAGING || sprite->state == WILD_STATE_PLAYING || sprite->state == WILD_STATE_EXCURSION) {
                SetState(field, sprite, WILD_STATE_RETURNING, 0);
            }
            break;
        }
    }
#endif
}

#ifdef SDK_PORT
WildPose OverworldEncounters_GetPose(FieldSystem *field, int slot, OverworldPokemonHandle handle)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (!manager || slot < 0 || slot >= OVERWORLD_ENCOUNTER_CAPACITY || !PortOptions_WildQuirks() || !PortOptions_WildHabits()) {
        return (WildPose) { 0 };
    }
    WildSprite *sprite = &manager->sprites[slot];
    if (!handle || handle != sprite->handle || sprite->special || sprite->placeholder) {
        return (WildPose) { 0 };
    }
    if (KeepingStill(sprite)) {
        return (WildPose) { .still = TRUE };
    }
    WildPose pose = WildQuirks_Pose(sprite->species, sprite->phase, &sprite->solo, FrameRate_Multiplier());
    if (pose.alpha) {
        MapObject *object = OverworldPokemon_GetObject(field, handle);
        if (!object || PlayerDistance(field, object) <= 1) {
            pose.alpha = 0;
        }
    }
    return pose;
}

int OverworldEncounters_GetAccents(FieldSystem *field, OverworldAccent *accents, int limit)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (!manager || !PortOptions_WildQuirks() || !PortOptions_WildHabits()) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < OVERWORLD_ENCOUNTER_CAPACITY && count < limit; i++) {
        WildSprite *sprite = &manager->sprites[i];
        if ((sprite->solo.kind < WILD_ACTIVITY_TREE_RUN && sprite->solo.kind != WILD_ACTIVITY_HEADACHE)
            || sprite->ownerMap != field->location->mapHeaderID) {
            continue;
        }
        WildPose pose = OverworldEncounters_GetPose(field, i, sprite->handle);
        if (pose.accent) {
            MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
            if (object) {
                VecFx32 pos = *MapObject_GetPos(object);
                if (pose.accent == WILD_ACCENT_HANDS) {
                    Billboard *billboard = ov5_021EB1A0(object);
                    if (!billboard || !Billboard_GetDrawFlag(billboard) || MapObject_GetFacingDir(object) != DIR_SOUTH) {
                        continue;
                    }
                    pos = *Billboard_GetPos(billboard);
                }
                accents[count++] = (OverworldAccent) { pos, pose.accent, MapObject_GetFacingDir(object), pose.progress };
            }
        }
    }
    return count;
}

BOOL OverworldEncounters_GetSnapshot(FieldSystem *field, int slot, OverworldEncounterSnapshot *snapshot)
{
    OverworldEncounterManager *manager = field->overworldEncounters;
    if (manager == NULL || slot < 0 || slot >= OVERWORLD_ENCOUNTER_CAPACITY) {
        return FALSE;
    }
    WildSprite *sprite = &manager->sprites[slot];
    MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
    if (object == NULL || sprite->placeholder) {
        return FALSE;
    }
    snapshot->species = Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_SPECIES, NULL);
    snapshot->level = Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_LEVEL, NULL);
    snapshot->personality = Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_PERSONALITY, NULL);
    snapshot->x = MapObject_GetX(object);
    snapshot->z = MapObject_GetZ(object);
    snapshot->state = sprite->state;
    snapshot->herd = sprite->herd;
    snapshot->track = sprite->track;
    const WildActivity *activity = InMeeting(manager, sprite) ? &manager->meeting : &sprite->solo;
    snapshot->activity = activity->kind;
    snapshot->step = activity->step;
    snapshot->pose = OverworldEncounters_GetPose(field, slot, sprite->handle);
    snapshot->cry = sprite->cry;
    snapshot->leg = activity->kind == WILD_ACTIVITY_TREE_RUN ? sprite->leg : 0;
    BOOL path = sprite->state == WILD_STATE_EXCURSION || activity->kind == WILD_ACTIVITY_RACE;
    snapshot->targetX = path ? sprite->path.x : 0;
    snapshot->targetZ = path ? sprite->path.z : 0;
    snapshot->facing = MapObject_GetFacingDir(object);
    snapshot->event = WildActivity_IsResponse(activity->kind) ? sprite->heard : WILD_EVENT_NONE;
    snapshot->eventX = sprite->heardX;
    snapshot->eventZ = sprite->heardZ;
    snapshot->witness = sprite->witness;
    snapshot->territorial = sprite->territory.turn && PortOptions_WildTerritories();
    snapshot->challenging = WildActivity_IsChallenge(activity->kind) && manager->pair[0] == sprite->handle;
    snapshot->left = sprite->territory.left;
    snapshot->top = sprite->territory.top;
    snapshot->right = sprite->territory.right;
    snapshot->bottom = sprite->territory.bottom;
    WildTerritory_Target(&sprite->territory, &snapshot->patrolX, &snapshot->patrolZ);
    WildSprite *adult = PortOptions_WildFamilies() ? FamilyParent(manager, sprite) : NULL;
    snapshot->hasParent = adult != NULL;
    snapshot->parent = adult ? Pokemon_GetValue(&adult->encounter.mons[0], MON_DATA_PERSONALITY, NULL) : 0;
    snapshot->care = 0;
    if (adult && manager->pair[0] == adult->handle && manager->pair[1] == sprite->handle) {
        if (activity->kind == WILD_ACTIVITY_TEND) {
            snapshot->care = 1;
        } else if (activity->kind == WILD_ACTIVITY_PROTECT) {
            snapshot->care = manager->threat ? 3 : 2;
        } else if (activity->kind == WILD_ACTIVITY_FEED) {
            snapshot->care = 4;
        }
    }
    return TRUE;
}
#endif
