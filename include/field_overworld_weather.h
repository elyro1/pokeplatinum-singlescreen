#ifndef POKEPLATINUM_FIELD_OVERWORLD_WEATHER_H
#define POKEPLATINUM_FIELD_OVERWORLD_WEATHER_H

#include "field/field_system_decl.h"

int FieldSystem_GetWeather(FieldSystem *fieldSystem, int mapHeaderID);
#ifdef SDK_PORT
int FieldSystem_GetWeatherAhead(FieldSystem *fieldSystem, int mapHeaderID, int secondsAhead); // At most a day back
#endif

#endif // POKEPLATINUM_FIELD_OVERWORLD_WEATHER_H
