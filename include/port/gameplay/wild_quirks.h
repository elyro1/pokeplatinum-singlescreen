#ifndef POKEPLATINUM_PORT_WILD_QUIRKS_H
#define POKEPLATINUM_PORT_WILD_QUIRKS_H

#include "port/gameplay/wild_activity.h"

enum WildAccent {
    WILD_ACCENT_NONE,
    WILD_ACCENT_PARCEL,
    WILD_ACCENT_SNOW,
    WILD_ACCENT_SPARK,
    WILD_ACCENT_STAR,
    WILD_ACCENT_GLOW,
    WILD_ACCENT_HANDS,
};

typedef struct WildPose {
    BOOL still;
    int alpha; // Zero leaves the material alone.
    float x, y, width, height; // Offsets and fractional changes in size
    int angle;
    int accent;
    float progress;
} WildPose;

BOOL WildQuirks_Raining(int weather);
BOOL WildQuirks_Snow(int map, int weather);
BOOL WildQuirks_Moonlit(int map, int weather, enum TimeOfDay time);
enum WildActivityKind WildQuirks_Habit(int species, BOOL water, enum TimeOfDay time, BOOL snow);
WildPose WildQuirks_Pose(int species, int age, const WildActivity *activity, int multiplier);

#endif
