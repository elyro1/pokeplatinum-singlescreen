#include "port/gameplay/travellers.h"

#include <stdlib.h>
#include <string.h>

#include "constants/field/map.h"
#include "constants/field/map_load.h"
#include "constants/overworld_weather.h"
#include "constants/scrcmd.h"
#include "generated/map_headers.h"
#include "generated/movement_types.h"
#include "generated/object_events_gfx.h"
#include "generated/species.h"

#include "field/field_system.h"

#include "port/gameplay/moving_weather.h"
#include "port/gameplay/people_walk.h"
#include "port/gameplay/people_social.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/traveller_battles.h"
#include "port/gameplay/traveller_cast.h"
#include "port/gameplay/wild_visitors.h"
#include "port/visuals/frame_rate.h"

#include "field_overworld_weather.h"
#include "field_task.h"
#include "heap.h"
#include "map_header.h"
#include "map_header_data.h"
#include "map_matrix.h"
#include "map_object_move.h"
#include "map_tile_behavior.h"
#include "math_util.h"
#include "message_util.h"
#include "overworld_pokemon.h"
#include "player_avatar.h"
#include "rtc.h"
#include "string_gf.h"
#include "system_data.h"
#include "terrain_collision_manager.h"
#include "map_header_util.h"

#include "res/text/bank/travellers.h"

typedef struct TravelRest {
    u16 step;
    u8 dir;
} TravelRest;

typedef struct TravelLeg {
    u16 x, z; // The door it starts at
    u16 steps;
    u16 firstMove, moves;
    u16 firstRest, rests;
    struct {
        u16 minX, minZ, maxX, maxZ;
    } box;
} TravelLeg;

typedef struct TravelRoad {
    u8 firstLeg, legs;
    u16 ends[2];
} TravelRoad;

#include "travellers_data.h"

enum Voice {
    VOICE_ANY,
    VOICE_HIKER,
    VOICE_JOGGER,
    VOICE_TRAINER,
    VOICE_CHILD,
    VOICE_ELDER,
    VOICE_POLICE,
    VOICE_SNOW,
};

enum {
    BY_DAY = 1, // Not out at night
    FAST = 2,
    SNOW = 4, // Only on the way to Snowpoint, where nobody else goes
    BY_NIGHT = 8, // Only then
};

typedef struct TravelKind {
    u16 graphicsID;
    u8 flags;
    u8 voice;
} TravelKind;

static const TravelKind sKinds[] = {
    { OBJ_EVENT_GFX_HIKER, 0, VOICE_HIKER },
    { OBJ_EVENT_GFX_JOGGER, BY_DAY | FAST, VOICE_JOGGER },
    { OBJ_EVENT_GFX_POKEMON_BREEDER_M, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_POKEMON_BREEDER_F, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_ACE_TRAINER_M, 0, VOICE_TRAINER },
    { OBJ_EVENT_GFX_ACE_TRAINER_F, 0, VOICE_TRAINER },
    { OBJ_EVENT_GFX_COLLECTOR, 0, VOICE_ANY },
    { OBJ_EVENT_GFX_EXPERT_M, BY_DAY, VOICE_ELDER },
    { OBJ_EVENT_GFX_EXPERT_F, BY_DAY, VOICE_ELDER },
    { OBJ_EVENT_GFX_POKEFAN_M, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_POKEFAN_F, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_GENTLEMAN, 0, VOICE_ANY },
    { OBJ_EVENT_GFX_WORKER, 0, VOICE_ANY },
    { OBJ_EVENT_GFX_RANCHER, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_COWGIRL, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_PARASOL_LADY, BY_DAY, VOICE_ANY },
    { OBJ_EVENT_GFX_CAMPER, BY_DAY, VOICE_CHILD },
    { OBJ_EVENT_GFX_PICNICKER, BY_DAY, VOICE_CHILD },
    { OBJ_EVENT_GFX_YOUNGSTER, BY_DAY, VOICE_CHILD },
    { OBJ_EVENT_GFX_LASS, BY_DAY, VOICE_CHILD },
    { OBJ_EVENT_GFX_FISHERMAN, 0, VOICE_ANY },
    { OBJ_EVENT_GFX_RUIN_MANIAC, 0, VOICE_HIKER },
    { OBJ_EVENT_GFX_ARTIST, 0, VOICE_ANY },
    { OBJ_EVENT_GFX_BLACK_BELT, 0, VOICE_TRAINER },
    { OBJ_EVENT_GFX_POLICEMAN, BY_NIGHT, VOICE_POLICE },
    { OBJ_EVENT_GFX_ACE_TRAINER_SNOW_M, SNOW, VOICE_SNOW },
    { OBJ_EVENT_GFX_ACE_TRAINER_SNOW_F, SNOW, VOICE_SNOW },
    { OBJ_EVENT_GFX_SKIER_M, SNOW | BY_DAY, VOICE_SNOW },
    { OBJ_EVENT_GFX_SKIER_F, SNOW | BY_DAY, VOICE_SNOW },
};

// The Pokemon of those who aren't in traveller_cast.h, because they don't battle
static const u16 sQuietPartners[] = { SPECIES_GLAMEOW, SPECIES_CHINGLING, SPECIES_MEDITITE };

#define DAY_SECONDS      (24 * 60 * 60)
#define STEP_MS          267 // What a normal step takes; a fast one takes half.
#define INDOORS_MS       20000
#define REST_PERCENT     30
#define REST_SECONDS_MIN 12
#define REST_SECONDS     18 // More at most
#define PARTNER_PERCENT  50
#define WEATHER_TALK_PERCENT 60 // Of those who have weather to talk about

#define SPAWN_X       26 // Tiles from the player
#define SPAWN_Z       22
#define FORGET_X      34
#define FORGET_Z      30
#define SCAN_TICKS    15
#define DOOR_STEPS    3 // Whoever has only come this far still steps out of the door.
#define DETOUR_MAX    16
#define DETOUR_AHEAD  8
#define PLAYER_TICKS  20 // Time to let the player go first
#define LOCAL_ID      0xFE00
#define ARRIVED_KEYS  8

enum WalkerState {
    WALKER_NONE,
    WALKER_AT_DOOR, // Not out yet
    WALKER_WALKING,
    WALKER_RESTING,
    WALKER_ENTERING,
    WALKER_INSIDE, // Its Pokémon follows
};

typedef struct Walker {
    enum WalkerState state;
    u32 key;
    TravelTrip trip;
    int leg, step;
    int restTicks, restDir, turnTicks;
    u32 handle;
    OverworldPokemonHandle partner;
    u16 partnerSpecies; // At the stage it has now
    BOOL partnerGone;
    PeopleStep gait, partnerGait;
    u8 detour[DETOUR_MAX];
    int detourLength, detourAt, detourGoal;
    int detourTicks;
} Walker;

static Walker sWalkers[TRAVELLERS_MAX];
static u32 sArrived[ARRIVED_KEYS]; // Legs done, since the clock may still have them on the way
static int sNextArrived;
static int sTalking; // The walker spoken to
static FieldSystem *sOwner;
static BOOL sArriving = TRUE;
static int sScanTicks;

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

int Travellers_RoadCount(void)
{
    return NELEMS(sRoads);
}

int Travellers_LegCount(int road)
{
    return sRoads[road].legs;
}

static int LegIndex(int road, BOOL back, int leg)
{
    return sRoads[road].firstLeg + (back ? sRoads[road].legs - 1 - leg : leg);
}

int Travellers_LegSteps(int road, BOOL back, int leg)
{
    return sLegs[LegIndex(road, back, leg)].steps;
}

void Travellers_GetTile(int road, BOOL back, int leg, int step, int *x, int *z)
{
    const TravelLeg *walk = &sLegs[LegIndex(road, back, leg)];
    int left = back ? walk->steps - step : step;
    *x = walk->x;
    *z = walk->z;
    for (int i = 0; i < walk->moves && left > 0; i++) {
        int move = sMoves[walk->firstMove + i], dir = move >> 6, tiles = move & 63;
        tiles = tiles < left ? tiles : left;
        *x += tiles * MapObject_GetDxFromDir(dir);
        *z += tiles * MapObject_GetDzFromDir(dir);
        left -= tiles;
    }
}

u16 Travellers_Destination(const TravelTrip *trip)
{
    return sRoads[trip->road].ends[trip->back ? 0 : 1];
}

static BOOL IsSnowRoad(int road)
{
    return sRoads[road].ends[0] == MAP_HEADER_SNOWPOINT_CITY || sRoads[road].ends[1] == MAP_HEADER_SNOWPOINT_CITY;
}

static int ChanceAt(int hour)
{
    return hour >= 7 && hour < 18 ? 85 : hour == 6 || (hour >= 18 && hour < 21) ? 50 : 15;
}

BOOL Travellers_GetTrip(int road, BOOL back, s64 slot, TravelTrip *trip)
{
    u32 roll = Mix(Mix(Mix('T', road), back), (u32)slot);
    s64 departure = slot * TRAVEL_SLOT_SECONDS + Mix(roll, 'D') % (TRAVEL_SLOT_SECONDS - 30);
    int hour = (int)(departure % DAY_SECONDS) / 3600;
    if ((int)(roll % 100) >= ChanceAt(hour)) {
        return FALSE;
    }
    BOOL night = hour < 6 || hour >= 20;
    int fitting[NELEMS(sKinds)], count = 0;
    for (int i = 0; i < NELEMS(sKinds); i++) {
        int flags = sKinds[i].flags;
        if (((flags & SNOW) != 0) == IsSnowRoad(road) && !(night ? flags & BY_DAY : flags & BY_NIGHT)) {
            fitting[count++] = i;
        }
    }
    *trip = (TravelTrip) {
        .road = road,
        .back = back,
        .departure = departure,
        .roll = roll,
        .kind = fitting[Mix(roll, 'K') % count],
    };
    trip->person = TravellerCast_Pick(sKinds[trip->kind].graphicsID, Mix(roll, 'N'));
    if (Mix(roll, 'P') % 100 < PARTNER_PERCENT) {
        trip->partner = trip->person != TRAVELLER_NOBODY ? TravellerCast_Partner(trip->person) : sQuietPartners[Mix(roll, 'S') % NELEMS(sQuietPartners)];
    }
    return TRUE;
}

// Seconds they stop at this tile, or 0.
static int RestAt(const TravelTrip *trip, int leg, int step, int *dir)
{
    int index = LegIndex(trip->road, trip->back, leg);
    const TravelLeg *walk = &sLegs[index];
    for (int i = 0; i < walk->rests; i++) {
        const TravelRest *rest = &sRests[walk->firstRest + i];
        if ((trip->back ? walk->steps - rest->step : rest->step) == step) {
            u32 roll = Mix(Mix(trip->roll, index), rest->step);
            *dir = rest->dir;
            return !(sKinds[trip->kind].flags & FAST) && roll % 100 < REST_PERCENT ? REST_SECONDS_MIN + (int)(Mix(roll, 'R') % REST_SECONDS) : 0;
        }
    }
    return 0;
}

static int StepDir(const TravelTrip *trip, int leg, int step)
{
    int x, z, nextX, nextZ;
    Travellers_GetTile(trip->road, trip->back, leg, step, &x, &z);
    Travellers_GetTile(trip->road, trip->back, leg, step + 1, &nextX, &nextZ);
    return GetDirectionBetweenPoints(x, z, nextX, nextZ);
}

enum TravelState Travellers_Locate(const TravelTrip *trip, int milliseconds, TravelPlace *place)
{
    int pace = sKinds[trip->kind].flags & FAST ? STEP_MS / 2 : STEP_MS;
    int left = milliseconds;
    for (int leg = 0; leg < sRoads[trip->road].legs; leg++) {
        const TravelLeg *walk = &sLegs[LegIndex(trip->road, trip->back, leg)];
        int from = 0;
        while (from < walk->steps) {
            // Up to the next stop, or to the end
            int next = walk->steps, seconds = 0, dir = DIR_SOUTH;
            for (int i = 0; i < walk->rests; i++) {
                int step = sRests[walk->firstRest + i].step, restDir;
                step = trip->back ? walk->steps - step : step;
                int restSeconds = step > from && step < next ? RestAt(trip, leg, step, &restDir) : 0;
                if (restSeconds != 0) {
                    next = step;
                    seconds = restSeconds;
                    dir = restDir;
                }
            }
            if (left < (next - from) * pace) {
                *place = (TravelPlace) { .leg = leg, .step = from + left / pace };
                place->dir = StepDir(trip, leg, place->step);
                Travellers_GetTile(trip->road, trip->back, leg, place->step, &place->x, &place->z);
                return TRAVEL_OUTSIDE;
            }
            left -= (next - from) * pace;
            if (left < seconds * 1000) {
                *place = (TravelPlace) { .leg = leg, .step = next, .dir = dir, .restSeconds = seconds - left / 1000 };
                Travellers_GetTile(trip->road, trip->back, leg, next, &place->x, &place->z);
                return TRAVEL_OUTSIDE;
            }
            left -= seconds * 1000;
            from = next;
        }
        if (left < INDOORS_MS && leg + 1 < sRoads[trip->road].legs) {
            return TRAVEL_INDOORS;
        }
        left -= INDOORS_MS;
    }
    return TRAVEL_ARRIVED;
}

static u32 LegKey(const TravelTrip *trip, int leg)
{
    return ((u32)(trip->departure / TRAVEL_SLOT_SECONDS) * (2 * NELEMS(sRoads)) + trip->road * 2 + (trip->back != FALSE)) * 4 + leg + 1;
}

static MapObject *FindObject(FieldSystem *field, u32 handle)
{
    int index = 0;
    MapObject *object;
    while (handle != 0 && MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if (MapObject_GetPokemonActorHandle(object) == handle) {
            return object;
        }
    }
    return NULL;
}

static void Forget(FieldSystem *field, Walker *walker)
{
    MapObject *object = FindObject(field, walker->handle);
    if (object != NULL) {
        MapObject_Delete(object);
    }
    if (walker->partner != OVERWORLD_POKEMON_NO_HANDLE) {
        OverworldPokemon_Despawn(field, walker->partner);
    }
    memset(walker, 0, sizeof(*walker));
}

static BOOL WasArrived(u32 key)
{
    for (int i = 0; i < ARRIVED_KEYS; i++) {
        if (sArrived[i] == key) {
            return TRUE;
        }
    }
    return FALSE;
}

static void TileOf(const Walker *walker, int step, int *x, int *z)
{
    Travellers_GetTile(walker->trip.road, walker->trip.back, walker->leg, step, x, z);
}

static fx32 GroundAt(FieldSystem *field, int x, int z)
{
    u8 source;
    return TerrainCollisionManager_GetHeight(field, PlayerAvatar_GetPos(field->playerAvatar)->y, (x * 16 + 8) * FX32_ONE, (z * 16 + 8) * FX32_ONE, &source);
}

static MapObject *CreatePerson(FieldSystem *field, Walker *walker, int x, int z, int dir)
{
    int index = 0, used = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        used++;
    }
    if (MapObjectMan_GetMaxObjects(field->mapObjMan) - used <= 4 || field->nextPokemonActorHandle == 0xFFFFFFFF) {
        return NULL;
    }
    ObjectEvent event = {
        .localID = LOCAL_ID + (walker - sWalkers),
        .graphicsID = sKinds[walker->trip.kind].graphicsID,
        .movementType = MOVEMENT_TYPE_NONE,
        .script = SCRIPT_TRAVELLERS_TALK,
        .dir = dir,
        .movementRangeX = -1,
        .movementRangeZ = -1,
        .x = x,
        .z = z,
        .y = GroundAt(field, x, z),
    };
    // A handle of its own keeps it across zones, and out of the save.
    walker->handle = ++field->nextPokemonActorHandle;
    object = MapObjectMan_AddPokemonActor(field->mapObjMan, &event, field->location->mapHeaderID, walker->handle);
    if (object == NULL) {
        walker->handle = 0;
        return NULL;
    }
    MapObject_SetFlagIsPersistent(object, TRUE);
    MapObject_SetDynamicHeightCalculationEnabled(object, TRUE);
    MapObject_RecalculateObjectHeight(object);
    return object;
}

static void CreatePartner(FieldSystem *field, Walker *walker, int x, int z, int dir)
{
    if (walker->trip.partner == SPECIES_NONE || walker->partnerGone || walker->partner != OVERWORLD_POKEMON_NO_HANDLE
        || !FollowerAssets_Ready()) {
        return;
    }
    walker->partnerSpecies = walker->trip.person != TRAVELLER_NOBODY ? TravellerBattles_PartnerSpecies(field, walker->trip.person, walker->trip.roll) : walker->trip.partner;
    OverworldPokemonSpawn spawn = {
        .appearance = { .species = walker->partnerSpecies },
        .ownerMap = field->location->mapHeaderID,
        .ownerID = LOCAL_ID + (walker - sWalkers),
        .x = x,
        .y = GroundAt(field, x, z) / (8 * FX32_ONE),
        .z = z,
        .direction = dir,
        .movementType = MOVEMENT_TYPE_NONE,
        .rangeX = -1,
        .rangeZ = -1,
        .role = OVERWORLD_POKEMON_TEMPORARY,
    };
    walker->partner = OverworldPokemon_Spawn(field, &spawn);
    walker->partnerGone = walker->partner == OVERWORLD_POKEMON_NO_HANDLE;
    walker->partnerGait = (PeopleStep) { 0 };
}

static BOOL IsFast(const Walker *walker)
{
    return (sKinds[walker->trip.kind].flags & FAST) != 0;
}

// The Pokémon goes where its Trainer stood.
static void Follow(FieldSystem *field, Walker *walker, int x, int z)
{
    MapObject *partner = OverworldPokemon_GetObject(field, walker->partner);
    if (partner == NULL) {
        return;
    }
    int fromX = MapObject_GetX(partner), fromZ = MapObject_GetZ(partner);
    if (abs(fromX - x) + abs(fromZ - z) == 1) {
        PeopleWalk_StepThroughDoor(partner, &walker->partnerGait, GetDirectionBetweenPoints(fromX, fromZ, x, z), IsFast(walker));
    }
}

static void LeaveDoor(FieldSystem *field, Walker *walker)
{
    int doorX, doorZ, x, z, dir = StepDir(&walker->trip, walker->leg, 0);
    TileOf(walker, 0, &doorX, &doorZ);
    TileOf(walker, 1, &x, &z);
    if (PeopleWalk_IsTaken(field, NULL, x, z) || PeopleWalk_IsTaken(field, NULL, doorX, doorZ) || !PeopleWalk_OpenDoor(field, doorX, doorZ)) {
        return;
    }
    MapObject *object = CreatePerson(field, walker, doorX, doorZ, dir);
    if (object == NULL) {
        Forget(field, walker);
        return;
    }
    walker->state = WALKER_WALKING;
    walker->step = 1;
    PeopleWalk_StepThroughDoor(object, &walker->gait, dir, IsFast(walker));
}

// Around whoever stands on the road.
static void PlanDetour(FieldSystem *field, Walker *walker, MapObject *object)
{
    int last = Travellers_LegSteps(walker->trip.road, walker->trip.back, walker->leg) - 1;
    for (int step = walker->step + 2; step <= walker->step + DETOUR_AHEAD && step <= last; step++) {
        int x, z;
        TileOf(walker, step, &x, &z);
        if (!PeopleWalk_IsLoaded(field, x, z) || PeopleWalk_IsTaken(field, object, x, z)) {
            continue;
        }
        int length = PeopleWalk_FindPath(field, object, x, z, walker->detour, DETOUR_MAX);
        if (length != 0 && length <= step - walker->step + 6) {
            walker->detourLength = length;
            walker->detourAt = 0;
            walker->detourGoal = step;
            walker->gait.blockedTicks = 0;
            return;
        }
    }
}

static void Walk(FieldSystem *field, Walker *walker, MapObject *object)
{
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    int steps = Travellers_LegSteps(walker->trip.road, walker->trip.back, walker->leg), dir;
    BOOL detour = walker->detourLength != 0;
    if (detour) {
        dir = walker->detour[walker->detourAt];
    } else {
        int restDir, seconds = walker->restTicks == 0 ? RestAt(&walker->trip, walker->leg, walker->step, &restDir) : 0;
        if (seconds != 0) {
            walker->state = WALKER_RESTING;
            walker->restTicks = FrameRate_Scale(seconds * 30);
            walker->restDir = restDir;
            walker->turnTicks = 0;
            return;
        }
        dir = StepDir(&walker->trip, walker->leg, walker->step);
        if (walker->step == steps - 1) {
            int doorX, doorZ;
            TileOf(walker, steps, &doorX, &doorZ);
            MapObject_TryFace(object, dir);
            if (!PeopleWalk_OpenDoor(field, doorX, doorZ)) {
                return;
            }
            PeopleWalk_StepThroughDoor(object, &walker->gait, dir, IsFast(walker));
            Follow(field, walker, x, z);
            walker->state = WALKER_ENTERING;
            return;
        }
    }
    int nextX = x + MapObject_GetDxFromDir(dir), nextZ = z + MapObject_GetDzFromDir(dir);
    if (!PeopleWalk_IsLoaded(field, nextX, nextZ)) {
        if (!PeopleWalk_InView(field, x, z, 0)) {
            Forget(field, walker);
        }
        return;
    }
    if (!PeopleWalk_Step(field, object, &walker->gait, dir, IsFast(walker))) {
        MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
        BOOL forPlayer = MapObject_GetX(player) == nextX && MapObject_GetZ(player) == nextZ;
        if (--walker->detourTicks <= 0 && walker->gait.blockedTicks >= (forPlayer ? FrameRate_Scale(PLAYER_TICKS) : 1)) {
            walker->detourTicks = FrameRate_Scale(PLAYER_TICKS);
            if (detour) {
                return; // Somebody stepped in the way again; that passes, or else they walk through.
            }
            PlanDetour(field, walker, object);
        }
        return;
    }
    walker->restTicks = 0;
    if (!detour) {
        if (walker->step > 0) {
            int behindX, behindZ;
            TileOf(walker, walker->step - 1, &behindX, &behindZ);
            CreatePartner(field, walker, behindX, behindZ, GetDirectionBetweenPoints(behindX, behindZ, x, z));
        }
        walker->step++;
    } else if (++walker->detourAt == walker->detourLength) {
        walker->detourLength = 0;
        walker->step = walker->detourGoal;
    }
    Follow(field, walker, x, z);
}

static void Rest(Walker *walker, MapObject *object)
{
    if (MapObject_GetFacingDir(object) != walker->restDir && --walker->turnTicks <= 0) {
        MapObject_TryFace(object, walker->restDir);
        walker->turnTicks = FrameRate_Scale(30); // After a talk they look at the player a little longer.
    }
    if (--walker->restTicks <= 0) {
        walker->restTicks = -1; // Not again on this tile
        walker->state = WALKER_WALKING;
    }
}

static void Arrive(Walker *walker)
{
    sArrived[sNextArrived] = walker->key;
    sNextArrived = (sNextArrived + 1) % ARRIVED_KEYS;
}

static void FollowInside(FieldSystem *field, Walker *walker)
{
    MapObject *partner = OverworldPokemon_GetObject(field, walker->partner);
    int doorX, doorZ;
    TileOf(walker, walker->step + 1, &doorX, &doorZ);
    if (partner != NULL && (MapObject_GetX(partner) != doorX || MapObject_GetZ(partner) != doorZ)) {
        if (abs(MapObject_GetX(partner) - doorX) + abs(MapObject_GetZ(partner) - doorZ) == 1) {
            if (PeopleWalk_OpenDoor(field, doorX, doorZ)) {
                Follow(field, walker, doorX, doorZ);
            }
            return;
        }
    }
    Forget(field, walker);
}

static void UpdateWalker(FieldSystem *field, Walker *walker)
{
    if (walker->state == WALKER_AT_DOOR) {
        LeaveDoor(field, walker);
        return;
    }
    MapObject *partner = OverworldPokemon_GetObject(field, walker->partner);
    if (walker->partner != OVERWORLD_POKEMON_NO_HANDLE && partner == NULL) {
        walker->partner = OVERWORLD_POKEMON_NO_HANDLE; // It made room for somebody more important.
        walker->partnerGone = TRUE;
    }
    BOOL partnerBusy = partner != NULL && PeopleWalk_Finish(partner, &walker->partnerGait) == PEOPLE_STEP_BUSY;
    if (walker->state == WALKER_INSIDE) {
        if (!partnerBusy) {
            FollowInside(field, walker);
        }
        return;
    }
    MapObject *object = FindObject(field, walker->handle);
    if (object == NULL) {
        Forget(field, walker);
        return;
    }
    if (PeopleWalk_Finish(object, &walker->gait) == PEOPLE_STEP_BUSY) {
        return;
    }
    int dx = abs(MapObject_GetX(object) - PlayerAvatar_GetXPos(field->playerAvatar));
    int dz = abs(MapObject_GetZ(object) - PlayerAvatar_GetZPos(field->playerAvatar));
    if (dx > FORGET_X || dz > FORGET_Z) {
        Forget(field, walker);
        return;
    }
    if (walker->state == WALKER_ENTERING) {
        Arrive(walker);
        MapObject_Delete(object);
        walker->handle = 0;
        walker->state = WALKER_INSIDE;
        return;
    }
    if (partnerBusy) {
        return;
    }
    if (walker->state == WALKER_RESTING) {
        Rest(walker, object);
    } else {
        Walk(field, walker, object);
    }
}

static BOOL IsNear(FieldSystem *field, int x, int z)
{
    return abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) <= SPAWN_X && abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) <= SPAWN_Z;
}

static BOOL IsRoadNear(FieldSystem *field, const TravelRoad *road)
{
    int x = PlayerAvatar_GetXPos(field->playerAvatar), z = PlayerAvatar_GetZPos(field->playerAvatar);
    for (int i = 0; i < road->legs; i++) {
        const TravelLeg *leg = &sLegs[road->firstLeg + i];
        if (x >= leg->box.minX - SPAWN_X && x <= leg->box.maxX + SPAWN_X && z >= leg->box.minZ - SPAWN_Z && z <= leg->box.maxZ + SPAWN_Z) {
            return TRUE;
        }
    }
    return FALSE;
}

static void Meet(FieldSystem *field, const TravelTrip *trip, const TravelPlace *place, BOOL arriving)
{
    u32 key = LegKey(trip, place->leg);
    Walker *walker = NULL;
    for (int i = 0; i < TRAVELLERS_MAX; i++) {
        if (sWalkers[i].state == WALKER_NONE) {
            walker = walker == NULL ? &sWalkers[i] : walker;
        } else if (sWalkers[i].key == key || (trip->person != TRAVELLER_NOBODY && sWalkers[i].trip.person == trip->person)) {
            return; // There is only one of each person.
        }
    }
    if (walker == NULL || WasArrived(key) || !IsNear(field, place->x, place->z) || !PeopleWalk_IsLoaded(field, place->x, place->z)) {
        return;
    }
    int steps = Travellers_LegSteps(trip->road, trip->back, place->leg);
    BOOL atDoor = place->step <= DOOR_STEPS;
    if (!atDoor) {
        u8 tile = TerrainCollisionManager_GetTileBehavior(field, place->x, place->z);
        int dx = abs(place->x - PlayerAvatar_GetXPos(field->playerAvatar)), dz = abs(place->z - PlayerAvatar_GetZPos(field->playerAvatar));
        // On a bridge, the ground's height is anybody's guess.
        if (place->step >= steps - 1 || (!arriving && PeopleWalk_InView(field, place->x, place->z, 1)) || dx + dz < 3
            || TileBehavior_IsBridge(tile) || TileBehavior_IsBridgeStart(tile) || PeopleWalk_IsTaken(field, NULL, place->x, place->z)) {
            return;
        }
    }
    *walker = (Walker) { .state = WALKER_AT_DOOR, .key = key, .trip = *trip, .leg = place->leg, .step = place->step };
    if (atDoor) {
        return;
    }
    if (CreatePerson(field, walker, place->x, place->z, place->dir) == NULL) {
        Forget(field, walker);
        return;
    }
    walker->state = WALKER_WALKING;
    int behindX, behindZ, x, z;
    TileOf(walker, place->step - 1, &behindX, &behindZ);
    TileOf(walker, place->step, &x, &z);
    if (!PeopleWalk_IsTaken(field, NULL, behindX, behindZ)) {
        CreatePartner(field, walker, behindX, behindZ, GetDirectionBetweenPoints(behindX, behindZ, x, z));
    }
    if (place->restSeconds != 0) {
        walker->state = WALKER_RESTING;
        walker->restTicks = FrameRate_Scale(place->restSeconds * 30);
        walker->restDir = place->dir;
    }
}

static void Scan(FieldSystem *field, BOOL arriving)
{
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    s64 time = (s64)RTC_ConvertDateToDay(&now->date) * DAY_SECONDS + now->time.hour * 3600 + now->time.minute * 60 + now->time.second;
    s64 slot = time / TRAVEL_SLOT_SECONDS;
    for (int road = 0; road < NELEMS(sRoads); road++) {
        if (!IsRoadNear(field, &sRoads[road])) {
            continue;
        }
        for (int way = 0; way < 2 * TRAVEL_SLOTS_BACK; way++) {
            TravelTrip trip;
            TravelPlace place;
            if (slot >= way / 2 && Travellers_GetTrip(road, way % 2, slot - way / 2, &trip) && trip.departure <= time
                && Travellers_Locate(&trip, (int)(time - trip.departure) * 1000, &place) == TRAVEL_OUTSIDE) {
                Meet(field, &trip, &place, arriving);
            }
        }
    }
}

static BOOL IsAllowed(FieldSystem *field)
{
    return PortOptions_Travellers() && field->playerAvatar != NULL && field->mapObjMan != NULL && MapObjectMan_IsDrawInitialized(field->mapObjMan)
        && field->mapLoadType == MAP_LOAD_TYPE_OVERWORLD && MapHeader_IsOnMainMatrix(field->location->mapHeaderID);
}

void Travellers_Arrive(void)
{
    sArriving = TRUE;
}

void Travellers_Update(FieldSystem *field)
{
    if (sOwner != field) {
        memset(sWalkers, 0, sizeof(sWalkers));
        sOwner = field;
        sArriving = TRUE;
    }
    if (!IsAllowed(field)) {
        for (int i = 0; i < TRAVELLERS_MAX; i++) {
            if (sWalkers[i].state != WALKER_NONE && field->mapObjMan != NULL) {
                Forget(field, &sWalkers[i]);
            }
        }
        return;
    }
    BOOL arriving = sArriving;
    sArriving = FALSE;
    if (!arriving && (field->processManager->pause || FieldSystem_IsRunningTask(field))) {
        return;
    }
    for (int i = 0; i < TRAVELLERS_MAX; i++) {
        if (sWalkers[i].state != WALKER_NONE && !(arriving && sWalkers[i].state == WALKER_AT_DOOR)) {
            UpdateWalker(field, &sWalkers[i]);
        } else if (sWalkers[i].state == WALKER_AT_DOOR) {
            memset(&sWalkers[i], 0, sizeof(sWalkers[i]));
        }
    }
    if (arriving || --sScanTicks <= 0) {
        sScanTicks = FrameRate_Scale(SCAN_TICKS);
        Scan(field, arriving);
    }
}

BOOL Travellers_GetSocialInfo(FieldSystem *field, const MapObject *object, int *nature, BOOL *passing)
{
    int slot = (int)MapObject_GetLocalID(object) - LOCAL_ID;
    if (sOwner != field || slot < 0 || slot >= TRAVELLERS_MAX) {
        return FALSE;
    }
    const Walker *walker = &sWalkers[slot];
    if (walker->handle != MapObject_GetPokemonActorHandle(object)
        || (walker->state != WALKER_WALKING && walker->state != WALKER_RESTING)
        || walker->step < 2 || walker->step + 1 >= Travellers_LegSteps(walker->trip.road, walker->trip.back, walker->leg)) {
        return FALSE;
    }
    *nature = PeopleSocial_Traveller(walker->trip.person, walker->trip.roll);
    *passing = walker->state == WALKER_WALKING;
    return TRUE;
}

MapObject *Travellers_GetPartner(FieldSystem *field, int index)
{
    const Walker *walker = &sWalkers[index];
    if (sOwner != field || (walker->state != WALKER_WALKING && walker->state != WALKER_RESTING)) {
        return NULL;
    }
    return OverworldPokemon_GetObject(field, walker->partner);
}

BOOL Travellers_GetSnapshot(FieldSystem *field, int index, TravellerSnapshot *snapshot)
{
    const Walker *walker = &sWalkers[index];
    MapObject *object = sOwner == field && walker->state != WALKER_NONE ? FindObject(field, walker->handle) : NULL;
    if (object == NULL) {
        return FALSE;
    }
    *snapshot = (TravellerSnapshot) {
        .road = walker->trip.road,
        .kind = walker->trip.kind,
        .person = walker->trip.person,
        .wish = TravellerBattles_Wish(field, walker->trip.person, walker->trip.roll),
        .partner = walker->partner != OVERWORLD_POKEMON_NO_HANDLE ? walker->partnerSpecies : SPECIES_NONE,
        .x = MapObject_GetX(object),
        .z = MapObject_GetZ(object),
        .back = walker->trip.back,
        .resting = walker->state == WALKER_RESTING,
    };
    return TRUE;
}

static void SetPlace(StringTemplate *names, int index, u16 map)
{
    String *name = String_Init(22, HEAP_ID_FIELD1);
    MapHeader_LoadName(map, HEAP_ID_FIELD1, name);
    StringTemplate_SetString(names, index, name, 0, 1, GAME_LANGUAGE);
    String_Free(name);
}

static void SetSpecies(StringTemplate *names, int index, u16 species)
{
    String *name = MessageUtil_SpeciesName(species, HEAP_ID_FIELD1);
    StringTemplate_SetString(names, index, name, 0, 1, GAME_LANGUAGE);
    String_Free(name);
}

// A species that only visits, on a stretch they have already walked.
static u16 FindRumour(FieldSystem *field, const Walker *walker, u16 *map)
{
    static WildEncounters encounters;
    u16 last = MAP_HEADER_EVERYWHERE;
    for (int step = walker->step; step >= 0; step -= 16) {
        int x, z;
        TileOf(walker, step, &x, &z);
        *map = MapMatrix_GetMapHeaderIDAtCoords(field->mapMatrix, x / MAP_TILES_COUNT_X, z / MAP_TILES_COUNT_Z);
        if (*map == last || *map >= MAP_HEADER_COUNT || !MapHeader_HasWildEncounters(*map)) {
            continue;
        }
        last = *map;
        WildVisitors visitors;
        MapHeaderData_LoadWildEncounters(&encounters, *map);
        WildVisitors_Now(field, *map, &encounters, FALSE, &visitors);
        if (visitors.count != 0) {
            return visitors.species[Mix(walker->trip.roll, 'V') % visitors.count];
        }
    }
    return SPECIES_NONE;
}

static BOOL IsBadWeather(int weather)
{
    return weather == OVERWORLD_WEATHER_FOG || (weather >= OVERWORLD_WEATHER_RAINING && weather <= OVERWORLD_WEATHER_BLIZZARD);
}

// The nearest place with bad weather on the rest of their road, or on what they have walked of it.
static int FindBadWeather(FieldSystem *field, const Walker *walker, BOOL ahead, u16 *map)
{
    int direction = ahead ? 1 : -1, legs = sRoads[walker->trip.road].legs;
    for (int leg = walker->leg; leg >= 0 && leg < legs; leg += direction) {
        int last = Travellers_LegSteps(walker->trip.road, walker->trip.back, leg);
        for (int step = leg == walker->leg ? walker->step : ahead ? 0 : last; step >= 0 && step <= last; step += 16 * direction) {
            int x, z;
            Travellers_GetTile(walker->trip.road, walker->trip.back, leg, step, &x, &z);
            *map = MapMatrix_GetMapHeaderIDAtCoords(field->mapMatrix, x / MAP_TILES_COUNT_X, z / MAP_TILES_COUNT_Z);
            // Not where you are standing, and what is always so is no news.
            if (*map == field->location->mapHeaderID || !MovingWeather_Covers(*map)) {
                continue;
            }
            int weather = FieldSystem_GetWeather(field, *map);
            if (IsBadWeather(weather) && weather != MapHeader_GetWeatherType(*map)) {
                return weather;
            }
        }
    }
    return OVERWORLD_WEATHER_CLEAR;
}

static u16 TalkAboutWeather(FieldSystem *field, const Walker *walker, u32 roll, StringTemplate *names)
{
    u16 here = field->location->mapHeaderID, map;
    if (!PortOptions_MovingWeather() || !MovingWeather_Covers(here) || IsSnowRoad(walker->trip.road)) {
        return 0xFFFF;
    }
    int now = FieldSystem_GetWeather(field, here);
    int behind = FindBadWeather(field, walker, FALSE, &map);
    if (IsBadWeather(now) && (behind == OVERWORLD_WEATHER_CLEAR || roll & 0x200)) {
        return now == OVERWORLD_WEATHER_FOG ? Travellers_Text_HereFog
            : MovingWeather_IsWet(now)      ? Travellers_Text_HereWet
                                            : Travellers_Text_HereSnow;
    }
    if (behind != OVERWORLD_WEATHER_CLEAR) {
        SetPlace(names, 1, map);
        return behind == OVERWORLD_WEATHER_FOG         ? Travellers_Text_BehindFog
            : behind == OVERWORLD_WEATHER_THUNDERSTORM ? Travellers_Text_BehindStorm
            : MovingWeather_IsWet(behind)              ? Travellers_Text_BehindRain
                                                       : Travellers_Text_BehindSnow;
    }
    for (int minutes = 30; minutes <= 120; minutes += 30) {
        int soon = FieldSystem_GetWeatherAhead(field, here, minutes * 60);
        if (IsBadWeather(soon) && soon != OVERWORLD_WEATHER_FOG) {
            return soon == OVERWORLD_WEATHER_THUNDERSTORM ? Travellers_Text_SoonStorm
                : MovingWeather_IsWet(soon)               ? Travellers_Text_SoonRain
                                                          : Travellers_Text_SoonSnow;
        }
    }
    if (FindBadWeather(field, walker, TRUE, &map) != OVERWORLD_WEATHER_CLEAR) {
        SetPlace(names, 1, map);
        return Travellers_Text_AheadBad;
    }
    return 0xFFFF;
}

static const Walker *FindSpokenTo(const MapObject *object)
{
    for (int i = 0; i < TRAVELLERS_MAX; i++) {
        if (sWalkers[i].state != WALKER_NONE && sWalkers[i].handle != 0 && sWalkers[i].handle == MapObject_GetPokemonActorHandle(object)) {
            sTalking = i;
            return &sWalkers[i];
        }
    }
    return NULL;
}

static u16 SmallTalk(FieldSystem *field, const Walker *walker, StringTemplate *names)
{
    static const u16 sGeneral[] = {
        Travellers_Text_Any1, Travellers_Text_Any2, Travellers_Text_Any3, Travellers_Text_Any4, Travellers_Text_Any5, Travellers_Text_Any6
    };
    static const u16 sVoices[][2] = {
        [VOICE_HIKER] = { Travellers_Text_Hiker1, Travellers_Text_Hiker2 },
        [VOICE_JOGGER] = { Travellers_Text_Jogger1, Travellers_Text_Jogger2 },
        [VOICE_TRAINER] = { Travellers_Text_Trainer1, Travellers_Text_Trainer2 },
        [VOICE_CHILD] = { Travellers_Text_Child1, Travellers_Text_Child2 },
        [VOICE_ELDER] = { Travellers_Text_Elder1, Travellers_Text_Elder2 },
        [VOICE_POLICE] = { Travellers_Text_Police1, Travellers_Text_Police2 },
        [VOICE_SNOW] = { Travellers_Text_Snow1, Travellers_Text_Snow2 },
    };
    const TravelTrip *trip = &walker->trip;
    u32 roll = Mix(trip->roll, 'W');
    SetPlace(names, 0, Travellers_Destination(trip));
    SetPlace(names, 1, sRoads[trip->road].ends[trip->back ? 1 : 0]);

    u16 warning = Mix(roll, 6) % 100 < WEATHER_TALK_PERCENT ? TalkAboutWeather(field, walker, roll, names) : 0xFFFF;
    if (warning != 0xFFFF) {
        return warning;
    }
    u16 map, rumour = roll % 100 < 40 ? FindRumour(field, walker, &map) : SPECIES_NONE;
    if (rumour != SPECIES_NONE) {
        SetPlace(names, 1, map);
        SetSpecies(names, 2, rumour);
        return roll & 0x100 ? Travellers_Text_Rumour1 : Travellers_Text_Rumour2;
    }
    if (walker->state == WALKER_RESTING && Mix(roll, 1) % 2 == 0) {
        return Travellers_Text_Rest;
    }
    if (walker->partner != OVERWORLD_POKEMON_NO_HANDLE && Mix(roll, 2) % 3 == 0) {
        SetSpecies(names, 2, walker->partnerSpecies);
        return roll & 0x100 ? Travellers_Text_Partner1 : Travellers_Text_Partner2;
    }
    if (PortOptions_SocialInteractions() && Mix(roll, 'S') % 3 == 0) {
        static const u16 habits[PEOPLE_NATURE_COUNT][2] = {
            [PEOPLE_FRIENDLY] = { Travellers_Text_Friendly1, Travellers_Text_Friendly2 },
            [PEOPLE_SHY] = { Travellers_Text_Shy1, Travellers_Text_Shy2 },
            [PEOPLE_CURIOUS] = { Travellers_Text_Curious1, Travellers_Text_Curious2 },
            [PEOPLE_PLAYFUL] = { Travellers_Text_Playful1, Travellers_Text_Playful2 },
            [PEOPLE_MUSICAL] = { Travellers_Text_Musical1, Travellers_Text_Musical2 },
            [PEOPLE_BRISK] = { Travellers_Text_Brisk1, Travellers_Text_Brisk2 },
        };
        return habits[PeopleSocial_Traveller(trip->person, trip->roll)][roll & 1];
    }
    int voice = sKinds[trip->kind].voice;
    if (voice != VOICE_ANY && Mix(roll, 3) % 4 != 0) {
        return sVoices[voice][Mix(roll, 4) % 2];
    }
    int hour = SaveData_GetGameTime(field->saveData)->time.hour;
    if (hour < 6 || hour >= 20) {
        return Travellers_Text_Night;
    }
    return sGeneral[Mix(roll, 5) % NELEMS(sGeneral)];
}

u16 Travellers_Talk(FieldSystem *field, const MapObject *object, StringTemplate *names, BOOL *wantsBattle)
{
    static const u16 sChallenges[] = {
        [VOICE_ANY] = Travellers_Text_ChallengeAny,
        [VOICE_HIKER] = Travellers_Text_ChallengeHiker,
        [VOICE_JOGGER] = Travellers_Text_ChallengeJogger,
        [VOICE_TRAINER] = Travellers_Text_ChallengeTrainer,
        [VOICE_CHILD] = Travellers_Text_ChallengeChild,
        [VOICE_ELDER] = Travellers_Text_ChallengeElder,
        [VOICE_POLICE] = Travellers_Text_ChallengePolice,
        [VOICE_SNOW] = Travellers_Text_ChallengeSnow,
    };
    const Walker *walker = FindSpokenTo(object);

    *wantsBattle = FALSE;
    if (walker == NULL) {
        return Travellers_Text_Any4;
    }
    switch (TravellerBattles_Wish(field, walker->trip.person, walker->trip.roll)) {
    case TRAVELLER_WANTS_BATTLE:
        *wantsBattle = TRUE;
        TravellerBattles_SetName(names, 0, walker->trip.person);
        return sChallenges[sKinds[walker->trip.kind].voice];
    case TRAVELLER_HAS_BATTLED:
        return Mix(walker->trip.roll, 7) % 2 ? Travellers_Text_Again1 : Travellers_Text_Again2;
    default:
        return SmallTalk(field, walker, names);
    }
}

u16 Travellers_PrepareBattle(FieldSystem *field)
{
    static const u16 sDefeats[] = {
        [VOICE_ANY] = Travellers_Text_DefeatAny,
        [VOICE_HIKER] = Travellers_Text_DefeatHiker,
        [VOICE_JOGGER] = Travellers_Text_DefeatJogger,
        [VOICE_TRAINER] = Travellers_Text_DefeatTrainer,
        [VOICE_CHILD] = Travellers_Text_DefeatChild,
        [VOICE_ELDER] = Travellers_Text_DefeatElder,
        [VOICE_POLICE] = Travellers_Text_DefeatPolice,
        [VOICE_SNOW] = Travellers_Text_DefeatSnow,
    };
    const TravelTrip *trip = &sWalkers[sTalking].trip;

    return TravellerBattles_Prepare(field, trip->person, trip->roll, sDefeats[sKinds[trip->kind].voice]);
}
