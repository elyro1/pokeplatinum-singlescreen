#ifndef POKEPLATINUM_PORT_GAMEPLAY_GYM_LEADER_SHUFFLE_H
#define POKEPLATINUM_PORT_GAMEPLAY_GYM_LEADER_SHUFFLE_H

#include <nitro/types.h>

#include "constants/battle.h"
#include "constants/heap.h"
#include "generated/map_headers.h"

#include "party.h"
#include "savedata.h"

// shuffledGymLeaders: each gym hosts a leader picked by a permutation of the eight, fixed per save by
// the trainer ID. The leader fights with one of eight teams per leader, picked by the badge count (stage).
// Gym and leader indices both follow badge order: 0 Roark ... 7 Volkner.

#define GYM_LEADER_COUNT  8
#define GYM_LEADER_STAGES 8

// The leader hosted by each gym for this trainer ID.
void GymLeaderShuffle_LeadersForID(u32 trainerID, u8 leaders[GYM_LEADER_COUNT]);
// The gym (0-7) of a story gym leader's trainer ID, or -1. Rematch and Fight Area IDs are not leaders.
int GymLeaderShuffle_GymOfLeader(u16 trainerID);
// Story leader trainer ID by leader index.
u16 GymLeaderShuffle_LeaderTrainerID(int leader);
// Stage 1-8: the next badge.
int GymLeaderShuffle_StageForBadges(int badgeCount);
int GymLeaderShuffle_TeamSize(int leader, int stage);
// Returns FALSE past the team's size.
BOOL GymLeaderShuffle_TeamMon(int leader, int stage, int slot, u16 *species, u8 *level);

// Whether a trainer has a row in the gym trainer table (regardless of the option).
BOOL GymLeaderShuffle_IsGymTrainer(u16 trainerID);

// The remaining calls do nothing unless shuffledGymLeaders is on.

// The leader to battle when a gym's story leader is challenged; other IDs are returned unchanged.
u16 GymLeaderShuffle_RemapTrainer(SaveData *saveData, u16 trainerID);
// Replaces a remapped leader's party (trainerID is the one RemapTrainer returned) with the stage's team,
// and the bag items with those of the stage's original leader. Returns FALSE for other trainers.
BOOL GymLeaderShuffle_BuildParty(SaveData *saveData, u16 trainerID, Party *party, u16 items[MAX_TRAINER_ITEMS], u8 genderMod, enum HeapID heapID);
// A gym trainer's species in a gym hosting another leader; other trainers and slots are unchanged.
u16 GymLeaderShuffle_GymTrainerSpecies(SaveData *saveData, u16 trainerID, int slot, u16 species);
// The overworld sprite for a gym's leader object.
u16 GymLeaderShuffle_LeaderGraphics(SaveData *saveData, enum MapHeaderID mapHeaderID, u16 graphicsID);

#endif
