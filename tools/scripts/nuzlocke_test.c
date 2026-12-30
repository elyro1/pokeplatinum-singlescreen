// Checks the run file and the Nuzlocke bookkeeping (run_config.c) for test_nuzlocke.py.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "constants/battle.h"
#include "port/gameplay/run_config.h"
#include "port/gameplay/run_setup.h"

static const WorldCode sWorld = { .seed = 4000000000u, .version = 1 };

static char *ReadAll(const char *path)
{
    static char buffer[65536];
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    size_t length = fread(buffer, 1, sizeof(buffer) - 1, file);
    fclose(file);
    buffer[length] = '\0';
    return buffer;
}

static void WriteAll(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    assert(fputs(text, file) >= 0);
    assert(fclose(file) == 0);
}

static BOOL SameGameplay(const GameplayConfig *a, const GameplayConfig *b)
{
    for (unsigned i = 0; i < GameplayConfig_OptionCount(); i++) {
        if (GameplayConfig_GetOptionValue(a, i) != GameplayConfig_GetOptionValue(b, i)) {
            return FALSE;
        }
    }
    return TRUE;
}

static void TestRoundTrip(void)
{
    GameplayConfig gameplay;
    GameplayConfig_LoadPreset(&gameplay, GAMEPLAY_PRESET_CLASSIC);
    gameplay.randomizedWildEncounters = TRUE;
    gameplay.expCap = EXP_CAP_SOFT;
    RunConfig run, parsed;
    RunConfig_Init(&run, &gameplay);
    run.worldSeed = 0xFEDCBA98;
    run.generatorVersion = 1;
    run.sharedWorld = TRUE;
    run.nuzlocke.enabled = TRUE;
    run.nuzlocke.dupes = TRUE;
    run.nuzlocke.ballsObtained = TRUE;
    assert(NuzlockeRun_CloseArea(&run.nuzlocke, 20, TRUE, 399));
    assert(NuzlockeRun_CloseArea(&run.nuzlocke, 50, FALSE, 0));
    assert(NuzlockeRun_CloseArea(&run.nuzlocke, 255, TRUE, 493));
    assert(NuzlockeRun_AddDead(&run.nuzlocke, 0xDEADBEEF, 0x0001E240, RUN_DEAD_FAINTED));
    assert(NuzlockeRun_AddDead(&run.nuzlocke, 0x00000001, 0xFFFFFFFF, RUN_DEAD_INELIGIBLE));
    run.registeredItemCount = 2;
    run.registeredItems[0] = 450;
    run.registeredItems[1] = 428;
    run.discoveries = 0x810A05;
    run.snorlax = RUN_SCENE_CAUGHT;
    RunRoamer *raikou = RunConfig_FindRoamer(&run, 243);
    *raikou = (RunRoamer) {
        .roamer = { .ivs = 0x3FFFFFFF, .personality = 0xDEADBEEF, .species = 243, .currentHP = 187, .level = 60, .status = 0x40, .active = TRUE },
        .routeIndex = 28,
        .state = RUN_ROAMER_ROAMING,
    };
    RunConfig_FindRoamer(&run, 244)->state = RUN_ROAMER_CAUGHT;
    RunConfig_FindRoamer(&run, 245)->state = RUN_ROAMER_DEFEATED;
    RunConfig_FindRoamer(&run, 380)->state = RUN_ROAMER_RESET;
    assert(RunConfig_FindRoamer(&run, 144) == NULL);

    SIM_ConfigText text = { 0 };
    RunConfig_Write(&text, &run);
    assert(RunConfig_Parse(SIM_ConfigText_Get(&text), &parsed));
    SIM_ConfigText_Free(&text);
    assert(SameGameplay(&run.gameplay, &parsed.gameplay));
    assert(parsed.worldSeed == 0xFEDCBA98 && parsed.generatorVersion == 1 && parsed.sharedWorld);
    assert(memcmp(&run.nuzlocke, &parsed.nuzlocke, sizeof(run.nuzlocke)) == 0);
    assert(parsed.discoveries == run.discoveries);
    assert(parsed.registeredItemCount == 2 && parsed.registeredItems[0] == 450 && parsed.registeredItems[1] == 428 && parsed.snorlax == RUN_SCENE_CAUGHT);

    for (int i = 0; i < RUN_ROAMER_COUNT; i++) {
        const RunRoamer *a = &run.roamers[i], *b = &parsed.roamers[i];
        assert(a->state == b->state && a->routeIndex == b->routeIndex && a->roamer.ivs == b->roamer.ivs
            && a->roamer.personality == b->roamer.personality && a->roamer.species == b->roamer.species && a->roamer.currentHP == b->roamer.currentHP
            && a->roamer.level == b->roamer.level && a->roamer.status == b->roamer.status && a->roamer.active == b->roamer.active);
    }

    assert(RunConfig_Parse("[Scenes]\nsnorlax=defeated\n", &parsed) && parsed.snorlax == RUN_SCENE_DEFEATED);
    assert(parsed.discoveries == 0);
    assert(RunConfig_Parse("[Scenes]\ndiscoveries=0A05\n", &parsed) && parsed.discoveries == 0xA05);
    assert(RunConfig_Parse("[Scenes]\ndiscoveries=10000\n", &parsed) && parsed.discoveries == 0x10000);
    assert(RunConfig_Parse("[Scenes]\ndiscoveries=100000000\n", &parsed) && parsed.discoveries == 0);
    assert(RunConfig_Parse("[Scenes]\nsnorlax=?\n", &parsed) && parsed.snorlax == RUN_SCENE_WAITING);
    // A roamer that can't be read comes back from Oak rather than being lost; other lines are skipped.
    assert(RunConfig_Parse("[Roamers]\n243=roaming:99:0:0:60:1:0\n244=roaming:1:0:0:60:0:0\n245=roaming:1:0:0\n380=gone\n144=caught\n"
                           "381=roaming:1:3fffffff:1:60:200:0:7\n",
        &parsed));
    for (u16 s = 243; s <= 245; s++) {
        assert(RunConfig_FindRoamer(&parsed, s)->state == RUN_ROAMER_RESET && !RunConfig_FindRoamer(&parsed, s)->roamer.active);
    }
    assert(RunConfig_FindRoamer(&parsed, 380)->state == RUN_ROAMER_WAITING);
    assert(RunConfig_FindRoamer(&parsed, 381)->state == RUN_ROAMER_RESET);

    // Damaged lines lose only themselves; unknown sections and keys are skipped.
    assert(RunConfig_Parse("[Gameplay]\nexpCap=hard\n[Nuzlocke]\nenabled=true\nstate=failed\ndupes=maybe\n"
                           "[Areas]\n20=caught:399\n999=failed\n-1=failed\nx=failed\n21=caught:\n22=open\n"
                           "[Dead]\nzz-1=fainted\n1-2=gone\n0000000a-0000000b=fainted\n"
                           "[RegisteredItems]\n0=2\n9999=3\nbike=4\n450=5\n450=6\n[Future]\nkey=value\n",
        &parsed));
    assert(parsed.gameplay.expCap == EXP_CAP_HARD);
    assert(parsed.nuzlocke.enabled && parsed.nuzlocke.failed && !parsed.nuzlocke.dupes);
    u16 species;
    assert(NuzlockeRun_AreaState(&parsed.nuzlocke, 20, &species) == RUN_AREA_CAUGHT && species == 399);
    assert(NuzlockeRun_AreaState(&parsed.nuzlocke, 21, NULL) == RUN_AREA_OPEN);
    assert(parsed.nuzlocke.deadCount == 1 && NuzlockeRun_FindDead(&parsed.nuzlocke, 10, 11, NULL));
    assert(parsed.registeredItemCount == 1 && parsed.registeredItems[0] == 450);
    // A malformed line (no '=') rejects the whole file.
    assert(!RunConfig_Parse("[Nuzlocke]\nenabled\n", &parsed));
}

static void TestBattleResults(void)
{
    static const struct {
        u32 result;
        enum RunAreaState state;
    } cases[] = {
        { BATTLE_RESULT_CAPTURED_MON, RUN_AREA_CAUGHT },
        { BATTLE_RESULT_WIN, RUN_AREA_FAILED }, // KO
        { BATTLE_RESULT_PLAYER_FLED, RUN_AREA_FAILED },
        { BATTLE_RESULT_ENEMY_FLED, RUN_AREA_FAILED }, // Roar, Teleport, a fleeing Pokemon
        { BATTLE_RESULT_LOSE, RUN_AREA_FAILED },
        { BATTLE_RESULT_DRAW, RUN_AREA_FAILED },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        NuzlockeRun run = { .enabled = TRUE, .ballsObtained = TRUE };
        u16 species;
        assert(NuzlockeRun_RecordBattle(&run, 30, cases[i].result, 396));
        assert(NuzlockeRun_AreaState(&run, 30, &species) == cases[i].state);
        assert(species == (cases[i].state == RUN_AREA_CAUGHT ? 396 : 0));
        // A used area stays as it is, whatever comes next.
        assert(!NuzlockeRun_RecordBattle(&run, 30, BATTLE_RESULT_CAPTURED_MON, 25));
        assert(!NuzlockeRun_CloseArea(&run, 30, FALSE, 0));
        assert(NuzlockeRun_AreaState(&run, 30, &species) == cases[i].state);
    }
    NuzlockeRun run = { 0 };
    assert(!NuzlockeRun_CloseArea(&run, RUN_AREA_COUNT, TRUE, 1));
    assert(NuzlockeRun_AreaState(&run, RUN_AREA_COUNT + 5, NULL) == RUN_AREA_OPEN);
}

static void TestDupes(void)
{
    u8 families[NUZLOCKE_FAMILY_BYTES] = { 0 };
    NuzlockeRun run = { .enabled = TRUE, .dupes = TRUE, .ballsObtained = TRUE };
    NuzlockeRun_AddFamily(families, 396); // Starly's line
    NuzlockeRun_AddFamily(families, 511); // Past the dex, still fits
    NuzlockeRun_AddFamily(families, 9999); // Ignored
    assert(NuzlockeRun_HasFamily(families, 396) && NuzlockeRun_HasFamily(families, 511) && !NuzlockeRun_HasFamily(families, 399));

    for (int tries = 0; tries < NUZLOCKE_REROLL_LIMIT; tries++) {
        assert(NuzlockeRun_ShouldReroll(&run, 20, 396, tries, families));
    }
    assert(!NuzlockeRun_ShouldReroll(&run, 20, 396, NUZLOCKE_REROLL_LIMIT, families));
    assert(!NuzlockeRun_ShouldReroll(&run, 20, 399, 0, families));
    // Only open areas, only with the clause, only from the first balls on, only while the run is on.
    NuzlockeRun_CloseArea(&run, 21, FALSE, 0);
    assert(!NuzlockeRun_ShouldReroll(&run, 21, 396, 0, families));
    run.dupes = FALSE;
    assert(!NuzlockeRun_ShouldReroll(&run, 20, 396, 0, families));
    run.dupes = TRUE;
    run.ballsObtained = FALSE;
    assert(!NuzlockeRun_ShouldReroll(&run, 20, 396, 0, families));
    run.ballsObtained = TRUE;
    run.failed = TRUE;
    assert(!NuzlockeRun_ShouldReroll(&run, 20, 396, 0, families));
}

static void TestGraveyard(void)
{
    u8 free[18];
    memset(free, 30, sizeof(free));
    assert(NuzlockeRun_GraveyardBox(free, 18) == 17);
    free[17] = 0;
    assert(NuzlockeRun_GraveyardBox(free, 18) == 0);
    free[0] = 0;
    free[1] = 0;
    assert(NuzlockeRun_GraveyardBox(free, 18) == 2);
    memset(free, 0, sizeof(free));
    assert(NuzlockeRun_GraveyardBox(free, 18) == -1);

    NuzlockeRun run = { 0 };
    for (u32 i = 0; i < RUN_DEAD_MAX; i++) {
        assert(NuzlockeRun_AddDead(&run, i, 7, i % 2));
    }
    assert(NuzlockeRun_AddDead(&run, 3, 7, RUN_DEAD_FAINTED)); // Already listed
    assert(!NuzlockeRun_AddDead(&run, RUN_DEAD_MAX, 7, RUN_DEAD_FAINTED));
    assert(NuzlockeRun_CountDead(&run, RUN_DEAD_FAINTED) == RUN_DEAD_MAX / 2);
    u8 kind;
    assert(NuzlockeRun_FindDead(&run, 5, 7, &kind) && kind == RUN_DEAD_INELIGIBLE);
    assert(!NuzlockeRun_FindDead(&run, 5, 8, NULL));
}

static void TestSetup(void)
{
    u8 values[ROW_COUNT] = { 0 };
    RunConfig run;
    values[ROW_RULES] = RULES_CLASSIC;
    values[ROW_RANDOMIZER] = 1;
    values[ROW_LEVEL_CAP] = EXP_CAP_HARD;
    values[ROW_MODE] = 1;
    RunSetup_BuildConfig(values, &sWorld, &run);
    GameplayConfig expected;
    GameplayConfig_LoadPreset(&expected, GAMEPLAY_PRESET_CLASSIC);
    assert(!expected.freeMoveRelearning && !expected.freeMoveTutors && !expected.mainStoryMoveTutors);
    expected.randomizedStarters = TRUE;
    expected.randomizedTrainers = TRUE;
    expected.randomizedWildEncounters = TRUE;
    expected.shuffledGymLeaders = TRUE;
    expected.expCap = EXP_CAP_HARD;
    expected.nuzlockeHMFallback = TRUE; // Against running out of HM users
    assert(SameGameplay(&run.gameplay, &expected));
    assert(run.worldSeed == 4000000000u && run.generatorVersion == 1 && !run.sharedWorld);
    assert(run.nuzlocke.enabled && run.nuzlocke.dupes && !run.nuzlocke.ballsObtained && run.nuzlocke.deadCount == 0);

    values[ROW_DUPES] = 1; // Off
    values[ROW_RULES] = RULES_SINGLE_SCREEN;
    RunSetup_BuildConfig(values, &sWorld, &run);
    assert(run.nuzlocke.enabled && !run.nuzlocke.dupes && run.gameplay.unlimitedVitaminEVs);
    values[ROW_RANDOMIZER] = 0;
    values[ROW_MODE] = 0;
    values[ROW_DUPES] = 0;
    RunSetup_BuildConfig(values, &sWorld, &run);
    assert(!run.nuzlocke.enabled && !run.nuzlocke.dupes);

    // Single-screen is the built-in defaults.
    values[ROW_RULES] = RULES_SINGLE_SCREEN;
    RunSetup_BuildConfig(values, &sWorld, &run);
    GameplayConfig_LoadDefaults(&expected);
    expected.expCap = EXP_CAP_HARD;
    assert(SameGameplay(&run.gameplay, &expected));

    // A code brings its own rules, whatever the rows say, and leaves the rest of the chosen rules alone.
    WorldCode code = { .seed = 5, .version = 1, .expCap = EXP_CAP_SOFT, .randomizedStarters = TRUE, .nuzlocke = TRUE };
    values[ROW_SEED] = SEED_CODE;
    RunSetup_BuildConfig(values, &code, &run);
    GameplayConfig_LoadDefaults(&expected);
    expected.expCap = EXP_CAP_SOFT;
    expected.randomizedStarters = TRUE;
    expected.missingWildSpecies = FALSE;
    assert(SameGameplay(&run.gameplay, &expected));
    assert(run.worldSeed == 5 && run.sharedWorld && run.nuzlocke.enabled && !run.nuzlocke.dupes);
    WorldCode again;
    WorldCode_FromRun(&run, &again);
    assert(memcmp(&again, &code, sizeof(code)) == 0);
}

static void TestWorldSection(void)
{
    static RunConfig parsed;
    // From before seeds: version 0, for WorldSeed_AdoptTrainerID.
    assert(RunConfig_Parse("[Gameplay]\nexpCap=hard\n", &parsed) && parsed.generatorVersion == 0 && !parsed.sharedWorld);
    assert(RunConfig_Parse("[Run]\nseed=0\ngeneratorVersion=1\n", &parsed) && parsed.generatorVersion == 1);
    assert(RunConfig_Parse("[Run]\nseed=4294967295\ngeneratorVersion=1\nshared=true\n", &parsed));
    assert(parsed.worldSeed == 0xFFFFFFFF && parsed.sharedWorld);

    // Another seed would be another world, so damage isn't skipped like elsewhere.
    static const char *const sBad[] = {
        "[Run]\nseed=12x\ngeneratorVersion=1\n",
        "[Run]\nseed=4294967296\ngeneratorVersion=1\n",
        "[Run]\nseed=-1\ngeneratorVersion=1\n",
        "[Run]\nseed=5\n",
        "[Run]\nsead=5\ngeneratorVersion=1\n",
        "[Run]\ngeneratorVersion=1\n",
        "[Run]\nseed=5\ngeneratorVersion=0\n",
        "[Run]\nseed=5\ngeneratorVersion=99\n",
    };
    for (unsigned i = 0; i < sizeof(sBad) / sizeof(sBad[0]); i++) {
        assert(!RunConfig_Parse(sBad[i], &parsed));
    }

    // Such a file is kept, and the randomizers stay off meanwhile.
    const char *newer = "[Run]\nseed=5\ngeneratorVersion=99\n[Gameplay]\nrandomizedWildEncounters=true\n";
    WriteAll("save6.bin.run.ini", newer);
    assert(!RunConfig_LoadForSave("save6.bin") && RunConfig_IsReadOnly() && !GameplayConfig_Get()->randomizedWildEncounters);
    assert(strstr(RunConfig_ReadOnlyReason(), "newer version") != NULL);
    RunConfig_OnSaveWritten("save6.bin");
    assert(strcmp(ReadAll("save6.bin.run.ini"), newer) == 0);
    RunConfig_EndSession();
}

static void TestSession(void)
{
    GameplayConfig gameplay;
    GameplayConfig_LoadPreset(&gameplay, GAMEPLAY_PRESET_CLASSIC);
    gameplay.catchRateMultiplier = 9;
    RunConfig run;
    RunConfig_Init(&run, &gameplay);
    run.nuzlocke.enabled = TRUE;

    remove("save1.bin.run.ini");
    remove("save2.bin.run.ini");
    WriteAll("save2.bin.run.ini", "[Nuzlocke]\nenabled=true\n");

    // Nothing is written until the save is: quitting before rolls both back.
    RunConfig_Begin(&run, "save1.bin");
    assert(RunConfig_IsActive() && GameplayConfig_Get()->catchRateMultiplier == 9);
    assert(access("save1.bin.run.ini", F_OK) != 0);
    // Another slot's save (e.g. a menu save) leaves its run file alone.
    RunConfig_OnSaveWritten("save2.bin");
    assert(strcmp(ReadAll("save2.bin.run.ini"), "[Nuzlocke]\nenabled=true\n") == 0);
    RunConfig_OnSaveWritten("save1.bin");
    RunConfig loaded;
    assert(RunConfig_ReadForSave("save1.bin", &loaded) && loaded.nuzlocke.enabled && loaded.gameplay.catchRateMultiplier == 9);
    assert(access("save1.bin.run.ini.tmp", F_OK) != 0);

    // The autosave copy gets its own; the next manual save the latest state.
    RunConfig_SetSaveAlias("autosave/tmp.bin");
    assert(access("autosave", F_OK) == 0 || mkdir("autosave", 0700) == 0);
    RunConfig_Get()->nuzlocke.ballsObtained = TRUE;
    RunConfig_OnSaveWritten("autosave/tmp.bin");
    RunConfig_SetSaveAlias(NULL);
    assert(RunConfig_ReadForSave("autosave/tmp.bin", &loaded) && loaded.nuzlocke.ballsObtained);
    assert(RunConfig_MoveSidecar("autosave/tmp.bin", "autosave/backup.bak"));
    assert(RunConfig_ReadForSave("autosave/backup.bak", &loaded) && access("autosave/tmp.bin.run.ini", F_OK) != 0);
    assert(RunConfig_MoveSidecar("autosave/missing.bin", "autosave/other.bak")); // Nothing to move
    RunConfig_RemoveSidecar("autosave/backup.bak");

    // Back at the menu: the built-in rules, and no writes.
    RunConfig_EndSession();
    GameplayConfig defaults;
    GameplayConfig_LoadDefaults(&defaults);
    assert(!RunConfig_IsActive() && SameGameplay(GameplayConfig_Get(), &defaults));
    RunConfig_OnSaveWritten("save1.bin");
    assert(RunConfig_ReadForSave("save1.bin", &loaded) && !loaded.nuzlocke.ballsObtained);

    // Continuing loads it. Changes (the Tab menu) apply at once and are written with the next save.
    assert(RunConfig_LoadForSave("save1.bin") && GameplayConfig_Get()->catchRateMultiplier == 9);
    assert(GameplayConfig_Get() == &RunConfig_Get()->gameplay && !RunConfig_IsReadOnly());
    GameplayConfig_Get()->catchRateMultiplier = 3;
    assert(RunConfig_ReadForSave("save1.bin", &loaded) && loaded.gameplay.catchRateMultiplier == 9);
    RunConfig_OnSaveWritten("save1.bin");
    assert(RunConfig_ReadForSave("save1.bin", &loaded) && loaded.gameplay.catchRateMultiplier == 3 && loaded.nuzlocke.enabled);

    // A save without a run file starts on the built-in rules and gets one with its next save.
    remove("save3.bin.run.ini");
    assert(!RunConfig_LoadForSave("save3.bin"));
    assert(RunConfig_IsActive() && !RunConfig_IsReadOnly() && SameGameplay(GameplayConfig_Get(), &defaults));
    assert(!RunConfig_Get()->nuzlocke.enabled && RunConfig_Get()->nuzlocke.deadCount == 0);
    assert(access("save3.bin.run.ini", F_OK) != 0);
    GameplayConfig_Get()->freeMoveTutors = FALSE;
    RunConfig_OnSaveWritten("save3.bin");
    assert(RunConfig_ReadForSave("save3.bin", &loaded) && !loaded.gameplay.freeMoveTutors && !loaded.nuzlocke.enabled);
    // The rules of the previous session don't carry over.
    remove("save4.bin.run.ini");
    assert(!RunConfig_LoadForSave("save4.bin") && GameplayConfig_Get()->freeMoveTutors);

    // A save from before run files takes the old game-wide ini's rules once; missing keys stay default.
    remove("save5.bin.run.ini");
    WriteAll(RUN_CONFIG_LEGACY_GAMEPLAY_PATH, "[Gameplay]\nrandomizedWildEncounters=true\nshinyRolls=1\n");
    assert(!RunConfig_LoadForSave("save5.bin") && !RunConfig_IsReadOnly());
    assert(GameplayConfig_Get()->randomizedWildEncounters && GameplayConfig_Get()->shinyRolls == 1);
    assert(GameplayConfig_Get()->catchRateMultiplier == defaults.catchRateMultiplier);
    RunConfig_OnSaveWritten("save5.bin");
    WriteAll(RUN_CONFIG_LEGACY_GAMEPLAY_PATH, "[Gameplay]\nrandomizedWildEncounters=false\n");
    assert(RunConfig_LoadForSave("save5.bin") && GameplayConfig_Get()->randomizedWildEncounters);
    // A save with an unreadable run file doesn't take them, nor does a broken ini.
    WriteAll(RUN_CONFIG_LEGACY_GAMEPLAY_PATH, "[Gameplay]\nfreeMoveTutors=false\n");
    WriteAll("save5.bin.run.ini", "[Nuzlocke]\nbroken\n");
    assert(!RunConfig_LoadForSave("save5.bin") && SameGameplay(GameplayConfig_Get(), &defaults));
    remove("save5.bin.run.ini");
    WriteAll(RUN_CONFIG_LEGACY_GAMEPLAY_PATH, "[Gameplay]\nbroken\n");
    assert(!RunConfig_LoadForSave("save5.bin") && SameGameplay(GameplayConfig_Get(), &defaults));
    remove(RUN_CONFIG_LEGACY_GAMEPLAY_PATH);

    // An unreadable run file is never overwritten by the session that couldn't read it, by an
    // autosave copy either.
    WriteAll("save3.bin.run.ini", "[Nuzlocke]\nbroken\n");
    assert(!RunConfig_LoadForSave("save3.bin"));
    assert(RunConfig_IsActive() && RunConfig_IsReadOnly() && SameGameplay(GameplayConfig_Get(), &defaults));
    RunConfig_OnSaveWritten("save3.bin");
    assert(strcmp(ReadAll("save3.bin.run.ini"), "[Nuzlocke]\nbroken\n") == 0);
    remove("autosave/tmp.bin.run.ini");
    RunConfig_SetSaveAlias("autosave/tmp.bin");
    RunConfig_OnSaveWritten("autosave/tmp.bin");
    RunConfig_SetSaveAlias(NULL);
    assert(access("autosave/tmp.bin.run.ini", F_OK) != 0);

    // A new game replaces it.
    RunConfig_Begin(&run, "save3.bin");
    assert(!RunConfig_IsReadOnly());
    RunConfig_OnSaveWritten("save3.bin");
    assert(RunConfig_ReadForSave("save3.bin", &loaded) && loaded.gameplay.catchRateMultiplier == 9);
    RunConfig_EndSession();
}

int main(void)
{
    GameplayConfig_Init();
    TestRoundTrip();
    TestBattleResults();
    TestDupes();
    TestGraveyard();
    TestSetup();
    TestWorldSection();
    TestSession();
    puts("Nuzlocke: run file round trip, sessions, area states, dupes, graveyard and setup checked.");
    return 0;
}
