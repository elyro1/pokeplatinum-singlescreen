#include "port/gameplay/wild_quirks.h"

#include <math.h>

#include "constants/overworld_weather.h"
#include "generated/map_headers.h"
#include "generated/species.h"

BOOL WildQuirks_Raining(int weather)
{
    return weather == OVERWORLD_WEATHER_RAINING || weather == OVERWORLD_WEATHER_HEAVY_RAIN || weather == OVERWORLD_WEATHER_THUNDERSTORM;
}

// Snowfields have ordinary tall grass tiles even in clear weather.
BOOL WildQuirks_Snow(int map, int weather)
{
    return map == MAP_HEADER_ROUTE_216 || map == MAP_HEADER_ROUTE_217 || map == MAP_HEADER_ACUITY_LAKEFRONT
        || map == MAP_HEADER_MT_CORONET_OUTSIDE_NORTH || map == MAP_HEADER_MT_CORONET_OUTSIDE_SOUTH
        || weather == OVERWORLD_WEATHER_SNOWING || weather == OVERWORLD_WEATHER_HEAVY_SNOW || weather == OVERWORLD_WEATHER_BLIZZARD;
}

BOOL WildQuirks_Moonlit(int map, int weather, enum TimeOfDay time)
{
    if ((time != TIMEOFDAY_NIGHT && time != TIMEOFDAY_LATE_NIGHT)
        || (weather != OVERWORLD_WEATHER_CLEAR && weather != OVERWORLD_WEATHER_CLEAR_8 && weather != OVERWORLD_WEATHER_CLEAR_13)) {
        return FALSE;
    }
    // The local Clefairy encounters are inside the mountain.
    return (map >= MAP_HEADER_MT_CORONET_1F_SOUTH && map <= MAP_HEADER_MT_CORONET_B1F)
        || map == MAP_HEADER_ROUTE_207 || map == MAP_HEADER_ROUTE_208 || map == MAP_HEADER_ROUTE_211_WEST
        || map == MAP_HEADER_ROUTE_211_EAST || map == MAP_HEADER_ROUTE_216;
}

enum WildActivityKind WildQuirks_Habit(int species, BOOL water, enum TimeOfDay time, BOOL snow)
{
    BOOL evening = time == TIMEOFDAY_TWILIGHT || time == TIMEOFDAY_NIGHT || time == TIMEOFDAY_LATE_NIGHT;
    if (species == SPECIES_WOOPER) {
        return WILD_ACTIVITY_SWAY;
    }
    if (water) {
        return species == SPECIES_MAGIKARP ? WILD_ACTIVITY_FLOP : WILD_ACTIVITY_NONE;
    }
    switch (species) {
    case SPECIES_DELIBIRD:
        return snow ? WILD_ACTIVITY_PARCEL : WILD_ACTIVITY_NONE;
    case SPECIES_SWINUB:
        return snow ? WILD_ACTIVITY_SNUFFLE : WILD_ACTIVITY_NONE;
    case SPECIES_ZUBAT:
        return WILD_ACTIVITY_SONAR;
    case SPECIES_DRIFLOON:
        return WILD_ACTIVITY_DRIFT;
    case SPECIES_BRONZOR:
        return WILD_ACTIVITY_MIRROR;
    case SPECIES_CROAGUNK:
        return WILD_ACTIVITY_CROAK;
    case SPECIES_BUNEARY:
        return WILD_ACTIVITY_THUMP;
    case SPECIES_BIDOOF:
        return WILD_ACTIVITY_GNAW;
    case SPECIES_KRICKETUNE:
        return evening ? WILD_ACTIVITY_CONDUCT : WILD_ACTIVITY_NONE;
    case SPECIES_CHINGLING:
        return WILD_ACTIVITY_CHIME;
    case SPECIES_VOLBEAT:
        return evening ? WILD_ACTIVITY_FIREFLY : WILD_ACTIVITY_NONE;
    case SPECIES_COMBEE:
        return WILD_ACTIVITY_FIGURE_EIGHT;
    case SPECIES_SPINDA:
        return WILD_ACTIVITY_STUMBLE;
    case SPECIES_MEDITITE:
        return WILD_ACTIVITY_MEDITATE;
    case SPECIES_ZIGZAGOON:
        return WILD_ACTIVITY_ZIGZAG;
    case SPECIES_HOUNDOUR:
        return evening ? WILD_ACTIVITY_HOWL : WILD_ACTIVITY_NONE;
    case SPECIES_SHUCKLE:
        return WILD_ACTIVITY_WITHDRAW;
    case SPECIES_PIKACHU:
        return WILD_ACTIVITY_STATIC;
    case SPECIES_MIME_JR:
        return WILD_ACTIVITY_MIME;
    case SPECIES_GIBLE:
        return WILD_ACTIVITY_CHOMP;
    default:
        return WILD_ACTIVITY_NONE;
    }
}

// Poses are relative to the normal billboard. Keep the collision tile and
// the position used by battle contact, shadows and the other actors intact.
WildPose WildQuirks_Pose(int species, int age, const WildActivity *activity, int multiplier)
{
    WildPose pose = { 0 };
    if (species == SPECIES_GASTLY) {
        float phase = (age % 360) * (6.2831853f / 360);
        pose.alpha = 19 + (int)roundf(12 * cosf(phase));
        pose.y = 1.5f * (1 - cosf(phase * 2));
    }
    if (!activity->step || (activity->kind < WILD_ACTIVITY_TREE_RUN && activity->kind != WILD_ACTIVITY_HEADACHE)) {
        return pose;
    }
    int step = activity->step;
    float t = WildActivity_Progress(activity, multiplier);
    float arc = sinf(3.14159265f * t);
    float turn = 6.2831853f * t;
    pose.progress = t;
    switch (activity->kind) {
    case WILD_ACTIVITY_HEADACHE:
        if (step == 3) {
            pose.still = TRUE;
            pose.accent = WILD_ACCENT_HANDS;
            pose.height = -0.16f * arc;
            pose.angle = (int)(1450 * arc * sinf(3 * turn));
        }
        break;
    case WILD_ACTIVITY_PARCEL:
        if (step == 2) {
            pose.accent = WILD_ACCENT_PARCEL;
        }
        break;
    case WILD_ACTIVITY_SNUFFLE:
        if (step == 1 || step == 3) {
            pose.x = 1.5f * sinf(3 * turn);
            pose.angle = (int)(900 * sinf(3 * turn));
        } else if (step == 4) {
            pose.accent = WILD_ACCENT_SNOW;
        }
        break;
    case WILD_ACTIVITY_STATIC:
    case WILD_ACTIVITY_MAGNET:
        if (step == 2) {
            pose.accent = WILD_ACCENT_SPARK;
            pose.x = sinf(6 * turn);
        }
        break;
    case WILD_ACTIVITY_MOON_DANCE:
        if (step == 6) {
            pose.accent = WILD_ACCENT_STAR;
        }
        break;
    case WILD_ACTIVITY_SONAR:
        if (step == 1) {
            pose.x = 4 * sinf(turn);
            pose.y = 6 * arc;
            pose.angle = (int)(2400 * sinf(turn));
        }
        break;
    case WILD_ACTIVITY_DRIFT:
        pose.y = 14 * arc;
        pose.x = 5 * sinf(turn);
        pose.angle = (int)(-1800 * sinf(turn));
        break;
    case WILD_ACTIVITY_MIRROR:
        if (step == 1) {
            pose.width = 0.9f * (fabsf(cosf(turn)) - 1);
            pose.y = 4 * arc;
        }
        break;
    case WILD_ACTIVITY_CROAK:
        pose.width = 0.22f * arc * (step == 1 ? 1 : fabsf(cosf(2 * turn)));
        break;
    case WILD_ACTIVITY_THUMP:
        if (step == 1) {
            pose.still = TRUE;
            pose.height = 0.12f * arc;
            pose.angle = (int)(1400 * arc);
        }
        break;
    case WILD_ACTIVITY_GNAW:
        if (step == 2) {
            pose.height = -0.14f * fabsf(sinf(4 * turn));
            pose.angle = (int)(850 * sinf(4 * turn));
        }
        break;
    case WILD_ACTIVITY_CONDUCT:
        if (step == 2) {
            pose.angle = (int)(2600 * sinf(3 * turn));
        }
        break;
    case WILD_ACTIVITY_CHIME:
        pose.angle = (int)(3800 * sinf(turn) * (step == 1 ? 1 : 1 - t));
        pose.x = -pose.angle / 800.0f;
        break;
    case WILD_ACTIVITY_FIREFLY:
        if (step == 1) {
            pose.accent = WILD_ACCENT_GLOW;
            pose.y = 4 * arc;
        }
        break;
    case WILD_ACTIVITY_FIGURE_EIGHT:
        pose.x = 7 * sinf(turn);
        pose.y = 4 * sinf(2 * turn);
        pose.angle = (int)(-2200 * sinf(turn));
        break;
    case WILD_ACTIVITY_FLOP:
        if (step == 1 || step == 3) {
            pose.angle = (int)((step == 1 ? 15500 : -15500) * arc);
        }
        break;
    case WILD_ACTIVITY_SWAY:
        if (step == 1) {
            pose.angle = (int)(3200 * sinf(2 * turn));
            pose.x = 2 * sinf(2 * turn);
        }
        break;
    case WILD_ACTIVITY_STUMBLE:
        if (step == 1 || step == 3) {
            pose.angle = (int)((step == 1 ? 5000 : -5000) * arc);
        }
        break;
    case WILD_ACTIVITY_MEDITATE:
        if (step == 2) {
            pose.still = TRUE;
            pose.y = 9 * arc;
        }
        break;
    case WILD_ACTIVITY_HOWL:
        if (step == 2) {
            pose.height = 0.16f * arc;
        }
        break;
    case WILD_ACTIVITY_WITHDRAW:
        if (step == 1) {
            pose.still = TRUE;
            pose.height = -0.46f * fminf(1, arc * 3);
            pose.width = pose.height * 0.4f;
        }
        break;
    case WILD_ACTIVITY_MIME:
        if (step == 1 || step == 3) {
            pose.x = (step == 1 ? 3 : -3) * fabsf(sinf(turn));
            pose.width = -fabsf(pose.x) * 0.04f;
        }
        break;
    case WILD_ACTIVITY_CHOMP:
        if (step == 3) {
            pose.height = -0.24f * fabsf(sinf(turn));
            pose.width = -pose.height;
        }
        break;
    }
    return pose;
}
