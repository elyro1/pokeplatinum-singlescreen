#ifndef POKEPLATINUM_PORT_WILD_WEATHER_H
#define POKEPLATINUM_PORT_WILD_WEATHER_H

#include <nitro/types.h>

#include "port/gameplay/wild_activity.h"

// BRACE means look for cover first, then duck in place if nothing is in reach.
enum WildActivityKind WildWeather_Reaction(int weather, int type1, int type2, int ability, BOOL timid, BOOL swimming);

#endif
