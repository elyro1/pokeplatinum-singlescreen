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
};

typedef struct LocalConditions {
    int hour, month, weather;
    BOOL stormSoon, afterRain, sprites;
    int variant;
} LocalConditions;

int RareEvents_Find(int map, int day, LocalConditions now);
void RareEvents_Plan(LocalScene *scene, int event, BOOL sprites, float time, float approached);

int LocalScenes_DailyVariant(int map, int day);
void LocalScenes_PlanPlaces(LocalScene *scene, int map, LocalConditions now, float seconds);
void LocalScenes_Plan(LocalScene *scene, int map, LocalConditions now, float seconds);

#endif
