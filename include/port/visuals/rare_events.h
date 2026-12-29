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
    RARE_END,
};

typedef struct RareSighting {
    const char *name, *clue;
    int map;
    int start, end; // Hours, end exclusive. Can wrap midnight.
    int period, offset;
} RareSighting;

extern const RareSighting gRareSightings[RARE_END];

static inline u16 RareEvents_Bit(int event)
{
    return (u16)(1u << (event - 1));
}

// Days until the next possible sighting, including a window already in progress.
int RareEvents_DaysAway(int event, int day, int hour);
BOOL RareEvents_NeedsSprites(int event);

#ifdef __cplusplus
}
#endif

#endif
