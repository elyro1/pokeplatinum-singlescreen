#ifndef POKEPLATINUM_LOCAL_SCENE_SCHEDULE_H
#define POKEPLATINUM_LOCAL_SCENE_SCHEDULE_H

#include "port/visuals/local_scenes.h"

enum LocalEffect {
    LOCAL_NONE,
    LOCAL_CRATE,
    LOCAL_SPARKS,
    LOCAL_STARS,
    LOCAL_DROPS,
    LOCAL_EYES,
    LOCAL_SNOWBALL,
    LOCAL_SIGH,
    LOCAL_FLASH,
    LOCAL_PETALS,
    LOCAL_DUST,
    LOCAL_NOTE,
    LOCAL_WAKE,
    LOCAL_BEACON,
    LOCAL_BALL,
    LOCAL_SHELL,
    LOCAL_SANDCASTLE,
    LOCAL_SLEEP,
    LOCAL_CAMP,
    LOCAL_PRINT,
    LOCAL_METEOR,
    LOCAL_SILHOUETTE,
    LOCAL_FOSSIL,
    LOCAL_LANTERN,
    LOCAL_SNOWMAN,
    LOCAL_EGG,
    LOCAL_BOTTLE,
    LOCAL_CROSS,
    LOCAL_CHEST,
    LOCAL_FIREWORK,
};

typedef struct LocalConditions {
    int hour, month, weather;
    BOOL stormSoon, afterRain, sprites;
    int variant;
} LocalConditions;

float RareEvents_FireworkAge(float time, int index);
int RareEvents_Find(int map, int day, LocalConditions now);
BOOL RareEvents_InReach(const LocalScene *seen, int x, int z, BOOL *trail);
void RareEvents_Plan(LocalScene *scene, int event, BOOL sprites, float time, float approached, BOOL trail);

int LocalScenes_DailyVariant(int map, int day);
void LocalScenes_PlanPlaces(LocalScene *scene, int map, LocalConditions now, float seconds);
void LocalScenes_Plan(LocalScene *scene, int map, LocalConditions now, float seconds);

#endif
