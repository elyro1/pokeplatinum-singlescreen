#ifndef POKEPLATINUM_FIELD_WILDLIFE_INTERNAL_H
#define POKEPLATINUM_FIELD_WILDLIFE_INTERNAL_H

#include "constants/field/map_tile_behaviors.h"

#include "port/visuals/field_wildlife.h"

#include "field_sprite.h"

enum Pose {
    BACK = 0,
    FRONT = 2,
    SIDE = 4,
};

typedef struct {
    FieldSystem *field;
    const SpriteView *view;
    int map, region, debug, facing, avatar, weather, partner;
    u32 seed;
    BOOL night, calm, cave;
    Vec3 player, motion;
    float time, delta, speed, still;
} WildlifeFrame;

static inline float Range(Vec3 a, Vec3 b)
{
    return hypotf(a.x - b.x, a.z - b.z);
}

static inline Vec3 Offset(Vec3 p, float x, float y, float z)
{
    return (Vec3) { p.x + x, p.y + y, p.z + z };
}

static inline Vec3 Mix(Vec3 a, Vec3 b, float t)
{
    return Offset(a, (b.x - a.x) * t, (b.y - a.y) * t, (b.z - a.z) * t);
}

static inline Vec3 WalkToward(Vec3 a, Vec3 b, float step)
{
    return Mix(a, b, fminf(1, step / fmaxf(0.01f, Range(a, b))));
}

static inline Vec3 Direction(int dir)
{
    return (Vec3) { (dir == DIR_EAST) - (dir == DIR_WEST), 0, (dir == DIR_SOUTH) - (dir == DIR_NORTH) };
}

static inline int Pose(int dir)
{
    return dir == DIR_NORTH ? BACK : dir == DIR_SOUTH ? FRONT
                                                      : SIDE;
}

static inline int Face(Vec3 from, Vec3 to)
{
    if (fabsf(to.x - from.x) > fabsf(to.z - from.z)) {
        return to.x > from.x ? DIR_EAST : DIR_WEST;
    }
    return to.z > from.z ? DIR_SOUTH : DIR_NORTH;
}

static inline BOOL Chance(const WildlifeFrame *v, int species, float probability)
{
    return v->debug ? v->debug == species : Random(v->seed, species) < probability;
}

static inline BOOL WaterTile(u8 tile)
{
    return tile == TILE_BEHAVIOR_WATER_RIVER || tile == TILE_BEHAVIOR_WATER_SEA;
}

static inline BOOL Wetland(u8 tile)
{
    return WaterTile(tile) || tile == TILE_BEHAVIOR_SHALLOW_WATER || (tile >= TILE_BEHAVIOR_MUD && tile <= TILE_BEHAVIOR_MUD_DEEP_WITH_GRASS);
}

static inline BOOL FloorAt(const WildlifeFrame *v, Vec3 *p)
{
    int x = (int)floorf(p->x / 16), z = (int)floorf(p->z / 16);
    u8 tile = TileBehavior(v->field, x, z);
    return tile != 255 && !Wetland(tile) && tile != TILE_BEHAVIOR_WATERFALL && !TerrainCollisionManager_CheckCollision(v->field, x, z)
        && GroundHeight(v->field, p->x, p->z, v->player.y, &p->y) && fabsf(p->y - v->player.y) < 9;
}

// A group keeps its individual temperaments for the life of its site.
#define WILDLIFE_GROUP_SIZE 6

typedef struct {
    float confidence, encouragement;
    int personality;
} WildlifeMood;

typedef struct {
    WildlifeMood member[WILDLIFE_GROUP_SIZE];
    BOOL initialized;
} WildlifeGroup;

enum WildlifePersonality {
    WILDLIFE_SHY,
    WILDLIFE_WATCHFUL,
    WILDLIFE_CURIOUS,
    WILDLIFE_PLAYFUL,
    WILDLIFE_BOLD,
    WILDLIFE_PERSONALITIES
};

typedef struct {
    OverworldPokemonAppearance appearance;
    int pose;
    BOOL right, centered, reflection;
    float opacity, size, tilt;
} WildlifePortrait;

void Wildlife_Portrait(WildlifePortrait look, Vec3 p, const char *action);
void Wildlife_Confidence(WildlifeGroup *group, int species, u32 key, int count, float distance, BOOL startled);
void WildlifeEncounters_Reset(void);
void WildlifeEncounters_Draw(const WildlifeFrame *v);
void WildlifeRoutines_Reset(void);
void WildlifeRoutines_Draw(const WildlifeFrame *v);

BOOL Wildlife_Visible(Vec3 p);
void Wildlife_Sprite(int species, Vec3 p, int pose, BOOL right, float bury, float scale, float tilt, const char *action);
void Wildlife_Puff(Vec3 p, float radius, float opacity, GXRgb color);
float Wildlife_AlarmRange(int species);

#endif
