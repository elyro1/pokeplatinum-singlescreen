#ifndef POKEPLATINUM_PORT_GAMEPLAY_BP_SHOP_MONS_H
#define POKEPLATINUM_PORT_GAMEPLAY_BP_SHOP_MONS_H

#include <nitro/types.h>

#include "constants/scrcmd.h"

#include "port/gameplay/gameplay_config.h"

// bpShopStarters/bpShopLegendaries/bpShopMythicals: the Battle Frontier's southwest Exchange Service
// Corner attendant sells Pokemon for BP. Only species Platinum offers no other way to get are listed
// (plus the two Sinnoh starters not picked); Darkrai, Shaymin and Arceus are left out on purpose.
// Groups are the BP_SHOP_MON_* values in constants/scrcmd.h, shared with the scripts.

BOOL BPShopMons_GroupEnabled(const GameplayConfig *config, u32 group);
u32 BPShopMons_Count(u32 group);
// SPECIES_NONE for an unknown group or index
u16 BPShopMons_Species(u32 group, u32 index);
// The base price scaled by bpPricePercent, rounded up like GameplayConfig_GetBPPrice
u16 BPShopMons_Price(const GameplayConfig *config, u32 group);
u8 BPShopMons_Level(u32 group);
// Mythicals are marked as fateful encounters, as event distributions are.
BOOL BPShopMons_IsFateful(u32 group);

#endif
