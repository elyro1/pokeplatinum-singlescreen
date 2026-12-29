#ifndef POKEPLATINUM_LOCAL_SCENE_MOTION_H
#define POKEPLATINUM_LOCAL_SCENE_MOTION_H

#include <assert.h>
#include <math.h>

#include "constants/map_object.h"
#include "constants/overworld_weather.h"
#include "constants/species.h"
#include "generated/map_headers.h"
#include "generated/object_events_gfx.h"

#include "local_scene_schedule.h"

#define CIRCLE 6.28318531f

static inline int Pick(LocalConditions now, int first, int second, int third)
{
    return now.variant == 0 ? first : now.variant == 1 ? second
                                                       : third;
}

static inline float Cycle(float t, float period)
{
    return t - period * floorf(t / period);
}

// A one-way trip in seconds, then a pause before heading back.
static inline float Shuttle(float t, float trip, float rest)
{
    float along = Cycle(t, 2 * (trip + rest));
    return fminf(1, fmaxf(0, fminf(along, 2 * trip + rest - along) / trip));
}

static inline float Hop(float t, float period, float duration)
{
    float age = Cycle(t, period);
    return age < duration ? sinf(CIRCLE / 2 * age / duration) : 0;
}

static inline LocalSceneActor *AddActor(LocalScene *scene, int graphics, float x, float z, int dir)
{
    assert(scene->count < LOCAL_SCENE_CAPACITY);
    LocalSceneActor *a = &scene->actors[scene->count++];
    *a = (LocalSceneActor) { .graphics = graphics, .x = x, .z = z, .dir = dir };
    return a;
}

static inline LocalSceneActor *Pokemon(LocalScene *scene, int species, float x, float z, int dir, float t)
{
    LocalSceneActor *a = AddActor(scene, 0, x, z, dir);
    a->species = species;
    a->frame = (int)floorf(t * 3) & 1;
    return a;
}

static inline void Walk(LocalSceneActor *a, float dx, float dz, float fraction)
{
    a->x += dx * fraction;
    a->z += dz * fraction;
    a->dir = dx ? (dx > 0 ? DIR_EAST : DIR_WEST) : (dz > 0 ? DIR_SOUTH : DIR_NORTH);
    if (!a->species) {
        a->frame = (int)((fabsf(dx) + fabsf(dz)) * fraction * 2) % 4;
    }
}

// Members of a procession follow the same corners, spaced by distance along the path.
static inline void Circuit(LocalSceneActor *a, float width, float depth, float distance)
{
    float d = Cycle(distance, 2 * (width + depth));
    if (d < width) {
        Walk(a, width, 0, d / width);
    } else if (d < width + depth) {
        a->x += width;
        Walk(a, 0, depth, (d - width) / depth);
    } else if (d < width * 2 + depth) {
        a->x += width;
        a->z += depth;
        Walk(a, -width, 0, (d - width - depth) / width);
    } else {
        a->z += depth;
        Walk(a, 0, -depth, (d - width * 2 - depth) / depth);
    }
}

static inline void WalkBothWays(LocalSceneActor *a, float dx, float dz, float t, float trip, float rest)
{
    float fraction = Shuttle(t, trip, rest);
    if (fraction <= 0 || fraction >= 1) {
        a->x += dx * fraction;
        a->z += dz * fraction;
    } else if (Cycle(t, (trip + rest) * 2) < trip + rest) {
        Walk(a, dx, dz, fraction);
    } else {
        a->x += dx;
        a->z += dz;
        Walk(a, -dx, -dz, 1 - fraction);
    }
}

#endif
