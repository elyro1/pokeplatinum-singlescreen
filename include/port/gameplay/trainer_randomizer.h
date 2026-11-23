#ifndef POKEPLATINUM_PORT_GAMEPLAY_TRAINER_RANDOMIZER_H
#define POKEPLATINUM_PORT_GAMEPLAY_TRAINER_RANDOMIZER_H

#include <nitro/types.h>

// randomizedTrainers: a trainer's Pokemon become the species the wild randomizer maps them to, fit to the slot's
// level. Gym leaders, the Elite Four and the champions keep their teams; gym trainers keep the gym shuffle's
// species while shuffledGymLeaders is on. Starter lines are not remapped here (the starter option owns them).

// Whether trainers of this class are left alone.
BOOL TrainerRandomizer_IsExcludedClass(u8 trainerClass);
// Returns species unchanged while the option is off or for an excluded trainer.
u16 TrainerRandomizer_MapSpecies(u16 trainerID, u8 trainerClass, u16 species, u8 level);

#endif
