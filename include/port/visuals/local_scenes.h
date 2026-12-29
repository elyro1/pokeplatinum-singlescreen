#ifndef POKEPLATINUM_PORT_LOCAL_SCENES_H
#define POKEPLATINUM_PORT_LOCAL_SCENES_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

#define LOCAL_SCENE_CAPACITY 8

// Scenery only. No map objects or encounter slots.
void LocalScenes_Observe(FieldSystem *field);
int LocalScenes_Draw(FieldSystem *field, int weather, float time);
void LocalScenes_Reset(void);

typedef struct LocalSceneActor {
    int graphics, species; // Both zero for a prop.
    float x, z; // Tile centres
    int dir, frame;
    float lift, dip; // World units above the ground, and a bow at the waist
    int effect;
    float fade; // 0 is opaque, 1 is gone.
} LocalSceneActor;

typedef struct LocalScene {
    const char *name;
    int count;
    int event; // Zero for ordinary local scenes.
    LocalSceneActor actors[LOCAL_SCENE_CAPACITY];
} LocalScene;

// Only the actors in view, for scene.py.
const LocalScene *LocalScenes_GetSnapshot(const FieldSystem *field);

#endif
