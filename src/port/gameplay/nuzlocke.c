#include "port/gameplay/nuzlocke.h"

#include <stdio.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/heap.h"
#include "constants/items.h"
#include "generated/text_banks.h"

#include "savedata/save_table.h"

#include "bag.h"
#include "field_overworld_state.h"
#include "location.h"
#include "map_header.h"
#include "message.h"
#include "party.h"
#include "pc_boxes.h"
#include "pokemon.h"
#include "savedata.h"
#include "string_gf.h"

#include "res/text/bank/nuzlocke.h"

typedef struct {
    BOOL counts; // A wild battle in an open area: its result closes the area
    BOOL ballsBlocked; // A wild battle in a used area
    u32 area;
} NuzlockeBattle;

static NuzlockeBattle sBattle;
static u32 sAreaVersion;
static BOOL sFailedScreenPending;
static u8 sFamilies[NUZLOCKE_FAMILY_BYTES];

typedef struct {
    BOOL pending;
    int partyCount;
    u8 boxFilled[MAX_PC_BOXES][MAX_MONS_PER_BOX];
} NuzlockeGift;

static NuzlockeGift sGift;

// pms.narc lookups open a file each; the families rebuild asks for every owned Pokemon.
static u16 Nuzlocke_BaseSpecies(u16 species)
{
    static u16 sCache[NATIONAL_DEX_COUNT + 1];
    if (species == 0 || species > NATIONAL_DEX_COUNT) {
        return species;
    }
    if (sCache[species] == 0) {
        sCache[species] = Pokemon_GetBaseSpeciesFromPersonalData(species);
    }
    return sCache[species];
}

static NuzlockeRun *Nuzlocke_Run(void)
{
    return RunConfig_IsActive() ? &RunConfig_Get()->nuzlocke : NULL;
}

BOOL Nuzlocke_IsActive(void)
{
    NuzlockeRun *run = Nuzlocke_Run();
    return run != NULL && NuzlockeRun_RulesActive(run);
}

static SaveData *Nuzlocke_Save(void)
{
    return SaveData_Ptr();
}

u32 Nuzlocke_CurrentArea(void)
{
    Location *location = FieldOverworldState_GetPlayerLocation(SaveData_GetFieldOverworldState(Nuzlocke_Save()));
    return MapHeader_GetMapLabelTextID(location->mapHeaderID);
}

// First encounters count from the first Poke Ball in the bag (the Route 202 tutorial) on.
static void Nuzlocke_UpdateBalls(NuzlockeRun *run)
{
    if (!run->ballsObtained && Bag_HasItemsInPocket(SaveData_GetBag(Nuzlocke_Save()), POCKET_BALLS)) {
        run->ballsObtained = TRUE;
        sAreaVersion++;
    }
}

enum RunAreaState Nuzlocke_CurrentAreaState(u16 *species)
{
    NuzlockeRun *run = Nuzlocke_Run();
    if (run == NULL) {
        if (species != NULL) {
            *species = 0;
        }
        return RUN_AREA_OPEN;
    }
    return NuzlockeRun_AreaState(run, Nuzlocke_CurrentArea(), species);
}

BOOL Nuzlocke_CurrentAreaCounts(void)
{
    if (!Nuzlocke_IsActive()) {
        return FALSE;
    }
    NuzlockeRun *run = Nuzlocke_Run();
    Nuzlocke_UpdateBalls(run);
    return run->ballsObtained && NuzlockeRun_AreaState(run, Nuzlocke_CurrentArea(), NULL) == RUN_AREA_OPEN;
}

BOOL Nuzlocke_MapCounts(u32 mapHeaderID)
{
    if (!Nuzlocke_IsActive()) {
        return FALSE;
    }
    NuzlockeRun *run = Nuzlocke_Run();
    Nuzlocke_UpdateBalls(run);
    return run->ballsObtained && NuzlockeRun_AreaState(run, MapHeader_GetMapLabelTextID(mapHeaderID), NULL) == RUN_AREA_OPEN;
}

u32 Nuzlocke_AreaVersion(void)
{
    return sAreaVersion;
}

u32 Nuzlocke_DeadCount(void)
{
    NuzlockeRun *run = Nuzlocke_Run();
    return run != NULL ? NuzlockeRun_CountDead(run, RUN_DEAD_FAINTED) : 0;
}

static void Nuzlocke_CloseArea(u32 area, BOOL caught, u16 species)
{
    if (NuzlockeRun_CloseArea(Nuzlocke_Run(), area, caught, species)) {
        sAreaVersion++;
        fprintf(stderr, "[nuzlocke] Area %u: %s %u\n", (unsigned)area, caught ? "caught" : "failed", (unsigned)species);
    }
}

void Nuzlocke_BattleStart(const FieldBattleDTO *dto)
{
    memset(&sBattle, 0, sizeof(sBattle));
    if (!Nuzlocke_IsActive()
        || (dto->battleType & (BATTLE_TYPE_TRAINER | BATTLE_TYPE_LINK | BATTLE_TYPE_FRONTIER | BATTLE_TYPE_PAL_PARK | BATTLE_TYPE_CATCH_TUTORIAL))) {
        return;
    }
    NuzlockeRun *run = Nuzlocke_Run();
    Nuzlocke_UpdateBalls(run);
    if (!run->ballsObtained) {
        return;
    }
    sBattle.area = Nuzlocke_CurrentArea();
    BOOL open = NuzlockeRun_AreaState(run, sBattle.area, NULL) == RUN_AREA_OPEN;
    sBattle.counts = open;
    sBattle.ballsBlocked = !open;
}

BOOL Nuzlocke_BallsBlocked(void)
{
    return sBattle.ballsBlocked && Nuzlocke_IsActive();
}

void Nuzlocke_BattleEnd(const FieldBattleDTO *dto)
{
    NuzlockeBattle battle = sBattle;
    memset(&sBattle, 0, sizeof(sBattle));
    if (!Nuzlocke_IsActive()) {
        return;
    }
    if (battle.counts) {
        u16 species = 0;
        if (dto->resultMask == BATTLE_RESULT_CAPTURED_MON) {
            species = Pokemon_GetValue(Party_GetPokemonBySlotIndex(dto->parties[dto->caughtBattlerIdx], 0), MON_DATA_SPECIES, NULL);
        }
        if (NuzlockeRun_RecordBattle(Nuzlocke_Run(), battle.area, dto->resultMask, species)) {
            sAreaVersion++;
            fprintf(stderr, "[nuzlocke] Area %u: %s %u\n", (unsigned)battle.area, species != 0 ? "caught" : "failed", (unsigned)species);
        }
    }
    // After a loss the whiteout ends the run instead.
    if (CheckPlayerWonBattle(dto->resultMask)) {
        Nuzlocke_CheckParty();
    }
}

static void Nuzlocke_RebuildFamilies(void)
{
    NuzlockeRun *run = Nuzlocke_Run();
    SaveData *save = Nuzlocke_Save();
    memset(sFamilies, 0, sizeof(sFamilies));
    for (u32 area = 0; area < RUN_AREA_COUNT; area++) {
        if (run->areaState[area] == RUN_AREA_CAUGHT && run->areaSpecies[area] != 0 && run->areaSpecies[area] <= NATIONAL_DEX_COUNT) {
            NuzlockeRun_AddFamily(sFamilies, Nuzlocke_BaseSpecies(run->areaSpecies[area]));
        }
    }
    // The starter and anything else the player owns counts as caught too.
    Party *party = SaveData_GetParty(save);
    for (int i = 0; i < Party_GetCurrentCount(party); i++) {
        u16 species = Pokemon_GetValue(Party_GetPokemonBySlotIndex(party, i), MON_DATA_SPECIES, NULL);
        if (species != 0 && species <= NATIONAL_DEX_COUNT) {
            NuzlockeRun_AddFamily(sFamilies, Nuzlocke_BaseSpecies(species));
        }
    }
    PCBoxes *boxes = SaveData_GetPCBoxes(save);
    for (u32 box = 0; box < MAX_PC_BOXES; box++) {
        for (u32 slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
            u16 species = PCBoxes_GetBoxMonData(boxes, box, slot, MON_DATA_SPECIES, NULL);
            if (species != 0 && species <= NATIONAL_DEX_COUNT) {
                NuzlockeRun_AddFamily(sFamilies, Nuzlocke_BaseSpecies(species));
            }
        }
    }
}

BOOL Nuzlocke_ShouldRerollSpecies(u16 species, int tries)
{
    NuzlockeRun *run = Nuzlocke_Run();
    if (run == NULL || !NuzlockeRun_RulesActive(run) || !run->dupes || species == 0 || species > NATIONAL_DEX_COUNT) {
        return FALSE;
    }
    if (tries == 0) {
        Nuzlocke_UpdateBalls(run);
        Nuzlocke_RebuildFamilies();
    }
    return NuzlockeRun_ShouldReroll(run, Nuzlocke_CurrentArea(), Nuzlocke_BaseSpecies(species), tries, sFamilies);
}

// Box 18 becomes the Graveyard; a full one overflows into the first box with room.
static BOOL Nuzlocke_StoreInGraveyard(PCBoxes *boxes, BoxPokemon *boxMon)
{
    u8 freeSlots[MAX_PC_BOXES];
    for (u32 box = 0; box < MAX_PC_BOXES; box++) {
        freeSlots[box] = MAX_MONS_PER_BOX - PCBoxes_CountMonsInBox(boxes, box);
    }
    int box = NuzlockeRun_GraveyardBox(freeSlots, MAX_PC_BOXES);
    if (box < 0 || !PCBoxes_TryStoreBoxMonInBox(boxes, box, boxMon)) {
        return FALSE;
    }
    if (box == MAX_PC_BOXES - 1) {
        MessageLoader *loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_NUZLOCKE, HEAP_ID_FIELD2);
        String *name = MessageLoader_GetNewString(loader, Nuzlocke_Text_GraveyardBox);
        PCBoxes_RenameBox(boxes, box, name);
        String_Free(name);
        MessageLoader_Free(loader);
    }
    return TRUE;
}

void Nuzlocke_CheckParty(void)
{
    if (!Nuzlocke_IsActive()) {
        return;
    }
    NuzlockeRun *run = Nuzlocke_Run();
    SaveData *save = Nuzlocke_Save();
    Party *party = SaveData_GetParty(save);
    PCBoxes *boxes = SaveData_GetPCBoxes(save);
    Nuzlocke_UpdateBalls(run);

    for (int i = Party_GetCurrentCount(party) - 1; i >= 0 && Party_GetCurrentCount(party) > 1; i--) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        u32 personality = Pokemon_GetValue(mon, MON_DATA_PERSONALITY, NULL);
        u32 otID = Pokemon_GetValue(mon, MON_DATA_OT_ID, NULL);
        BOOL fainted = !Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL) && Pokemon_GetValue(mon, MON_DATA_HP, NULL) == 0;
        BOOL flagged = NuzlockeRun_FindDead(run, personality, otID, NULL);
        if (!fainted && !flagged) {
            continue;
        }
        if (!flagged) {
            NuzlockeRun_AddDead(run, personality, otID, RUN_DEAD_FAINTED);
            fprintf(stderr, "[nuzlocke] %08x died\n", (unsigned)personality);
        }
        if (Nuzlocke_StoreInGraveyard(boxes, Pokemon_GetBoxPokemon(mon))) {
            Party_RemovePokemonBySlotIndex(party, i);
        }
    }
}

BOOL Nuzlocke_IsDeadMon(u32 personality, u32 otID)
{
    return Nuzlocke_IsActive() && NuzlockeRun_FindDead(Nuzlocke_Run(), personality, otID, NULL);
}

void Nuzlocke_BeginGift(void)
{
    sGift.pending = FALSE;
    if (!Nuzlocke_IsActive()) {
        return;
    }
    SaveData *save = Nuzlocke_Save();
    PCBoxes *boxes = SaveData_GetPCBoxes(save);
    sGift.pending = TRUE;
    sGift.partyCount = Party_GetCurrentCount(SaveData_GetParty(save));
    for (u32 box = 0; box < MAX_PC_BOXES; box++) {
        for (u32 slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
            sGift.boxFilled[box][slot] = PCBoxes_GetBoxMonData(boxes, box, slot, MON_DATA_SPECIES_EXISTS, NULL) != 0;
        }
    }
}

void Nuzlocke_EndGift(void)
{
    if (!sGift.pending || !Nuzlocke_IsActive()) {
        sGift.pending = FALSE;
        return;
    }
    sGift.pending = FALSE;
    NuzlockeRun *run = Nuzlocke_Run();
    Nuzlocke_UpdateBalls(run);
    if (!run->ballsObtained) {
        return; // The starter
    }

    SaveData *save = Nuzlocke_Save();
    Party *party = SaveData_GetParty(save);
    PCBoxes *boxes = SaveData_GetPCBoxes(save);
    BoxPokemon *boxMon = NULL;
    int giftBox = -1, giftSlot = -1;
    if (Party_GetCurrentCount(party) > sGift.partyCount) {
        boxMon = Pokemon_GetBoxPokemon(Party_GetPokemonBySlotIndex(party, Party_GetCurrentCount(party) - 1));
    } else {
        for (u32 box = 0; box < MAX_PC_BOXES && boxMon == NULL; box++) {
            for (u32 slot = 0; slot < MAX_MONS_PER_BOX; slot++) {
                if (!sGift.boxFilled[box][slot] && PCBoxes_GetBoxMonData(boxes, box, slot, MON_DATA_SPECIES_EXISTS, NULL)) {
                    boxMon = PCBoxes_GetBoxMonAt(boxes, box, slot);
                    giftBox = box;
                    giftSlot = slot;
                    break;
                }
            }
        }
    }
    if (boxMon == NULL) {
        return; // Nothing was handed over
    }

    u32 area = Nuzlocke_CurrentArea();
    if (NuzlockeRun_AreaState(run, area, NULL) == RUN_AREA_OPEN) {
        Nuzlocke_CloseArea(area, TRUE, BoxPokemon_GetValue(boxMon, MON_DATA_SPECIES, NULL));
        return;
    }

    // Still handed over so the script goes on; it just can't be used.
    NuzlockeRun_AddDead(run, BoxPokemon_GetValue(boxMon, MON_DATA_PERSONALITY, NULL), BoxPokemon_GetValue(boxMon, MON_DATA_OT_ID, NULL), RUN_DEAD_INELIGIBLE);
    fprintf(stderr, "[nuzlocke] Gift in used area %u is ineligible\n", (unsigned)area);
    if (giftBox >= 0 && giftBox != MAX_PC_BOXES - 1) {
        BoxPokemon copy = *boxMon;
        PCBoxes_InitBoxMonAt(boxes, giftBox, giftSlot);
        if (!Nuzlocke_StoreInGraveyard(boxes, &copy)) {
            PCBoxes_TryStoreBoxMonAt(boxes, giftBox, giftSlot, &copy);
        }
    }
    // A party gift moves on the next step, after the script's nickname prompt.
}

void Nuzlocke_OnBlackOut(void)
{
    if (!Nuzlocke_IsActive()) {
        return;
    }
    Nuzlocke_Run()->failed = TRUE;
    sFailedScreenPending = TRUE;
    sAreaVersion++;
    fprintf(stderr, "[nuzlocke] Run failed\n");
}

BOOL Nuzlocke_TakeFailedScreen(void)
{
    BOOL pending = sFailedScreenPending;
    sFailedScreenPending = FALSE;
    return pending;
}
