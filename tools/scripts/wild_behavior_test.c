#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "constants/overworld_weather.h"
#include "generated/map_headers.h"
#include "generated/species.h"

#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_herds.h"
#include "port/gameplay/wild_tracks.h"
#include "port/gameplay/wild_visitors.h"

#include "res/pokemon/species_footprint_types.h"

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

static void TestTrail(u32 key, const WildTrackMap *map, int *trails, int *longest)
{
    WildTrail trail = { .cellX = 3, .cellZ = 5 }, again = { .cellX = 3, .cellZ = 5 };
    if (!WildTracks_Lay(key, map, &trail)) {
        return;
    }
    WildTracks_Lay(key, map, &again);
    assert(memcmp(&trail, &again, sizeof(trail)) == 0);
    (*trails)++;
    *longest = trail.count > *longest ? trail.count : *longest;
    int endX = trail.endX - 3 * WILD_TRACK_CELL_TILES, endZ = trail.endZ - 5 * WILD_TRACK_CELL_TILES;
    assert(endX >= 0 && endX < 32 && endZ >= 0 && endZ < 32 && map->ground[endZ][endX] != WILD_TRACK_NO_GROUND);
    assert(trail.count >= 6 && trail.count <= WILD_TRACK_PRINTS);
    for (int i = 0; i < trail.count; i++) {
        const WildTrackPrint *print = &trail.prints[i];
        int x = (int)floorf(print->x / 16) - 3 * 32, z = (int)floorf(print->z / 16) - 5 * 32;
        assert(x >= 0 && x < 32 && z >= 0 && z < 32 && map->ground[z][x] == print->ground && print->ground != WILD_TRACK_NO_GROUND);
        assert(print->y == map->height[z][x]);
        assert(fabsf(hypotf(print->headingX, print->headingZ) - 1) < 0.01f);
    }
    // It leads to the Pokemon, which doesn't stand on its own prints.
    const WildTrackPrint *last = &trail.prints[trail.count - 1];
    float distance = hypotf(last->x - trail.endX * 16 - 8, last->z - trail.endZ * 16 - 8);
    assert(distance >= 12 && distance < 48);
}

static void TestTracks(void)
{
    static const u16 maps[] = {
        MAP_HEADER_ROUTE_212_SOUTH, MAP_HEADER_ROUTE_213, MAP_HEADER_ROUTE_216, MAP_HEADER_ROUTE_217,
        MAP_HEADER_ACUITY_LAKEFRONT, MAP_HEADER_ROUTE_222, MAP_HEADER_ROUTE_224, MAP_HEADER_ROUTE_228
    };
    int keys = 0, trails = 0, corridors = 0, longest = 0;
    static WildTrackMap open, corridor, small, cliff;
    memset(open.ground, WILD_TRACK_SNOW, sizeof(open.ground));
    for (int i = 0; i < 32; i++) {
        corridor.ground[16][i] = WILD_TRACK_SAND;
        small.ground[4][i % 8] = WILD_TRACK_MUD;
        // A ledge that nothing walks across, every ten tiles.
        for (int x = 0; x < 32; x++) {
            cliff.ground[i][x] = WILD_TRACK_SAND;
            cliff.height[i][x] = i / 10 * 16;
        }
    }
    for (int cell = 0; cell < 2000; cell++) {
        u32 key = WildTracks_Key(1234, 0, cell % 40, cell / 40, 9);
        assert(key == WildTracks_Key(1234, 0, cell % 40, cell / 40, 9));
        if (key == 0) {
            continue;
        }
        keys++;
        TestTrail(key, &open, &trails, &longest);
        TestTrail(key, &corridor, &corridors, &longest);
        WildTrail trail = { 0 };
        assert(!WildTracks_Lay(key, &small, &trail) && trail.count == 0);
        if (WildTracks_Lay(key, &cliff, &trail)) {
            for (int i = 0; i < trail.count; i++) {
                assert(trail.prints[i].y == cliff.height[trail.endZ][trail.endX]);
            }
        }
    }
    assert(keys > 500 && keys < 700 && trails == keys && corridors > keys * 9 / 10 && longest <= WILD_TRACK_PRINTS);
    for (int i = 0; i < NELEMS(maps); i++) {
        assert(WildTracks_Species(77, maps[i], 0) != SPECIES_NONE && WildTracks_Species(77, maps[i], 6) == SPECIES_NONE);
        for (int key = 1; key < 40; key++) {
            for (int attempt = 0; attempt < 6; attempt++) {
                u16 species = WildTracks_Species(key, maps[i], attempt);
                assert(species == SPECIES_NONE || sFootprintTypes[species].hasPrint);
            }
        }
    }
    assert(WildTracks_Species(77, MAP_HEADER_ROUTE_201, 0) == SPECIES_NONE);
    assert(!WildTracks_IsFound(77));
    WildTracks_SetFound(77);
    assert(WildTracks_IsFound(77));
}

static u16 Same(u32 seed, u16 species, u8 level)
{
    return species;
}

static BOOL Visits(WildVisitorQuery query, u16 species)
{
    for (query.day = 0; query.day < 200; query.day++) {
        WildVisitors visitors;
        WildVisitors_List(&query, &visitors);
        for (int i = 0; i < visitors.count; i++) {
            if (visitors.species[i] == species) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static void TestVisitors(void)
{
    assert(WildVisitors_Season(12) == WILD_SEASON_WINTER && WildVisitors_Season(2) == WILD_SEASON_WINTER);
    assert(WildVisitors_Season(3) == WILD_SEASON_SPRING && WildVisitors_Season(8) == WILD_SEASON_SUMMER && WildVisitors_Season(11) == WILD_SEASON_AUTUMN);

    static const u16 residents[] = { SPECIES_BIDOOF, SPECIES_NONE, SPECIES_JUMPLUFF };
    WildVisitorQuery query = { .seed = 9, .map = MAP_HEADER_ROUTE_209, .month = 4, .hour = 12, .level = 18, .residents = residents, .residentCount = 3, .fit = Same };
    assert(Visits(query, SPECIES_MAREEP) && !Visits(query, SPECIES_HOPPIP)); // Jumpluff's line lives there
    assert(Visits(query, SPECIES_LEDYBA) && !Visits(query, SPECIES_SWINUB));
    query.hour = 22;
    assert(!Visits(query, SPECIES_LEDYBA));
    query.month = 7;
    assert(Visits(query, SPECIES_VOLBEAT) && Visits(query, SPECIES_TAUROS));
    query.level = 5;
    assert(!Visits(query, SPECIES_TAUROS));
    query.month = 1;
    assert(Visits(query, SPECIES_SWINUB) && !Visits(query, SPECIES_ELECTRIKE) && !Visits(query, SPECIES_CASTFORM));
    query.weather = OVERWORLD_WEATHER_THUNDERSTORM;
    assert(Visits(query, SPECIES_ELECTRIKE));
    query.water = TRUE;
    assert(Visits(query, SPECIES_SEEL) && !Visits(query, SPECIES_ELECTRIKE));

    int changes = 0;
    u16 last = SPECIES_NONE;
    for (query.map = 0; query.map < MAP_HEADER_COUNT; query.map++) {
        for (int month = 1; month <= 12; month++) {
            for (int day = 0; day < 20; day++) {
                query.month = month;
                query.day = day;
                query.water = day & 1;
                query.weather = day % 17;
                WildVisitors visitors, again;
                WildVisitors_List(&query, &visitors);
                WildVisitors_List(&query, &again);
                assert(memcmp(&visitors, &again, sizeof(visitors)) == 0 && visitors.count <= WILD_VISITOR_MAX);
                for (int i = 0; i < visitors.count; i++) {
                    assert(visitors.species[i] != SPECIES_NONE && visitors.odds[i] != 0);
                    for (int j = 0; j < i; j++) {
                        assert(WildBehavior_Get(visitors.species[i]).line != WildBehavior_Get(visitors.species[j]).line);
                    }
                }
                if (visitors.count != 0) {
                    changes += visitors.species[0] != last;
                    last = visitors.species[0];
                }
            }
        }
    }
    assert(changes > 1000);
    query.map = MAP_HEADER_OLD_CHATEAU;
    WildVisitors none;
    WildVisitors_List(&query, &none);
    assert(none.count == 0);
}

int main(void)
{
    TestVisitors();
    TestTracks();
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
