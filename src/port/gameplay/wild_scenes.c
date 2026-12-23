#include "port/gameplay/wild_scenes.h"

#include <stdlib.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "generated/map_headers.h"
#include "generated/movement_types.h"
#include "generated/species.h"

#include "field/field_system.h"
#include "overlay005/footprint_type.h"
#include "overlay005/land_data.h"
#include "overlay005/ov5_021EB1A0.h"

#include "port/gameplay/port_options.h"
#include "port/gameplay/run_config.h"
#include "port/gameplay/wild_randomizer.h"
#include "port/visuals/frame_rate.h"

#include "encounter.h"
#include "field_battle_data_transfer.h"
#include "inlines.h"
#include "map_object.h"
#include "math_util.h"
#include "player_avatar.h"
#include "script_manager.h"
#include "terrain_collision_manager.h"

#define SCENE_MAP     MAP_HEADER_ROUTE_213
#define SCENE_X       671
#define SCENE_Z       820
#define SCENE_SPECIES SPECIES_SNORLAX
#define SCENE_LEVEL   34 // Knows Rest, Snore, Sleep Talk and Body Slam

#define NEAR_TILES  24
#define FAR_TILES   30
#define RETRY_TICKS 15
#define EMOTE_SLEEP 14 // sReactionEmoteTextures, counted from 1
#define SNORE_TICKS 75
#define PAUSE_TICKS 60
#define STRIDE      15.0f
#define TRACK_WIDTH 7.0f

// From the path along the shore up to its feet, in tiles.
static const float sWay[][2] = {
    { 667.5f, 836.5f }, { 667.0f, 833.0f }, { 666.5f, 830.5f }, { 667.5f, 828.6f }, { 670.0f, 827.6f }, { 672.3f, 826.4f },
    { 673.6f, 824.6f }, { 673.2f, 822.8f }, { 671.5f, 820.5f }
};

static OverworldPokemonHandle sSleeper;
static struct FollowerEmote *sBubble;
static int sBubbleFrame, sTicks;
static int sBattleResult;
static FieldSystem *sOwner;
static WildTrail sTrail;

u16 WildScenes_Species(void)
{
    return WildRandomizer_MapSpecies(SCENE_SPECIES, SCENE_LEVEL);
}

static void HideBubble(void)
{
    FollowingPokemon_FreeEmote(sBubble);
    sBubble = NULL;
}

// Handles start over with another save, so an old one may be somebody else's.
static MapObject *FindSleeper(FieldSystem *field)
{
    MapObject *object = sOwner == field ? OverworldPokemon_GetObject(field, sSleeper) : NULL;
    if (object == NULL || MapObject_GetX(object) != SCENE_X || MapObject_GetZ(object) != SCENE_Z) {
        sSleeper = OVERWORLD_POKEMON_NO_HANDLE;
        return NULL;
    }
    return object;
}

static void Leave(FieldSystem *field)
{
    HideBubble();
    if (sSleeper != OVERWORLD_POKEMON_NO_HANDLE) {
        OverworldPokemon_Despawn(field, sSleeper);
        sSleeper = OVERWORLD_POKEMON_NO_HANDLE;
    }
    sTrail.count = 0;
}

static BOOL IsOut(FieldSystem *field)
{
    return PortOptions_LivingWorld() && PortOptions_OverworldEncountersEnabled() && field->overworldPokemon != NULL
        && field->playerAvatar != NULL && field->mapObjMan != NULL && MapObjectMan_IsDrawInitialized(field->mapObjMan)
        && field->mapLoadType == MAP_LOAD_TYPE_OVERWORLD && field->location->mapHeaderID == SCENE_MAP
        && RunConfig_Get()->snorlax == RUN_SCENE_WAITING;
}

static int Distance(FieldSystem *field)
{
    int dx = abs(PlayerAvatar_GetXPos(field->playerAvatar) - SCENE_X), dz = abs(PlayerAvatar_GetZPos(field->playerAvatar) - SCENE_Z);
    return dx > dz ? dx : dz;
}

static BOOL TileTaken(FieldSystem *field)
{
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if ((MapObject_GetX(object) == SCENE_X && MapObject_GetZ(object) == SCENE_Z)
            || (MapObject_GetXPrev(object) == SCENE_X && MapObject_GetZPrev(object) == SCENE_Z)) {
            return TRUE;
        }
    }
    return FALSE;
}

static fx32 GroundAt(FieldSystem *field, float x, float z)
{
    u8 source;
    return TerrainCollisionManager_GetHeight(field, PlayerAvatar_GetPos(field->playerAvatar)->y, (fx32)(x * FX32_ONE), (fx32)(z * FX32_ONE), &source);
}

static void Arrive(FieldSystem *field)
{
    for (int i = 0; i < NELEMS(sWay); i++) {
        if (!LandDataManager_CanEnterTile(field->landDataMan, (int)sWay[i][0], (int)sWay[i][1])
            || !LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, (int)sWay[i][0], (int)sWay[i][1], NULL)) {
            return;
        }
    }
    if (TileTaken(field)) {
        return;
    }
    OverworldPokemonSpawn spawn = {
        .appearance = { .species = WildScenes_Species() },
        .ownerMap = SCENE_MAP,
        .ownerID = SCENE_SPECIES,
        .x = SCENE_X,
        .y = GroundAt(field, SCENE_X * 16 + 8, SCENE_Z * 16 + 8) / (8 * FX32_ONE),
        .z = SCENE_Z,
        .direction = DIR_SOUTH,
        .movementType = MOVEMENT_TYPE_NONE,
        .rangeX = -1,
        .rangeZ = -1,
        .role = OVERWORLD_POKEMON_WORLD,
    };
    sSleeper = OverworldPokemon_Spawn(field, &spawn);
    if (OverworldPokemon_GetObject(field, sSleeper) == NULL) {
        sSleeper = OVERWORLD_POKEMON_NO_HANDLE;
        return;
    }
    sOwner = field;
    OverworldPokemon_SetAsleep(field, sSleeper, TRUE);

    if (!FootprintType_SpeciesHasPrint(spawn.appearance.species, 0)) {
        return;
    }
    float points[NELEMS(sWay)][2];
    for (int i = 0; i < NELEMS(sWay); i++) {
        points[i][0] = sWay[i][0] * 16;
        points[i][1] = sWay[i][1] * 16;
    }
    sTrail = (WildTrail) { .key = 1, .map = SCENE_MAP, .species = spawn.appearance.species, .level = SCENE_LEVEL, .large = TRUE, .endX = SCENE_X, .endZ = SCENE_Z };
    sTrail.count = WildTracks_Walk(points, NELEMS(sWay), STRIDE, TRACK_WIDTH, sTrail.prints, WILD_TRACK_PRINTS);
    while (sTrail.count > 0 && sTrail.prints[sTrail.count - 1].z < SCENE_Z * 16 + 24) {
        sTrail.count--; // It lies on the last ones.
    }
    for (int i = 0; i < sTrail.count; i++) {
        WildTrackPrint *print = &sTrail.prints[i];
        print->ground = WILD_TRACK_SAND;
        print->y = GroundAt(field, print->x, print->z) / (float)FX32_ONE;
    }
}

void WildScenes_Update(FieldSystem *field)
{
    MapObject *object = FindSleeper(field);
    // Back from its battle: it must not be seen again before the script notes how that ended.
    if (sBattleResult == BATTLE_RESULT_WIN || sBattleResult == BATTLE_RESULT_CAPTURED_MON) {
        Leave(field);
        return;
    }
    if (object == NULL) {
        // Gone with its map, or it had to make room for one of the story's people.
        HideBubble();
        sTrail.count = 0;
    }
    if (!IsOut(field) || Distance(field) > FAR_TILES) {
        Leave(field);
        return;
    }
    sTicks -= sTicks > 0;
    if (object == NULL) {
        if (sTicks == 0 && Distance(field) <= NEAR_TILES) {
            sTicks = FrameRate_Scale(RETRY_TICKS);
            Arrive(field);
        }
        return;
    }
    if (sBubble != NULL) {
        FollowingPokemon_UpdateEmote(sBubble, object, ++sBubbleFrame / FrameRate_Multiplier());
        if (sTicks == 0) {
            HideBubble();
            sTicks = FrameRate_Scale(PAUSE_TICKS);
        }
    } else if (sTicks == 0) {
        sBubble = FollowingPokemon_CreateEmote(object, EMOTE_SLEEP);
        sBubbleFrame = 0;
        sTicks = FrameRate_Scale(SNORE_TICKS);
    }
}

void WildScenes_OnFieldExit(FieldSystem *field)
{
    HideBubble();
}

BOOL WildScenes_TryInteract(FieldSystem *field, OverworldPokemonHandle handle, MapObject *object)
{
    if (handle == OVERWORLD_POKEMON_NO_HANDLE || handle != sSleeper) {
        return FALSE;
    }
    ScriptManager_Set(field, SCRIPT_LEGENDARIES_SLEEPER, object);
    return TRUE;
}

const WildTrail *WildScenes_GetTrail(void)
{
    return sTrail.count != 0 ? &sTrail : NULL;
}

void WildScenes_StartBattle(FieldTask *task)
{
    // Three or four turns, and then it may use Rest.
    Encounter_NewVsSleepingSpecies(task, WildScenes_Species(), SCENE_LEVEL, 3 + LCRNG_RandMod(2), &sBattleResult);
}

u32 WildScenes_FinishBattle(void)
{
    int resultMask = sBattleResult;
    sBattleResult = BATTLE_IN_PROGRESS;
    if (!CheckPlayerWonBattle(resultMask)) {
        return HIDDEN_LEGENDARY_LOST;
    }
    if (resultMask == BATTLE_RESULT_CAPTURED_MON) {
        RunConfig_Get()->snorlax = RUN_SCENE_CAUGHT;
        return HIDDEN_LEGENDARY_CAUGHT;
    }
    if (resultMask == BATTLE_RESULT_WIN) {
        RunConfig_Get()->snorlax = RUN_SCENE_DEFEATED;
        return HIDDEN_LEGENDARY_GONE;
    }
    return HIDDEN_LEGENDARY_STAYED;
}
