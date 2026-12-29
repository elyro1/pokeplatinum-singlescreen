#include "port/gameplay/wild_play.h"

#include <math.h>

#include "constants/map_object.h"
#include "generated/pokemon_types.h"
#include "generated/species.h"

enum WildPlayKind WildPlay_Choose(int species, int type1, int type2)
{
    if (species == SPECIES_BUIZEL || species == SPECIES_FLOATZEL) {
        return WILD_PLAY_PUDDLE;
    }
    if (species == SPECIES_PONYTA || species == SPECIES_RAPIDASH) {
        return WILD_PLAY_ROLL;
    }
    return type1 == TYPE_BUG || type2 == TYPE_BUG ? WILD_PLAY_CLIMB : WILD_PLAY_NONE;
}

enum WildPlayBeat WildPlay_Advance(WildPlay *play, int delta)
{
    int before = play->age;
    play->age += delta;
    int t = play->age;
    switch (play->kind) {
    case WILD_PLAY_PUDDLE:
        for (int i = 0; i < 3; i++) {
            int landing = 36 + 46 * i;
            if (before < landing - 24 && t >= landing - 24) {
                return PLAY_HOP;
            }
            if (before < landing && t >= landing) {
                play->impact = t;
                return PLAY_SPLASH;
            }
        }
        return t < 160 ? PLAY_WAIT : PLAY_DONE;
    case WILD_PLAY_ROLL:
        if ((before < 32 && t >= 32) || (before < 88 && t >= 88) || (before < 136 && t >= 136)) {
            play->impact = t;
            return PLAY_RUSTLE;
        }
        return t < 168 ? PLAY_WAIT : PLAY_DONE;
    case WILD_PLAY_CLIMB:
        if (before < 84 && t >= 84) {
            play->impact = t;
            return PLAY_RUSTLE;
        }
        return t < 198 ? PLAY_WAIT : PLAY_DONE;
    default:
        return PLAY_DONE;
    }
}

static float Ease(float t, int start, int end)
{
    float u = fminf(1, fmaxf(0, (t - start) / (end - start)));
    return u * u * (3 - 2 * u);
}

WildPlayPose WildPlay_Pose(const WildPlay *play)
{
    WildPlayPose pose = { 0 };
    float t = play->age;
    if (play->kind == WILD_PLAY_ROLL) {
        float side = play->facing == DIR_WEST ? -1 : 1;
        float back = Ease(t, 12, 56) - Ease(t, 112, 156);
        // Rock on the back, then push off the ground to stand up.
        float angle = side * back * (2.86f + 0.35f * sinf(t * 0.19f));
        pose.angle = (int)(angle * (65536 / 6.2831853f));
        pose.x = -side * 5 * back;
        pose.y = 3 * back;
    } else if (play->kind == WILD_PLAY_CLIMB) {
        float reach = Ease(t, 0, 30) - Ease(t, 164, 194);
        float height = Ease(t, 8, 92) - Ease(t, 115, 188);
        float sway = sinf(t * 0.29f) * reach;
        int dx = (play->facing == DIR_EAST) - (play->facing == DIR_WEST);
        int dz = (play->facing == DIR_SOUTH) - (play->facing == DIR_NORTH);
        pose.x = 11 * dx * reach + sway;
        pose.z = 9 * dz * reach;
        pose.y = 34 * height + 1.25f * fabsf(sway);
        pose.angle = (int)(1200 * sway);
    }
    return pose;
}
