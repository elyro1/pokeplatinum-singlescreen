#include "port/gameplay/town_nights.h"

#include <assert.h>
#include <stdio.h>

#include "generated/map_headers.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define DAYS 200

static int CountHome(int map, int day, int minute, int *listed)
{
    int home = 0;
    *listed = 0;
    for (int id = 0; id < 64; id++) {
        *listed += TownNights_IsListed(map, id);
        home += TownNights_IsHome(map, id, day, minute);
    }
    return home;
}

static void Towns(void)
{
    int people = 0, home = 0;
    for (int map = 0; map < 600; map++) {
        for (int day = 0; day < DAYS; day++) {
            int listed;
            // Everyone is out by day, and whoever goes home does so once and comes back once.
            assert(CountHome(map, day, AT(8, 30), &listed) == 0 && CountHome(map, day, AT(18, 59), &listed) == 0);
            home += CountHome(map, day, AT(2, 0), &listed);
            people += listed;
        }
    }
    float share = (float)home / people;
    printf("%d townspeople, %.0f%% home at 2:00\n", people / DAYS, share * 100);
    assert(people > 100 * DAYS && share > 0.75f && share < 0.92f);
}

static void Evenings(void)
{
    for (int map = 0; map < 600; map++) {
        for (int id = 0; id < 64; id++) {
            if (!TownNights_IsListed(map, id)) {
                continue;
            }
            for (int day = 1; day < 30; day++) {
                int changes = 0;
                BOOL was = FALSE;
                // Noon to noon, across midnight.
                for (int time = AT(12, 0); time < AT(36, 0); time++) {
                    BOOL now = TownNights_IsHome(map, id, day + time / AT(24, 0), time % AT(24, 0));
                    changes += now != was;
                    was = now;
                }
                assert(!was && (changes == 0 || changes == 2));
            }
        }
    }
}

static void Companions(void)
{
    // Hearthome's prams go home with whoever pushes them; Eterna's children don't stay up.
    for (int day = 1; day < 60; day++) {
        for (int minute = 0; minute < AT(24, 0); minute += 7) {
            assert(TownNights_IsHome(MAP_HEADER_HEARTHOME_CITY, 2, day, minute) == TownNights_IsHome(MAP_HEADER_HEARTHOME_CITY, 3, day, minute));
            assert(TownNights_IsHome(MAP_HEADER_HEARTHOME_CITY, 28, day, minute) == TownNights_IsHome(MAP_HEADER_HEARTHOME_CITY, 29, day, minute));
        }
        assert(TownNights_IsHome(MAP_HEADER_ETERNA_CITY, 2, day, AT(20, 0)));
    }
    // Somebody blocks this exit until the story moves on.
    assert(!TownNights_IsListed(MAP_HEADER_ETERNA_CITY, 23) || !TownNights_IsHome(MAP_HEADER_ETERNA_CITY, 23, 1, AT(12, 0)));
    assert(!TownNights_IsListed(MAP_HEADER_ROUTE_201, 0));
}

static void Houses(void)
{
    int dark = 0;
    for (int house = 0; house < 1000; house++) {
        int x = house * 7, z = house * 13;
        assert(!TownNights_IsHouseDark(x, z, 5, AT(21, 29)) && !TownNights_IsHouseDark(x, z, 5, AT(6, 30)) && !TownNights_IsHouseDark(x, z, 5, AT(12, 0)));
        dark += TownNights_IsHouseDark(x, z, 5, AT(3, 0));
        // Midnight itself changes nothing.
        assert(!TownNights_IsHouseDark(x, z, 4, AT(23, 59)) || TownNights_IsHouseDark(x, z, 5, 0));
    }
    printf("%d of 1000 houses dark at 3:00\n", dark);
    assert(dark > 800 && dark < 900);
}

int main(void)
{
    Towns();
    Evenings();
    Companions();
    Houses();
    puts("town nights test: ok");
    return 0;
}
