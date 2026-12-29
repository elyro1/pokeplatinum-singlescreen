#include "port/gameplay/wild_weather.h"

#include "constants/overworld_weather.h"
#include "generated/abilities.h"
#include "generated/pokemon_types.h"

enum WildActivityKind WildWeather_Reaction(int weather, int type1, int type2, int ability, BOOL timid, BOOL swimming)
{
    switch (weather) {
    case OVERWORLD_WEATHER_RAINING:
    case OVERWORLD_WEATHER_HEAVY_RAIN:
    case OVERWORLD_WEATHER_THUNDERSTORM:
        if (weather == OVERWORLD_WEATHER_THUNDERSTORM) {
            if (type1 == TYPE_ELECTRIC || type2 == TYPE_ELECTRIC || ability == ABILITY_LIGHTNING_ROD
                || ability == ABILITY_VOLT_ABSORB || ability == ABILITY_MOTOR_DRIVE) {
                return WILD_ACTIVITY_CHARGE;
            }
        }
        if (type1 == TYPE_WATER || type2 == TYPE_WATER || ability == ABILITY_SWIFT_SWIM) {
            return swimming ? WILD_ACTIVITY_RAIN_SWIM : WILD_ACTIVITY_RAIN_PLAY;
        }
        if (type1 == TYPE_GRASS || type2 == TYPE_GRASS || ability == ABILITY_RAIN_DISH
            || ability == ABILITY_HYDRATION || ability == ABILITY_DRY_SKIN) {
            return WILD_ACTIVITY_SOAK;
        }
        if (weather == OVERWORLD_WEATHER_RAINING && !timid && type1 != TYPE_FIRE && type2 != TYPE_FIRE) {
            return WILD_ACTIVITY_NONE;
        }
        break;
    case OVERWORLD_WEATHER_SNOWING:
    case OVERWORLD_WEATHER_HEAVY_SNOW:
    case OVERWORLD_WEATHER_BLIZZARD:
    case OVERWORLD_WEATHER_HAILING:
        if (type1 == TYPE_ICE || type2 == TYPE_ICE || ability == ABILITY_SNOW_CLOAK || ability == ABILITY_ICE_BODY) {
            return WILD_ACTIVITY_FLURRY;
        }
        if (weather == OVERWORLD_WEATHER_SNOWING) {
            return WILD_ACTIVITY_NONE;
        }
        break;
    case OVERWORLD_WEATHER_SANDSTORM:
        if (type1 == TYPE_GROUND || type2 == TYPE_GROUND || type1 == TYPE_ROCK || type2 == TYPE_ROCK
            || type1 == TYPE_STEEL || type2 == TYPE_STEEL || ability == ABILITY_SAND_VEIL) {
            return WILD_ACTIVITY_NONE;
        }
        break;
    case OVERWORLD_WEATHER_FOG:
    case OVERWORLD_WEATHER_DEEP_FOG:
        return timid ? WILD_ACTIVITY_LISTEN : WILD_ACTIVITY_NONE;
    default:
        return WILD_ACTIVITY_NONE;
    }
    return swimming ? WILD_ACTIVITY_NONE : WILD_ACTIVITY_BRACE;
}
