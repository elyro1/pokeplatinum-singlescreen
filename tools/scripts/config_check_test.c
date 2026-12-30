#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <simulator/config/config_check.h>
#include <simulator/config/sim_config.h>

#include "constants/overworld_encounters.h"
#include "port/gameplay/run_config.h"
#include "port/config/sim_config_prj.h"

static void Write(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");
    assert(file != NULL);
    fputs(text, file);
    fclose(file);
}

static char *Read(const char *path)
{
    static char buffer[65536];
    FILE *file = fopen(path, "r");
    assert(file != NULL);
    size_t length = fread(buffer, 1, sizeof(buffer) - 1, file);
    fclose(file);
    buffer[length] = '\0';
    return buffer;
}

// The line of out that starts with key=
static const char *PrintedLine(const char *out, const char *key)
{
    static char line[256];
    size_t length = strlen(key);
    for (const char *p = out; p != NULL && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
        if (strncmp(p, key, length) == 0 && p[length] == '=') {
            const char *end = strchr(p, '\n');
            size_t size = end ? (size_t)(end - p) : strlen(p);
            assert(size < sizeof(line));
            memcpy(line, p, size);
            line[size] = '\0';
            return line;
        }
    }
    fprintf(stderr, "%s not printed\n", key);
    abort();
}

static void CheckProjectConfig(void)
{
    SIM_Config_prj_type config;

    // The trap from AGENTS.md: a key appended at the end lands in [Cheats]
    Write("sim_config_prj.ini",
        "[General]\n"
        "GridBag=false\n"
        "TextSpeed=Faster\n"
        "BreakDebuggerOnAssert=true\n"
        "[Cheats]\n"
        "WalkThroughWalls=true\n"
        "BW2BattleVisuals=true\n");
    int warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_prj_LoadDefaults(&config);
    assert(SIM_Config_prj_LoadConfigFile(&config));
    assert(SIM_ConfigCheck_WarningCount() == warnings + 1);
    assert(!config.bw2BattleVisuals && !config.gridBag && config.walkThroughWalls);
    assert(config.textSpeed == PORT_SPEED_FASTER);
    // Was written but never read back
    assert(config.breakDebuggerOnGfAssert);

    // Invalid values keep the previous value instead of turning into false
    Write("sim_config_prj.ini",
        "[General]\n"
        "PokemonFollower=yes\n"
        "NicknameMode=Sometimes\n"
        "pokemonfollower=false\n"
        "GridBag=true\n"
        "GridBag=false\n"
        "[Developer]\n"
        "OverworldEncounterCount=-3\n");
    warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_prj_LoadDefaults(&config);
    assert(SIM_Config_prj_LoadConfigFile(&config));
    // yes, Sometimes, the wrong case, the repeated GridBag and -3
    assert(SIM_ConfigCheck_WarningCount() == warnings + 5);
    assert(config.pokemonFollower && config.nicknameMode == NICKNAME_MODE_ASK && !config.gridBag);
    assert(config.overworldEncounterCount == OVERWORLD_ENCOUNTER_DEFAULT_COUNT);

    // The legacy key still migrates, silently
    Write("sim_config_prj.ini", "[General]\nBattleAnimationSpeedFix=false\n");
    warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_prj_LoadDefaults(&config);
    assert(SIM_Config_prj_LoadConfigFile(&config));
    assert(SIM_ConfigCheck_WarningCount() == warnings && config.battlePacing == BATTLE_PACING_QUICK);
    *SIM_Config_prj_GetConfig() = config;
    FILE *out = fopen("printed.txt", "w");
    SIM_Config_prj_PrintEffective(out);
    fclose(out);
    char *printed = Read("printed.txt");
    assert(strstr(PrintedLine(printed, "BattlePacing"), "; sim_config_prj.ini:2 (from the old BattleAnimationSpeedFix)"));
    assert(strstr(PrintedLine(printed, "GridBag"), "; default") && !strstr(PrintedLine(printed, "GridBag"), "no "));

    // Every saved key reads back
    SIM_Config_prj_LoadDefaults(&config);
    assert(config.wildHabits && config.wildQuirks && config.wildInteractions && config.wildWeather && config.wildForaging);
    assert(config.wildChainReactions);
    assert(config.wildTerritories);
    assert(config.wildFamilies);
    assert(config.wildNesting);
    assert(config.wildFeeding);
    assert(config.wildEnvironmentalPlay);
    assert(config.ambientWildlife);
    assert(config.followerWorld);
    config.wildHabits = FALSE;
    config.wildQuirks = FALSE;
    config.wildInteractions = FALSE;
    config.wildWeather = FALSE;
    config.wildForaging = FALSE;
    config.wildChainReactions = FALSE;
    config.wildTerritories = FALSE;
    config.wildFamilies = FALSE;
    config.wildNesting = FALSE;
    config.wildFeeding = FALSE;
    config.wildEnvironmentalPlay = FALSE;
    config.ambientWildlife = FALSE;
    config.followerWorld = FALSE;
    config.breakDebuggerOnGfAssert = TRUE;
    config.bw2BattleVisuals = TRUE;
    config.overworldEncounterCount = 3;
    config.runningShoes = RUNNING_SHOES_AUTO_RUN;
    SIM_Config_prj_SaveConfigFile(&config);
    char saved[65536];
    strcpy(saved, Read("sim_config_prj.ini"));
    warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_prj_type loaded;
    SIM_Config_prj_LoadDefaults(&loaded);
    assert(SIM_Config_prj_LoadConfigFile(&loaded) && SIM_ConfigCheck_WarningCount() == warnings);
    SIM_Config_prj_SaveConfigFile(&loaded);
    assert(strcmp(saved, Read("sim_config_prj.ini")) == 0);
    assert(loaded.livingWorld && !loaded.wildHabits && !loaded.wildQuirks && !loaded.wildInteractions && !loaded.wildWeather && !loaded.wildForaging);
    assert(!loaded.wildChainReactions);
    assert(!loaded.wildTerritories);
    assert(!loaded.wildFamilies);
    assert(!loaded.wildNesting);
    assert(!loaded.wildFeeding);
    assert(!loaded.wildEnvironmentalPlay);
    assert(!loaded.ambientWildlife);
    assert(!loaded.followerWorld);
    assert(loaded.breakDebuggerOnGfAssert && loaded.bw2BattleVisuals && loaded.overworldEncounterCount == 3);

    // Without a file, --print-config says so
    remove("sim_config_prj.ini");
    SIM_Config_prj_LoadDefaults(&config);
    assert(!SIM_Config_prj_LoadConfigFile(&config));
    *SIM_Config_prj_GetConfig() = config;
    out = fopen("printed.txt", "w");
    SIM_Config_prj_PrintEffective(out);
    fclose(out);
    assert(strstr(PrintedLine(Read("printed.txt"), "60Fps"), "; default (no sim_config_prj.ini)"));
}

static void CheckSimConfig(void)
{
    SIM_config_type config;

    SIM_Config_LoadDefaults(&config);
    assert(config.netSettings.mode == SIM_NET_AUTOMATIC);
    assert(!config.layeredFS);
    assert(!config.shaderPack[0] && !config.shaderFullScreen && config.shaderLiveReload);
    strcpy(config.shaderPack, "Example pack");
    config.shaderFullScreen = TRUE;
    config.shaderLiveReload = FALSE;
    config.layeredFS = TRUE;
    config.netSettings.mode = SIM_NET_LOCAL;
    strcpy(config.netSettings.serverIp, "10.0.0.7");
    config.osNvramConfig.ncd.alarm.minute = 12;
    config.osNvramConfig.ncd.alarm.second = 34;
    SIM_Config_SaveConfigFile(&config);

    int warnings = SIM_ConfigCheck_WarningCount();
    SIM_config_type loaded;
    SIM_Config_LoadDefaults(&loaded);
    assert(SIM_Config_LoadConfigFile(&loaded) && SIM_ConfigCheck_WarningCount() == warnings);
    assert(loaded.netSettings.mode == SIM_NET_LOCAL);
    assert(loaded.layeredFS);
    assert(!strcmp(loaded.shaderPack, "Example pack") && loaded.shaderFullScreen && !loaded.shaderLiveReload);
    // Written to [LAN] but used to be read from [Net]
    assert(strcmp(loaded.netSettings.serverIp, "10.0.0.7") == 0);
    // Alarm_Second used to overwrite the minute
    assert(loaded.osNvramConfig.ncd.alarm.minute == 12 && loaded.osNvramConfig.ncd.alarm.second == 34);

    Write("sim_config.ini",
        "[General]\n"
        "MasterVolume=loud\n"
        "ScreenLayout=sideways\n"
        "FullScreen=1\n"
        "WindowWidth=2160\n"
        "[Net]\n"
        "ServerIp=10.0.0.8\n"
        "[PAD]\n"
        "WindowHeight=1000\n"
        "[LAN]\n"
        "Mode=99\n");
    warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_LoadDefaults(&loaded);
    assert(SIM_Config_LoadConfigFile(&loaded));
    assert(SIM_ConfigCheck_WarningCount() == warnings + 5);
    assert(loaded.masterVolume == 50 && loaded.screenLayout == SIM_CONFIG_SCREEN_LAYOUT_TOP_ONLY && !loaded.fullScreen);
    assert(loaded.windowWidth == 2160 && loaded.windowHeight == 0);
    assert(loaded.netSettings.mode == SIM_NET_DISABLED);
    assert(strcmp(loaded.netSettings.serverIp, "10.0.0.8") == 0);

    FILE *out = fopen("printed.txt", "w");
    SIM_Config_PrintEffective(&loaded, out);
    fclose(out);
    char *printed = Read("printed.txt");
    assert(strstr(PrintedLine(printed, "WindowWidth"), "; sim_config.ini:5"));
    assert(strstr(PrintedLine(printed, "MasterVolume"), "; default (sim_config.ini:2 has an invalid value)"));
    assert(strstr(PrintedLine(printed, "ServerIp"), "; sim_config.ini:7 (from [Net])"));

    Write("sim_config.ini", "[Shaders]\nPack=../escape\nTarget=Both\nLiveReload=1\n");
    warnings = SIM_ConfigCheck_WarningCount();
    SIM_Config_LoadDefaults(&loaded);
    assert(SIM_Config_LoadConfigFile(&loaded) && SIM_ConfigCheck_WarningCount() == warnings + 3);
    assert(!loaded.shaderPack[0] && !loaded.shaderFullScreen && loaded.shaderLiveReload);
    assert(!SIM_Config_ValidShaderPack("..") && !SIM_Config_ValidShaderPack("dir\\name"));
    assert(!SIM_Config_ValidShaderPack("C:drive") && !SIM_Config_ValidShaderPack("test ; comment"));
}

// A hand-edited run file reports what it ignores; the other sections are the game's own.
static void CheckRunFile(void)
{
    GameplayConfig_Init();
    Write("save1.bin.run.ini",
        "[Gameplay]\n"
        "shinyRolls=8\n"
        "catchRateMultiplier=999\n"
        "infiniteTMs=maybe\n"
        "InfiniteTMs=false\n"
        "guaranteedFishing=false\n"
        "[Nuzlocke]\n"
        "enabled=true\n"
        "[Areas]\n"
        "20=failed\n");
    int warnings = SIM_ConfigCheck_WarningCount();
    assert(RunConfig_LoadForSave("save1.bin"));
    assert(SIM_ConfigCheck_WarningCount() == warnings + 3);
    GameplayConfig *config = GameplayConfig_Get();
    assert(config->shinyRolls == 8 && config->catchRateMultiplier == 1 && config->infiniteTMs); // invalid: default
    assert(!config->guaranteedFishing && RunConfig_Get()->nuzlocke.enabled);

    // The slot list reads run files too, without repeating the warnings
    RunConfig run;
    warnings = SIM_ConfigCheck_WarningCount();
    assert(RunConfig_ReadForSave("save1.bin", &run));
    assert(SIM_ConfigCheck_WarningCount() == warnings);
    RunConfig_EndSession();
}

int main(void)
{
    CheckProjectConfig();
    CheckSimConfig();
    CheckRunFile();
    puts("config check tests passed");
    return 0;
}
