#include "port/gameplay/people_social.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "constants/field/map_load.h"

#include "field/field_system.h"
#include "port/gameplay/moving_weather.h"
#include "port/gameplay/people_walk.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/town_nights.h"
#include "port/gameplay/travellers.h"
#include "port/visuals/frame_rate.h"

#include "field_task.h"
#include "map_header.h"
#include "map_object.h"
#include "map_object_move.h"
#include "player_avatar.h"
#include "terrain_collision_manager.h"

#define SOCIAL_MAX    16
#define TARGET_PLAYER (-1)
#define TARGET_SELF   (-2)

const SocialHabits gSocialHabits[PEOPLE_NATURE_COUNT] = {
    [PEOPLE_FRIENDLY] = { 92, 95, 120 },
    [PEOPLE_SHY] = { 40, 15, 420 },
    [PEOPLE_CURIOUS] = { 85, 70, 190 },
    [PEOPLE_PLAYFUL] = { 82, 90, 145 },
    [PEOPLE_MUSICAL] = { 71, 75, 180 },
    [PEOPLE_BRISK] = { 50, 35, 300 },
};

typedef struct Person {
    MapObject *object;
    int map, id;
    u32 handle, roll;
    BOOL present, passing, greeted, answering;
    int target, age, delay, idle;
    SocialPose pose;
} Person;

static Person sPeople[SOCIAL_MAX];
static FieldSystem *sOwner;
static int sSkip;
static BOOL sSuspended;

// A separate stream per person. Watching people doesn't use the game's RNG.
static u32 Mix(u32 n)
{
    n = (n ^ (n >> 16)) * 0x85EBCA6B;
    n = (n ^ (n >> 13)) * 0xC2B2AE35;
    return n ^ (n >> 16);
}

int PeopleSocial_Resident(int map, int localID)
{
    return Mix(((u32)map << 16) | localID) % PEOPLE_NATURE_COUNT;
}

int PeopleSocial_Traveller(int person, u32 trip)
{
    // The few walkers without a name only have an identity for this trip.
    return Mix(person < 0 ? trip : 0x80000000u + person) % PEOPLE_NATURE_COUNT;
}

void PeopleSocial_Reset(void)
{
    memset(sPeople, 0, sizeof(sPeople));
    sOwner = NULL;
    sSkip = 0;
    sSuspended = FALSE;
}

static BOOL SamePerson(const Person *p, const MapObject *object)
{
    return p->object == object && p->id == MapObject_GetLocalID(object)
        && p->handle == MapObject_GetPokemonActorHandle(object) && p->map == MapObject_GetEventOwner(object);
}

const SocialPose *PeopleSocial_Get(const MapObject *object)
{
    if (!sOwner || sSuspended || MapObject_FieldSystem(object) != sOwner || !PortOptions_SocialInteractions()) {
        return NULL;
    }
    for (int i = 0; i < SOCIAL_MAX; i++) {
        if (SamePerson(&sPeople[i], object)) {
            return &sPeople[i].pose;
        }
    }
    return NULL;
}

static void Notice(MapObject *object, int nature, BOOL passing, u32 minute)
{
    Person *freeSlot = NULL;
    for (int i = 0; i < SOCIAL_MAX; i++) {
        Person *p = &sPeople[i];
        if (SamePerson(p, object)) {
            p->present = TRUE;
            p->passing = passing;
            return;
        }
        if (!p->object && !freeSlot) {
            freeSlot = p;
        }
    }
    if (!freeSlot) {
        return;
    }
    int map = MapObject_GetEventOwner(object), id = MapObject_GetLocalID(object);
    u32 roll = Mix(minute ^ ((u32)map << 16) ^ id);
    *freeSlot = (Person) {
        .object = object,
        .map = map,
        .id = id,
        .handle = MapObject_GetPokemonActorHandle(object),
        .present = TRUE,
        .passing = passing,
        .roll = roll,
        .delay = passing ? 0 : 10 + roll % 28,
        .idle = 75 + (roll >> 8) % 120,
        .pose = { .nature = nature, .other = TARGET_SELF },
    };
}

static void Gather(FieldSystem *field)
{
    for (int i = 0; i < SOCIAL_MAX; i++) {
        sPeople[i].present = FALSE;
    }
    u32 minute = MovingWeather_Now(field) / 60;
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if (object == player || MapObject_IsHidden(object) || MapObject_IsMovementPaused(object)
            || !PeopleWalk_InView(field, MapObject_GetX(object), MapObject_GetZ(object), 0)) {
            continue;
        }
        int nature;
        BOOL passing;
        if (MapObject_GetPokemonActorHandle(object)) {
            if (!Travellers_GetSocialInfo(field, object, &nature, &passing)) {
                continue;
            }
        } else {
            int map = MapObject_GetEventOwner(object), id = MapObject_GetLocalID(object);
            if (!TownNights_CanSocialize(map, id)) {
                continue;
            }
            nature = PeopleSocial_Resident(map, id);
            passing = MapObject_IsMoving(object);
        }
        Notice(object, nature, passing, minute);
    }
    // A previous frame's object may have left or its slot may have been reused.
    for (int i = 0; i < SOCIAL_MAX; i++) {
        if (!sPeople[i].present) {
            sPeople[i] = (Person) { 0 };
        }
    }
}

static int Distance(MapObject *a, MapObject *b)
{
    return abs(MapObject_GetX(a) - MapObject_GetX(b)) + abs(MapObject_GetZ(a) - MapObject_GetZ(b));
}

static BOOL Open(FieldSystem *field, int x, int z)
{
    return PeopleWalk_IsLoaded(field, x, z) && !TerrainCollisionManager_CheckCollision(field, x, z)
        && !PeopleWalk_IsTaken(field, NULL, x, z);
}

// Only neighbours on the same level. No talking through a wall or a third person.
static BOOL CanTalk(FieldSystem *field, MapObject *a, MapObject *b)
{
    int x = MapObject_GetX(a), z = MapObject_GetZ(a);
    int dx = MapObject_GetX(b) - x, dz = MapObject_GetZ(b) - z;
    int distance = abs(dx) + abs(dz);
    if (!distance || distance > 2 || abs(MapObject_GetPos(a)->y - MapObject_GetPos(b)->y) > 8 * FX32_ONE) {
        return FALSE;
    }
    if (distance == 1) {
        return TRUE;
    }
    if (dx && dz) {
        return Open(field, x + dx, z) && Open(field, x, z + dz);
    }
    return Open(field, x + dx / 2, z + dz / 2);
}

static int Exchange(int first, int second, BOOL passing, u32 roll)
{
    if (passing) {
        return SOCIAL_PASSING;
    }
    if (roll % 4 == 0) {
        return SOCIAL_CHAT;
    }
    if (first == PEOPLE_MUSICAL || second == PEOPLE_MUSICAL) {
        return SOCIAL_DUET;
    }
    if (first == PEOPLE_PLAYFUL || second == PEOPLE_PLAYFUL) {
        return SOCIAL_JOKE;
    }
    if (first == PEOPLE_CURIOUS || second == PEOPLE_CURIOUS) {
        return SOCIAL_DIRECTIONS;
    }
    return SOCIAL_CHAT;
}

static void Start(Person *p, int action, int target, BOOL answering)
{
    p->pose.action = action;
    p->target = target;
    p->pose.other = target >= 0 ? sPeople[target].id : target;
    p->answering = answering;
    p->age = 0;
}

static BOOL TryPair(FieldSystem *field, int slot)
{
    Person *p = &sPeople[slot];
    int best = -1, distance = 3;
    for (int i = 0; i < SOCIAL_MAX; i++) {
        Person *other = &sPeople[i];
        if (i == slot || !other->present || other->pose.action || other->delay) {
            continue;
        }
        int d = Distance(p->object, other->object);
        if (d < distance && CanTalk(field, p->object, other->object)) {
            best = i;
            distance = d;
        }
    }
    if (best < 0) {
        return FALSE;
    }
    Person *other = &sPeople[best];
    int a = p->pose.nature, b = other->pose.nature;
    int action = Exchange(a, b, p->passing || other->passing, p->roll);
    int lead = action == SOCIAL_DIRECTIONS ? PEOPLE_CURIOUS
        : action == SOCIAL_JOKE            ? PEOPLE_PLAYFUL
        : action == SOCIAL_DUET            ? PEOPLE_MUSICAL
                                           : PEOPLE_FRIENDLY;
    BOOL reply = (p->roll & 4) != 0;
    if (a != b && (a == PEOPLE_SHY || b == PEOPLE_SHY)) {
        reply = a == PEOPLE_SHY;
    } else if (a != b && (a == lead || b == lead)) {
        reply = b == lead;
    }
    Start(p, action, best, reply);
    Start(other, action, slot, !reply);
    return TRUE;
}

static void Choose(FieldSystem *field, int slot, MapObject *player)
{
    Person *p = &sPeople[slot];
    int distance = Distance(p->object, player);
    if (distance > 4) {
        p->greeted = FALSE;
    }
    if (p->pose.action || p->delay > 0) {
        return;
    }
    if (TryPair(field, slot)) {
        return;
    }
    int nature = p->pose.nature;
    if (!p->greeted && distance <= 2 && CanTalk(field, p->object, player)) {
        p->greeted = TRUE;
        if (nature != PEOPLE_BRISK || distance == 1) {
            Start(p, p->passing ? SOCIAL_PASSING : SOCIAL_HELLO, TARGET_PLAYER, FALSE);
            return;
        }
    }
    if (!p->passing && --p->idle <= 0) {
        Start(p, SOCIAL_IDLE, TARGET_SELF, FALSE);
    }
}

static void Finish(Person *p)
{
    p->roll = Mix(p->roll + 1);
    p->delay = gSocialHabits[p->pose.nature].rest + p->roll % 100;
    p->idle = 60 + (p->roll >> 8) % 120;
    p->pose = (SocialPose) { .nature = p->pose.nature, .other = TARGET_SELF };
}

// Poses last for one draw. The map object's movement, facing and script stay intact.
static void Gesture(SocialPose *pose, int age, BOOL answering)
{
    int nature = pose->nature, action = pose->action;
    if (action == SOCIAL_IDLE) {
        if (nature == PEOPLE_MUSICAL || nature == PEOPLE_PLAYFUL) {
            pose->symbol = nature == PEOPLE_MUSICAL ? SOCIAL_NOTE : SOCIAL_SMILE;
            pose->lean = 950 * sinf(age * 0.2f);
            pose->lift = nature == PEOPLE_PLAYFUL ? fabsf(sinf(age * 0.2f)) * 3 * FX32_ONE : 0;
        } else if (nature == PEOPLE_SHY || nature == PEOPLE_BRISK) {
            pose->lift = -2 * FX32_ONE * sinf(age * 0.065f);
            pose->lean = (nature == PEOPLE_BRISK ? 1000 : -600) * sinf(age * 0.065f);
        } else {
            pose->dir = age < 22 ? DIR_WEST : DIR_EAST;
        }
        return;
    }
    if (action == SOCIAL_HELLO || action == SOCIAL_PASSING) {
        if (nature == PEOPLE_SHY && age > 12) {
            pose->dir = Direction_GetOpposite(pose->dir);
        }
        if (age < 15) {
            float wave = sinf(age * 0.21f);
            pose->lean = (pose->dir == DIR_WEST ? 900 : -900) * wave;
            pose->lift = (nature == PEOPLE_PLAYFUL ? 4 : -2) * FX32_ONE * wave;
        }
        if (action == SOCIAL_HELLO && age < 28) {
            if (nature == PEOPLE_FRIENDLY || nature == PEOPLE_PLAYFUL) {
                pose->symbol = SOCIAL_SMILE;
            } else if (nature == PEOPLE_MUSICAL) {
                pose->symbol = SOCIAL_NOTE;
            } else if (nature == PEOPLE_CURIOUS) {
                pose->symbol = SOCIAL_QUESTION;
            }
        }
        return;
    }

    // Leave a beat between turns. The listener nods before replying.
    int beat = age / 32, tick = age % 32;
    BOOL speaking = (beat % 2) == answering;
    if (speaking && tick < 26) {
        pose->symbol = SOCIAL_DOTS;
        if (action == SOCIAL_DUET) {
            pose->symbol = SOCIAL_NOTE;
        } else if (action == SOCIAL_DIRECTIONS && beat == 0) {
            pose->symbol = SOCIAL_QUESTION;
        } else if (beat == 2 || (action == SOCIAL_JOKE && beat == 1)) {
            pose->symbol = SOCIAL_SMILE;
        }
    }
    if (action == SOCIAL_DUET) {
        pose->lean = (answering ? 1100 : -1100) * sinf(age * 0.2f);
    } else if (action == SOCIAL_JOKE && beat > 0) {
        pose->lift = 3 * FX32_ONE * fabsf(sinf(tick * 0.2f));
    } else if (action == SOCIAL_DIRECTIONS && beat == 1 && tick < 22) {
        pose->dir = DIR_NORTH;
    } else if (!speaking && tick >= 12 && tick < 27) {
        pose->lift = -2 * FX32_ONE * sinf((tick - 12) * 0.21f);
    } else if (speaking && tick < 15) {
        pose->lean = (pose->dir == DIR_WEST ? 750 : -750) * sinf(tick * 0.21f);
    }
}

static void Animate(Person *p, MapObject *player)
{
    SocialPose *pose = &p->pose;
    int action = pose->action;
    static const int durations[] = {
        [SOCIAL_CHAT] = 96,
        [SOCIAL_JOKE] = 96,
        [SOCIAL_DUET] = 96,
        [SOCIAL_DIRECTIONS] = 96,
        [SOCIAL_PASSING] = 15,
        [SOCIAL_HELLO] = 33,
        [SOCIAL_IDLE] = 48,
    };
    if (p->age >= durations[action] || (p->passing && action != SOCIAL_PASSING)) {
        Finish(p);
        return;
    }
    MapObject *object = p->object;
    pose->dir = MapObject_GetFacingDir(object);
    if (p->target != TARGET_SELF) {
        MapObject *other = player;
        if (p->target >= 0) {
            Person *partner = &sPeople[p->target];
            if (!partner->present || partner->pose.action != action || partner->target != p - sPeople) {
                Finish(p);
                return;
            }
            other = partner->object;
        }
        int distance = Distance(object, other);
        if (!distance || distance > 3) {
            Finish(p);
            return;
        }
        pose->dir = GetDirectionBetweenPoints(MapObject_GetX(object), MapObject_GetZ(object), MapObject_GetX(other), MapObject_GetZ(other));
    }
    pose->symbol = SOCIAL_SILENT;
    pose->lean = 0;
    pose->lift = 0;
    Gesture(pose, p->age++, p->answering);
}

void PeopleSocial_Update(FieldSystem *field)
{
    if (!PortOptions_SocialInteractions() || !field->playerAvatar || !field->mapObjMan || !MapObjectMan_IsDrawInitialized(field->mapObjMan)
        || field->mapLoadType != MAP_LOAD_TYPE_OVERWORLD || !MapHeader_IsOnMainMatrix(field->location->mapHeaderID)) {
        if (sOwner) {
            PeopleSocial_Reset();
        }
        return;
    }
    if (sOwner != field) {
        PeopleSocial_Reset();
        sOwner = field;
    }
    if (field->processManager->pause || FieldSystem_IsRunningTask(field)) {
        // Yield to scripts without greeting the player again after each line.
        if (!sSuspended) {
            for (int i = 0; i < SOCIAL_MAX; i++) {
                if (sPeople[i].pose.action) {
                    Finish(&sPeople[i]);
                }
            }
            sSuspended = TRUE;
            sSkip = 0;
        }
        return;
    }
    sSuspended = FALSE;
    if (sSkip) {
        sSkip--;
        return;
    }
    sSkip = FrameRate_Multiplier() - 1;
    Gather(field);
    MapObject *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    for (int i = 0; i < SOCIAL_MAX; i++) {
        if (sPeople[i].delay > 0) {
            sPeople[i].delay--;
        }
    }
    for (int i = 0; i < SOCIAL_MAX; i++) {
        if (sPeople[i].present) {
            Choose(field, i, player);
        }
    }
    for (int i = 0; i < SOCIAL_MAX; i++) {
        if (sPeople[i].pose.action) {
            Animate(&sPeople[i], player);
        }
    }
}
