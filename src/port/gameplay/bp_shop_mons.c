#include "port/gameplay/bp_shop_mons.h"

#include "constants/species.h"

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

// Platinum's own legendaries (lake trio, Dialga, Palkia, Giratina, Heatran, Regigigas, the Regis,
// Cresselia and the roaming birds) can be caught, so they aren't sold.
static const u16 sLegendaries[] = {
    SPECIES_MEWTWO,
    SPECIES_RAIKOU,
    SPECIES_ENTEI,
    SPECIES_SUICUNE,
    SPECIES_LUGIA,
    SPECIES_HO_OH,
    SPECIES_LATIAS,
    SPECIES_LATIOS,
    SPECIES_KYOGRE,
    SPECIES_GROUDON,
    SPECIES_RAYQUAZA,
};

// Phione breeds from Manaphy. Darkrai, Shaymin and Arceus are left for their own events.
static const u16 sMythicals[] = {
    SPECIES_MEW,
    SPECIES_CELEBI,
    SPECIES_JIRACHI,
    SPECIES_DEOXYS,
    SPECIES_MANAPHY,
};

typedef struct {
    const u16 *species;
    u8 count;
    u8 level;
    u16 basePrice;
} BPShopMonGroupData;

static const BPShopMonGroupData sGroups[BP_SHOP_MON_GROUP_COUNT] = {
    [BP_SHOP_MON_STARTERS] = { sStarters, NELEMS(sStarters), 5, 32 },
    [BP_SHOP_MON_LEGENDARIES] = { sLegendaries, NELEMS(sLegendaries), 50, 100 },
    [BP_SHOP_MON_MYTHICALS] = { sMythicals, NELEMS(sMythicals), 50, 150 },
};

BOOL BPShopMons_GroupEnabled(const GameplayConfig *config, u32 group)
{
    switch (group) {
    case BP_SHOP_MON_STARTERS:
        return config->bpShopStarters;
    case BP_SHOP_MON_LEGENDARIES:
        return config->bpShopLegendaries;
    case BP_SHOP_MON_MYTHICALS:
        return config->bpShopMythicals;
    case BP_SHOP_MON_ANY_GROUP:
        return config->bpShopStarters || config->bpShopLegendaries || config->bpShopMythicals;
    default:
        return FALSE;
    }
}

u32 BPShopMons_Count(u32 group)
{
    return group < BP_SHOP_MON_GROUP_COUNT ? sGroups[group].count : 0;
}

u16 BPShopMons_Species(u32 group, u32 index)
{
    return index < BPShopMons_Count(group) ? sGroups[group].species[index] : SPECIES_NONE;
}

u16 BPShopMons_Price(const GameplayConfig *config, u32 group)
{
    if (group >= BP_SHOP_MON_GROUP_COUNT) {
        return 0;
    }

    u32 price = ((u32)sGroups[group].basePrice * config->bpPricePercent + 99) / 100;
    return price > 65535 ? 65535 : price;
}

u8 BPShopMons_Level(u32 group)
{
    return group < BP_SHOP_MON_GROUP_COUNT ? sGroups[group].level : 1;
}

BOOL BPShopMons_IsFateful(u32 group)
{
    return group == BP_SHOP_MON_MYTHICALS;
}
