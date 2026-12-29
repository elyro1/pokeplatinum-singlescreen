#include "port/gameplay/follower_world.h"

#include <stdlib.h>

#include "field/field_system.h"
#include "overlay005/ov5_021EB1A0.h"

#include "port/gameplay/people_walk.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/travellers.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_foraging.h"
#include "port/gameplay/wild_scenes.h"
#include "port/visuals/field_flowers.h"
#include "port/visuals/frame_rate.h"

#include "map_header.h"
#include "map_object.h"
#include "map_object_move.h"
#include "map_tile_behavior.h"
#include "overworld_encounters.h"
#include "terrain_collision_manager.h"

enum FollowerInterest FollowerWorld_Meeting(int species, int other, int distance, BOOL alarmed)
{
    WildBehavior self = WildBehavior_Get(species);
    WildBehavior wild = WildBehavior_Get(other);
    if (alarmed || wild.temper == WILD_TEMPER_AGGRESSIVE || WildActivity_Hunts(other, species)) {
        return distance <= 5 && (alarmed || self.line != wild.line) ? FOLLOWER_CAUTION : FOLLOWER_IDLE;
    }
    if (self.line == wild.line && distance <= 5) {
        return self.stage > wild.stage ? FOLLOWER_KIN : FOLLOWER_PLAY;
    }
    return distance <= 4 && !WildActivity_Hunts(species, other) ? FOLLOWER_GREET : FOLLOWER_IDLE;
}

void FollowerWorld_Reset(FollowerWorld *world)
{
    FollowingPokemon_FreeEmote(world->bubble);
    *world = (FollowerWorld) { 0 };
}

static BOOL NoticePartner(FieldSystem *field, FollowerWorld *world, MapObject *object)
{
    if (!PortOptions_Travellers()) {
        return FALSE;
    }
    for (int i = 0; i < TRAVELLERS_MAX; i++) {
        MapObject *partner = Travellers_GetPartner(field, i);
        if (!partner || MapObject_GetPokemonActorHandle(partner) == world->last || MapObject_IsHidden(partner)
            || abs(MapObject_GetY(partner) - MapObject_GetY(object)) >= 2
            || MapObject_IsStatusOnElevatedBridge(partner) != MapObject_IsStatusOnElevatedBridge(object)) {
            continue;
        }
        int distance = abs(MapObject_GetX(object) - MapObject_GetX(partner)) + abs(MapObject_GetZ(object) - MapObject_GetZ(partner));
        if (distance && distance <= 4) {
            world->target = MapObject_GetPokemonActorHandle(partner);
            world->kind = FOLLOWER_PARTNER;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL NoticeTracks(FieldSystem *field, FollowerWorld *world, MapObject *object)
{
    if (world->sniffed || MapObject_IsStatusOnElevatedBridge(object)) {
        return FALSE;
    }
    for (int i = 0; i <= WILD_TRACK_TRAILS; i++) {
        const WildTrail *trail = i == WILD_TRACK_TRAILS ? WildScenes_GetTrail() : WildTracks_Get(i);
        if (!trail || trail->map != field->location->mapHeaderID || WildTracks_IsFound(trail->key)) {
            continue;
        }
        // Look along the trail towards the freshest prints, even when standing on one.
        for (int j = trail->count - 1; j >= 0; j--) {
            const WildTrackPrint *print = &trail->prints[j];
            if (abs((int)(print->x / 16) - MapObject_GetX(object)) + abs((int)(print->z / 16) - MapObject_GetZ(object)) <= 2
                && abs((int)print->y - MapObject_GetY(object) * 8) < 16) {
                world->kind = FOLLOWER_TRACKS;
                world->x = trail->endX;
                world->z = trail->endZ;
                for (int k = j + 1; k < trail->count; k++) {
                    int x = (int)(trail->prints[k].x / 16), z = (int)(trail->prints[k].z / 16);
                    if (x != MapObject_GetX(object) || z != MapObject_GetZ(object)) {
                        world->x = x;
                        world->z = z;
                        break;
                    }
                }
                world->sniffed = TRUE;
                return TRUE;
            }
        }
    }
    return FALSE;
}

static BOOL NoticeScenery(FieldSystem *field, FollowerWorld *world, MapObject *object)
{
    if (world->inspected || !MapHeader_IsOutdoors(field->location->mapHeaderID) || MapObject_IsStatusOnElevatedBridge(object)) {
        return FALSE;
    }
    int x = MapObject_GetX(object), z = MapObject_GetZ(object);
    for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
        int tx = x + MapObject_GetDxFromDir(dir), tz = z + MapObject_GetDzFromDir(dir);
        if (!PeopleWalk_IsLoaded(field, tx, tz)) {
            continue;
        }
        if (WildForaging_FindRipePatch(field, tx, tz, MapObject_GetY(object), 0)) {
            world->kind = FOLLOWER_BERRIES;
        } else if (FieldFlowers_AtTile(field, tx, tz) != FIELD_FLOWER_NONE) {
            world->kind = FOLLOWER_FLOWERS;
        } else if (TileBehavior_IsSurfable(TerrainCollisionManager_GetTileBehavior(field, tx, tz))) {
            world->kind = FOLLOWER_WATER;
        } else {
            continue;
        }
        world->x = tx;
        world->z = tz;
        world->inspected = TRUE;
        return TRUE;
    }
    return FALSE;
}

static void ChooseInterest(FieldSystem *field, FollowerWorld *world, MapObject *object, int species)
{
    BOOL scan = world->scan == 0;
    if (scan) {
        world->scan = FrameRate_Scale(12);
    }
    if (scan && NoticePartner(field, world, object)) {
        return;
    }
    if (PortOptions_LivingWorld() && PortOptions_OverworldEncountersEnabled()) {
        if ((scan && NoticeTracks(field, world, object))
            || OverworldEncounters_NoticeFollower(field, object, species, world, scan)) {
            return;
        }
    }
    if (scan && world->idle >= FrameRate_Scale(75)) {
        NoticeScenery(field, world, object);
    }
}

static void Face(MapObject *object, int x, int z)
{
    int dx = x - MapObject_GetX(object), dz = z - MapObject_GetZ(object);
    if (dx || dz) {
        int dir = abs(dx) > abs(dz) ? (dx > 0 ? DIR_EAST : DIR_WEST) : (dz > 0 ? DIR_SOUTH : DIR_NORTH);
        if (dir != MapObject_GetFacingDir(object)) {
            MapObject_TryFace(object, dir);
        }
    }
}

static void Finish(FollowerWorld *world, MapObject *object)
{
    MapObject_TryFace(object, world->facing);
    FollowingPokemon_FreeEmote(world->bubble);
    world->bubble = NULL;
    world->kind = FOLLOWER_IDLE;
    world->target = 0;
    world->x = world->z = 0;
    world->age = 0;
    world->cooldown = FrameRate_Scale(105);
}

// Gestures never take over the follower's movement controller.
void FollowerWorld_Update(FieldSystem *field, FollowerWorld *world, MapObject *object, int species)
{
    OverworldPokemonHandle handle = MapObject_GetPokemonActorHandle(object);
    if (world->scan) {
        world->scan--;
    }
    if (world->kind == FOLLOWER_NAP) {
        FollowingPokemon_UpdateEmote(world->bubble, object, 24);
        return;
    }
    world->idle++;
    if (world->kind == FOLLOWER_IDLE) {
        if (world->cooldown) {
            world->cooldown--;
            return;
        }
        if (world->idle < FrameRate_Scale(24)) {
            return;
        }
        world->facing = MapObject_GetFacingDir(object);
        if (world->idle >= FrameRate_Scale(30 * 20)) {
            world->kind = FOLLOWER_NAP;
            OverworldPokemon_SetAsleep(field, handle, TRUE);
            world->bubble = FollowingPokemon_CreateEmote(object, FOLLOWER_EMOTE_ASLEEP);
            return;
        }
        ChooseInterest(field, world, object, species);
        if (!world->kind) {
            return;
        }
        if (world->target) {
            world->last = world->target;
        }
    }

    if (world->target) {
        MapObject *other = OverworldPokemon_GetObject(field, world->target);
        if (!other || MapObject_IsHidden(other)
            || abs(MapObject_GetX(other) - MapObject_GetX(object)) + abs(MapObject_GetZ(other) - MapObject_GetZ(object)) > 7) {
            Finish(world, object);
            return;
        }
        world->x = MapObject_GetX(other);
        world->z = MapObject_GetZ(other);
    }

    Face(object, world->x, world->z);
    int age = world->age++;
    int duration = 48;
    switch (world->kind) {
    case FOLLOWER_GREET:
    case FOLLOWER_PARTNER:
        if (!age) {
            OverworldPokemon_Sip(field, handle);
        } else if (world->kind == FOLLOWER_PARTNER && age == FrameRate_Scale(12)) {
            OverworldPokemon_Hop(field, world->target);
        }
        break;
    case FOLLOWER_KIN:
        duration = 80;
        if (age == FrameRate_Scale(20)) {
            OverworldPokemon_Sip(field, handle);
        }
        break;
    case FOLLOWER_PLAY:
        duration = 70;
        if (!age) {
            world->bubble = FollowingPokemon_CreateEmote(object, FOLLOWER_EMOTE_HAPPY);
        }
        if (!age || age == FrameRate_Scale(28) || age == FrameRate_Scale(54)) {
            OverworldPokemon_Hop(field, handle);
        }
        break;
    case FOLLOWER_TRACKS:
    case FOLLOWER_CAUTION:
    case FOLLOWER_LISTEN:
        if (!age) {
            int emote = world->kind == FOLLOWER_CAUTION ? FOLLOWER_EMOTE_SWEAT
                : world->kind == FOLLOWER_TRACKS ? FOLLOWER_EMOTE_ALERT : FOLLOWER_EMOTE_PUZZLED;
            world->bubble = FollowingPokemon_CreateEmote(object, emote);
            if (world->kind != FOLLOWER_LISTEN) {
                OverworldPokemon_Hop(field, handle);
            }
        }
        break;
    case FOLLOWER_FLOWERS:
        duration = 72;
        // fall through
    case FOLLOWER_BERRIES:
    case FOLLOWER_WATER:
        if (age == FrameRate_Scale(6)) {
            OverworldPokemon_Sip(field, handle);
        } else if (world->kind == FOLLOWER_BERRIES && age == FrameRate_Scale(36)) {
            OverworldPokemon_Hop(field, handle);
        } else if (world->kind == FOLLOWER_FLOWERS && age == FrameRate_Scale(36)) {
            world->bubble = FollowingPokemon_CreateEmote(object, FOLLOWER_EMOTE_HAPPY);
        }
        break;
    default:
        break;
    }
    int bubbleAge = age / FrameRate_Multiplier() - (world->kind == FOLLOWER_FLOWERS ? 36 : 0);
    if (world->bubble && bubbleAge >= 36) {
        FollowingPokemon_FreeEmote(world->bubble);
        world->bubble = NULL;
    }
    FollowingPokemon_UpdateEmote(world->bubble, object, bubbleAge);
    if (world->age >= FrameRate_Scale(duration)) {
        Finish(world, object);
    }
}
