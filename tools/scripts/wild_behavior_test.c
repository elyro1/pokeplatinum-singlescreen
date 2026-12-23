#include <assert.h>
#include <stdio.h>

#include "generated/map_headers.h"
#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"

static int Sleepers(int species, enum TimeOfDay time, BOOL cave)
{
    int count = 0;
    for (int roll = 0; roll < 100; roll++) {
        count += WildBehavior_IsBedtime(species, time, cave, roll) != FALSE;
    }
    // A roll of 100 is a Pokemon that never sleeps (Insomnia).
    assert(!WildBehavior_IsBedtime(species, time, cave, 100));
    return count;
}

int main(void)
{
    assert(Sleepers(SPECIES_BIDOOF, TIMEOFDAY_NIGHT, FALSE) == 75 && Sleepers(SPECIES_BIDOOF, TIMEOFDAY_LATE_NIGHT, FALSE) == 75);
    assert(Sleepers(SPECIES_BIDOOF, TIMEOFDAY_MORNING, FALSE) == 0 && Sleepers(SPECIES_BIDOOF, TIMEOFDAY_TWILIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_HOOTHOOT, TIMEOFDAY_DAY, FALSE) == 75 && Sleepers(SPECIES_HOOTHOOT, TIMEOFDAY_TWILIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_ZUBAT, TIMEOFDAY_DAY, TRUE) == 0 && Sleepers(SPECIES_MACHOP, TIMEOFDAY_NIGHT, TRUE) == 0);
    assert(Sleepers(SPECIES_GEODUDE, TIMEOFDAY_NIGHT, FALSE) == 0 && Sleepers(SPECIES_MAGIKARP, TIMEOFDAY_NIGHT, FALSE) == 0);
    assert(Sleepers(SPECIES_SNORLAX, TIMEOFDAY_DAY, FALSE) == 80 && Sleepers(SPECIES_ABRA, TIMEOFDAY_NIGHT, TRUE) == 80);

    assert(WildBehavior_Get(SPECIES_STARLY).temper == WILD_TEMPER_TIMID);
    assert(WildBehavior_Get(SPECIES_LUXIO).temper == WILD_TEMPER_AGGRESSIVE);
    assert(WildBehavior_Get(SPECIES_BIDOOF).temper == WILD_TEMPER_CALM);
    // The last species is in the table; anything outside it is harmless.
    assert(WildBehavior_Get(SPECIES_ARCEUS).hours == WILD_HOURS_DAY);
    assert(WildBehavior_Get(SPECIES_NONE).temper == WILD_TEMPER_CALM && WildBehavior_Get(SPECIES_EGG).hours == WILD_HOURS_ALWAYS);
    assert(WildBehavior_Get(-1).temper == WILD_TEMPER_CALM && WildBehavior_Get(30000).temper == WILD_TEMPER_CALM);

    for (int front = 0; front < 2; front++) {
        assert(WildBehavior_NoticeRange(WILD_TEMPER_CALM, TRUE, TRUE, front) == 0);
        assert(WildBehavior_NoticeRange(WILD_TEMPER_TIMID, FALSE, FALSE, front) == 0);
        assert(WildBehavior_NoticeRange(WILD_TEMPER_TIMID, TRUE, TRUE, front) > WildBehavior_NoticeRange(WILD_TEMPER_TIMID, TRUE, FALSE, front));
        assert(WildBehavior_NoticeRange(WILD_TEMPER_AGGRESSIVE, FALSE, FALSE, front) > 0);
    }
    assert(WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_201) && WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_202));
    assert(!WildBehavior_IsPeacefulMap(MAP_HEADER_ROUTE_203));
    puts("Wild behaviour: hours, tempers, notice ranges and peaceful routes passed.");
}
