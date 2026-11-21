// Checks shuffledGymLeaders' tables and mappings for test_gym_leader_shuffle.py.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/gym_leader_shuffle.c"

static GameplayConfig sConfig;
static u32 sTrainerID;
static int sBadges;

GameplayConfig *GameplayConfig_Get(void)
{
    return &sConfig;
}

TrainerInfo *SaveData_GetTrainerInfo(SaveData *saveData)
{
    return (TrainerInfo *)saveData;
}

u32 TrainerInfo_ID(const TrainerInfo *info)
{
    return sTrainerID;
}

int TrainerInfo_BadgeCount(const TrainerInfo *info)
{
    return sBadges;
}

static const u8 sTeamSizes[GYM_LEADER_STAGES] = { 3, 3, 3, 4, 4, 4, 5, 5 };
static const u8 sAceLevels[GYM_LEADER_STAGES] = { 14, 22, 26, 32, 37, 41, 44, 50 };

int main(void)
{
    SaveData *save = (SaveData *)&sConfig; // any non-NULL pointer; the stubs ignore it

    // Teams: the doc's sizes and ace levels, the ace strictly the strongest.
    for (int leader = 0; leader < GYM_LEADER_COUNT; leader++) {
        for (int stage = 1; stage <= GYM_LEADER_STAGES; stage++) {
            int size = GymLeaderShuffle_TeamSize(leader, stage);
            assert(size == sTeamSizes[stage - 1]);
            u16 species;
            u8 level, ace = 0;
            for (int slot = 0; slot < size; slot++) {
                assert(GymLeaderShuffle_TeamMon(leader, stage, slot, &species, &level));
                assert(species > SPECIES_NONE && species <= SPECIES_ARCEUS);
                if (slot < size - 1) {
                    assert(level < sAceLevels[stage - 1]);
                } else {
                    ace = level;
                }
            }
            assert(ace == sAceLevels[stage - 1]);
            assert(!GymLeaderShuffle_TeamMon(leader, stage, size, &species, &level));
        }
    }
    assert(GymLeaderShuffle_StageForBadges(0) == 1);
    assert(GymLeaderShuffle_StageForBadges(7) == 8);
    assert(GymLeaderShuffle_StageForBadges(8) == 8);

    // Every trainer ID gets a permutation, and each gym sees every leader across IDs.
    int seen[GYM_LEADER_COUNT][GYM_LEADER_COUNT] = { 0 };
    int identity = 0;
    for (u32 id = 0; id < 20000; id++) {
        u8 leaders[GYM_LEADER_COUNT], used = 0, fixed = 0;
        GymLeaderShuffle_LeadersForID(id * 2654435761u, leaders);
        for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
            assert(leaders[gym] < GYM_LEADER_COUNT);
            assert(!(used & (1 << leaders[gym])));
            used |= 1 << leaders[gym];
            seen[gym][leaders[gym]]++;
            fixed += leaders[gym] == gym;
        }
        identity += fixed == GYM_LEADER_COUNT;
    }
    for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
        for (int leader = 0; leader < GYM_LEADER_COUNT; leader++) {
            assert(seen[gym][leader] > 20000 / GYM_LEADER_COUNT / 2);
        }
    }
    assert(identity < 10);

    // Only the eight story leader IDs are remapped, and only while the option is on.
    sTrainerID = 12345;
    u8 leaders[GYM_LEADER_COUNT];
    GymLeaderShuffle_LeadersForID(sTrainerID, leaders);
    assert(GymLeaderShuffle_RemapTrainer(save, TRAINER_LEADER_ROARK) == TRAINER_LEADER_ROARK);
    assert(GymLeaderShuffle_LeaderGraphics(save, MAP_HEADER_OREBURGH_CITY_GYM, OBJ_EVENT_GFX_ROARK) == OBJ_EVENT_GFX_ROARK);
    sConfig.shuffledGymLeaders = TRUE;
    for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
        assert(GymLeaderShuffle_RemapTrainer(save, sLeaderTrainerIDs[gym]) == sLeaderTrainerIDs[leaders[gym]]);
        assert(GymLeaderShuffle_LeaderGraphics(save, sLeaderMaps[gym], sLeaderGraphics[gym]) == sLeaderGraphics[leaders[gym]]);
        // The sprite only changes in the leader's own gym.
        assert(GymLeaderShuffle_LeaderGraphics(save, sLeaderMaps[(gym + 1) % GYM_LEADER_COUNT], sLeaderGraphics[gym]) == sLeaderGraphics[gym]);
    }
    assert(GymLeaderShuffle_RemapTrainer(save, TRAINER_LEADER_ROARK_REMATCH) == TRAINER_LEADER_ROARK_REMATCH);
    assert(GymLeaderShuffle_RemapTrainer(save, TRAINER_LEADER_VOLKNER_FIGHT_AREA) == TRAINER_LEADER_VOLKNER_FIGHT_AREA);
    assert(GymLeaderShuffle_GymOfLeader(TRAINER_LEADER_BYRON_REMATCH) < 0);

    // Gym trainers: the table row for the hosted leader, the original species at home.
    for (unsigned int i = 0; i < sizeof(sGymTrainerSpecies) / sizeof(sGymTrainerSpecies[0]); i++) {
        const GymTrainerSpecies *trainer = &sGymTrainerSpecies[i];
        for (int slot = 0; slot < trainer->partySize; slot++) {
            for (int leader = 0; leader < GYM_LEADER_COUNT; leader++) {
                assert(trainer->species[slot][leader] > SPECIES_NONE && trainer->species[slot][leader] <= SPECIES_ARCEUS);
            }
            assert(GymLeaderShuffle_GymTrainerSpecies(save, trainer->trainerID, slot, 1) == trainer->species[slot][leaders[trainer->gym]]);
        }
        assert(GymLeaderShuffle_GymTrainerSpecies(save, trainer->trainerID, trainer->partySize, 7) == 7);
        printf("%u %u\n", trainer->trainerID, trainer->gym);
    }
    assert(GymLeaderShuffle_GymTrainerSpecies(save, TRAINER_LEADER_ROARK, 0, SPECIES_GEODUDE) == SPECIES_GEODUDE);

    sConfig.shuffledGymLeaders = FALSE;
    assert(GymLeaderShuffle_GymTrainerSpecies(save, sGymTrainerSpecies[0].trainerID, 0, 7) == 7);
    return 0;
}
