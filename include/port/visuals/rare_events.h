#ifndef POKEPLATINUM_PORT_RARE_EVENTS_H
#define POKEPLATINUM_PORT_RARE_EVENTS_H

#include <nitro/types.h>

#ifdef __cplusplus
extern "C" {
#endif

// The order is also the bit order in the run file. Append new discoveries.
enum RareEvent {
    RARE_NONE,
    RARE_MOON,
    RARE_MIGRATION,
    RARE_GIANT,
    RARE_REUNION,
    RARE_STRANDED,
    RARE_PROCESSION,
    RARE_CAMP,
    RARE_FRENZY,
    RARE_GUARDIAN,
    RARE_SHADOW,
    RARE_METEORS,
    RARE_PARADE,
    RARE_DOUBLE,
    RARE_JUGGLER,
    RARE_DIG,
    RARE_LANTERNS,
    RARE_FIREFLIES,
    RARE_SNOWMAN,
    RARE_HATCH,
    RARE_FUSION,
    RARE_CHORUS,
    RARE_DUEL,
    RARE_TREASURE,
    RARE_FIREWORKS,
    RARE_END,
};

typedef struct RareSighting {
    const char *name, *clue;
    int map;
    int start, end; // Hours, end exclusive. Can wrap midnight.
    int period, offset;
} RareSighting;

extern const RareSighting gRareSightings[RARE_END];

static inline u32 RareEvents_Bit(int event)
{
    return 1u << (event - 1);
}

// Days until the next possible sighting, including a window already in progress.
int RareEvents_DaysAway(int event, int day, int hour);
BOOL RareEvents_NeedsSprites(int event);

#ifdef __cplusplus
}
#endif

#endif
