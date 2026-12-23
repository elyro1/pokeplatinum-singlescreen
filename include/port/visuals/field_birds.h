#ifndef POKEPLATINUM_FIELD_BIRDS_H
#define POKEPLATINUM_FIELD_BIRDS_H

#include "field/field_system_decl.h"

#include "port/visuals/field_visuals.h"

typedef struct FieldBirdsScene {
    float time; // Seconds; starts over when the field was left.
    enum FieldAtmosphereRegion region;
    BOOL calm; // Weather to fly in. Without it, birds in the air leave and no others come.
    float shadow; // Opacity of what the sun casts, 0 at night and under clouds.
} FieldBirdsScene;

// Scenery of the Living world setting: flocks that cross high above the land, and small birds on
// open ground that take off when somebody comes near. Returns the number drawn.
int FieldBirds_Draw(FieldSystem *field, const FieldBirdsScene *scene);
// For the tests.
typedef struct FieldBirdFlock {
    int species, count;
    int x, z; // Tiles; where one that crosses the sky comes closest to the player.
    BOOL overhead, startled;
} FieldBirdFlock;

int FieldBirds_GetFlocks(FieldBirdFlock *flocks, int capacity);

#endif
