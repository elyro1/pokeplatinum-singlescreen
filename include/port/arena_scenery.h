#ifndef PORT_ARENA_SCENERY_H
#define PORT_ARENA_SCENERY_H

typedef struct ArenaLight {
    float sunset;
    float night;
    float lamps;
    float fireflies;
    float shadowReach;
    float shadowStrength;
} ArenaLight;

ArenaLight ArenaScenery_Light(int seconds, int weather);
int ArenaScenery_Load(int field, ArenaLight light);

#endif
