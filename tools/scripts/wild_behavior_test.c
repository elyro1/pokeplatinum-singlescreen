#include <assert.h>
#include <stdio.h>

#include "generated/map_headers.h"
#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_herds.h"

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

static void TestHerds(void)
{
    // The same place and time always give the same herd; blocks begin when the tables change (4, 10 and 20).
    assert(WildHerd_TimeBlock(5, 4) != WildHerd_TimeBlock(5, 3) && WildHerd_TimeBlock(5, 10) != WildHerd_TimeBlock(5, 9));
    assert(WildHerd_TimeBlock(5, 20) != WildHerd_TimeBlock(5, 19) && WildHerd_TimeBlock(5, 23) != WildHerd_TimeBlock(6, 0));
    int herds = 0, drinkers = 0, sizes[WILD_HERD_MAX + 1] = { 0 }, evolved = 0, chosen = 0;
    static const u16 species[] = { SPECIES_BIDOOF, SPECIES_BIBAREL, SPECIES_ONIX, SPECIES_STARAPTOR, SPECIES_STARLY };
    static const u8 odds[] = { 40, 20, 19, 1, 20 };
    for (int cell = 0; cell < 4000; cell++) {
        u32 key = WildHerd_Key(1234, 0, cell % 60, cell / 60, 9);
        assert(key == WildHerd_Key(1234, 0, cell % 60, cell / 60, 9));
        if (key == 0) {
            continue;
        }
        herds++;
        drinkers += WildHerd_Drinks(key) != FALSE;
        int size = WildHerd_Size(key, 15);
        assert(size >= WILD_HERD_MIN && size <= WILD_HERD_MAX && WildHerd_Size(key, 4) <= 4 && WildHerd_Size(key, 2) == 0);
        sizes[size]++;
        assert(WildHerd_SleepRoll(key) >= 0 && WildHerd_SleepRoll(key) < 100);
        for (int i = 0; i < WILD_HERD_HOME_TRIES; i++) {
            int x, z;
            WildHerd_HomeTile(key, 3, 7, i, &x, &z);
            assert(x / WILD_HERD_CELL_TILES == 3 && z / WILD_HERD_CELL_TILES == 7);
        }
        u16 leader = 0, member = 0;
        if (WildHerd_ChooseSpecies(key, species, odds, 5, &leader, &member)) {
            chosen++;
            assert(leader != SPECIES_ONIX && WildBehavior_Get(leader).line == WildBehavior_Get(member).line);
            assert(member == SPECIES_BIDOOF || member == SPECIES_STARLY);
            evolved += leader == SPECIES_BIBAREL;
        }
        assert(!WildHerd_ChooseSpecies(key, &species[2], (const u8[]) { 100 }, 1, &leader, &member));
    }
    assert(herds > 1800 && herds < 2200 && drinkers > herds * 2 / 5 && drinkers < herds * 3 / 5);
    assert(sizes[3] > herds / 4 && sizes[4] > herds / 4 && sizes[5] > herds / 4);
    assert(chosen > herds * 9 / 10 && evolved > chosen / 3);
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
    assert(WildBehavior_Get(SPECIES_BIBAREL).line == SPECIES_BIDOOF && WildBehavior_Get(SPECIES_STARAPTOR).stage == 2);
    TestHerds();
    puts("Wild behaviour: hours, tempers, notice ranges, peaceful routes and herds passed.");
}
