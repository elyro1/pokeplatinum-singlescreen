#ifndef POKEPLATINUM_FIELD_WILDLIFE_INTERNAL_H
#define POKEPLATINUM_FIELD_WILDLIFE_INTERNAL_H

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
    int map, region, debug, facing, avatar;
    u32 seed;
    BOOL night, calm, cave;
    Vec3 player, motion;
    float time, delta, speed, still;
} WildlifeFrame;

void WildlifeRoutines_Reset(void);
void WildlifeRoutines_Draw(const WildlifeFrame *v);

BOOL Wildlife_Visible(Vec3 p);
void Wildlife_Sprite(int species, Vec3 p, int pose, BOOL right, float bury, float scale, float tilt, const char *action);
void Wildlife_Puff(Vec3 p, float radius, float opacity, GXRgb color);
float Wildlife_AlarmRange(int species);

#endif
