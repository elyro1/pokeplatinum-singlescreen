#include "port/gameplay/legendaries.h"

#include <nitro.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/init_script_types.h"
#include "constants/items.h"
#include "constants/roamer_states.h"
#include "constants/species.h"
#include "generated/map_headers.h"
#include "generated/vars_flags.h"

#include "field/field_system.h"
#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/run_config.h"
#include "savedata/save_table.h"

#include "bag.h"
#include "encounter.h"
#include "field_battle_data_transfer.h"
#include "field_task.h"
#include "heap.h"
#include "map_header.h"
#include "map_object.h"
#include "party.h"
#include "pc_boxes.h"
#include "pokedex.h"
#include "pokemon.h"
#include "roaming_pokemon.h"
#include "save_catchrecords.h"
#include "save_player.h"
#include "script_manager.h"
#include "system_flags.h"
#include "trainer_info.h"
#include "vars_flags.h"

#define BRAIN_GIFT_LEVEL 50
#define GOLD_PRINT_GIVEN 4 // VAR_BATTLE_*_PRINT_STATE
#define NO_OBJECT        0xFFFF

typedef struct {
    u16 species;
    u16 printStateVar;
    u16 receivedFlag;
    u16 mapHeaderID;
} BrainGift;

static const BrainGift sBrainGifts[] = {
    { SPECIES_MEW, VAR_BATTLE_TOWER_PRINT_STATE, FLAG_RECEIVED_BRAIN_GIFT_MEW, MAP_HEADER_BATTLE_TOWER },
    { SPECIES_CELEBI, VAR_BATTLE_HALL_PRINT_STATE, FLAG_RECEIVED_BRAIN_GIFT_CELEBI, MAP_HEADER_BATTLE_HALL },
    { SPECIES_JIRACHI, VAR_BATTLE_ARCADE_PRINT_STATE, FLAG_RECEIVED_BRAIN_GIFT_JIRACHI, MAP_HEADER_BATTLE_ARCADE },
    { SPECIES_DEOXYS, VAR_BATTLE_FACTORY_PRINT_STATE, FLAG_RECEIVED_BRAIN_GIFT_DEOXYS, MAP_HEADER_BATTLE_FACTORY },
    { SPECIES_MANAPHY, VAR_BATTLE_CASTLE_PRINT_STATE, FLAG_RECEIVED_BRAIN_GIFT_MANAPHY, MAP_HEADER_BATTLE_CASTLE },
};

typedef struct {
    u16 species;
    u16 mapHeaderID;
    u16 caughtFlag;
    u16 defeatedFlag;
    u16 required[3]; // Species to have caught first
    BOOL requiresRoamers; // Those species only appear with extraRoamers
    u16 requiredFlag;
} HiddenLegendary;

static const HiddenLegendary sHiddenLegendaries[] = {
    { SPECIES_LUGIA, MAP_HEADER_ROUTE_220, FLAG_CAUGHT_LUGIA, FLAG_DEFEATED_LUGIA, { SPECIES_ARTICUNO, SPECIES_ZAPDOS, SPECIES_MOLTRES }, FALSE },
    { SPECIES_HO_OH, MAP_HEADER_ROUTE_209_LOST_TOWER_5F, FLAG_CAUGHT_HO_OH, FLAG_DEFEATED_HO_OH, { SPECIES_RAIKOU, SPECIES_ENTEI, SPECIES_SUICUNE }, TRUE },
    { SPECIES_GROUDON, MAP_HEADER_STARK_MOUNTAIN_ROOM_3, FLAG_CAUGHT_GROUDON, FLAG_DEFEATED_GROUDON, { SPECIES_NONE }, FALSE, FLAG_CAUGHT_HEATRAN },
    { SPECIES_KYOGRE, MAP_HEADER_MT_CORONET_B1F, FLAG_CAUGHT_KYOGRE, FLAG_DEFEATED_KYOGRE, { SPECIES_NONE }, FALSE },
    { SPECIES_RAYQUAZA, MAP_HEADER_SPEAR_PILLAR, FLAG_CAUGHT_RAYQUAZA, FLAG_DEFEATED_RAYQUAZA, { SPECIES_GROUDON, SPECIES_KYOGRE }, FALSE },
    { SPECIES_MEWTWO, MAP_HEADER_VICTORY_ROAD_1F_ROOM_3, FLAG_CAUGHT_MEWTWO, FLAG_DEFEATED_MEWTWO, { SPECIES_NONE }, FALSE },
};

// The object to remove once the field is back from its battle, so it isn't seen again before the script goes on
static u16 sBattledObject = NO_OBJECT;

static BOOL IsPostgame(SaveData *saveData)
{
    return SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(saveData))
        && Pokedex_IsNationalDexObtained(SaveData_GetPokedex(saveData));
}

static BOOL HasItem(FieldSystem *fieldSystem, u16 item)
{
    return Bag_CanRemoveItem(SaveData_GetBag(fieldSystem->saveData), item, 1, HEAP_ID_FIELD2);
}

BOOL Legendaries_IsEventUnlocked(enum DistributionEvent eventID)
{
    return GameplayConfig_Get()->mythicalEvents && (eventID == DISTRIBUTION_EVENT_DARKRAI || eventID == DISTRIBUTION_EVENT_SHAYMIN || eventID == DISTRIBUTION_EVENT_ARCEUS);
}

static BOOL AnyRoamer(int first, int last, u8 state)
{
    for (int slot = first; slot <= last; slot++) {
        if (RunConfig_Get()->roamers[slot - ROAMING_SLOT_MAX].state == state) {
            return TRUE;
        }
    }
    return FALSE;
}

static const u16 sBirdStateVars[] = { VAR_ROAMING_MOLTRES_STATE, VAR_ROAMING_ZAPDOS_STATE, VAR_ROAMING_ARTICUNO_STATE };
static const u8 sBirdSlots[] = { ROAMING_SLOT_MOLTRES, ROAMING_SLOT_ZAPDOS, ROAMING_SLOT_ARTICUNO };

static u32 CountBirds(FieldSystem *fieldSystem, u16 state)
{
    u32 count = 0;
    for (u32 i = 0; i < NELEMS(sBirdStateVars); i++) {
        count += FieldSystem_TryGetVar(fieldSystem, sBirdStateVars[i]) == state;
    }
    return count;
}

// A wave is over once each of its roamers was caught or defeated.
static u32 DueRoamers(FieldSystem *fieldSystem)
{
    if (!GameplayConfig_Get()->extraRoamers || !FieldSystem_CheckFlag(fieldSystem, FLAG_ACTIVATED_ROAMING_LEGENDARY_BIRDS)) {
        return ROAMERS_NONE;
    }
    if (AnyRoamer(ROAMING_SLOT_RAIKOU, ROAMING_SLOT_SUICUNE, RUN_ROAMER_WAITING)) {
        if (CountBirds(fieldSystem, ROAMER_STATE_ROAMING) == 0) {
            return ROAMERS_BEASTS;
        }
    } else if (AnyRoamer(ROAMING_SLOT_LATIAS, ROAMING_SLOT_LATIOS, RUN_ROAMER_WAITING)
        && !AnyRoamer(ROAMING_SLOT_RAIKOU, ROAMING_SLOT_SUICUNE, RUN_ROAMER_ROAMING)) {
        return ROAMERS_LATIS;
    }
    return AnyRoamer(ROAMING_SLOT_RAIKOU, ROAMING_SLOT_LATIOS, RUN_ROAMER_RESET) ? ROAMERS_RETURN : ROAMERS_NONE;
}

BOOL Legendaries_CheckEvent(FieldSystem *fieldSystem, u32 event)
{
    const GameplayConfig *config = GameplayConfig_Get();
    BOOL items = config->mythicalEvents && IsPostgame(fieldSystem->saveData);

    switch (event) {
    case LEGENDARY_EVENT_MEMBER_CARD:
        return items && FieldSystem_CheckFlag(fieldSystem, FLAG_WOKE_UP_CANALAVE_CITY_SAILOR_ELDRITCH_HOUSE_LITTLE_BOY)
            && !FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_DARKRAI) && !HasItem(fieldSystem, ITEM_MEMBER_CARD);
    case LEGENDARY_EVENT_OAKS_LETTER:
        return items && !FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_SHAYMIN) && !HasItem(fieldSystem, ITEM_OAKS_LETTER);
    case LEGENDARY_EVENT_AZURE_FLUTE:
        return items && FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_DIALGA) && FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_PALKIA)
            && FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_GIRATINA) && !FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_ARCEUS)
            && !HasItem(fieldSystem, ITEM_AZURE_FLUTE);
    case LEGENDARY_EVENT_BRAIN_GIFT:
    case LEGENDARY_EVENT_BRAIN_GIFT_HERE:
        return Legendaries_NextBrainGift(fieldSystem, event == LEGENDARY_EVENT_BRAIN_GIFT_HERE) != SPECIES_NONE;
    case LEGENDARY_EVENT_ROAMERS:
        // Oak first has his say about three caught birds, and asks again after it.
        if (CountBirds(fieldSystem, ROAMER_STATE_CAPTURED) == NELEMS(sBirdStateVars)
            && !FieldSystem_CheckFlag(fieldSystem, FLAG_CAUGHT_ROAMING_LEGENDARY_BIRDS)) {
            return FALSE;
        }
        return DueRoamers(fieldSystem) != ROAMERS_NONE;
    }
    return FALSE;
}

u16 Legendaries_NextBrainGift(FieldSystem *fieldSystem, BOOL hereOnly)
{
    if (!GameplayConfig_Get()->frontierBrainMythicals) {
        return SPECIES_NONE;
    }
    for (u32 i = 0; i < NELEMS(sBrainGifts); i++) {
        const BrainGift *gift = &sBrainGifts[i];
        if ((!hereOnly || gift->mapHeaderID == fieldSystem->location->mapHeaderID)
            && FieldSystem_TryGetVar(fieldSystem, gift->printStateVar) == GOLD_PRINT_GIVEN
            && !FieldSystem_CheckFlag(fieldSystem, gift->receivedFlag)) {
            return gift->species;
        }
    }
    return SPECIES_NONE;
}

u32 Legendaries_GiveBrainGift(FieldSystem *fieldSystem, u16 species)
{
    SaveData *saveData = fieldSystem->saveData;
    TrainerInfo *trainerInfo = SaveData_GetTrainerInfo(saveData);
    const BrainGift *gift = NULL;

    for (u32 i = 0; i < NELEMS(sBrainGifts); i++) {
        if (sBrainGifts[i].species == species) {
            gift = &sBrainGifts[i];
        }
    }
    if (gift == NULL) {
        GF_ASSERT(FALSE);
        return BRAIN_GIFT_NO_ROOM;
    }

    Pokemon *mon = Pokemon_New(HEAP_ID_FIELD2);
    u8 fateful = TRUE; // As from an event distribution
    Pokemon_Init(mon);
    Pokemon_InitWith(mon, species, BRAIN_GIFT_LEVEL, INIT_IVS_RANDOM, FALSE, 0, OTID_NOT_SET, 0);
    Pokemon_SetCatchData(mon, trainerInfo, ITEM_POKE_BALL, MapHeader_GetMapLabelTextID(fieldSystem->location->mapHeaderID), TERRAIN_MAX, HEAP_ID_FIELD2);
    Pokemon_ApplyShinyRolls(mon, TrainerInfo_ID(trainerInfo));
    Pokemon_SetValue(mon, MON_DATA_FATEFUL_ENCOUNTER, &fateful);

    u32 result = BRAIN_GIFT_NO_ROOM;
    if (Party_AddPokemon(SaveData_GetParty(saveData), mon)) {
        result = BRAIN_GIFT_TO_PARTY;
    } else if (PCBoxes_TryStoreBoxMon(SaveData_GetPCBoxes(saveData), Pokemon_GetBoxPokemon(mon))) {
        result = BRAIN_GIFT_TO_PC;
    }
    if (result != BRAIN_GIFT_NO_ROOM) {
        SaveData_UpdateCatchRecords(saveData, mon);
        FieldSystem_SetFlag(fieldSystem, gift->receivedFlag);
    }

    Heap_Free(mon);
    return result;
}

u32 Legendaries_SendOutRoamers(FieldSystem *fieldSystem)
{
    u32 due = DueRoamers(fieldSystem);
    if (due == ROAMERS_NONE) {
        return due;
    }

    for (int slot = ROAMING_SLOT_RAIKOU; slot <= ROAMING_SLOT_LATIOS; slot++) {
        RunRoamer *extra = &RunConfig_Get()->roamers[slot - ROAMING_SLOT_MAX];
        BOOL starts = slot <= ROAMING_SLOT_SUICUNE ? due == ROAMERS_BEASTS : due == ROAMERS_LATIS;
        if (extra->state == RUN_ROAMER_RESET || (extra->state == RUN_ROAMER_WAITING && starts)) {
            extra->state = RUN_ROAMER_ROAMING;
            RoamingPokemon_ActivateSlot(fieldSystem->saveData, slot);
        }
    }
    // Oak's own script would bring the birds back, but only the next time he's asked.
    for (u32 i = 0; i < NELEMS(sBirdStateVars); i++) {
        u16 *state = FieldSystem_GetVarPointer(fieldSystem, sBirdStateVars[i]);
        if (*state == ROAMER_STATE_RESET) {
            *state = ROAMER_STATE_ROAMING;
            RoamingPokemon_ActivateSlot(fieldSystem->saveData, sBirdSlots[i]);
        }
    }
    return due;
}

void Legendaries_SetRoamerState(u16 species, u16 state)
{
    RunRoamer *extra = RunConfig_FindRoamer(RunConfig_Get(), species);
    if (extra == NULL) {
        return;
    }
    if (state == ROAMER_STATE_CAPTURED) {
        extra->state = RUN_ROAMER_CAUGHT;
    } else if (state == ROAMER_STATE_DEFEATED) {
        extra->state = RUN_ROAMER_DEFEATED;
    }
}

static const HiddenLegendary *HiddenLegendaryHere(FieldSystem *fieldSystem)
{
    for (u32 i = 0; i < NELEMS(sHiddenLegendaries); i++) {
        if (sHiddenLegendaries[i].mapHeaderID == fieldSystem->location->mapHeaderID) {
            return &sHiddenLegendaries[i];
        }
    }
    return NULL;
}

static BOOL IsHiddenLegendaryOut(FieldSystem *fieldSystem, const HiddenLegendary *legendary)
{
    const GameplayConfig *config = GameplayConfig_Get();
    if (!config->hiddenLegendaries || !IsPostgame(fieldSystem->saveData)
        || FieldSystem_CheckFlag(fieldSystem, legendary->caughtFlag) || FieldSystem_CheckFlag(fieldSystem, legendary->defeatedFlag)) {
        return FALSE;
    }
    // Heatran stands where Groudon does, so only the one from there counts.
    if (legendary->requiredFlag != 0 && !FieldSystem_CheckFlag(fieldSystem, legendary->requiredFlag)) {
        return FALSE;
    }
    if (legendary->requiresRoamers && !config->extraRoamers) {
        return TRUE;
    }
    const Pokedex *pokedex = SaveData_GetPokedex(fieldSystem->saveData);
    for (u32 i = 0; i < NELEMS(legendary->required); i++) {
        if (legendary->required[i] != SPECIES_NONE && !Pokedex_HasCaughtSpecies(pokedex, legendary->required[i])) {
            return FALSE;
        }
    }
    return TRUE;
}

u16 Legendaries_HiddenSpecies(FieldSystem *fieldSystem)
{
    const HiddenLegendary *legendary = HiddenLegendaryHere(fieldSystem);
    return legendary != NULL ? legendary->species : SPECIES_NONE;
}

void Legendaries_StartHiddenBattle(FieldTask *task, u16 localID, u8 level, int *resultMask)
{
    sBattledObject = localID;
    Encounter_NewVsSpeciesAtLevel(task, Legendaries_HiddenSpecies(FieldTask_GetFieldSystem(task)), level, resultMask, TRUE);
}

u32 Legendaries_FinishHiddenBattle(FieldSystem *fieldSystem, int resultMask)
{
    const HiddenLegendary *legendary = HiddenLegendaryHere(fieldSystem);
    sBattledObject = NO_OBJECT;
    if (legendary == NULL || !CheckPlayerWonBattle(resultMask)) {
        return HIDDEN_LEGENDARY_LOST;
    }
    if (resultMask == BATTLE_RESULT_CAPTURED_MON) {
        FieldSystem_SetFlag(fieldSystem, legendary->caughtFlag);
        return HIDDEN_LEGENDARY_CAUGHT;
    }
    FieldSystem_SetFlag(fieldSystem, legendary->defeatedFlag);
    return HIDDEN_LEGENDARY_GONE;
}

void Legendaries_OnInitScript(FieldSystem *fieldSystem, u8 initScriptType)
{
    if (initScriptType == INIT_SCRIPT_ON_TRANSITION) {
        const HiddenLegendary *legendary = HiddenLegendaryHere(fieldSystem);
        sBattledObject = NO_OBJECT;
        if (legendary != NULL) {
            // One flag for all six: no two are on the same map, and it's set anew on entering each.
            if (IsHiddenLegendaryOut(fieldSystem, legendary)) {
                FieldSystem_ClearFlag(fieldSystem, FLAG_HIDE_HIDDEN_LEGENDARY);
            } else {
                FieldSystem_SetFlag(fieldSystem, FLAG_HIDE_HIDDEN_LEGENDARY);
            }
        }
    } else if (initScriptType == INIT_SCRIPT_ON_LOAD && sBattledObject != NO_OBJECT) {
        MapObject *object = MapObjMan_LocalMapObjByIndex(fieldSystem->mapObjMan, sBattledObject);
        sBattledObject = NO_OBJECT;
        if (object != NULL) {
            MapObject_SetFlagAndDeleteObject(object);
        }
    }
}

void Legendaries_OnLeagueCleared(SaveData *saveData)
{
    if (RunConfig_Get()->snorlax == RUN_SCENE_DEFEATED) {
        RunConfig_Get()->snorlax = RUN_SCENE_WAITING;
    }
    VarsFlags *varsFlags = SaveData_GetVarsFlags(saveData);
    for (u32 i = 0; i < NELEMS(sHiddenLegendaries); i++) {
        VarsFlags_ClearFlag(varsFlags, sHiddenLegendaries[i].defeatedFlag);
    }
    for (int i = 0; i < RUN_ROAMER_COUNT; i++) {
        RunRoamer *extra = &RunConfig_Get()->roamers[i];
        if (extra->state == RUN_ROAMER_DEFEATED) {
            extra->state = RUN_ROAMER_RESET;
        }
    }
}
