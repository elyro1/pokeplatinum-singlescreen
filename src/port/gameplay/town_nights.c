#include "port/gameplay/town_nights.h"

#include "generated/map_headers.h"

#include "port/gameplay/port_options.h"

#include "field/field_system.h"

#include "field_task.h"
#include "map_header.h"
#include "map_header_data.h"
#include "math_util.h"
#include "player_avatar.h"
#include "rtc.h"
#include "system_data.h"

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
} TownPerson;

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
#define VIEW_HEIGHT    11 // Tiles from the player, with room for a tall sprite.
#define VIEW_MARGIN    3

static BOOL sArriving = TRUE;
static int sTicks;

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

static BOOL IsHomeNow(FieldSystem *field, int map, int localID)
{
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

static BOOL InView(FieldSystem *field, int x, int z)
{
    int width = (field->npcSceneViewWidth > 256 ? field->npcSceneViewWidth : 256) / 32 + VIEW_MARGIN;
    int dx = x - PlayerAvatar_GetXPos(field->playerAvatar), dz = z - PlayerAvatar_GetZPos(field->playerAvatar);
    return dx >= -width && dx <= width && dz >= -VIEW_HEIGHT && dz <= VIEW_HEIGHT;
}

static BOOL TileTaken(FieldSystem *field, int x, int z)
{
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if ((MapObject_GetX(object) == x && MapObject_GetZ(object) == z) || (MapObject_GetXPrev(object) == x && MapObject_GetZPrev(object) == z)) {
            return TRUE;
        }
    }
    return FALSE;
}

void TownNights_Arrive(void)
{
    sArriving = TRUE;
}

void TownNights_Update(FieldSystem *field)
{
    BOOL arriving = sArriving;
    if (!arriving) {
        if (--sTicks > 0 || field->processManager->pause || FieldSystem_IsRunningTask(field)) {
            return;
        }
    }
    sArriving = FALSE;
    sTicks = UPDATE_TICKS;
    const ObjectEvent *events = MapHeaderData_GetObjectEvents(field);
    int count = MapHeaderData_GetNumObjectEvents(field);
    for (int i = 0; i < count; i++) {
        const ObjectEvent *event = &events[i];
        int owner = EventOwner(field, event);
        if (!TownNights_IsListed(owner, event->localID)) {
            continue;
        }
        BOOL home = IsHomeNow(field, owner, event->localID);
        MapObject *object = FindObject(field, owner, event->localID);
        if (home && object != NULL) {
            if (arriving || !InView(field, MapObject_GetX(object), MapObject_GetZ(object))) {
                MapObject_Delete(object);
            }
        } else if (!home && object == NULL) {
            if ((arriving || !InView(field, event->x, event->z)) && !TileTaken(field, event->x, event->z)) {
                MapObjectMan_AddMapObjectFromHeader(field->mapObjMan, event, field->location->mapHeaderID);
            }
        }
    }
}
