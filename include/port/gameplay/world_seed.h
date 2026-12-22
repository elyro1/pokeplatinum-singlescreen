#ifndef POKEPLATINUM_PORT_GAMEPLAY_WORLD_SEED_H
#define POKEPLATINUM_PORT_GAMEPLAY_WORLD_SEED_H

#include <nitro/types.h>

#include "port/gameplay/run_config.h"

#include "savedata.h"

#ifdef __cplusplus
extern "C" {
#endif

// The seed behind the randomizers, kept in the run file, and the code that shares a world.
// See docs/randomizer_seeds.md.

// Raise it when a randomizer's code or generated data changes what a seed gives, and keep the old
// generator for runs of the older version. test_world_seed.py fails when a seed's world changes.
#define WORLD_GENERATOR_VERSION     1
#define WORLD_GENERATOR_VERSION_MAX 31 // What fits in a code

#define WORLD_CODE_CHARS  12
#define WORLD_CODE_LENGTH (WORLD_CODE_CHARS + 2) // XXXX-XXXX-XXXX

// The rules a code carries. The other gameplay options stay each player's own.
typedef struct {
    u32 seed;
    u8 version;
    u8 expCap; // enum ExpCapMode
    BOOL randomizedWildEncounters;
    BOOL randomizedStarters;
    BOOL shuffledGymLeaders;
    BOOL randomizedTrainers;
    BOOL missingWildSpecies; // Decides what some wild slots hold before they are randomized
    BOOL nuzlocke;
    BOOL dupes;
} WorldCode;

enum WorldCodeResult {
    WORLD_CODE_OK,
    WORLD_CODE_INVALID, // Not a code, or a typo
    WORLD_CODE_NEWER, // From a newer version of the game
};

void WorldCode_FromRun(const RunConfig *run, WorldCode *code);
void WorldCode_ApplyToRun(const WorldCode *code, RunConfig *run);
void WorldCode_Format(const WorldCode *code, char out[WORLD_CODE_LENGTH + 1]);
// Any case, with or without dashes and spaces; I and L read as 1, O as 0. Leaves code alone unless it is OK.
enum WorldCodeResult WorldCode_Parse(const char *text, WorldCode *code);
// The digit's position in the code alphabet moved by step, wrapping around.
char WorldCode_StepDigit(char digit, int step);
BOOL WorldCode_AnyRandomizer(const WorldCode *code);
// Options that stay as the code set them in a run started from one (sharedWorld).
BOOL WorldCode_FixesOption(const char *name);

// Everyone's world of a day: all randomizers, no level cap, no Nuzlocke.
void WorldCode_ForDate(int year, int month, int day, WorldCode *code);
void WorldCode_Today(WorldCode *code); // By UTC, so it changes for everyone at once
u32 WorldSeed_Random(void);

// The loaded run's seed; the trainer ID for a save whose run file has none yet.
u32 WorldSeed_Current(SaveData *saveData);
// Older versions took the trainer ID as the seed. Stores it, so the world stays and can be shared.
void WorldSeed_AdoptTrainerID(SaveData *saveData);

#ifdef __cplusplus
}
#endif

#endif
