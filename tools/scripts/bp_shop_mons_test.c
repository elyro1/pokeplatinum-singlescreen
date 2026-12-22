// Prints the species the BP shop sells for test_bp_shop_mons.py and checks the prices.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/bp_shop_mons.c"

int main(void)
{
    GameplayConfig config;
    memset(&config, 0, sizeof(config));

    config.bpPricePercent = 100;
    assert(BPShopMons_Price(&config) == 32);
    config.bpPricePercent = 25; // rounded up, like item prices
    assert(BPShopMons_Price(&config) == 8);
    config.bpPricePercent = 1;
    assert(BPShopMons_Price(&config) == 1);
    config.bpPricePercent = 0;
    assert(BPShopMons_Price(&config) == 0);

    // A list menu holds 28 entries, including "No thanks".
    assert(BPShopMons_Count() > 0 && BPShopMons_Count() < 28);
    assert(BPShopMons_Species(BPShopMons_Count()) == SPECIES_NONE);
    for (u32 i = 0; i < BPShopMons_Count(); i++) {
        printf("%u\n", BPShopMons_Species(i));
    }
    return 0;
}
