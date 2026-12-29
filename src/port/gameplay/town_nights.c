#include "port/gameplay/town_nights.h"

#include "generated/map_headers.h"
#include "generated/movement_types.h"

#include "field/field_system.h"

#include "port/gameplay/moving_weather.h"
#include "port/gameplay/people_walk.h"
#include "port/gameplay/people_social.h"
#include "port/gameplay/port_options.h"
#include "port/visuals/frame_rate.h"

#include "field_overworld_weather.h"
#include "field_task.h"
#include "map_header.h"
#include "map_header_data.h"
#include "map_object_move.h"
#include "math_util.h"
#include "player_avatar.h"
#include "rtc.h"
#include "system_data.h"
#include "terrain_collision_manager.h"

enum TownRole {
    TOWN_CHILD,
    TOWN_ADULT,
    TOWN_LATE,
};

typedef struct TownPerson {
    u16 map;
    u8 localID;
    u8 leader; // Whose hours they keep; companions leave together.
    u8 role;
    u8 settled; // Always at the same place, by day
    u16 doorX, doorZ; // Of the house they go to, from the south
} TownPerson;

#define SPOT_LOOK_AROUND 4

typedef struct TownSpot {
    u16 map;
    u16 x, z;
    u8 dir;
    u8 paired; // With the one after or before it
} TownSpot;

#include "town_nights_data.h"

typedef struct TownHours {
    u16 leave, leaveSpread; // Minutes of the day, and the time over which people leave.
    u16 back, backSpread;
    u8 stayPercent; // Out all night.
} TownHours;

static const TownHours sHours[] = {
    [TOWN_CHILD] = { 19 * 60, 60, 7 * 60, 60, 0 },
    [TOWN_ADULT] = { 20 * 60, 120, 6 * 60, 90, 8 },
    [TOWN_LATE] = { 21 * 60 + 30, 120, 6 * 60 + 30, 90, 40 },
};

#define NOON           (12 * 60)
#define DAY_MINUTES    (24 * 60)
#define UPDATE_TICKS   15
#define MORNING_END    (9 * 60 + 30) // And up to an hour more
#define EVENING_START  (16 * 60 + 30) // And up to an hour and a half more
#define MEET_PERCENT   70
#define PAIR_PERCENT   65
#define TOWN_PEOPLE    24
#define TOWN_SPOTS     16
#define STROLLS_MAX    6
#define REPLAN_TICKS   30
#define NOTICE_SECONDS 75 // Until the last one makes for home when it rains, or comes back out
#define WET_PERCENT    15 // Of the grown-ups don't mind.

enum StrollState {
    STROLL_NONE,
    STROLL_FROM_DOOR, // Not out yet
    STROLL_WALKING,
    STROLL_ENTERING,
};

// Somebody on their way where the player can see it.
typedef struct Stroll {
    enum StrollState state;
    u16 map;
    u8 localID;
    TownPlace goal;
    PeopleStep gait;
    BOOL hurry;
    int length, at;
    int waitTicks;
    u8 path[PEOPLE_PATH_MAX];
} Stroll;

static BOOL sArriving = TRUE;
static int sTicks;
static Stroll sStrolls[STROLLS_MAX];

static const TownPerson *FindPerson(int map, int localID)
{
    for (int i = 0; i < NELEMS(sTownPeople); i++) {
        if (sTownPeople[i].map == map && sTownPeople[i].localID == localID) {
            return &sTownPeople[i];
        }
    }
    return NULL;
}

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

BOOL TownNights_IsListed(int map, int localID)
{
    return FindPerson(map, localID) != NULL;
}

BOOL TownNights_IsHome(int map, int localID, int day, int minute)
{
    const TownPerson *person = FindPerson(map, localID);
    if (person == NULL) {
        return FALSE;
    }
    // A night belongs to the day it began on, and each has its own late walkers.
    int evening = minute < NOON ? day - 1 : day;
    const TownHours *hours = &sHours[person->role];
    u32 roll = Mix(Mix(Mix('N', map), person->leader), evening);
    if (roll % 100 < hours->stayPercent) {
        return FALSE;
    }
    int leave = hours->leave + Mix(roll, 'L') % hours->leaveSpread, back = hours->back + Mix(roll, 'B') % hours->backSpread;
    return minute >= NOON ? minute >= leave : minute < back;
}

// Who meets where this morning or evening: the spot of each of the town's people, or -1.
static void AssignSpots(int map, int day, int period, BOOL social, const TownSpot *spots[TOWN_SPOTS], int assigned[TOWN_PEOPLE], int *firstPerson)
{
    int spotCount = 0, people = 0, first = -1;
    for (int i = 0; i < NELEMS(sTownSpots) && spotCount < TOWN_SPOTS; i++) {
        if (sTownSpots[i].map == map) {
            spots[spotCount++] = &sTownSpots[i];
        }
    }
    for (int i = 0; i < NELEMS(sTownPeople) && people < TOWN_PEOPLE; i++) {
        if (sTownPeople[i].map == map) {
            first = first < 0 ? i : first;
            assigned[people++] = -1;
        }
    }
    *firstPerson = first;
    BOOL taken[TOWN_SPOTS] = { FALSE }, asked[TOWN_PEOPLE] = { FALSE };
    u32 roll = Mix(Mix(Mix('R', map), day), period);
    for (int turn = 0; turn < people; turn++) {
        // A new order every time
        int next = -1;
        u32 best = 0;
        for (int i = 0; i < people; i++) {
            u32 rank = Mix(roll, i);
            if (!asked[i] && (next < 0 || rank < best)) {
                next = i;
                best = rank;
            }
        }
        asked[next] = TRUE;
        u32 own = Mix(best, 'G');
        const TownPerson *person = &sTownPeople[first + next];
        int meeting = MEET_PERCENT, pairing = PAIR_PERCENT;
        if (social) {
            const SocialHabits *habits = &gSocialHabits[PeopleSocial_Resident(map, person->localID)];
            meeting = habits->visitPercent;
            pairing = habits->pairPercent;
        }
        if (person->settled || (int)(own % 100) >= meeting) {
            continue;
        }
        int free[TOWN_SPOTS], freeCount = 0, partners[TOWN_SPOTS], partnerCount = 0;
        for (int i = 0; i < spotCount; i++) {
            if (taken[i]) {
                continue;
            }
            free[freeCount++] = i;
            int other = spots[i]->dir == DIR_EAST ? i + 1 : i - 1;
            if (spots[i]->paired && taken[other]) {
                partners[partnerCount++] = i;
            }
        }
        if (freeCount == 0) {
            break;
        }
        int spot = partnerCount != 0 && (int)(Mix(own, 'P') % 100) < pairing ? partners[Mix(own, 'S') % partnerCount] : free[Mix(own, 'S') % freeCount];
        taken[spot] = TRUE;
        assigned[next] = spot;
    }
}

static TownPlace SpotOf(const TownPerson *person, int day, int period, BOOL social)
{
    const TownSpot *spots[TOWN_SPOTS];
    int assigned[TOWN_PEOPLE], first;
    AssignSpots(person->map, day, period, social, spots, assigned, &first);
    int spot = assigned[person - &sTownPeople[first]];
    if (spot < 0) {
        return (TownPlace) { .kind = TOWN_PLACE_USUAL };
    }
    TownPlace place = { TOWN_PLACE_SPOT, spots[spot]->x, spots[spot]->z, spots[spot]->dir };
    if (spots[spot]->paired) {
        // Alone, they look around.
        int other = place.dir == DIR_EAST ? spot + 1 : spot - 1;
        BOOL company = FALSE;
        for (int i = 0; first + i < NELEMS(sTownPeople) && i < TOWN_PEOPLE && sTownPeople[first + i].map == person->map; i++) {
            company |= assigned[i] == other;
        }
        place.dir = company ? place.dir : SPOT_LOOK_AROUND;
    }
    return place;
}

TownPlace TownNights_GetPlace(int map, int localID, int day, int minute, BOOL social)
{
    const TownPerson *person = FindPerson(map, localID);
    if (person == NULL || person->settled) {
        return (TownPlace) { .kind = TOWN_PLACE_USUAL };
    }
    // Whoever is out all night goes back at midnight, so that the spots are free in the morning.
    u32 roll = Mix(Mix(Mix('M', map), localID), day);
    if (minute < sHours[person->role].back) {
        return (TownPlace) { .kind = TOWN_PLACE_USUAL };
    }
    if (minute < MORNING_END + (int)(Mix(roll, 'E') % 60)) {
        return SpotOf(person, day, 0, social);
    }
    if (minute < EVENING_START + (int)(Mix(roll, 'S') % 90)) {
        return (TownPlace) { .kind = TOWN_PLACE_USUAL };
    }
    return SpotOf(person, day, 1, social);
}

BOOL TownNights_IsHouseDark(int x, int z, int day, int minute)
{
    int evening = minute < NOON ? day - 1 : day;
    u32 roll = Mix(Mix(Mix('H', x), z), evening);
    if (roll % 100 < 15) {
        return FALSE; // Somebody is up all night.
    }
    // Minutes since noon: lights out from 21:30 to 1:00, on again from 5:30 to 6:30.
    int time = (minute + DAY_MINUTES - NOON) % DAY_MINUTES;
    return time >= 570 + (int)(Mix(roll, 'L') % 210) && time < 1050 + (int)(Mix(roll, 'B') % 60);
}

BOOL TownNights_IsHouseDarkNow(FieldSystem *field, int x, int z)
{
    if (!PortOptions_TownNights()) {
        return FALSE;
    }
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    return TownNights_IsHouseDark(x, z, RTC_ConvertDateToDay(&now->date), now->time.hour * 60 + now->time.minute);
}

// Out of the rain. In Snowpoint City they are used to the weather.
static BOOL IsShelteringNow(FieldSystem *field, int map, int localID)
{
    const TownPerson *person = PortOptions_MovingWeather() && PortOptions_TownRoutines() && map != MAP_HEADER_SNOWPOINT_CITY ? FindPerson(map, localID) : NULL;
    if (person == NULL) {
        return FALSE;
    }
    u32 roll = Mix(Mix(Mix('U', map), person->leader), SaveData_GetGameTime(field->saveData)->date.day);
    if (person->role != TOWN_CHILD && roll % 100 < WET_PERCENT) {
        return FALSE;
    }
    return MovingWeather_IsRough(FieldSystem_GetWeatherAhead(field, map, -(int)(Mix(roll, 'D') % NOTICE_SECONDS)));
}

static BOOL IsHomeNow(FieldSystem *field, int map, int localID)
{
    if (IsShelteringNow(field, map, localID)) {
        return TRUE;
    }
    if (!PortOptions_TownNights()) {
        return FALSE;
    }
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    return TownNights_IsHome(map, localID, RTC_ConvertDateToDay(&now->date), now->time.hour * 60 + now->time.minute);
}

// Events that stand for a neighboring map's object carry its map in place of the flag.
static int EventOwner(FieldSystem *field, const ObjectEvent *event)
{
    return event->script == 0xFFFF ? event->hiddenFlag : field->location->mapHeaderID;
}

static MapObject *FindObject(FieldSystem *field, int map, int localID)
{
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if (MapObject_GetPokemonActorHandle(object) == 0 && MapObject_GetLocalID(object) == localID && MapObject_GetEventOwner(object) == map) {
            return object;
        }
    }
    return NULL;
}

BOOL TownNights_StaysHome(FieldSystem *field, const ObjectEvent *event)
{
    int owner = EventOwner(field, event);
    // Somebody already in view stays until the update finds them out of sight.
    return IsHomeNow(field, owner, event->localID) && FindObject(field, owner, event->localID) == NULL;
}

void TownNights_Arrive(void)
{
    sArriving = TRUE;
}

static const ObjectEvent *FindEvent(FieldSystem *field, int map, int localID)
{
    const ObjectEvent *events = MapHeaderData_GetObjectEvents(field);
    for (int i = 0; i < MapHeaderData_GetNumObjectEvents(field); i++) {
        if (events[i].localID == localID && EventOwner(field, &events[i]) == map) {
            return &events[i];
        }
    }
    return NULL;
}

// Where they should be now, with the tile of their event if that is their usual place.
static TownPlace PlaceNow(FieldSystem *field, const ObjectEvent *event)
{
    int map = EventOwner(field, event);
    TownPlace place = { .kind = TOWN_PLACE_USUAL };
    if (IsHomeNow(field, map, event->localID)) {
        const TownPerson *person = FindPerson(map, event->localID);
        return (TownPlace) { TOWN_PLACE_HOME, person->doorX, person->doorZ, DIR_SOUTH };
    }
    if (PortOptions_TownRoutines()) {
        const GameTime *now = SaveData_GetGameTime(field->saveData);
        place = TownNights_GetPlace(map, event->localID, RTC_ConvertDateToDay(&now->date), now->time.hour * 60 + now->time.minute, PortOptions_SocialInteractions());
    }
    if (place.kind == TOWN_PLACE_USUAL) {
        place.x = event->x;
        place.z = event->z;
        place.dir = event->dir;
    }
    return place;
}

static int MovementAt(const TownPlace *place, const ObjectEvent *event)
{
    if (place->kind == TOWN_PLACE_USUAL) {
        return event->movementType;
    }
    return place->dir == SPOT_LOOK_AROUND ? MOVEMENT_TYPE_LOOK_AROUND : MOVEMENT_TYPE_LOOK_NORTH + place->dir;
}

// Without any memory of its own, this also puts people right who were saved elsewhere.
static BOOL IsSettledAt(const MapObject *object, const TownPlace *place, const ObjectEvent *event)
{
    return MapObject_GetXInitial(object) == place->x && MapObject_GetZInitial(object) == place->z
        && MapObject_GetMovementType(object) == MovementAt(place, event)
        // SetOut's range tells who was interrupted on the way.
        && MapObject_GetMovementRangeX(object) == (place->kind == TOWN_PLACE_USUAL ? event->movementRangeX : 0);
}

static void Settle(MapObject *object, const TownPlace *place, const ObjectEvent *event)
{
    int dir = place->dir == SPOT_LOOK_AROUND ? DIR_SOUTH : place->dir;
    MapObject_SetXInitial(object, place->x);
    MapObject_SetZInitial(object, place->z);
    MapObject_SetYInitial(object, MapObject_GetY(object));
    MapObject_SetInitialDir(object, dir);
    MapObject_SetMovementRangeX(object, place->kind == TOWN_PLACE_USUAL ? event->movementRangeX : 0);
    MapObject_SetMovementRangeZ(object, place->kind == TOWN_PLACE_USUAL ? event->movementRangeZ : 0);
    MapObject_SwitchMovementType(object, MovementAt(place, event));
    MapObject_TryFace(object, dir);
}

static void Put(FieldSystem *field, MapObject *object, const TownPlace *place, const ObjectEvent *event)
{
    u8 source;
    fx32 height = place->kind == TOWN_PLACE_USUAL ? event->y
        : TerrainCollisionManager_GetHeight(field, event->y, (place->x * 16 + 8) * FX32_ONE, (place->z * 16 + 8) * FX32_ONE, &source);
    MapObject_SetPosDirFromCoords(object, place->x, height / (8 * FX32_ONE), place->z, place->dir == SPOT_LOOK_AROUND ? DIR_SOUTH : place->dir);
    MapObject_RecalculateObjectHeight(object);
    Settle(object, place, event);
}

static MapObject *Create(FieldSystem *field, const ObjectEvent *event)
{
    return MapObjectMan_AddMapObjectFromHeader(field->mapObjMan, event, field->location->mapHeaderID);
}

static Stroll *FindStroll(int map, int localID)
{
    for (int i = 0; i < STROLLS_MAX; i++) {
        if (sStrolls[i].state != STROLL_NONE && sStrolls[i].map == map && sStrolls[i].localID == localID) {
            return &sStrolls[i];
        }
    }
    return NULL;
}

BOOL TownNights_CanSocialize(int map, int localID)
{
    const TownPerson *person = FindPerson(map, localID);
    return person && !person->settled && !FindStroll(map, localID);
}

static BOOL StartStroll(int map, const ObjectEvent *event, const TownPlace *goal, enum StrollState state)
{
    for (int i = 0; i < STROLLS_MAX; i++) {
        if (sStrolls[i].state == STROLL_NONE) {
            sStrolls[i] = (Stroll) { .state = state, .map = map, .localID = event->localID, .goal = *goal };
            return TRUE;
        }
    }
    return FALSE;
}

// No movement of their own, and out of their usual range. Settle undoes both.
static void SetOut(MapObject *object)
{
    MapObject_SwitchMovementType(object, MOVEMENT_TYPE_NONE);
    MapObject_SetMovementRangeX(object, -1);
    MapObject_SetMovementRangeZ(object, -1);
}

static BOOL StandsStill(const MapObject *object)
{
    const VecFx32 *position = MapObject_GetPos(object);
    return !MapObject_IsMoving(object) && !MapObject_IsMovementPaused(object)
        && position->x == (MapObject_GetX(object) * 16 + 8) * FX32_ONE && position->z == (MapObject_GetZ(object) * 16 + 8) * FX32_ONE;
}

static void UpdateStroll(FieldSystem *field, Stroll *stroll)
{
    const ObjectEvent *event = FindEvent(field, stroll->map, stroll->localID);
    if (event == NULL) {
        stroll->state = STROLL_NONE; // Out of the loaded maps
        return;
    }
    MapObject *object = FindObject(field, stroll->map, stroll->localID);
    if (stroll->state == STROLL_FROM_DOOR) {
        const TownPerson *person = FindPerson(stroll->map, stroll->localID);
        int x = person->doorX, z = person->doorZ;
        if (object != NULL || !PeopleWalk_IsLoaded(field, x, z)) {
            stroll->state = STROLL_NONE;
            return;
        }
        if (PeopleWalk_IsTaken(field, NULL, x, z) || PeopleWalk_IsTaken(field, NULL, x, z + 1) || !PeopleWalk_OpenDoor(field, x, z)
            || (object = Create(field, event)) == NULL) {
            return;
        }
        TownPlace door = { TOWN_PLACE_SPOT, x, z, DIR_SOUTH };
        Put(field, object, &door, event);
        SetOut(object);
        PeopleWalk_StepThroughDoor(object, &stroll->gait, DIR_SOUTH, FALSE);
        stroll->state = STROLL_WALKING;
        return;
    }
    if (object == NULL) {
        stroll->state = STROLL_NONE;
        return;
    }
    if (PeopleWalk_Finish(object, &stroll->gait) == PEOPLE_STEP_BUSY) {
        return;
    }
    if (stroll->state == STROLL_WALKING && !stroll->hurry && IsShelteringNow(field, stroll->map, stroll->localID)) {
        // Wherever they were going, now it's home.
        stroll->hurry = TRUE;
        stroll->goal = PlaceNow(field, event);
        stroll->length = stroll->at = stroll->waitTicks = 0;
    }
    BOOL home = stroll->goal.kind == TOWN_PLACE_HOME;
    int x = MapObject_GetX(object), z = MapObject_GetZ(object), goalX = stroll->goal.x, goalZ = stroll->goal.z + home;
    BOOL unseen = !PeopleWalk_InView(field, x, z, 0) && (home || !PeopleWalk_InView(field, goalX, goalZ, 0));
    if (stroll->state == STROLL_ENTERING || (home && unseen)) {
        MapObject_Delete(object);
        stroll->state = STROLL_NONE;
        return;
    }
    if (unseen && PeopleWalk_IsLoaded(field, goalX, goalZ) && !PeopleWalk_IsTaken(field, object, goalX, goalZ)) {
        Put(field, object, &stroll->goal, event);
        stroll->state = STROLL_NONE;
        return;
    }
    if (x == goalX && z == goalZ) {
        if (!home) {
            Settle(object, &stroll->goal, event);
            stroll->state = STROLL_NONE;
            return;
        }
        MapObject_TryFace(object, DIR_NORTH);
        if (PeopleWalk_OpenDoor(field, stroll->goal.x, stroll->goal.z)) {
            PeopleWalk_StepThroughDoor(object, &stroll->gait, DIR_NORTH, stroll->hurry);
            stroll->state = STROLL_ENTERING;
        }
        return;
    }
    if (stroll->waitTicks > 0) {
        stroll->waitTicks--;
    }
    // At the start, and around whoever stands in the way
    if (stroll->at == stroll->length || (stroll->gait.blockedTicks != 0 && stroll->waitTicks == 0)) {
        if (stroll->waitTicks > 0) {
            return;
        }
        stroll->waitTicks = FrameRate_Scale(REPLAN_TICKS);
        int length = PeopleWalk_FindPath(field, object, goalX, goalZ, stroll->path, PEOPLE_PATH_MAX);
        if (length != 0) {
            stroll->length = length;
            stroll->at = 0;
        } else if (stroll->at == stroll->length) {
            return;
        }
    }
    if (PeopleWalk_Step(field, object, &stroll->gait, stroll->path[stroll->at], stroll->hurry)) {
        stroll->at++;
    }
}

static void UpdatePerson(FieldSystem *field, const ObjectEvent *event, BOOL arriving)
{
    int map = EventOwner(field, event);
    const TownPerson *person = FindPerson(map, event->localID);
    if (person == NULL || FindStroll(map, event->localID) != NULL) {
        return;
    }
    TownPlace place = PlaceNow(field, event);
    MapObject *object = FindObject(field, map, event->localID);
    BOOL strolls = PortOptions_TownRoutines() && !person->settled && !arriving;
    BOOL goalSeen = !arriving && PeopleWalk_InView(field, place.x, place.z, 0);
    if (object == NULL) {
        if (place.kind == TOWN_PLACE_HOME) {
            return;
        }
        if (!goalSeen && !PeopleWalk_IsTaken(field, NULL, place.x, place.z)) {
            object = Create(field, event);
            if (object != NULL && place.kind == TOWN_PLACE_SPOT) {
                Put(field, object, &place, event);
            }
        } else if (goalSeen && strolls && PeopleWalk_IsLoaded(field, person->doorX, person->doorZ)) {
            StartStroll(map, event, &place, STROLL_FROM_DOOR);
        }
        return;
    }
    BOOL seen = !arriving && PeopleWalk_InView(field, MapObject_GetX(object), MapObject_GetZ(object), 0);
    if (place.kind == TOWN_PLACE_HOME) {
        if (!seen) {
            MapObject_Delete(object);
            return;
        }
    } else if (IsSettledAt(object, &place, event)) {
        return;
    } else if (!seen && !goalSeen) {
        MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
        // On arrival others may still be about to leave the tile.
        if (arriving ? MapObject_GetX(player) != place.x || MapObject_GetZ(player) != place.z : !PeopleWalk_IsTaken(field, object, place.x, place.z)) {
            Put(field, object, &place, event);
        }
        return;
    }
    if (strolls && StandsStill(object) && StartStroll(map, event, &place, STROLL_WALKING)) {
        SetOut(object);
    }
}

void TownNights_Update(FieldSystem *field)
{
    BOOL arriving = sArriving;
    if (!arriving && (field->processManager->pause || FieldSystem_IsRunningTask(field))) {
        return;
    }
    sArriving = FALSE;
    for (int i = 0; i < STROLLS_MAX; i++) {
        if (arriving) {
            sStrolls[i].state = STROLL_NONE;
        } else if (sStrolls[i].state != STROLL_NONE) {
            UpdateStroll(field, &sStrolls[i]);
        }
    }
    if (!arriving && --sTicks > 0) {
        return;
    }
    sTicks = FrameRate_Scale(UPDATE_TICKS);
    const ObjectEvent *events = MapHeaderData_GetObjectEvents(field);
    int count = MapHeaderData_GetNumObjectEvents(field);
    for (int i = 0; i < count; i++) {
        UpdatePerson(field, &events[i], arriving);
    }
}
