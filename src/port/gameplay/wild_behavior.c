#include "port/gameplay/wild_behavior.h"

#include "generated/map_headers.h"
#include "generated/species.h"

#include "wild_behavior_data.h"

WildBehavior WildBehavior_Get(int species)
{
    if (species <= SPECIES_NONE || species >= (int)(sizeof(sBehaviors) / sizeof(sBehaviors[0]))) {
        return (WildBehavior) { WILD_TEMPER_CALM, WILD_HOURS_ALWAYS, species, 0, FALSE };
    }
    return sBehaviors[species];
}

BOOL WildBehavior_IsBedtime(int species, enum TimeOfDay time, BOOL cave, int roll)
{
    BOOL night = time == TIMEOFDAY_NIGHT || time == TIMEOFDAY_LATE_NIGHT;

    switch (WildBehavior_Get(species).hours) {
    case WILD_HOURS_SLEEPY:
        return roll < 80;
    case WILD_HOURS_DAY:
        return !cave && night && roll < 75;
    case WILD_HOURS_NIGHT:
        // Up from dusk on.
        return !cave && !night && time != TIMEOFDAY_TWILIGHT && roll < 75;
    default:
        return FALSE;
    }
}

int WildBehavior_NoticeRange(enum WildTemper temper, BOOL moving, BOOL running, BOOL inFront)
{
    switch (temper) {
    case WILD_TEMPER_TIMID:
        if (!moving) {
            return 0;
        }
        return running ? 5 : 2;
    case WILD_TEMPER_AGGRESSIVE:
        if (!inFront) {
            return running ? 3 : 2;
        }
        return running ? 6 : 5;
    default:
        return 0;
    }
}

BOOL WildBehavior_IsPeacefulMap(int mapHeaderID)
{
    switch (mapHeaderID) {
    case MAP_HEADER_ROUTE_201:
    case MAP_HEADER_ROUTE_202:
    case MAP_HEADER_VERITY_LAKEFRONT:
    case MAP_HEADER_LAKE_VERITY:
    case MAP_HEADER_LAKE_VERITY_LOW_WATER:
        return TRUE;
    default:
        return FALSE;
    }
}
