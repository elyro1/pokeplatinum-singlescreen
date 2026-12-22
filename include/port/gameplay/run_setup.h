#ifndef POKEPLATINUM_PORT_GAMEPLAY_RUN_SETUP_H
#define POKEPLATINUM_PORT_GAMEPLAY_RUN_SETUP_H

#include "port/gameplay/run_config.h"
#include "port/gameplay/world_seed.h"

#include "overlay_manager.h"

enum RunSetupRow {
    ROW_RULES,
    ROW_RANDOMIZER,
    ROW_LEVEL_CAP,
    ROW_MODE,
    ROW_DUPES,
    ROW_SEED,
    ROW_CODE,
    ROW_START,
    ROW_COUNT,
};

enum RunSetupRules {
    RULES_SINGLE_SCREEN,
    RULES_CLASSIC,
    RULES_COUNT,
};

enum RunSetupSeed {
    SEED_RANDOM,
    SEED_DAILY,
    SEED_CODE,
    SEED_COUNT,
};

// Between New Game and Rowan's intro; B goes back to the main menu.
extern const ApplicationManagerTemplate gRunSetupAppTemplate;

// The run for the setup screen's values, indexed by enum RunSetupRow. A random world takes only the seed from
// code; the daily world and a share code also bring their rules.
void RunSetup_BuildConfig(const u8 *values, const WorldCode *code, RunConfig *run);

#endif
