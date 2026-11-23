// Checks randomizedTrainers' exclusions for test_trainer_randomizer.py.
#include <assert.h>
#include <stdio.h>

#include "../../src/port/gameplay/trainer_randomizer.c"

static GameplayConfig sConfig;

GameplayConfig *GameplayConfig_Get(void)
{
    return &sConfig;
}

BOOL GymLeaderShuffle_IsGymTrainer(u16 trainerID)
{
    return trainerID == 77;
}

u16 WildRandomizer_MapSpeciesAlways(u16 species, u8 level)
{
    return species + 1000 + level;
}

int main(void)
{
    sConfig.randomizedTrainers = FALSE;
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_YOUNGSTER, 10, 5) == 10);

    sConfig.randomizedTrainers = TRUE;
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_YOUNGSTER, 10, 5) == 1015);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_RIVAL, 10, 5) == 1015);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_LEADER_ROARK, 10, 5) == 10);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_LEADER_VOLKNER, 10, 5) == 10);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_ELITE_FOUR_FLINT, 10, 5) == 10);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_CHAMPION_CYNTHIA, 10, 5) == 10);
    assert(TrainerRandomizer_MapSpecies(1, TRAINER_CLASS_CHAMPION_IRIS, 10, 5) == 10);

    // Gym trainers are left to the gym shuffle only while it is on.
    assert(TrainerRandomizer_MapSpecies(77, TRAINER_CLASS_YOUNGSTER, 10, 5) == 1015);
    sConfig.shuffledGymLeaders = TRUE;
    assert(TrainerRandomizer_MapSpecies(77, TRAINER_CLASS_YOUNGSTER, 10, 5) == 10);
    assert(TrainerRandomizer_MapSpecies(78, TRAINER_CLASS_YOUNGSTER, 10, 5) == 1015);

    printf("ok\n");
    return 0;
}
