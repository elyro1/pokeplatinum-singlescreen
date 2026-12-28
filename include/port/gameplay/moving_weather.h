#ifndef POKEPLATINUM_PORT_MOVING_WEATHER_H
#define POKEPLATINUM_PORT_MOVING_WEATHER_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// The Moving weather setting: rain, snow, thunderstorms and fog that drift across Sinnoh (docs/living_world.md).
// Where they are follows from the date and time alone, so it can be told in advance; nothing is saved.
// Weather is OVERWORLD_WEATHER_*, time is seconds since 2000-01-01.

// Rules, whatever the setting says.
BOOL MovingWeather_Covers(int map);
// The weather over a map whose own weather is base. Rain and snow of its own only get worse; ash, sand,
// blizzards and fog stay.
int MovingWeather_OnMap(int map, int base, s64 time);
// What a battle on the map gets of it: early routes are spared, and moving fog never counts.
int MovingWeather_InBattle(int map, int base, int weather);
BOOL MovingWeather_IsWet(int weather); // Any rain
BOOL MovingWeather_IsRough(int weather); // Somewhere people would rather not be: any rain, heavy snow

// Moving fog that the port draws itself, thinner than the original's and with the lights of the night.
// Only Route 210 has room for the original's on the ground; without the port's Weather effects it is merely cloudy.
BOOL MovingWeather_IsLightFog(int map, int weather);
int MovingWeather_Overlay(int map, int weather); // What the original's weather effects should show

s64 MovingWeather_Now(FieldSystem *field);
// The field was entered behind a black screen: take the weather of the moment.
void MovingWeather_Arrive(FieldSystem *field);
// Changes the weather while the player is there.
void MovingWeather_Update(FieldSystem *field);

#endif
