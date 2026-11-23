#include "port/gameplay/trainer_randomizer.h"

#include "generated/trainer_classes.h"

#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/gym_leader_shuffle.h"
#include "port/gameplay/wild_randomizer.h"

BOOL TrainerRandomizer_IsExcludedClass(u8 trainerClass)
{
    switch (trainerClass) {
    case TRAINER_CLASS_LEADER_ROARK:
    case TRAINER_CLASS_LEADER_GARDENIA:
    case TRAINER_CLASS_LEADER_WAKE:
    case TRAINER_CLASS_LEADER_MAYLENE:
    case TRAINER_CLASS_LEADER_FANTINA:
    case TRAINER_CLASS_LEADER_CANDICE:
    case TRAINER_CLASS_LEADER_VOLKNER:
    case TRAINER_CLASS_LEADER_BYRON:
    case TRAINER_CLASS_ELITE_FOUR_AARON:
    case TRAINER_CLASS_ELITE_FOUR_BERTHA:
    case TRAINER_CLASS_ELITE_FOUR_FLINT:
    case TRAINER_CLASS_ELITE_FOUR_LUCIAN:
    case TRAINER_CLASS_CHAMPION_CYNTHIA:
    case TRAINER_CLASS_CHAMPION_IRIS:
    case TRAINER_CLASS_TOWER_TYCOON:
        return TRUE;
    default:
        return FALSE;
    }
}

u16 TrainerRandomizer_MapSpecies(u16 trainerID, u8 trainerClass, u16 species, u8 level)
{
    if (!GameplayConfig_Get()->randomizedTrainers || TrainerRandomizer_IsExcludedClass(trainerClass)) {
        return species;
    }
    // The gym shuffle already picked these Pokemon.
    if (GameplayConfig_Get()->shuffledGymLeaders && GymLeaderShuffle_IsGymTrainer(trainerID)) {
        return species;
    }
    return WildRandomizer_MapSpeciesAlways(species, level);
}
