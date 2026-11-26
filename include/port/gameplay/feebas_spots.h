#ifndef POKEPLATINUM_PORT_GAMEPLAY_FEEBAS_SPOTS_H
#define POKEPLATINUM_PORT_GAMEPLAY_FEEBAS_SPOTS_H

#include <nitro/types.h>

// feebasSpots: whether entry `tile` of the lake's fishing tile list is a Feebas spot today.
// dailyRand is the RecordMixedRNG value the original four spots come from; they are always included,
// and the extra spots follow the same value, so all of them change once a day.
BOOL FeebasSpots_IsSpot(u32 dailyRand, int numTiles, int tile, u8 spots);

#endif
