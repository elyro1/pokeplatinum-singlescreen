#include "port/gameplay/people_walk.h"

#include <stdlib.h>
#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "generated/movement_actions.h"

#include "field/field_system.h"
#include "overlay005/land_data.h"
#include "overlay005/map_prop_animation.h"
#include "overlay005/ov5_021D431C.h"

#include "port/visuals/frame_rate.h"

#include "map_object_move.h"
#include "map_tile_behavior.h"
#include "player_avatar.h"
#include "terrain_collision_manager.h"
#include "unk_020655F4.h"

#define VIEW_HEIGHT   11 // Tiles from the player, with room for a tall sprite
#define VIEW_MARGIN   3
#define GHOST_TICKS   90
#define SEARCH_RADIUS 40
#define SEARCH_SIZE   (2 * SEARCH_RADIUS + 1)

#define DOOR_TAG        0x70 // Scripts and the player's own warps use small numbers.
#define DOOR_HOLD_TICKS 14   // Longer than a step
#define DOOR_REACH      14   // The ground this close to the player stays loaded.

enum DoorState {
    DOOR_IDLE,
    DOOR_OPENING,
    DOOR_OPEN,
    DOOR_CLOSING,
};

static struct {
    enum DoorState state;
    int x, z;
    int holdTicks;
} sDoor;

BOOL PeopleWalk_InView(FieldSystem *field, int x, int z, int margin)
{
    int width = (field->npcSceneViewWidth > 256 ? field->npcSceneViewWidth : 256) / 32 + VIEW_MARGIN + margin;
    int height = VIEW_HEIGHT + margin;
    int dx = x - PlayerAvatar_GetXPos(field->playerAvatar), dz = z - PlayerAvatar_GetZPos(field->playerAvatar);
    return dx >= -width && dx <= width && dz >= -height && dz <= height;
}

BOOL PeopleWalk_IsLoaded(FieldSystem *field, int x, int z)
{
    return x >= 0 && z >= 0 && LandDataManager_CanEnterTile(field->landDataMan, x, z)
        && LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, x, z, NULL);
}

BOOL PeopleWalk_IsTaken(FieldSystem *field, const MapObject *self, int x, int z)
{
    int index = 0;
    MapObject *object;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        if (object != self
            && ((MapObject_GetX(object) == x && MapObject_GetZ(object) == z) || (MapObject_GetXPrev(object) == x && MapObject_GetZPrev(object) == z))) {
            return TRUE;
        }
    }
    return FALSE;
}

// The same tiles as in tools/scripts/sinnoh_terrain.py.
static BOOL IsWalkable(u8 tile)
{
    return !(tile == TILE_BEHAVIOR_WATER_RIVER || tile == TILE_BEHAVIOR_WATERFALL || tile == TILE_BEHAVIOR_WATER_SEA || tile == TILE_BEHAVIOR_ICE
        || (tile >= TILE_BEHAVIOR_JUMP_EAST && tile <= TILE_BEHAVIOR_JUMP_SOUTH)
        || (tile >= TILE_BEHAVIOR_SLIDE_EASTWARD && tile <= TILE_BEHAVIOR_SLIDE_SOUTHWARD)
        || tile == TILE_BEHAVIOR_ROCK_CLIMB_N_S || tile == TILE_BEHAVIOR_ROCK_CLIMB_E_W
        || (tile >= TILE_BEHAVIOR_DYNAMIC_HEIGHT_COLLISION && tile <= TILE_BEHAVIOR_WARP_SOUTH)
        || (tile >= TILE_BEHAVIOR_BIKE_BRIDGE_N_S && tile <= TILE_BEHAVIOR_BIKE_BRIDGE_E_W_OVER_SAND)
        || tile == TILE_BEHAVIOR_BERRY_PATCH || (tile >= TILE_BEHAVIOR_BIKE_RAMP_EASTWARD && tile <= TILE_BEHAVIOR_BIKE_SLOPE_BOTTOM));
}

static BOOL BlocksEdge(u8 tile, int dir)
{
    static BOOL (*const blocks[])(u8) = {
        TileBehavior_BlocksMovementNorthward, TileBehavior_BlocksMovementSouthward, TileBehavior_BlocksMovementWestward, TileBehavior_BlocksMovementEastward
    };
    return blocks[dir](tile);
}

int PeopleWalk_FindPath(FieldSystem *field, const MapObject *object, int goalX, int goalZ, u8 *path, int max)
{
    // 0: not seen; otherwise the direction it was entered in, plus one
    static u8 from[SEARCH_SIZE * SEARCH_SIZE];
    static u16 queue[SEARCH_SIZE * SEARCH_SIZE];
    enum { START = 5, CLOSED = 6 };
    int startX = MapObject_GetX(object), startZ = MapObject_GetZ(object);
    int left = startX - SEARCH_RADIUS, top = startZ - SEARCH_RADIUS;
    if (goalX == startX && goalZ == startZ) {
        return 0;
    }
    BOOL far = abs(goalX - startX) > SEARCH_RADIUS || abs(goalZ - startZ) > SEARCH_RADIUS || !PeopleWalk_IsLoaded(field, goalX, goalZ);
    memset(from, 0, sizeof(from));
    int index = 0;
    MapObject *other;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &other, &index, MAP_OBJ_STATUS_0)) {
        int x = MapObject_GetX(other) - left, z = MapObject_GetZ(other) - top;
        if (other != object && x >= 0 && x < SEARCH_SIZE && z >= 0 && z < SEARCH_SIZE) {
            from[z * SEARCH_SIZE + x] = CLOSED;
        }
    }
    int goal = far ? -1 : (goalZ - top) * SEARCH_SIZE + goalX - left, start = SEARCH_RADIUS * SEARCH_SIZE + SEARCH_RADIUS;
    int head = 0, tail = 0;
    from[start] = START;
    if (!far && from[goal] == CLOSED) {
        return 0;
    }
    queue[tail++] = start;
    int nearest = start, nearestDistance = abs(goalX - startX) + abs(goalZ - startZ);
    while (head < tail && (far || from[goal] == 0)) {
        int place = queue[head++], x = place % SEARCH_SIZE, z = place / SEARCH_SIZE;
        int distance = abs(left + x - goalX) + abs(top + z - goalZ);
        if (distance < nearestDistance) {
            nearest = place;
            nearestDistance = distance;
        }
        for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
            int nextX = x + MapObject_GetDxFromDir(dir), nextZ = z + MapObject_GetDzFromDir(dir);
            int next = nextZ * SEARCH_SIZE + nextX;
            if (nextX < 0 || nextX >= SEARCH_SIZE || nextZ < 0 || nextZ >= SEARCH_SIZE || from[next] != 0) {
                continue;
            }
            if (!PeopleWalk_IsLoaded(field, left + nextX, top + nextZ) || TerrainCollisionManager_CheckCollision(field, left + nextX, top + nextZ)
                || !IsWalkable(TerrainCollisionManager_GetTileBehavior(field, left + nextX, top + nextZ))) {
                from[next] = CLOSED;
                continue;
            }
            if (BlocksEdge(TerrainCollisionManager_GetTileBehavior(field, left + x, top + z), dir)
                || BlocksEdge(TerrainCollisionManager_GetTileBehavior(field, left + nextX, top + nextZ), Direction_GetOpposite(dir))) {
                continue;
            }
            from[next] = dir + 1;
            queue[tail++] = next;
        }
    }
    if (far) {
        goal = nearest;
    } else if (from[goal] == 0 || from[goal] == CLOSED) {
        return 0;
    }
    int length = 0;
    for (int place = goal; place != start; length++) {
        int dir = from[place] - 1;
        place -= MapObject_GetDzFromDir(dir) * SEARCH_SIZE + MapObject_GetDxFromDir(dir);
    }
    if (length > max) {
        return 0;
    }
    int at = length;
    for (int place = goal; place != start;) {
        int dir = from[place] - 1;
        path[--at] = dir;
        place -= MapObject_GetDzFromDir(dir) * SEARCH_SIZE + MapObject_GetDxFromDir(dir);
    }
    return length;
}

PeopleStepResult PeopleWalk_Finish(MapObject *object, PeopleStep *step)
{
    if (step->moving) {
        if (!sub_020656AC(object)) {
            return PEOPLE_STEP_BUSY;
        }
        step->moving = FALSE;
        if (step->ghost) {
            step->ghost = FALSE;
            MapObject_SetStatusFlagOff(object, MAP_OBJ_STATUS_18);
        }
    }
    return MapObject_IsMovementPaused(object) ? PEOPLE_STEP_BUSY : PEOPLE_STEP_READY;
}

void PeopleWalk_StepThroughDoor(MapObject *object, PeopleStep *step, int dir, BOOL fast)
{
    LocalMapObj_SetAnimationCode(object, (fast ? MOVEMENT_ACTION_WALK_FAST_NORTH : MOVEMENT_ACTION_WALK_NORMAL_NORTH) + dir);
    step->moving = TRUE;
    step->blockedTicks = 0;
}

BOOL PeopleWalk_Step(FieldSystem *field, MapObject *object, PeopleStep *step, int dir, BOOL fast)
{
    int x = MapObject_GetX(object) + MapObject_GetDxFromDir(dir), z = MapObject_GetZ(object) + MapObject_GetDzFromDir(dir);
    if (sub_02063E94(object, x, MapObject_GetY(object), z, dir) != MAP_OBJ_COLLISION_NONE) {
        if (++step->blockedTicks < FrameRate_Scale(GHOST_TICKS)) {
            MapObject_TryFace(object, dir);
            return FALSE;
        }
        step->ghost = TRUE;
        MapObject_SetStatusFlagOn(object, MAP_OBJ_STATUS_18);
    }
    PeopleWalk_StepThroughDoor(object, step, dir, fast);
    return TRUE;
}

static void ForgetDoor(FieldSystem *field)
{
    if (sDoor.state != DOOR_IDLE && field->mapPropOneShotAnimMan != NULL) {
        FieldSystem_UnloadAnimation(field, DOOR_TAG);
    }
    sDoor.state = DOOR_IDLE;
}

static BOOL IsDoorNear(FieldSystem *field, int x, int z)
{
    return abs(x - PlayerAvatar_GetXPos(field->playerAvatar)) <= DOOR_REACH && abs(z - PlayerAvatar_GetZPos(field->playerAvatar)) <= DOOR_REACH;
}

BOOL PeopleWalk_OpenDoor(FieldSystem *field, int x, int z)
{
    if (sDoor.state == DOOR_IDLE) {
        // Unseen doors just let people through.
        if (!IsDoorNear(field, x, z) || !PeopleWalk_InView(field, x, z, 0) || !DoorAnimation_TryFindDoorAndLoad(field, x, z, DOOR_TAG)) {
            return TRUE;
        }
        DoorAnimation_PlayOpenAnimation(field, DOOR_TAG);
        sDoor.state = DOOR_OPENING;
        sDoor.x = x;
        sDoor.z = z;
    }
    if (sDoor.x != x || sDoor.z != z) {
        return FALSE; // One door at a time
    }
    sDoor.holdTicks = FrameRate_Scale(DOOR_HOLD_TICKS);
    return sDoor.state == DOOR_OPEN;
}

void PeopleWalk_UpdateDoor(FieldSystem *field)
{
    if (sDoor.state == DOOR_IDLE) {
        return;
    }
    if (!IsDoorNear(field, sDoor.x, sDoor.z)) {
        ForgetDoor(field); // Before its model is unloaded
        return;
    }
    BOOL finished = MapPropOneShotAnimationManager_IsAnimationLoopFinished(field->mapPropOneShotAnimMan, DOOR_TAG);
    if (sDoor.state == DOOR_OPENING && finished) {
        sDoor.state = DOOR_OPEN;
    } else if (sDoor.state == DOOR_OPEN && --sDoor.holdTicks <= 0) {
        DoorAnimation_PlayCloseAnimation(field, DOOR_TAG);
        sDoor.state = DOOR_CLOSING;
    } else if (sDoor.state == DOOR_CLOSING && finished) {
        ForgetDoor(field);
    }
}

void PeopleWalk_OnFieldExit(FieldSystem *field)
{
    ForgetDoor(field);
}
