// Prints the BP shop groups for test_bp_shop_mons.py and checks prices and the settings.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/bp_shop_mons.c"

int main(void)
{
    GameplayConfig config;
    memset(&config, 0, sizeof(config));

    // Groups follow their own setting; the script's "any" check needs one of them.
    assert(!BPShopMons_GroupEnabled(&config, BP_SHOP_MON_ANY_GROUP));
    config.bpShopLegendaries = TRUE;
    assert(BPShopMons_GroupEnabled(&config, BP_SHOP_MON_ANY_GROUP));
    assert(BPShopMons_GroupEnabled(&config, BP_SHOP_MON_LEGENDARIES));
    assert(!BPShopMons_GroupEnabled(&config, BP_SHOP_MON_STARTERS));
    assert(!BPShopMons_GroupEnabled(&config, BP_SHOP_MON_MYTHICALS));
    assert(!BPShopMons_GroupEnabled(&config, BP_SHOP_MON_GROUP_COUNT));

    config.bpPricePercent = 100;
    assert(BPShopMons_Price(&config, BP_SHOP_MON_STARTERS) == 32);
    assert(BPShopMons_Price(&config, BP_SHOP_MON_LEGENDARIES) == 100);
    assert(BPShopMons_Price(&config, BP_SHOP_MON_MYTHICALS) == 150);
    config.bpPricePercent = 25; // rounded up, like item prices
    assert(BPShopMons_Price(&config, BP_SHOP_MON_STARTERS) == 8);
    assert(BPShopMons_Price(&config, BP_SHOP_MON_MYTHICALS) == 38);
    config.bpPricePercent = 0;
    assert(BPShopMons_Price(&config, BP_SHOP_MON_LEGENDARIES) == 0);

    assert(BPShopMons_Level(BP_SHOP_MON_STARTERS) == 5 && BPShopMons_Level(BP_SHOP_MON_MYTHICALS) == 50);
    assert(BPShopMons_IsFateful(BP_SHOP_MON_MYTHICALS) && !BPShopMons_IsFateful(BP_SHOP_MON_LEGENDARIES));
    assert(BPShopMons_Species(BP_SHOP_MON_STARTERS, BPShopMons_Count(BP_SHOP_MON_STARTERS)) == SPECIES_NONE);
    assert(BPShopMons_Species(BP_SHOP_MON_GROUP_COUNT, 0) == SPECIES_NONE);

    for (u32 group = 0; group < BP_SHOP_MON_GROUP_COUNT; group++) {
        // A list menu holds 28 entries, including "No thanks".
        assert(BPShopMons_Count(group) > 0 && BPShopMons_Count(group) < 28);
        for (u32 i = 0; i < BPShopMons_Count(group); i++) {
            printf("%u %u\n", group, BPShopMons_Species(group, i));
        }
    }
    return 0;
}
