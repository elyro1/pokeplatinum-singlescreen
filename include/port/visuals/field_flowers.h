#ifndef POKEPLATINUM_FIELD_FLOWERS_H
#define POKEPLATINUM_FIELD_FLOWERS_H

#include "field/field_system_decl.h"

enum FieldFlower {
    FIELD_FLOWER_NONE,
    FIELD_FLOWER_RED,
    FIELD_FLOWER_BLUE,
    FIELD_FLOWER_PURPLE,
    FIELD_FLOWER_YELLOW,
};

// The flowers stand this high above the ground, and their art is drawn this
// far south of the tile they belong to.
#define FIELD_FLOWER_HEIGHT 12
#define FIELD_FLOWER_SOUTH  6

// The flowers on a tile of Floaroma Town or Floaroma Meadow.
enum FieldFlower FieldFlowers_AtTile(const FieldSystem *field, int tileX, int tileZ);

#endif
