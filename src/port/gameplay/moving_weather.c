#include "port/gameplay/moving_weather.h"

#include <stdlib.h>

#include "constants/overworld_weather.h"
#include "generated/map_headers.h"

#include "field/field_system.h"
#include "field/field_system_sub2_t.h"
#include "overlay005/ov5_021D5EB8.h"
#include "port/gameplay/port_options.h"
#include "port/visuals/frame_rate.h"

#include "field_map_change.h"
#include "field_overworld_state.h"
#include "field_task.h"
#include "map_header.h"
#include "math_util.h"
#include "rtc.h"
#include "system_data.h"

// Every few hours an area of bad weather may set out from the west. It crosses the region in half a day to a day.
// Clouds surround it, and the worst is in the middle.

#define HOUR_SECONDS  3600
#define DAY_SECONDS   (24 * HOUR_SECONDS)
#define FRONT_SECONDS (3 * HOUR_SECONDS) // At most one sets out in each
#define FRONT_PERCENT 88
#define FRONTS_BACK   14 // None takes longer than this many to cross.
#define REGION_WIDTH  930 // Tiles
#define REGION_NORTH  200
#define REGION_HEIGHT 760
#define CLOUDS_REACH  1.75f // Squared distance from the center, 1 being where rain begins
#define CORE_REACH    0.5f
#define FOG_LIFTS     10 // Hours
#define FOG_FALLS     21
#define UPDATE_TICKS  30

enum FrontKind {
    FRONT_CLOUDS,
    FRONT_RAIN,
    FRONT_DOWNPOUR,
    FRONT_THUNDERSTORM,
    FRONT_SNOW,
    FRONT_HEAVY_SNOW,
    FRONT_FOG,
    FRONT_KIND_COUNT,
};

// How many in 100, from March, June, September and December
static const u8 sKindOdds[4][FRONT_KIND_COUNT] = {
    { 18, 32, 18, 8, 0, 0, 24 },
    { 24, 22, 12, 30, 0, 0, 12 },
    { 14, 24, 18, 8, 0, 0, 36 },
    { 14, 14, 6, 0, 34, 20, 12 },
};

enum PlaceFlags {
    EARLY = 1, // Before the first Gym: only gentle weather, and none of it in battle
    NO_HAIL = 2, // Before the second: snow doesn't hail in battle
    HIGH = 4, // Rain falls as snow from November to March.
    WARM = 8, // It never snows.
};

typedef struct WeatherPlace {
    u16 map;
    u16 x, z; // The middle, in tiles of the main matrix; test_moving_weather.py checks them
    u8 flags;
} WeatherPlace;

// Left out are the lakes, the islands and paths of legendary Pokémon, and maps whose own weather is always as bad as it gets.
static const WeatherPlace sPlaces[] = {
    { MAP_HEADER_ACUITY_LAKEFRONT, 320, 224, 0 },
    { MAP_HEADER_SNOWPOINT_CITY, 368, 224, 0 },
    { MAP_HEADER_SURVIVAL_AREA, 656, 336, 0 },
    { MAP_HEADER_ROUTE_226, 720, 336, WARM },
    { MAP_HEADER_ROUTE_225, 624, 368, 0 },
    { MAP_HEADER_ROUTE_216, 336, 400, 0 },
    { MAP_HEADER_BATTLE_FRONTIER, 640, 432, 0 },
    { MAP_HEADER_FIGHT_AREA, 640, 432, 0 },
    { MAP_HEADER_ROUTE_230, 720, 432, WARM },
    { MAP_HEADER_ROUTE_229, 800, 432, WARM },
    { MAP_HEADER_RESORT_AREA, 816, 464, WARM },
    { MAP_HEADER_IRON_ISLAND, 112, 496, 0 },
    { MAP_HEADER_ROUTE_205_NORTH, 272, 528, NO_HAIL },
    { MAP_HEADER_ROUTE_211_WEST, 368, 528, NO_HAIL | HIGH },
    { MAP_HEADER_ROUTE_211_EAST, 432, 528, HIGH },
    { MAP_HEADER_CELESTIC_TOWN, 464, 528, HIGH },
    { MAP_HEADER_ROUTE_224, 896, 528, 0 },
    { MAP_HEADER_ETERNA_CITY, 315, 539, NO_HAIL },
    { MAP_HEADER_ETERNA_FOREST_OUTSIDE, 224, 544, NO_HAIL },
    { MAP_HEADER_POKEMON_LEAGUE, 848, 576, 0 },
    { MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE, 176, 592, NO_HAIL },
    { MAP_HEADER_ROUTE_210_SOUTH, 560, 592, 0 },
    { MAP_HEADER_ROUTE_215, 624, 592, 0 },
    { MAP_HEADER_VEILSTONE_CITY, 704, 608, 0 },
    { MAP_HEADER_ROUTE_205_SOUTH, 208, 624, NO_HAIL },
    { MAP_HEADER_FLOAROMA_TOWN, 176, 640, NO_HAIL },
    { MAP_HEADER_ROUTE_206, 304, 640, NO_HAIL },
    { MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 240, 656, NO_HAIL },
    { MAP_HEADER_SOLACEON_TOWN, 576, 656, 0 },
    { MAP_HEADER_ROUTE_223, 848, 672, 0 },
    { MAP_HEADER_ROUTE_204_NORTH, 176, 688, NO_HAIL },
    { MAP_HEADER_ROUTE_214, 720, 688, 0 },
    { MAP_HEADER_AMITY_SQUARE, 480, 704, 0 },
    { MAP_HEADER_HEARTHOME_CITY, 480, 704, 0 },
    { MAP_HEADER_ROUTE_209, 549, 709, 0 },
    { MAP_HEADER_ROUTE_204_SOUTH, 176, 720, EARLY },
    { MAP_HEADER_ROUTE_207, 320, 720, EARLY },
    { MAP_HEADER_ROUTE_208, 416, 720, HIGH },
    { MAP_HEADER_CANALAVE_CITY, 48, 736, 0 },
    { MAP_HEADER_ROUTE_218, 96, 752, 0 },
    { MAP_HEADER_ROUTE_203, 224, 752, EARLY },
    { MAP_HEADER_OREBURGH_CITY, 293, 763, EARLY },
    { MAP_HEADER_JUBILIFE_CITY, 160, 768, EARLY },
    { MAP_HEADER_VALOR_LAKEFRONT, 704, 768, 0 },
    { MAP_HEADER_SUNYSHORE_CITY, 864, 768, 0 },
    { MAP_HEADER_ROUTE_212_NORTH, 464, 784, 0 },
    { MAP_HEADER_TROPHY_GARDEN, 464, 784, 0 },
    { MAP_HEADER_ROUTE_222, 784, 784, 0 },
    { MAP_HEADER_ROUTE_202, 176, 816, EARLY },
    { MAP_HEADER_VERITY_LAKEFRONT, 64, 832, EARLY },
    { MAP_HEADER_GREAT_MARSH_1, 608, 832, 0 },
    { MAP_HEADER_GREAT_MARSH_2, 608, 832, 0 },
    { MAP_HEADER_GREAT_MARSH_3, 608, 832, 0 },
    { MAP_HEADER_GREAT_MARSH_4, 608, 832, 0 },
    { MAP_HEADER_GREAT_MARSH_5, 608, 832, 0 },
    { MAP_HEADER_GREAT_MARSH_6, 608, 832, 0 },
    { MAP_HEADER_PASTORIA_CITY, 608, 832, 0 },
    { MAP_HEADER_ROUTE_213, 688, 832, 0 },
    { MAP_HEADER_ROUTE_201, 128, 848, EARLY },
    { MAP_HEADER_SANDGEM_TOWN, 176, 848, EARLY },
    { MAP_HEADER_ROUTE_212_SOUTH, 512, 848, 0 },
    { MAP_HEADER_TWINLEAF_TOWN, 112, 880, EARLY },
    { MAP_HEADER_ROUTE_219, 176, 880, EARLY },
    { MAP_HEADER_ROUTE_220, 192, 912, 0 },
    { MAP_HEADER_ROUTE_221, 272, 912, 0 },
};

typedef struct Front {
    enum FrontKind kind;
    float x, z;
    float reachX, reachZ;
} Front;

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

static float Between(u32 roll, float low, float high)
{
    return low + (high - low) * (roll % 1024) / 1023;
}

static const WeatherPlace *FindPlace(int map)
{
    for (int i = 0; i < NELEMS(sPlaces); i++) {
        if (sPlaces[i].map == map) {
            return &sPlaces[i];
        }
    }
    return NULL;
}

BOOL MovingWeather_Covers(int map)
{
    return FindPlace(map) != NULL;
}

// Days since March 1st; the exact day of a leap year doesn't matter.
static int DayOfSeasons(s64 time)
{
    int day = (int)(time / DAY_SECONDS % 1461);
    day = day < 366 ? day : (day - 366) % 365;
    return (day + 306) % 365;
}

static BOOL GetFront(s64 slot, s64 time, Front *front)
{
    u32 roll = Mix('F', (u32)slot);
    if (roll % 100 >= FRONT_PERCENT) {
        return FALSE;
    }
    s64 start = slot * FRONT_SECONDS + Mix(roll, 'T') % FRONT_SECONDS;
    if (time < start) {
        return FALSE;
    }
    const u8 *odds = sKindOdds[DayOfSeasons(start) * 4 / 365];
    int pick = Mix(roll, 'K') % 100, kind = 0;
    while (pick >= odds[kind]) {
        pick -= odds[kind++];
    }
    float hours = (float)(time - start) / HOUR_SECONDS;
    front->kind = kind;
    front->reachX = Between(Mix(roll, 'A'), 100, 200);
    front->reachZ = Between(Mix(roll, 'B'), 100, 200);
    // The wind blows from the west, more or less.
    float speed = kind == FRONT_FOG ? Between(Mix(roll, 'V'), 45, 70) : Between(Mix(roll, 'V'), 60, 110);
    front->x = -1.4f * front->reachX + speed * hours;
    front->z = REGION_NORTH + Between(Mix(roll, 'Z'), 0, REGION_HEIGHT) + Between(Mix(roll, 'W'), -14, 14) * hours;
    return front->x < REGION_WIDTH + 1.4f * front->reachX;
}

static int Severity(int weather)
{
    static const u8 sOrder[] = {
        [OVERWORLD_WEATHER_CLEAR] = 0,
        [OVERWORLD_WEATHER_CLOUDY] = 1,
        [OVERWORLD_WEATHER_FOG] = 2,
        [OVERWORLD_WEATHER_SNOWING] = 3,
        [OVERWORLD_WEATHER_HEAVY_SNOW] = 4,
        [OVERWORLD_WEATHER_RAINING] = 5,
        [OVERWORLD_WEATHER_HEAVY_RAIN] = 6,
        [OVERWORLD_WEATHER_THUNDERSTORM] = 7,
    };
    return sOrder[weather];
}

static int WeatherIn(const Front *front, float distance, s64 time)
{
    BOOL core = distance < CORE_REACH;
    int hour = (int)(time % DAY_SECONDS) / HOUR_SECONDS;
    if (distance >= CLOUDS_REACH) {
        return OVERWORLD_WEATHER_CLEAR;
    }
    if (distance >= 1) {
        return front->kind == FRONT_FOG ? OVERWORLD_WEATHER_CLEAR : OVERWORLD_WEATHER_CLOUDY;
    }
    switch (front->kind) {
    case FRONT_RAIN:
        return OVERWORLD_WEATHER_RAINING;
    case FRONT_DOWNPOUR:
        return core ? OVERWORLD_WEATHER_HEAVY_RAIN : OVERWORLD_WEATHER_RAINING;
    case FRONT_THUNDERSTORM:
        return core ? OVERWORLD_WEATHER_THUNDERSTORM : OVERWORLD_WEATHER_HEAVY_RAIN;
    case FRONT_SNOW:
        return OVERWORLD_WEATHER_SNOWING;
    case FRONT_HEAVY_SNOW:
        return core ? OVERWORLD_WEATHER_HEAVY_SNOW : OVERWORLD_WEATHER_SNOWING;
    case FRONT_FOG:
        return hour >= FOG_LIFTS && hour < FOG_FALLS ? OVERWORLD_WEATHER_CLEAR : OVERWORLD_WEATHER_FOG;
    default:
        return OVERWORLD_WEATHER_CLOUDY;
    }
}

static int WeatherAt(const WeatherPlace *place, s64 time)
{
    int worst = OVERWORLD_WEATHER_CLEAR;
    for (int i = 0; i < FRONTS_BACK; i++) {
        Front front;
        if (!GetFront(time / FRONT_SECONDS - i, time, &front)) {
            continue;
        }
        float x = (place->x - front.x) / front.reachX, z = (place->z - front.z) / front.reachZ;
        int weather = WeatherIn(&front, x * x + z * z, time);
        if (Severity(weather) > Severity(worst)) {
            worst = weather;
        }
    }
    return worst;
}

static int ToSnow(int weather)
{
    return weather == OVERWORLD_WEATHER_RAINING ? OVERWORLD_WEATHER_SNOWING
        : MovingWeather_IsWet(weather)          ? OVERWORLD_WEATHER_HEAVY_SNOW
                                                : weather;
}

static BOOL IsSnow(int weather)
{
    return weather >= OVERWORLD_WEATHER_SNOWING && weather <= OVERWORLD_WEATHER_BLIZZARD;
}

BOOL MovingWeather_IsWet(int weather)
{
    return weather >= OVERWORLD_WEATHER_RAINING && weather <= OVERWORLD_WEATHER_THUNDERSTORM;
}

BOOL MovingWeather_IsRough(int weather)
{
    return MovingWeather_IsWet(weather) || weather == OVERWORLD_WEATHER_HEAVY_SNOW || weather == OVERWORLD_WEATHER_BLIZZARD;
}

int MovingWeather_OnMap(int map, int base, s64 time)
{
    const WeatherPlace *place = FindPlace(map);
    if (place == NULL) {
        return base;
    }
    int weather = WeatherAt(place, time);
    if (IsSnow(base)) {
        weather = ToSnow(weather);
        return IsSnow(weather) && weather > base ? weather : base;
    }
    if (MovingWeather_IsWet(base)) {
        return MovingWeather_IsWet(weather) && weather > base ? weather : base;
    }
    int season = DayOfSeasons(time);
    if (place->flags & HIGH && season >= 245) { // From November on
        weather = ToSnow(weather);
    }
    if (place->flags & WARM && IsSnow(weather)) {
        weather = OVERWORLD_WEATHER_RAINING;
    }
    if (place->flags & EARLY) {
        weather = MovingWeather_IsWet(weather) ? OVERWORLD_WEATHER_RAINING : IsSnow(weather) ? OVERWORLD_WEATHER_SNOWING
                                                                                             : weather;
    }
    return weather == OVERWORLD_WEATHER_CLEAR ? base : weather;
}

int MovingWeather_InBattle(int map, int base, int weather)
{
    const WeatherPlace *place = FindPlace(map);
    if (place == NULL || weather == base) {
        return weather;
    }
    if (weather == OVERWORLD_WEATHER_FOG || place->flags & EARLY || (place->flags & NO_HAIL && IsSnow(weather))) {
        return OVERWORLD_WEATHER_CLOUDY; // It dims the arena and does nothing else.
    }
    return weather;
}

static BOOL IsMovingFog(int map, int weather)
{
    return weather == OVERWORLD_WEATHER_FOG && MovingWeather_Covers(map) && MapHeader_GetWeatherType(map) != OVERWORLD_WEATHER_FOG;
}

BOOL MovingWeather_IsLightFog(int map, int weather)
{
    return IsMovingFog(map, weather) && SIM_Config_prj_GetConfig()->weatherEffects;
}

int MovingWeather_Overlay(int map, int weather)
{
    if (IsMovingFog(map, weather)) {
        return SIM_Config_prj_GetConfig()->weatherEffects ? OVERWORLD_WEATHER_CLEAR : OVERWORLD_WEATHER_CLOUDY;
    }
    return weather;
}

s64 MovingWeather_Now(FieldSystem *field)
{
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    return (s64)RTC_ConvertDateToDay(&now->date) * DAY_SECONDS + now->time.hour * HOUR_SECONDS + now->time.minute * 60 + now->time.second;
}

void MovingWeather_Arrive(FieldSystem *field)
{
    int map = field->location->mapHeaderID;
    // Without the setting this also clears what a save brought along, but leaves the calendar's weather
    // until the next map, as the original does.
    if (MovingWeather_Covers(map) && (PortOptions_MovingWeather() || MapHeader_GetWeatherType(map) < OVERWORLD_WEATHER_YEARLY_START)) {
        FieldOverworldState_SetWeather(SaveData_GetFieldOverworldState(field->saveData), FieldMapChange_GetWeather(field, map));
    }
}

void MovingWeather_Update(FieldSystem *field)
{
    static BOOL sWasOn;
    static int sTicks;
    BOOL on = PortOptions_MovingWeather();
    if ((!on && !sWasOn) || --sTicks > 0 || field->processManager->pause || FieldSystem_IsRunningTask(field) || field->unk_04->unk_0C == NULL) {
        return;
    }
    sTicks = FrameRate_Scale(UPDATE_TICKS);
    sWasOn = on;
    int map = field->location->mapHeaderID;
    if (!MovingWeather_Covers(map)) {
        return;
    }
    FieldOverworldState *state = SaveData_GetFieldOverworldState(field->saveData);
    int weather = FieldMapChange_GetWeather(field, map);
    if (weather != FieldOverworldState_GetWeather(state)) {
        FieldOverworldState_SetWeather(state, weather);
        ov5_021D5F7C(field->unk_04->unk_0C, MovingWeather_Overlay(map, weather));
    }
}
