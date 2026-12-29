#include "port/gameplay/town_nights.h"
#include "port/gameplay/people_social.h"
#include "port/gameplay/traveller_cast.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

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

static void Personalities(void)
{
    int residents[PEOPLE_NATURE_COUNT] = { 0 };
    int visits[PEOPLE_NATURE_COUNT] = { 0 };
    assert(!TownNights_CanSocialize(MAP_HEADER_ROUTE_201, 0));
    assert(!TownNights_CanSocialize(MAP_HEADER_ETERNA_CITY, 23));
    assert(!TownNights_CanSocialize(MAP_HEADER_HEARTHOME_CITY, 3));
    for (int map = 0; map < 600; map++) {
        for (int id = 0; id < 64; id++) {
            if (!TownNights_CanSocialize(map, id)) {
                continue;
            }
            int nature = PeopleSocial_Resident(map, id);
            assert(nature >= 0 && nature < PEOPLE_NATURE_COUNT);
            residents[nature]++;
            for (int day = 0; day < DAYS; day++) {
                visits[nature] += TownNights_GetPlace(map, id, day, AT(18, 30), TRUE).kind == TOWN_PLACE_SPOT;
            }
        }
    }
    for (int i = 0; i < PEOPLE_NATURE_COUNT; i++) {
        assert(residents[i] > 0 && visits[i] > 0);
    }
    assert(visits[PEOPLE_FRIENDLY] / residents[PEOPLE_FRIENDLY] > visits[PEOPLE_SHY] / residents[PEOPLE_SHY] + DAYS / 4);
    for (int person = 0; person < TravellerCast_Count(); person++) {
        int nature = PeopleSocial_Traveller(person, 123);
        assert(nature >= 0 && nature < PEOPLE_NATURE_COUNT && nature == PeopleSocial_Traveller(person, 456));
    }
}

// Mornings and evenings elsewhere, the day at the usual place, and never two people at one spot.
static void Places(BOOL social)
{
    int meeting = 0, people = 0, pairs = 0;
    for (int map = 0; map < 600; map++) {
        for (int day = 1; day < 30; day++) {
            for (int minute = 0; minute < AT(24, 0); minute += 30) {
                TownPlace places[64];
                for (int id = 0; id < 64; id++) {
                    places[id] = TownNights_GetPlace(map, id, day, minute, social);
                    if (!TownNights_IsListed(map, id)) {
                        assert(places[id].kind == TOWN_PLACE_USUAL);
                        continue;
                    }
                    assert(places[id].kind != TOWN_PLACE_HOME && (minute < AT(10, 30) || minute >= AT(16, 30) || places[id].kind == TOWN_PLACE_USUAL));
                    people += minute == AT(18, 0) || minute == AT(9, 0);
                    if (places[id].kind != TOWN_PLACE_SPOT) {
                        continue;
                    }
                    meeting += minute == AT(18, 0) || minute == AT(9, 0);
                    for (int other = 0; other < id; other++) {
                        if (TownNights_IsListed(map, other) && places[other].kind == TOWN_PLACE_SPOT) {
                            assert(places[other].x != places[id].x || places[other].z != places[id].z);
                            pairs += minute == AT(18, 0) && places[other].z == places[id].z && abs(places[other].x - places[id].x) == 1;
                        }
                    }
                }
            }
        }
    }
    printf("%.0f%% meet elsewhere in the mornings and evenings, %d pairs per evening\n", 100.0f * meeting / people, pairs / 29);
    assert(meeting > people / 3 && pairs > 10 * 29);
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

// Who isn't at their usual place at a time: day (days since 2000-01-01) and minute
static void Timetable(int day, int minute)
{
    static const char *const sDirs[] = { "north", "south", "west", "east", "around" };
    for (int map = 0; map < 600; map++) {
        for (int id = 0; id < 64; id++) {
            TownPlace place = TownNights_GetPlace(map, id, day, minute, TRUE);
            if (TownNights_IsHome(map, id, day, minute)) {
                printf("map %d person %d at home\n", map, id);
            } else if (place.kind == TOWN_PLACE_SPOT) {
                printf("map %d person %d at %d,%d looking %s\n", map, id, place.x, place.z, sDirs[place.dir]);
            }
        }
    }
}

int main(int argc, char **argv)
{
    if (argc == 3) {
        Timetable(atoi(argv[1]), atoi(argv[2]));
        return 0;
    }
    Towns();
    Evenings();
    Companions();
    Personalities();
    Places(FALSE);
    Places(TRUE);
    Houses();
    puts("town nights test: ok");
    return 0;
}
