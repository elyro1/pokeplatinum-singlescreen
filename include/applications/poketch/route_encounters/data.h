#ifndef POKEPLATINUM_POKETCH_ROUTE_ENCOUNTERS_DATA_H
#define POKEPLATINUM_POKETCH_ROUTE_ENCOUNTERS_DATA_H

#include <nitro/types.h>

#include "constants/rtc.h"

#include "overlay006/wild_encounters.h"

// Each method has at most 12 slots, so the deduplicated list always fits one page.
#define ROUTE_ENCOUNTERS_MAX_MONS MAX_GRASS_ENCOUNTERS

enum RouteEncounterMethod {
    ROUTE_ENCOUNTER_METHOD_WALK = 0,
    ROUTE_ENCOUNTER_METHOD_GBA_SLOT, // Walking slots 8 and 9 of the inserted GBA game.
    ROUTE_ENCOUNTER_METHOD_SURF,
    ROUTE_ENCOUNTER_METHOD_OLD_ROD,
    ROUTE_ENCOUNTER_METHOD_GOOD_ROD,
    ROUTE_ENCOUNTER_METHOD_SUPER_ROD,
    ROUTE_ENCOUNTER_METHOD_VISITORS, // Not in the table: port/gameplay/wild_visitors.h
    ROUTE_ENCOUNTER_METHOD_COUNT,
};

typedef struct RouteEncounterMon {
    u16 species;
    u8 seen;
    u8 caught;
} RouteEncounterMon;

typedef struct RouteEncounterList {
    u32 count;
    RouteEncounterMon mons[ROUTE_ENCOUNTERS_MAX_MONS];
} RouteEncounterList;

typedef BOOL (*RouteEncounterDexCheck)(void *context, u16 species);

// Bitmask of methods (1 << method) with a nonzero rate and at least one species.
// gbaPair: the inserted GBA game's two species, or NULL without one (or the National Dex).
// GBA slot is a method only with a pair.
u32 RouteEncounters_AvailableMethods(const WildEncounters *encounters, const int *gbaPair);
// Next available method after current in direction step (+1/-1), wrapping; current if none.
enum RouteEncounterMethod RouteEncounters_StepMethod(u32 methods, enum RouteEncounterMethod current, int step);
// Unique species in slot order. Walking slots 2 and 3 follow timeOfDay like the encounter code;
// with a gbaPair, walking slots 8 and 9 move to the GBA slot method.
void RouteEncounters_BuildList(const WildEncounters *encounters, enum RouteEncounterMethod method, enum TimeOfDay timeOfDay, const int *gbaPair, RouteEncounterDexCheck hasSeen, RouteEncounterDexCheck hasCaught, void *context, RouteEncounterList *list);
// The same for a given list of species.
void RouteEncounters_BuildSpeciesList(const int *species, int count, RouteEncounterDexCheck hasSeen, RouteEncounterDexCheck hasCaught, void *context, RouteEncounterList *list);

#endif // POKEPLATINUM_POKETCH_ROUTE_ENCOUNTERS_DATA_H
