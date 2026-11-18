#include "port/gameplay/level_cap.h"

#include "constants/pokemon.h"

#include "port/gameplay/gameplay_config.h"

#include "generated/badges.h"

#include "save_player.h"
#include "savedata.h"
#include "system_flags.h"
#include "trainer_info.h"
#include "vars_flags.h"

// Platinum's gyms are fought in a fixed order, so the badge count picks the next leader.
// Levels are each party's strongest Pokemon in res/trainers/data.
static const u8 sLevelCaps[MAX_BADGES + 1] = {
    14, // Roark
    22, // Gardenia
    26, // Fantina
    32, // Maylene
    37, // Crasher Wake
    41, // Byron
    44, // Candice
    50, // Volkner
    62, // Cynthia; the Elite Four's top levels are 53-59
};

static const u32 sExpScalingDown[] = { 4, 8, 16, 32, 64 };
static const u32 sExpScalingUp[] = { 16, 8, 4, 2, 1 };

#define SCALING_STEPS (sizeof(sExpScalingDown) / sizeof(sExpScalingDown[0]))

u32 LevelCap_ForProgress(int badgeCount, BOOL gameCompleted)
{
    if (gameCompleted) {
        return MAX_POKEMON_LEVEL;
    }
    if (badgeCount < 0) {
        badgeCount = 0;
    }
    if (badgeCount > MAX_BADGES) {
        badgeCount = MAX_BADGES;
    }
    return sLevelCaps[badgeCount];
}

u32 LevelCap_ScaleExpWith(u8 expCap, BOOL boost, u32 cap, u32 level, u32 exp)
{
    if (expCap == EXP_CAP_NONE) {
        return exp;
    }

    if (level < cap) {
        if (!boost) {
            return exp;
        }
        u32 difference = cap - level;
        return exp + exp / sExpScalingUp[difference < SCALING_STEPS ? difference : SCALING_STEPS - 1];
    }

    if (expCap == EXP_CAP_HARD) {
        return 0;
    }

    u32 difference = level - cap;
    return exp / sExpScalingDown[difference < SCALING_STEPS ? difference : SCALING_STEPS - 1];
}

u32 LevelCap_GetCurrent(void)
{
    if (GameplayConfig_Get()->expCap == EXP_CAP_NONE) {
        return MAX_POKEMON_LEVEL;
    }

    SaveData *saveData = SaveData_Ptr();
    return LevelCap_ForProgress(TrainerInfo_BadgeCount(SaveData_GetTrainerInfo(saveData)),
        SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(saveData)));
}

u32 LevelCap_ScaleExp(u32 level, u32 exp)
{
    const GameplayConfig *config = GameplayConfig_Get();

    if (config->expCap == EXP_CAP_NONE) {
        return exp;
    }
    return LevelCap_ScaleExpWith(config->expCap, config->levelCapExpBoost, LevelCap_GetCurrent(), level, exp);
}

BOOL LevelCap_BlocksRareCandy(u32 level)
{
    const GameplayConfig *config = GameplayConfig_Get();
    return config->expCap != EXP_CAP_NONE && config->rareCandyRespectsCap && level >= LevelCap_GetCurrent();
}
