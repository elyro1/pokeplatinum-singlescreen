#ifndef POKEPLATINUM_PORT_WILD_PLAY_H
#define POKEPLATINUM_PORT_WILD_PLAY_H

#include <nitro/types.h>

enum WildPlayKind {
    WILD_PLAY_NONE,
    WILD_PLAY_PUDDLE,
    WILD_PLAY_ROLL,
    WILD_PLAY_CLIMB,
};

typedef struct WildPlay {
    int kind;
    int x, z; // Puddle, patch of grass or tree
    int ground, facing;
    int age; // Sixtieths of a second, negative while approaching
    int impact; // Last splash or rustle, zero before the first
} WildPlay;

typedef struct WildPlayPose {
    float x, y, z;
    int angle; // 65536 per turn
} WildPlayPose;

enum WildPlayBeat {
    PLAY_WAIT,
    PLAY_HOP,
    PLAY_SPLASH,
    PLAY_RUSTLE,
    PLAY_DONE,
};

enum WildPlayKind WildPlay_Choose(int species, int type1, int type2);
enum WildPlayBeat WildPlay_Advance(WildPlay *play, int delta);
WildPlayPose WildPlay_Pose(const WildPlay *play);

#endif
