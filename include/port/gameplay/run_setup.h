#ifndef POKEPLATINUM_PORT_GAMEPLAY_RUN_SETUP_H
#define POKEPLATINUM_PORT_GAMEPLAY_RUN_SETUP_H

#include "port/gameplay/run_config.h"

#include "overlay_manager.h"

enum RunSetupRow {
    ROW_RULES,
    ROW_WILD,
    ROW_STARTERS,
    ROW_GYM_LEADERS,
    ROW_TRAINERS,
    ROW_LEVEL_CAP,
    ROW_MODE,
    ROW_DUPES,
    ROW_START,
    ROW_COUNT,
};

enum RunSetupRules {
    RULES_CURRENT,
    RULES_SINGLE_SCREEN,
    RULES_CLASSIC,
    RULES_COUNT,
};

// Between New Game and Rowan's intro; B goes back to the main menu.
extern const ApplicationManagerTemplate gRunSetupAppTemplate;

// The run for the setup screen's values, indexed by enum RunSetupRow.
void RunSetup_BuildConfig(const u8 *values, RunConfig *run);

#endif
