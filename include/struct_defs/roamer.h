#ifndef POKEPLATINUM_STRUCT_ROAMER_H
#define POKEPLATINUM_STRUCT_ROAMER_H

#include <nitro/types.h>

typedef struct Roamer {
    int currentMapId;
    u32 ivs;
    u32 personality;
    u16 species;
    u16 currentHP;
    u8 level;
    u8 status;
    u8 active;
} Roamer;

#endif // POKEPLATINUM_STRUCT_ROAMER_H
