#ifndef POKEPLATINUM_PORT_WILD_NEST_H
#define POKEPLATINUM_PORT_WILD_NEST_H

#include <nitro/types.h>

#define WILD_NEST_LAYERS 3
#define WILD_NEST_LIMIT  2

enum WildNestMaterial {
    WILD_NEST_NONE,
    WILD_NEST_TWIGS,
    WILD_NEST_GRASS,
};

enum WildNestPhase {
    WILD_NEST_FETCH,
    WILD_NEST_GATHER,
    WILD_NEST_CARRY,
    WILD_NEST_WEAVE,
    WILD_NEST_REST,
    WILD_NEST_AWAY,
    WILD_NEST_RETURN,
};

typedef struct WildNest {
    s16 x, z;
    int ground;
    u16 ticks;
    u8 material, layers, phase, blocked;
    u8 berry, lastFed; // Berry tag and the last youngster's rank in the herd.
    u16 feedTicks;
} WildNest;

enum WildNestAction {
    NEST_FREE,
    NEST_WAIT,
    NEST_STEP_OUT,
    NEST_COLLECT,
    NEST_STEP_HOME,
    NEST_PLACE,
    NEST_SETTLE,
};

enum WildNestMaterial WildNest_Material(int species, BOOL raisingYoung);
BOOL WildNest_Busy(const WildNest *nest);
BOOL WildNest_Near(const WildNest *nest, int x, int z);
void WildNest_Recall(WildNest *nest);
int WildNest_FeedPriority(const WildNest *nest, int rank, int x, int z);
void WildNest_Fed(WildNest *nest, int rank, int multiplier);
// Called between steps. A bundle only counts after the builder arrives home.
enum WildNestAction WildNest_Advance(WildNest *nest, BOOL home, int multiplier);

#endif
