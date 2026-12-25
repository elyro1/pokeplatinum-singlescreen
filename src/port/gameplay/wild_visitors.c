#include "port/gameplay/wild_visitors.h"

#include <stdlib.h>
#include <string.h>

#include "constants/overworld_weather.h"
#include "generated/map_headers.h"
#include "generated/species.h"

#include "field/field_system.h"

#include "port/gameplay/nuzlocke.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_randomizer.h"
#include "port/gameplay/world_seed.h"

#include "field_overworld_weather.h"
#include "inlines.h"
#include "math_util.h"
#include "rtc.h"
#include "system_data.h"

#define WEATHER_ODDS 14
#define SEASON_ODDS  8 // Each of two
#define WATER_ODDS   14
#define POOL_LIMIT   8

enum Hours {
    ANY_HOUR,
    BY_DAY,
    BY_NIGHT, // from dusk
};

enum Habitat {
    NOWHERE,
    MEADOW,
    FOREST,
    MOUNTAIN,
    COAST,
    SNOWFIELD,
    DESERT,
    HABITAT_COUNT,
};

typedef struct Visitor {
    u16 species; // Evolves with the route's level.
    u8 minLevel;
    u8 hours;
} Visitor;

typedef Visitor Pool[POOL_LIMIT];

static const u8 sHabitats[MAP_HEADER_COUNT] = {
    [MAP_HEADER_LAKE_VERITY] = MEADOW,
    [MAP_HEADER_LAKE_VERITY_LOW_WATER] = MEADOW,
    [MAP_HEADER_LAKE_VALOR] = MEADOW,
    [MAP_HEADER_VALOR_LAKEFRONT] = MEADOW,
    [MAP_HEADER_ROUTE_201] = MEADOW,
    [MAP_HEADER_ROUTE_202] = MEADOW,
    [MAP_HEADER_ROUTE_203] = MEADOW,
    [MAP_HEADER_ROUTE_204_SOUTH] = MEADOW,
    [MAP_HEADER_ROUTE_205_SOUTH] = MEADOW,
    [MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE] = MEADOW,
    [MAP_HEADER_ROUTE_209] = MEADOW,
    [MAP_HEADER_ROUTE_210_SOUTH] = MEADOW,
    [MAP_HEADER_ROUTE_212_NORTH] = MEADOW,
    [MAP_HEADER_ROUTE_204_NORTH] = FOREST,
    [MAP_HEADER_ROUTE_205_NORTH] = FOREST,
    [MAP_HEADER_ETERNA_FOREST] = FOREST,
    [MAP_HEADER_ROUTE_212_SOUTH] = FOREST,
    [MAP_HEADER_ROUTE_215] = FOREST,
    [MAP_HEADER_ROUTE_229] = FOREST,
    [MAP_HEADER_ROUTE_206] = MOUNTAIN,
    [MAP_HEADER_ROUTE_207] = MOUNTAIN,
    [MAP_HEADER_ROUTE_208] = MOUNTAIN,
    [MAP_HEADER_ROUTE_210_NORTH] = MOUNTAIN,
    [MAP_HEADER_ROUTE_211_WEST] = MOUNTAIN,
    [MAP_HEADER_ROUTE_211_EAST] = MOUNTAIN,
    [MAP_HEADER_ROUTE_214] = MOUNTAIN,
    [MAP_HEADER_ROUTE_225] = MOUNTAIN,
    [MAP_HEADER_ROUTE_227] = MOUNTAIN,
    [MAP_HEADER_STARK_MOUNTAIN_OUTSIDE] = MOUNTAIN,
    [MAP_HEADER_FUEGO_IRONWORKS_OUTSIDE] = COAST,
    [MAP_HEADER_IRON_ISLAND] = COAST,
    [MAP_HEADER_CANALAVE_CITY] = COAST,
    [MAP_HEADER_SUNYSHORE_CITY] = COAST,
    [MAP_HEADER_ROUTE_213] = COAST,
    [MAP_HEADER_ROUTE_218] = COAST,
    [MAP_HEADER_ROUTE_219] = COAST,
    [MAP_HEADER_ROUTE_220] = COAST,
    [MAP_HEADER_ROUTE_221] = COAST,
    [MAP_HEADER_ROUTE_222] = COAST,
    [MAP_HEADER_ROUTE_223] = COAST,
    [MAP_HEADER_ROUTE_224] = COAST,
    [MAP_HEADER_ROUTE_226] = COAST,
    [MAP_HEADER_ROUTE_230] = COAST,
    [MAP_HEADER_ROUTE_216] = SNOWFIELD,
    [MAP_HEADER_ROUTE_217] = SNOWFIELD,
    [MAP_HEADER_ACUITY_LAKEFRONT] = SNOWFIELD,
    [MAP_HEADER_LAKE_ACUITY] = SNOWFIELD,
    [MAP_HEADER_MT_CORONET_OUTSIDE_NORTH] = SNOWFIELD,
    [MAP_HEADER_MT_CORONET_OUTSIDE_SOUTH] = SNOWFIELD,
    [MAP_HEADER_ROUTE_228] = DESERT,
};

static const Pool sSeasons[HABITAT_COUNT][WILD_SEASON_COUNT] = {
    [MEADOW] = {
        [WILD_SEASON_SPRING] = { { SPECIES_HOPPIP }, { SPECIES_SUNKERN, 0, BY_DAY }, { SPECIES_MAREEP }, { SPECIES_NIDORAN_F }, { SPECIES_NIDORAN_M }, { SPECIES_LEDYBA, 0, BY_DAY }, { SPECIES_JIGGLYPUFF } },
        [WILD_SEASON_SUMMER] = { { SPECIES_VOLBEAT, 0, BY_NIGHT }, { SPECIES_ILLUMISE, 0, BY_NIGHT }, { SPECIES_GROWLITHE }, { SPECIES_DODUO }, { SPECIES_ZIGZAGOON }, { SPECIES_TAUROS, 17 }, { SPECIES_MILTANK, 17 } },
        [WILD_SEASON_AUTUMN] = { { SPECIES_SENTRET }, { SPECIES_MURKROW, 0, BY_NIGHT }, { SPECIES_TEDDIURSA }, { SPECIES_EKANS }, { SPECIES_SKITTY }, { SPECIES_STANTLER, 15 } },
        [WILD_SEASON_WINTER] = { { SPECIES_SWINUB }, { SPECIES_SNOVER }, { SPECIES_SMOOCHUM }, { SPECIES_SNORUNT, 0, BY_NIGHT }, { SPECIES_DELIBIRD, 10 } },
    },
    [FOREST] = {
        [WILD_SEASON_SPRING] = { { SPECIES_CATERPIE, 0, BY_DAY }, { SPECIES_WEEDLE, 0, BY_DAY }, { SPECIES_ODDISH, 0, BY_NIGHT }, { SPECIES_BELLSPROUT }, { SPECIES_SLAKOTH }, { SPECIES_HOPPIP } },
        [WILD_SEASON_SUMMER] = { { SPECIES_VENONAT, 0, BY_NIGHT }, { SPECIES_NINCADA }, { SPECIES_YANMA }, { SPECIES_EXEGGCUTE }, { SPECIES_PINSIR, 14 }, { SPECIES_HERACROSS, 14 } },
        [WILD_SEASON_AUTUMN] = { { SPECIES_SHROOMISH }, { SPECIES_SEEDOT }, { SPECIES_PARAS }, { SPECIES_PINECO }, { SPECIES_TEDDIURSA }, { SPECIES_SPINARAK, 0, BY_NIGHT } },
        [WILD_SEASON_WINTER] = { { SPECIES_SNOVER }, { SPECIES_SWINUB }, { SPECIES_HOOTHOOT, 0, BY_NIGHT }, { SPECIES_SNORUNT, 0, BY_NIGHT }, { SPECIES_STANTLER, 15 }, { SPECIES_DELIBIRD, 10 } },
    },
    [MOUNTAIN] = {
        [WILD_SEASON_SPRING] = { { SPECIES_MANKEY }, { SPECIES_SWABLU }, { SPECIES_MAKUHITA }, { SPECIES_ARON }, { SPECIES_SPEAROW, 0, BY_DAY } },
        [WILD_SEASON_SUMMER] = { { SPECIES_SANDSHREW }, { SPECIES_VULPIX }, { SPECIES_GROWLITHE }, { SPECIES_NUMEL }, { SPECIES_SLUGMA } },
        [WILD_SEASON_AUTUMN] = { { SPECIES_TEDDIURSA }, { SPECIES_PHANPY }, { SPECIES_MURKROW, 0, BY_NIGHT }, { SPECIES_GLIGAR, 15 }, { SPECIES_STANTLER, 15 } },
        [WILD_SEASON_WINTER] = { { SPECIES_SWINUB }, { SPECIES_SNOVER }, { SPECIES_SNORUNT }, { SPECIES_SNEASEL, 15, BY_NIGHT }, { SPECIES_DELIBIRD, 10 } },
    },
    [COAST] = {
        [WILD_SEASON_SPRING] = { { SPECIES_SWABLU }, { SPECIES_TAILLOW, 0, BY_DAY }, { SPECIES_HOPPIP }, { SPECIES_PSYDUCK } },
        [WILD_SEASON_SUMMER] = { { SPECIES_KRABBY }, { SPECIES_EXEGGCUTE }, { SPECIES_CORPHISH }, { SPECIES_VOLBEAT, 0, BY_NIGHT }, { SPECIES_ILLUMISE, 0, BY_NIGHT } },
        [WILD_SEASON_AUTUMN] = { { SPECIES_TAILLOW, 0, BY_DAY }, { SPECIES_SLOWPOKE }, { SPECIES_FARFETCHD }, { SPECIES_MURKROW, 0, BY_NIGHT }, { SPECIES_ZIGZAGOON } },
        [WILD_SEASON_WINTER] = { { SPECIES_SPHEAL }, { SPECIES_SEEL }, { SPECIES_DELIBIRD }, { SPECIES_SNOVER } },
    },
    [SNOWFIELD] = {
        [WILD_SEASON_SPRING] = { { SPECIES_TEDDIURSA }, { SPECIES_SWABLU }, { SPECIES_BUNEARY } },
        [WILD_SEASON_SUMMER] = { { SPECIES_STANTLER }, { SPECIES_TEDDIURSA }, { SPECIES_SWABLU } },
        [WILD_SEASON_AUTUMN] = { { SPECIES_STANTLER }, { SPECIES_TEDDIURSA }, { SPECIES_HOOTHOOT, 0, BY_NIGHT } },
        [WILD_SEASON_WINTER] = { { SPECIES_SNORUNT }, { SPECIES_SMOOCHUM }, { SPECIES_DELIBIRD }, { SPECIES_SPHEAL } },
    },
};

static const Pool sFreshWater[WILD_SEASON_COUNT] = {
    [WILD_SEASON_SPRING] = { { SPECIES_POLIWAG }, { SPECIES_MARILL }, { SPECIES_SURSKIT } },
    [WILD_SEASON_SUMMER] = { { SPECIES_LOTAD }, { SPECIES_SURSKIT }, { SPECIES_GOLDEEN } },
    [WILD_SEASON_AUTUMN] = { { SPECIES_WOOPER }, { SPECIES_SLOWPOKE }, { SPECIES_BARBOACH } },
    [WILD_SEASON_WINTER] = { { SPECIES_SEEL }, { SPECIES_SPHEAL } },
};

static const Pool sSea[WILD_SEASON_COUNT] = {
    [WILD_SEASON_SPRING] = { { SPECIES_LUVDISC }, { SPECIES_HORSEA }, { SPECIES_KRABBY } },
    [WILD_SEASON_SUMMER] = { { SPECIES_CORSOLA }, { SPECIES_STARYU }, { SPECIES_MANTYKE }, { SPECIES_REMORAID } },
    [WILD_SEASON_AUTUMN] = { { SPECIES_WAILMER }, { SPECIES_CHINCHOU, 0, BY_NIGHT }, { SPECIES_CARVANHA } },
    [WILD_SEASON_WINTER] = { { SPECIES_SPHEAL }, { SPECIES_SEEL }, { SPECIES_SHELLDER }, { SPECIES_LAPRAS, 25 } },
};

static const Pool sRain = { { SPECIES_LOTAD }, { SPECIES_WOOPER }, { SPECIES_POLIWAG }, { SPECIES_SURSKIT }, { SPECIES_CASTFORM } };
static const Pool sThunder = { { SPECIES_ELECTRIKE }, { SPECIES_MAREEP }, { SPECIES_PLUSLE }, { SPECIES_MINUN }, { SPECIES_PIKACHU }, { SPECIES_VOLTORB } };
static const Pool sSnow = { { SPECIES_SWINUB }, { SPECIES_SNORUNT }, { SPECIES_SPHEAL }, { SPECIES_SMOOCHUM }, { SPECIES_DELIBIRD }, { SPECIES_CASTFORM } };
static const Pool sFog = { { SPECIES_DUSKULL }, { SPECIES_SHUPPET }, { SPECIES_MISDREAVUS }, { SPECIES_GASTLY }, { SPECIES_NATU }, { SPECIES_DRIFLOON } };
static const Pool sSandstorm = { { SPECIES_TRAPINCH }, { SPECIES_BALTOY }, { SPECIES_LARVITAR }, { SPECIES_SANDSHREW }, { SPECIES_ARON } };
static const Pool sAshfall = { { SPECIES_SLUGMA }, { SPECIES_TORKOAL }, { SPECIES_SPINDA }, { SPECIES_HOUNDOUR }, { SPECIES_MAGMAR } };

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

enum WildSeason WildVisitors_Season(int month)
{
    return (month + 9) % 12 / 3;
}

static const Visitor *WeatherPool(int weather)
{
    switch (weather) {
    case OVERWORLD_WEATHER_RAINING:
    case OVERWORLD_WEATHER_HEAVY_RAIN:
        return sRain;
    case OVERWORLD_WEATHER_THUNDERSTORM:
        return sThunder;
    case OVERWORLD_WEATHER_SNOWING:
    case OVERWORLD_WEATHER_HEAVY_SNOW:
    case OVERWORLD_WEATHER_BLIZZARD:
    case OVERWORLD_WEATHER_HAILING:
        return sSnow;
    case OVERWORLD_WEATHER_FOG:
    case OVERWORLD_WEATHER_DEEP_FOG:
        return sFog;
    case OVERWORLD_WEATHER_SANDSTORM:
        return sSandstorm;
    case OVERWORLD_WEATHER_SLOW_ASHFALL:
        return sAshfall;
    }
    return NULL;
}

static BOOL IsHere(const Visitor *visitor, const WildVisitorQuery *query)
{
    BOOL night = query->hour >= 18 || query->hour < 4;
    return query->level >= visitor->minLevel
        && (visitor->hours == ANY_HOUR || (visitor->hours == BY_NIGHT) == night);
}

static BOOL IsKnown(u16 species, const WildVisitorQuery *query, const WildVisitors *visitors)
{
    u16 line = WildBehavior_Get(species).line;
    for (int i = 0; i < query->residentCount; i++) {
        if (query->residents[i] != SPECIES_NONE && WildBehavior_Get(query->residents[i]).line == line) {
            return TRUE;
        }
    }
    for (int i = 0; i < visitors->count; i++) {
        if (WildBehavior_Get(visitors->species[i]).line == line) {
            return TRUE;
        }
    }
    return FALSE;
}

// The first count of the pool in today's order that fit the hour and aren't there already.
static void Invite(const WildVisitorQuery *query, u32 key, const Visitor *pool, int count, int odds, WildVisitors *visitors)
{
    u8 order[POOL_LIMIT];
    int size = 0;
    while (pool != NULL && size < POOL_LIMIT && pool[size].species != SPECIES_NONE) {
        order[size] = size;
        size++;
    }
    for (int i = 0; i < size && count > 0 && visitors->count < WILD_VISITOR_MAX; i++) {
        int j = i + Mix(key, i) % (size - i);
        u8 index = order[j];
        order[j] = order[i];
        order[i] = index;
        if (!IsHere(&pool[index], query)) {
            continue;
        }
        u16 species = query->fit(query->seed, pool[index].species, query->level);
        if (species == SPECIES_NONE || IsKnown(species, query, visitors)) {
            continue;
        }
        visitors->species[visitors->count] = species;
        visitors->odds[visitors->count++] = odds;
        count--;
    }
}

void WildVisitors_List(const WildVisitorQuery *query, WildVisitors *visitors)
{
    memset(visitors, 0, sizeof(*visitors));
    visitors->level = query->level;
    int habitat = query->map >= 0 && query->map < MAP_HEADER_COUNT ? sHabitats[query->map] : NOWHERE;
    if (habitat == NOWHERE || query->level == 0) {
        return;
    }
    enum WildSeason season = WildVisitors_Season(query->month);
    u32 key = Mix(Mix(Mix(query->seed, 'V'), query->map), query->day);
    if (query->water) {
        Invite(query, Mix(key, 'W'), habitat == COAST ? sSea[season] : sFreshWater[season], 1, WATER_ODDS, visitors);
        return;
    }
    Invite(query, Mix(key, 'R'), WeatherPool(query->weather), 1, WEATHER_ODDS, visitors);
    Invite(query, Mix(key, 'S'), sSeasons[habitat][season], 2, SEASON_ODDS, visitors);
}

static u16 Fit(u32 seed, u16 species, u8 level)
{
    return WildRandomizer_MapSpecies(WildRandomizer_FitToLevel(seed, species, level), level);
}

// PLATINUM_DEBUG_VISITORS=1: nobody but visitors, where there are any.
static BOOL DebugOnly(void)
{
    static int only = -1;
    if (only < 0) {
        const char *value = getenv("PLATINUM_DEBUG_VISITORS");
        only = value != NULL && atoi(value) != 0;
    }
    return only;
}

void WildVisitors_Now(FieldSystem *field, u16 zone, const WildEncounters *table, BOOL water, WildVisitors *visitors)
{
    memset(visitors, 0, sizeof(*visitors));
    if (!PortOptions_LivingWorld() || !PortOptions_OverworldEncountersEnabled() || table == NULL
        || (Nuzlocke_IsActive() && Nuzlocke_MapCounts(zone))) {
        return;
    }
    u16 residents[MAX_GRASS_ENCOUNTERS];
    u8 odds[MAX_GRASS_ENCOUNTERS];
    int count = WildEncounters_ListVisible(field, zone, table, water, residents, odds);
    if (count == 0) {
        return;
    }
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    const WaterEncounter *swimmer = &table->surfEncounters.encounters[0];
    const WildVisitorQuery query = {
        .seed = WorldSeed_Current(field->saveData),
        .map = zone,
        .day = RTC_ConvertDateToDay(&now->date),
        .month = now->date.month,
        .hour = now->time.hour,
        .weather = FieldSystem_GetWeather(field, zone),
        .water = water,
        .level = water ? (swimmer->minLevel + swimmer->maxLevel) / 2 : table->grassEncounters.encounters[0].level,
        .residents = residents,
        .residentCount = count,
        .fit = Fit,
    };
    WildVisitors_List(&query, visitors);
    for (int i = 0; i < visitors->count && DebugOnly(); i++) {
        visitors->odds[i] = 255;
    }
}

u8 WildVisitors_Level(FieldSystem *field, const WildEncounters *table, BOOL water, u16 species, u8 level)
{
    int rolled;
    if (water) {
        const WaterEncounter *swimmer = &table->surfEncounters.encounters[0];
        rolled = swimmer->minLevel + LCRNG_RandMod(swimmer->maxLevel - swimmer->minLevel + 1);
    } else {
        rolled = table->grassEncounters.encounters[LCRNG_RandMod(4)].level;
    }
    // Not below the level it evolves at.
    return WildRandomizer_FitToLevel(WorldSeed_Current(field->saveData), species, rolled) == species ? rolled : level;
}
