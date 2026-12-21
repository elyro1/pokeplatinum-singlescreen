#ifndef PORT_ARENA_SCENERY_H
#define PORT_ARENA_SCENERY_H

// Keep a separate atlas cache key for the room that uses Starry Sky's model.
#define ARENA_SCENE_CHAMPION_ROOM 64

// Shared by the cave panorama, the light on the ground and the cutout pass.
#define ARENA_CAVE_PASSAGES 6
#define ARENA_CAVE_PLATFORM_TILE 12

// Radius of the batt_bg ground disc at scale 1.
#define ARENA_GROUND_RADIUS 85.67f

typedef struct ArenaSun {
    float x, z;
    float opacity;
} ArenaSun;

typedef struct ArenaLight {
    float sunset;
    float night;
    float lamps;
    float fireflies;
    float shadowReach;
    float shadowStrength;
    float shadowSide; // Horizontal component of the cast direction in camera space
} ArenaLight;

ArenaLight ArenaScenery_Light(int seconds, int weather);
ArenaSun ArenaScenery_Sun(int field, float sunset);
float ArenaScenery_CaveBearing(void);
int ArenaScenery_Load(int field, ArenaLight light);

#endif
