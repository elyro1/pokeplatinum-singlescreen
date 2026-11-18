#ifndef POKEPLATINUM_STRUCT_020425E0_H
#define POKEPLATINUM_STRUCT_020425E0_H

#include "game_options.h"

typedef struct ChooseStarterData {
    int species;
    const Options *options;
    u16 displaySpecies[3]; // Port: species shown per slot when randomizedStarters remaps them, 0 = original.
} ChooseStarterData;

#endif // POKEPLATINUM_STRUCT_020425E0_H
