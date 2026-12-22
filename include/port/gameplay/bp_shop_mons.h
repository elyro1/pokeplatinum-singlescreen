#ifndef POKEPLATINUM_PORT_GAMEPLAY_BP_SHOP_MONS_H
#define POKEPLATINUM_PORT_GAMEPLAY_BP_SHOP_MONS_H

#include <nitro/types.h>

#include "port/gameplay/gameplay_config.h"

// bpShopStarters: the Battle Frontier's southwest Exchange Service Corner attendant sells the starters
// for BP. For legendaries and mythicals see legendaries.h.

#define BP_SHOP_MON_LEVEL 5

u32 BPShopMons_Count(void);
// SPECIES_NONE for an unknown index
u16 BPShopMons_Species(u32 index);
// The base price scaled by bpPricePercent, rounded up like GameplayConfig_GetBPPrice
u16 BPShopMons_Price(const GameplayConfig *config);

#endif
