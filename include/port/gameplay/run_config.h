#ifndef POKEPLATINUM_PORT_GAMEPLAY_RUN_CONFIG_H
#define POKEPLATINUM_PORT_GAMEPLAY_RUN_CONFIG_H

#include <nitro/types.h>
#include <simulator/config/config_check.h>
#include <stddef.h>

#include "generated/roaming_slots.h"

#include "struct_defs/roamer.h"

#include "port/gameplay/gameplay_config.h"

#ifdef __cplusplus
extern "C" {
#endif

// A save's run settings live in a sidecar file next to it (save1.bin.run.ini), never in the
// .sav, so saves stay DS-compatible. The file is rewritten whenever the game writes the save,
// so quitting without saving rolls both back together.

#define RUN_CONFIG_SUFFIX          ".run.ini"
#define RUN_AREA_COUNT             256 // Location name text IDs (MapHeader_GetMapLabelTextID)
#define RUN_DEAD_MAX               1024
#define REGISTERED_ITEMS_EXTRA_MAX 23 // The game has 19 items that can be registered

enum RunAreaState {
    RUN_AREA_OPEN,
    RUN_AREA_CAUGHT,
    RUN_AREA_FAILED,
};

enum RunDeadKind {
    RUN_DEAD_FAINTED,
    RUN_DEAD_INELIGIBLE, // A gift received in a used area
};

typedef struct {
    u32 personality;
    u32 otID;
    u8 kind; // enum RunDeadKind
} RunDeadMon;

typedef struct {
    BOOL enabled;
    BOOL dupes;
    BOOL failed;
    BOOL ballsObtained; // First encounters only count from the first Poke Ball on
    u8 areaState[RUN_AREA_COUNT]; // enum RunAreaState
    u16 areaSpecies[RUN_AREA_COUNT]; // The catch of a RUN_AREA_CAUGHT area
    u16 deadCount;
    RunDeadMon dead[RUN_DEAD_MAX];
} NuzlockeRun;

#define RUN_ROAMER_COUNT (ROAMING_SLOT_TOTAL - ROAMING_SLOT_MAX)

enum RunRoamerState {
    RUN_ROAMER_WAITING, // Its wave hasn't started
    RUN_ROAMER_ROAMING,
    RUN_ROAMER_CAUGHT,
    RUN_ROAMER_DEFEATED,
    RUN_ROAMER_RESET, // Defeated, and the League was beaten since: Oak sends it out again
};

// extraRoamers: the slots from ROAMING_SLOT_RAIKOU on, which the save has no room for
typedef struct {
    Roamer roamer; // Active only while RUN_ROAMER_ROAMING
    u8 routeIndex; // enum RoamerRouteIndex
    u8 state; // enum RunRoamerState
} RunRoamer;

// The Living world's one-time scenes (wild_scenes.h)
enum RunSceneState {
    RUN_SCENE_WAITING,
    RUN_SCENE_CAUGHT,
    RUN_SCENE_DEFEATED, // Back after the League
};

typedef struct {
    GameplayConfig gameplay;
    // The randomizers' seed (world_seed.h). Version 0: a run file from before seeds, played by the trainer ID.
    u32 worldSeed;
    u8 generatorVersion;
    BOOL sharedWorld; // Started from a share code or the daily world, which fix some gameplay options
    NuzlockeRun nuzlocke;
    RunRoamer roamers[RUN_ROAMER_COUNT];
    // multipleRegisteredItems: those after the save's own one (registered_items.c)
    u16 registeredItems[REGISTERED_ITEMS_EXTRA_MAX];
    u8 registeredItemCount;
    u8 snorlax; // enum RunSceneState
    u32 discoveries; // One bit per rare world event.
} RunConfig;

void RunConfig_Init(RunConfig *run, const GameplayConfig *gameplay);
BOOL RunConfig_Parse(const char *text, RunConfig *run);
// NULL for a species that isn't one of the extra roamers
RunRoamer *RunConfig_FindRoamer(RunConfig *run, u16 species);
void RunConfig_Write(SIM_ConfigText *text, const RunConfig *run);
void RunConfig_SidecarPath(const char *savePath, char *out, size_t capacity);
// Reads a save's sidecar; FALSE when there is none or it can't be parsed.
BOOL RunConfig_ReadForSave(const char *savePath, RunConfig *run);

// The game-wide rules file of older versions, read only for saves that have no sidecar yet.
#define RUN_CONFIG_LEGACY_GAMEPLAY_PATH "./gameplay_config.ini"

// The session: the loaded or new save and its run settings.
// Continuing a save loads its sidecar. A save without one starts from the legacy gameplay_config.ini
// if there is one, else the built-in rules, and gets a sidecar on its next save. TRUE if a sidecar was read.
BOOL RunConfig_LoadForSave(const char *savePath);
void RunConfig_Begin(const RunConfig *run, const char *savePath);
// Back at the main menu: no save is loaded, the built-in rules apply again.
void RunConfig_EndSession(void);
BOOL RunConfig_IsActive(void);
// The save's sidecar couldn't be read: the session plays the built-in rules and never writes it.
BOOL RunConfig_IsReadOnly(void);
// Why, as a sentence for the player; NULL when it could be read.
const char *RunConfig_ReadOnlyReason(void);
RunConfig *RunConfig_Get(void);

// Called after the game wrote savePath. Writes the session's sidecar next to it, but only for
// the session's own save (or the autosave alias).
void RunConfig_OnSaveWritten(const char *savePath);
// Autosave writes a temporary copy; its sidecar goes along with it.
void RunConfig_SetSaveAlias(const char *savePath);
BOOL RunConfig_MoveSidecar(const char *fromSavePath, const char *toSavePath);
void RunConfig_RemoveSidecar(const char *savePath);

// Nuzlocke bookkeeping, independent of the game state so the tests can drive it.
BOOL NuzlockeRun_RulesActive(const NuzlockeRun *run);
enum RunAreaState NuzlockeRun_AreaState(const NuzlockeRun *run, u32 area, u16 *species);
// Only an open area changes: a catch marks it caught, anything else failed. TRUE if it changed.
BOOL NuzlockeRun_CloseArea(NuzlockeRun *run, u32 area, BOOL caught, u16 species);
// The same for a wild battle's FieldBattleDTO resultMask.
BOOL NuzlockeRun_RecordBattle(NuzlockeRun *run, u32 area, u32 resultMask, u16 caughtSpecies);
BOOL NuzlockeRun_FindDead(const NuzlockeRun *run, u32 personality, u32 otID, u8 *kind);
BOOL NuzlockeRun_AddDead(NuzlockeRun *run, u32 personality, u32 otID, u8 kind);
u32 NuzlockeRun_CountDead(const NuzlockeRun *run, u8 kind);

// Dupes clause: an open area's encounter is rerolled while its evolution line (base species) was
// already caught, up to NUZLOCKE_REROLL_LIMIT times.
#define NUZLOCKE_REROLL_LIMIT 16
#define NUZLOCKE_FAMILY_BYTES 64 // One bit per base species up to 511
void NuzlockeRun_AddFamily(u8 *families, u16 baseSpecies);
BOOL NuzlockeRun_HasFamily(const u8 *families, u16 baseSpecies);
BOOL NuzlockeRun_ShouldReroll(const NuzlockeRun *run, u32 area, u16 baseSpecies, int tries, const u8 *families);
// The box a dead Pokemon goes to: the last one, else the first with room; -1 when all are full.
int NuzlockeRun_GraveyardBox(const u8 *freeSlots, int boxCount);

#ifdef __cplusplus
}
#endif

#endif
