#ifndef POKEPLATINUM_PORT_WILD_VISITORS_H
#define POKEPLATINUM_PORT_WILD_VISITORS_H

#include <nitro/types.h>

#include "field/field_system_decl.h"
#include "overlay006/wild_encounters.h"

// Visible wild Pokémon that aren't in a route's table (the Living world setting): the season and the
// weather bring them. The world seed, the route and the date decide which, so everybody who comes
// back on the same day finds the same ones. Only their number and individuals are rolled.
#define WILD_VISITOR_MAX 3

typedef struct WildVisitors {
    int count;
    u16 species[WILD_VISITOR_MAX];
    u8 odds[WILD_VISITOR_MAX]; // against 100 for the whole table
    u8 level; // what the evolutions fit
} WildVisitors;

typedef struct WildVisitorQuery {
    u32 seed;
    int map; // the zone
    int day; // RTC_ConvertDateToDay
    int month; // 1 to 12
    int hour;
    int weather; // OVERWORLD_WEATHER_*
    BOOL water;
    u8 level;
    const u16 *residents; // the table's own species: their lines don't visit
    int residentCount;
    u16 (*fit)(u32 seed, u16 species, u8 level); // the form it has at that level
} WildVisitorQuery;

enum WildSeason {
    WILD_SEASON_SPRING, // from March
    WILD_SEASON_SUMMER,
    WILD_SEASON_AUTUMN,
    WILD_SEASON_WINTER,
    WILD_SEASON_COUNT,
};

enum WildSeason WildVisitors_Season(int month);
void WildVisitors_List(const WildVisitorQuery *query, WildVisitors *visitors);
// Those on a zone's grass or water right now; none when the setting is off.
void WildVisitors_Now(FieldSystem *field, u16 zone, const WildEncounters *table, BOOL water, WildVisitors *visitors);
// A level from the table that leaves the species as it is.
u8 WildVisitors_Level(FieldSystem *field, const WildEncounters *table, BOOL water, u16 species, u8 level);

#endif
