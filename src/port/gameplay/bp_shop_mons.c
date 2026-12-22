#include "port/gameplay/bp_shop_mons.h"

#include "constants/species.h"

#define BASE_PRICE 32

static const u16 sStarters[] = {
    SPECIES_BULBASAUR,
    SPECIES_CHARMANDER,
    SPECIES_SQUIRTLE,
    SPECIES_CHIKORITA,
    SPECIES_CYNDAQUIL,
    SPECIES_TOTODILE,
    SPECIES_TREECKO,
    SPECIES_TORCHIC,
    SPECIES_MUDKIP,
    SPECIES_TURTWIG,
    SPECIES_CHIMCHAR,
    SPECIES_PIPLUP,
};

u32 BPShopMons_Count(void)
{
    return NELEMS(sStarters);
}

u16 BPShopMons_Species(u32 index)
{
    return index < NELEMS(sStarters) ? sStarters[index] : SPECIES_NONE;
}

u16 BPShopMons_Price(const GameplayConfig *config)
{
    return (BASE_PRICE * (u32)config->bpPricePercent + 99) / 100;
}
