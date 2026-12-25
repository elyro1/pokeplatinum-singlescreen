#include "port/gameplay/travellers.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "generated/map_headers.h"

#define DAY 86400

static int Distance(const TravelPlace *a, const TravelPlace *b)
{
    return abs(a->x - b->x) + abs(a->z - b->z);
}

// Everybody walks every tile from door to door, in time.
static void Trips(void)
{
    int trips = 0, partners = 0, rests = 0;
    for (int road = 0; road < Travellers_RoadCount(); road++) {
        for (int back = 0; back < 2; back++) {
            for (s64 slot = 9000 * (DAY / TRAVEL_SLOT_SECONDS); slot < 9000 * (DAY / TRAVEL_SLOT_SECONDS) + 60; slot++) {
                TravelTrip trip;
                if (!Travellers_GetTrip(road, back, slot * 7, &trip)) {
                    continue;
                }
                trips++;
                partners += trip.partner != 0;
                TravelPlace last = { .leg = -1 }, place;
                BOOL rested = FALSE;
                enum TravelState state;
                int time = 0;
                for (; (state = Travellers_Locate(&trip, time, &place)) != TRAVEL_ARRIVED; time += 100) {
                    if (state == TRAVEL_INDOORS) {
                        assert(last.step >= Travellers_LegSteps(road, back, last.leg) - 1);
                        continue;
                    }
                    if (place.leg != last.leg) {
                        assert(place.leg == last.leg + 1 && place.step == 0);
                    } else {
                        assert(place.step - last.step == Distance(&place, &last) && place.step - last.step <= 1);
                    }
                    rested |= place.restSeconds != 0;
                    last = place;
                }
                rests += rested;
                assert(last.leg == Travellers_LegCount(road) - 1);
                assert(time / 1000 < (TRAVEL_SLOTS_BACK - 1) * TRAVEL_SLOT_SECONDS);
            }
        }
    }
    printf("%d trips, %d with a Pokémon, %d with a stop\n", trips, partners, rests);
    assert(trips > 500 && partners > trips * 2 / 5 && partners < trips * 3 / 5 && rests > trips / 4);
}

// The way back passes the same tiles.
static void WayBack(void)
{
    for (int road = 0; road < Travellers_RoadCount(); road++) {
        int legs = Travellers_LegCount(road);
        for (int leg = 0; leg < legs; leg++) {
            int steps = Travellers_LegSteps(road, FALSE, leg);
            assert(steps == Travellers_LegSteps(road, TRUE, legs - 1 - leg));
            for (int step = 0; step <= steps; step++) {
                int x, z, backX, backZ;
                Travellers_GetTile(road, FALSE, leg, step, &x, &z);
                Travellers_GetTile(road, TRUE, legs - 1 - leg, steps - step, &backX, &backZ);
                assert(x == backX && z == backZ);
            }
        }
    }
}

static void Hours(void)
{
    int byHour[24] = { 0 };
    for (s64 slot = 9000 * (DAY / TRAVEL_SLOT_SECONDS); slot < 9020 * (DAY / TRAVEL_SLOT_SECONDS); slot++) {
        TravelTrip trip;
        if (Travellers_GetTrip(slot % 7, slot % 2, slot, &trip)) {
            byHour[trip.departure % DAY / 3600]++;
        }
    }
    printf("sets out at 3:00 %d, 12:00 %d, 19:00 %d\n", byHour[3], byHour[12], byHour[19]);
    assert(byHour[3] < byHour[19] && byHour[19] < byHour[12] && byHour[3] > 0);
}

// Who is where at a time: day (days since 2000-01-01) and second
static void Timetable(int day, int second)
{
    s64 time = (s64)day * DAY + second;
    for (int road = 0; road < Travellers_RoadCount(); road++) {
        for (int way = 0; way < 2 * TRAVEL_SLOTS_BACK; way++) {
            TravelTrip trip;
            TravelPlace place;
            if (Travellers_GetTrip(road, way % 2, time / TRAVEL_SLOT_SECONDS - way / 2, &trip) && trip.departure <= time
                && Travellers_Locate(&trip, (int)(time - trip.departure) * 1000, &place) == TRAVEL_OUTSIDE) {
                printf("road %2d %s kind %2d partner %3d leg %d step %3d of %3d at %d,%d facing %d%s\n", road, trip.back ? "back" : "out ", trip.kind, trip.partner,
                    place.leg, place.step, Travellers_LegSteps(road, trip.back, place.leg), place.x, place.z, place.dir, place.restSeconds ? " (resting)" : "");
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
    Trips();
    WayBack();
    Hours();
    puts("travellers test: ok");
    return 0;
}
