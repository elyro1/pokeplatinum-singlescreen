#include "overworld_encounters.h"

#include <string.h>

#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "constants/field/map_tile_behaviors.h"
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
#include "constants/battle/condition.h"
#include "generated/map_headers.h"
#include "overlay005/ov5_021EB1A0.h"

#include "sound_playback.h"
#include "system_data.h"
#include "unk_020559DC.h"

#include "port/debug/debug_field.h"
#include "port/gameplay/nuzlocke.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_herds.h"
#include "port/gameplay/wild_tracks.h"
#include "port/gameplay/wild_visitors.h"
#include "port/gameplay/world_seed.h"
#include "port/visuals/field_shore.h"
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
#define SHORE_RADIUS       6
#define DRINK_TICKS        (6 * 30)
#define SPOOKED_HERDS      32
#define ACROSS_SHORE_ODDS  35 // percent of spawns tried on the side the player isn't on

// The speech bubbles of sReactionEmoteTextures, counted from 1.
enum WildBubble {
    WILD_BUBBLE_PUZZLED = 8,
    WILD_BUBBLE_ALERT = 9,
    WILD_BUBBLE_SWEAT = 10,
    WILD_BUBBLE_SILENT = 13,
    WILD_BUBBLE_ASLEEP = 14,
};

enum WildState {
    WILD_STATE_IDLE,
    WILD_STATE_ASLEEP,
    WILD_STATE_ALERTED, // stops and faces the player before it flees or chases
    WILD_STATE_FLEEING,
    WILD_STATE_CHASING,
    WILD_STATE_RETURNING, // back to its own patch after a chase
    WILD_STATE_TRAVELLING, // to its target: a new patch, or the water's edge
    WILD_STATE_DRINKING,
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
    int targetX, targetZ;
    int waterDir; // -1, or where the water is from the target
    int tripTicks; // until it moves on
    BOOL thirsty; // prefers the water to fresh grass
    int sipTicks;
    u32 track; // WildTrail key, 0 for one that nobody's footprints lead to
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

// Only a chaser runs into the player. The others walk around, so that a battle is the player's choice.
static BOOL WouldBump(FieldSystem *field, const WildSprite *sprite, int x, int z)
{
#ifdef SDK_PORT
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    return PortOptions_LivingWorld() && sprite->state != WILD_STATE_CHASING
        && ((MapObject_GetX(player) == x && MapObject_GetZ(player) == z)
            || (MapObject_GetXPrev(player) == x && MapObject_GetZPrev(player) == z));
#else
    return FALSE;
#endif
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
        || TerrainCollisionManager_GetTileBehavior(field, x, z) != sprite->habitat || WouldBump(field, sprite, x, z)
        || sub_02063E94(object, x, MapObject_GetY(object), z, dir) != MAP_OBJ_COLLISION_NONE) {
        MapObject_TryFace(object, dir);
        return;
    }
    LocalMapObj_SetAnimationCode(object, MOVEMENT_ACTION_WALK_SLOW_NORTH + dir);
    sprite->stepping = TRUE;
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

static void ShowBubble(FieldSystem *field, WildSprite *sprite, MapObject *object, enum WildBubble type, int ticks)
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
        if (type == WILD_BUBBLE_ASLEEP && neighbor != NULL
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

static void SetState(FieldSystem *field, WildSprite *sprite, enum WildState state, int ticks)
{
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
    ShowBubble(field, sprite, object, WILD_BUBBLE_PUZZLED, 30);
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
    int species = Pokemon_GetValue((Pokemon *)&sprite->encounter.mons[0], MON_DATA_SPECIES, NULL);
    return WildBehavior_IsBedtime(species, FieldSystem_GetTimeOfDay(field), MapHeader_IsCave(sprite->ownerMap), sprite->sleepRoll);
}

static void BeginLife(FieldSystem *field, WildSprite *sprite)
{
    Pokemon *mon = &sprite->encounter.mons[0];
    MapObject *object = OverworldPokemon_GetObject(field, sprite->handle);
    int ability = Pokemon_GetValue(mon, MON_DATA_ABILITY, NULL);
    BOOL roamer = (sprite->encounter.battleType & BATTLE_TYPE_ROAMER) != 0;
    sprite->temper = WildBehavior_Get(Pokemon_GetValue(mon, MON_DATA_SPECIES, NULL)).temper;
    if (roamer || Pokemon_IsShiny(mon) || (sprite->track != 0 && sprite->temper == WILD_TEMPER_TIMID)) {
        // Never lose a rare find to its own nerves.
        sprite->temper = WILD_TEMPER_CALM;
    }
    sprite->sleepRoll = roamer || ability == ABILITY_INSOMNIA || ability == ABILITY_VITAL_SPIRIT
        ? 100
        : sprite->herd != 0 ? WildHerd_SleepRoll(sprite->herd)
                            : Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL) % 100;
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
    if (!LoadedTile(field, x, z, sprite->ownerMap) || WouldBump(field, sprite, x, z)) {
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

static void TakeStep(WildSprite *sprite, MapObject *object, int dir, enum MovementAction north)
{
    LocalMapObj_SetAnimationCode(object, north + dir);
    sprite->stepping = TRUE;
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
    int range = WildBehavior_NoticeRange(sprite->temper, manager->movingTicks > 0, manager->runningTicks > 0,
        MapObject_GetFacingDir(object) == PlayerDirection(field, object));
    if (distance > range || sprite->ignoreTicks > 0 || !SameLevel(field, object)) {
        return FALSE;
    }
    return sprite->temper == WILD_TEMPER_TIMID || (!TooManyChasers(manager) && CanChase(field, manager, sprite, object));
}

static WildSprite *HerdLeader(OverworldEncounterManager *manager, u32 herd)
{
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
    return TRUE;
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
    for (int attempt = 0; sprite->herd != 0 && attempt < 12; attempt++) {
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

// Keeps up with the leader and drinks where it drinks. Returns whether that takes this tick.
static BOOL FollowHerd(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    WildSprite *leader = HerdLeader(manager, sprite->herd);
    if (leader == NULL || leader == sprite) {
        return TakeTrip(field, sprite, object);
    }
    MapObject *front = OverworldPokemon_GetObject(field, leader->handle);
    int distance = front == NULL ? HERD_STRAY + 1
                                 : Abs(MapObject_GetX(front) - MapObject_GetX(object)) + Abs(MapObject_GetZ(front) - MapObject_GetZ(object));
    if (distance > HERD_STRAY) {
        sprite->herd = 0;
        sprite->anchorX = MapObject_GetX(object);
        sprite->anchorZ = MapObject_GetZ(object);
        if (!HabitatTile(field, sprite->anchorX, sprite->anchorZ, TileBehavior_IsSurfable(sprite->habitat), sprite->ownerMap)) {
            SetState(field, sprite, WILD_STATE_RETURNING, 0);
        }
        return TRUE;
    }
    if (leader->state != WILD_STATE_FLEEING && leader->state != WILD_STATE_CHASING) {
        sprite->anchorX = MapObject_GetX(front);
        sprite->anchorZ = MapObject_GetZ(front);
        if (sprite->tripTicks > 0) {
            sprite->tripTicks--;
        } else if ((leader->state == WILD_STATE_DRINKING && leader->stateTicks > FrameTicks(60))
            || (leader->state == WILD_STATE_TRAVELLING && leader->waterDir >= 0)) {
            sprite->tripTicks = FrameTicks(DRINK_TICKS);
            if (GoDrink(field, sprite, object, leader->targetX, leader->targetZ, 3)) {
                return TRUE;
            }
        }
        if (distance > 2 && --sprite->wanderTicks < FrameTicks(60)) {
            return StepToward(field, sprite, object, MapObject_GetX(front), MapObject_GetZ(front),
                distance > 4 ? MOVEMENT_ACTION_WALK_NORMAL_NORTH : MOVEMENT_ACTION_WALK_SLOW_NORTH);
        }
    }
    return FALSE;
}

static void Alert(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    BOOL bold = sprite->temper == WILD_TEMPER_AGGRESSIVE;
    MapObject_TryFace(object, PlayerDirection(field, object));
    ShowBubble(field, sprite, object, WILD_BUBBLE_ALERT, 24);
    if (bold) {
        Sound_PlayPokemonCry(Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_SPECIES, NULL),
            Pokemon_GetValue(&sprite->encounter.mons[0], MON_DATA_FORM, NULL));
    }
    SetState(field, sprite, WILD_STATE_ALERTED, bold ? 20 : 10);
    if (!bold) {
        ScatterHerd(field, manager, sprite->herd, 12);
    }
}

static void UpdateLife(FieldSystem *field, OverworldEncounterManager *manager, WildSprite *sprite, MapObject *object)
{
    if (sprite->stepping) {
        if (!sub_020656AC(object)) {
            return;
        }
        sprite->stepping = FALSE;
    }
    if (MapObject_IsMovementPaused(object)) {
        return;
    }
    if (sprite->awakeTicks > 0) {
        sprite->awakeTicks--;
    }
    if (sprite->ignoreTicks > 0) {
        sprite->ignoreTicks--;
    }
    if (sprite->stateTicks > 0) {
        sprite->stateTicks--;
    }
    int distance = PlayerDistance(field, object);
    switch (sprite->state) {
    case WILD_STATE_ASLEEP:
        if (!IsBedtime(field, sprite)
            || (manager->runningTicks > 0 && distance <= WAKE_DISTANCE && LCRNG_RandMod(FrameTicks(20)) == 0)) {
            WakeUp(field, sprite, object);
        } else if (sprite->stateTicks == 0) {
            ShowBubble(field, sprite, object, WILD_BUBBLE_ASLEEP, 75);
            sprite->stateTicks = FrameTicks(120 + LCRNG_RandMod(60));
        }
        break;
    case WILD_STATE_IDLE:
        if (NoticesPlayer(field, manager, sprite, object, distance)) {
            Alert(field, manager, sprite, object);
        } else if (sprite->awakeTicks == 0 && distance > WAKE_DISTANCE && IsBedtime(field, sprite)) {
            FallAsleep(field, sprite, object);
        } else if (!FollowHerd(field, manager, sprite, object)) {
            Wander(field, sprite, object);
        }
        break;
    case WILD_STATE_TRAVELLING:
        if (NoticesPlayer(field, manager, sprite, object, distance)) {
            Alert(field, manager, sprite, object);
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
        if (sprite->stateTicks > 0) {
            break;
        }
        if (sprite->temper == WILD_TEMPER_AGGRESSIVE) {
            SetState(field, sprite, WILD_STATE_CHASING, CHASE_TICKS);
        } else {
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
            ShowBubble(field, sprite, object, WILD_BUBBLE_SWEAT, 60);
            MapObject_TryFace(object, PlayerDirection(field, object));
            SetState(field, sprite, WILD_STATE_RETURNING, 60);
            sprite->ignoreTicks = FrameTicks(IGNORE_TICKS);
        }
        break;
    case WILD_STATE_CHASING:
        if (sprite->stateTicks == 0 || distance > CHASE_GIVE_UP || !CanChase(field, manager, sprite, object)) {
            ShowBubble(field, sprite, object, WILD_BUBBLE_SILENT, 45);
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
        } else if (StepToward(field, sprite, object, sprite->anchorX, sprite->anchorZ, MOVEMENT_ACTION_WALK_NORMAL_NORTH)) {
            sprite->steps = 0;
        } else if (sprite->steps < RETURN_PATIENCE) {
            // Maybe another one is only passing by.
            sprite->steps++;
            sprite->stateTicks = FrameTicks(15);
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
    DEBUG_OverrideVisibleWild(&sprite->encounter.mons[0]);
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
        // Player collision exempts followers and wild sprites; explicitly
        // reserve all actors' current/previous tiles before materializing.
        BOOL occupied = FALSE;
        int index = 0;
        MapObject *other;
        while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &other, &index, MAP_OBJ_STATUS_0)) {
            if (Abs(MapObject_GetY(other) - MapObject_GetY(player)) < 2
                && ((MapObject_GetX(other) == x && MapObject_GetZ(other) == z)
                    || (MapObject_GetXPrev(other) == x && MapObject_GetZPrev(other) == z))) {
                occupied = TRUE;
            }
        }
        if (occupied) {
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
                    sprite->tripTicks = 0; // joins the leader's next drink at once
                } else if (sprite->thirsty) {
                    sprite->tripTicks = FrameTicks(30); // once all of them stand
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
                if (sprite->state == WILD_STATE_IDLE && !sprite->stepping) {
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
            if (PortOptions_LivingWorld()) {
                UpdateLife(field, manager, sprite, object);
                continue;
            }
            if (sprite->state != WILD_STATE_IDLE) {
                SetState(field, sprite, WILD_STATE_IDLE, 0); // the setting was turned off
            }
#endif
            Wander(field, sprite, object);
        }
    }
    int spawnLimit = OVERWORLD_ENCOUNTER_DEFAULT_COUNT;
#ifdef SDK_PORT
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
        if (sprite->handle == handle && sprite->state == WILD_STATE_ASLEEP) {
            WakeUp(field, sprite, OverworldPokemon_GetObject(field, handle));
        }
    }
#endif
}

#ifdef SDK_PORT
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
    return TRUE;
}
#endif
