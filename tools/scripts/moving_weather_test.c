// With the file itself, for the fronts it keeps to itself.
#include "../../src/port/gameplay/moving_weather.c"

#include <assert.h>
#include <stdio.h>

#define YEAR_DAYS 365

static const char *const sNames[] = { "clear", "cloudy", "rain", "heavy rain", "storm", "snow", "heavy snow", "blizzard" };

static const char *Name(int weather)
{
    return weather < NELEMS(sNames) ? sNames[weather] : weather == OVERWORLD_WEATHER_FOG ? "fog" : "?";
}

static s64 At(int day, int hour)
{
    return ((s64)day * 24 + hour) * HOUR_SECONDS;
}

// All fronts have left before they are forgotten.
static void Crossings(void)
{
    int fronts = 0;
    for (s64 slot = 50000; slot < 60000; slot++) {
        Front front;
        fronts += GetFront(slot, (slot + 1) * FRONT_SECONDS, &front);
        assert(!GetFront(slot, (slot + FRONTS_BACK) * FRONT_SECONDS, &front));
    }
    assert(fronts > 8000);
}

// Every map has its share of everything, and mostly fair weather.
static void Shares(void)
{
    int all[16] = { 0 }, seasons[4][16] = { 0 }, total = 0;
    for (int i = 0; i < NELEMS(sPlaces); i++) {
        const WeatherPlace *place = &sPlaces[i];
        int counts[16] = { 0 }, hours = 0;
        for (int day = 9000; day < 9000 + 2 * YEAR_DAYS; day++) {
            for (int hour = 0; hour < 24; hour += 2, hours++) {
                int weather = MovingWeather_OnMap(place->map, OVERWORLD_WEATHER_CLEAR, At(day, hour));
                counts[weather]++;
                all[weather]++;
                seasons[DayOfSeasons(At(day, hour)) * 4 / 365][weather]++;
                total++;
                assert(!(place->flags & EARLY) || weather < OVERWORLD_WEATHER_HEAVY_RAIN || weather == OVERWORLD_WEATHER_SNOWING || weather == OVERWORLD_WEATHER_FOG);
                assert(!(place->flags & WARM) || !IsSnow(weather));
                assert(weather != OVERWORLD_WEATHER_FOG || hour < FOG_LIFTS || hour >= FOG_FALLS);
                int battle = MovingWeather_InBattle(place->map, OVERWORLD_WEATHER_CLEAR, weather);
                assert(battle != OVERWORLD_WEATHER_FOG && (battle == weather || battle == OVERWORLD_WEATHER_CLOUDY));
                assert(!(place->flags & EARLY) || battle <= OVERWORLD_WEATHER_CLOUDY);
                assert(!(place->flags & NO_HAIL) || !IsSnow(battle));
            }
        }
        int fair = counts[OVERWORLD_WEATHER_CLEAR] + counts[OVERWORLD_WEATHER_CLOUDY], fog = counts[OVERWORLD_WEATHER_FOG];
        if (fair * 100 < hours * 62 || fair * 100 > hours * 90 || fog == 0) {
            fprintf(stderr, "map %d: %d%% fair, %d hours of fog\n", place->map, fair * 100 / hours, fog);
            assert(getenv("SHOW"));
        }
    }
    for (int season = 0; season < 5; season++) {
        static const char *const names[] = { "spring", "summer", "autumn", "winter", "year" };
        const int *counts = season < 4 ? seasons[season] : all;
        int hours = 0;
        for (int weather = 0; weather < 16; weather++) {
            hours += counts[weather];
        }
        printf("%s:", names[season]);
        for (int weather = 0; weather < 16; weather++) {
            if (counts[weather] != 0) {
                printf("  %s %.1f%%", Name(weather), 100.0 * counts[weather] / hours);
            }
        }
        puts("");
    }
}

// Rain comes with a warning, and stays long enough to be worth it.
static void Changes(void)
{
    int clear = OVERWORLD_WEATHER_CLEAR, spells = 0, minutes = 0, sudden = 0, changes = 0, last = clear;
    for (int i = 0; i < YEAR_DAYS * 24 * 12; i++) {
        int weather = MovingWeather_OnMap(MAP_HEADER_ROUTE_209, clear, At(9000, 0) + i * 300);
        BOOL wet = MovingWeather_IsWet(weather);
        spells += wet && !MovingWeather_IsWet(last);
        sudden += wet && last == clear;
        minutes += wet * 5;
        changes += weather != last;
        last = weather;
    }
    printf("Route 209: %d spells of rain a year, %d minutes each, %.1f changes a day\n", spells, minutes / spells, (double)changes / YEAR_DAYS);
    assert(spells > 60 && minutes / spells > 60 && minutes / spells < 400 && sudden == 0 && changes < 10 * YEAR_DAYS);
}

static void OwnWeather(void)
{
    for (int i = 0; i < 20000; i++) {
        s64 time = At(9000, 0) + (s64)i * 1700;
        assert(MovingWeather_OnMap(MAP_HEADER_ROUTE_215, OVERWORLD_WEATHER_RAINING, time) >= OVERWORLD_WEATHER_RAINING);
        assert(MovingWeather_IsWet(MovingWeather_OnMap(MAP_HEADER_ROUTE_215, OVERWORLD_WEATHER_RAINING, time)));
        int snow = MovingWeather_OnMap(MAP_HEADER_ROUTE_216, OVERWORLD_WEATHER_HEAVY_SNOW, time);
        assert(snow == OVERWORLD_WEATHER_HEAVY_SNOW);
        assert(MovingWeather_OnMap(MAP_HEADER_ROUTE_228, OVERWORLD_WEATHER_SANDSTORM, time) == OVERWORLD_WEATHER_SANDSTORM);
        assert(MovingWeather_OnMap(MAP_HEADER_ROUTE_210_NORTH, OVERWORLD_WEATHER_FOG, time) == OVERWORLD_WEATHER_FOG);
        assert(MovingWeather_OnMap(MAP_HEADER_ETERNA_FOREST, OVERWORLD_WEATHER_23, time) == OVERWORLD_WEATHER_23);
    }
    assert(MovingWeather_InBattle(MAP_HEADER_ROUTE_210_NORTH, OVERWORLD_WEATHER_FOG, OVERWORLD_WEATHER_FOG) == OVERWORLD_WEATHER_FOG);
}

int main(int argc, char **argv)
{
    if (argc == 2 && atoi(argv[1]) < 0) {
        for (int i = 0; i < NELEMS(sPlaces); i++) {
            printf("%d %d %d\n", sPlaces[i].map, sPlaces[i].x, sPlaces[i].z);
        }
        return 0;
    }
    if (argc == 3) {
        for (int i = 0; i < NELEMS(sPlaces); i++) {
            printf("%d %s\n", sPlaces[i].map, Name(MovingWeather_OnMap(sPlaces[i].map, 0, (s64)atoi(argv[1]) * DAY_SECONDS + atoi(argv[2]))));
        }
        return 0;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    Crossings();
    Shares();
    Changes();
    OwnWeather();
    puts("moving weather test: ok");
    return 0;
}
