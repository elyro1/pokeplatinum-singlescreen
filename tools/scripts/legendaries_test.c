// Drives legendaries.c with a fake save for test_legendaries.py.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/legendaries.c"

static u8 sFlags[NUM_FLAGS];
static u16 sVars[0x10000];
static BOOL sPostgame;
static BOOL sCaught[NATIONAL_DEX_COUNT + 1];
static BOOL sItems[MAX_ITEMS];
static u32 sActivated; // Bit per roaming slot
static Location sLocation;
static FieldSystem sFieldSystem;
static GameplayConfig *sConfig;

BOOL FieldSystem_CheckFlag(FieldSystem *fieldSystem, u16 flag)
{
    return sFlags[flag];
}
void FieldSystem_SetFlag(FieldSystem *fieldSystem, u16 flag)
{
    sFlags[flag] = TRUE;
}
void FieldSystem_ClearFlag(FieldSystem *fieldSystem, u16 flag)
{
    sFlags[flag] = FALSE;
}
void VarsFlags_ClearFlag(VarsFlags *varsFlags, u16 flag)
{
    sFlags[flag] = FALSE;
}
u16 *FieldSystem_GetVarPointer(FieldSystem *fieldSystem, u16 var)
{
    return &sVars[var];
}
u16 FieldSystem_TryGetVar(FieldSystem *fieldSystem, u16 var)
{
    return sVars[var];
}
VarsFlags *SaveData_GetVarsFlags(SaveData *saveData)
{
    return NULL;
}
Pokedex *SaveData_GetPokedex(SaveData *saveData)
{
    return NULL;
}
Bag *SaveData_GetBag(SaveData *saveData)
{
    return NULL;
}
BOOL SystemFlag_CheckGameCompleted(VarsFlags *varsFlags)
{
    return sPostgame;
}
BOOL Pokedex_IsNationalDexObtained(const Pokedex *pokedex)
{
    return sPostgame;
}
BOOL Pokedex_HasCaughtSpecies(const Pokedex *pokedex, u16 species)
{
    return sCaught[species];
}
BOOL Bag_CanRemoveItem(Bag *bag, u16 item, u16 count, enum HeapID heapID)
{
    return sItems[item];
}
void RoamingPokemon_ActivateSlot(SaveData *saveData, const u8 slot)
{
    sActivated |= 1u << slot;
}
MapObject *MapObjMan_LocalMapObjByIndex(const MapObjectManager *manager, int index)
{
    return NULL;
}
void MapObject_SetFlagAndDeleteObject(MapObject *object)
{
    assert(0);
}
BOOL CheckPlayerWonBattle(u32 result)
{
    return result != BATTLE_RESULT_LOSE && result != BATTLE_RESULT_DRAW;
}

static void Reset(void)
{
    RunConfig run;
    GameplayConfig config;
    memset(sFlags, 0, sizeof(sFlags));
    memset(sVars, 0, sizeof(sVars));
    memset(sCaught, 0, sizeof(sCaught));
    memset(sItems, 0, sizeof(sItems));
    sActivated = 0;
    sPostgame = TRUE;
    GameplayConfig_LoadPreset(&config, GAMEPLAY_PRESET_SINGLE_SCREEN_MOD);
    RunConfig_Init(&run, &config);
    RunConfig_Begin(&run, "save1.bin");
    sConfig = GameplayConfig_Get();
    sFieldSystem.location = &sLocation;
    sLocation.mapHeaderID = 1;
}

static void TestItems(void)
{
    FieldSystem *field = &sFieldSystem;
    Reset();
    assert(Legendaries_IsEventUnlocked(DISTRIBUTION_EVENT_DARKRAI) && Legendaries_IsEventUnlocked(DISTRIBUTION_EVENT_ARCEUS));
    assert(!Legendaries_IsEventUnlocked(DISTRIBUTION_EVENT_ROTOM));

    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_MEMBER_CARD));
    sFlags[FLAG_WOKE_UP_CANALAVE_CITY_SAILOR_ELDRITCH_HOUSE_LITTLE_BOY] = TRUE;
    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_MEMBER_CARD));
    sItems[ITEM_MEMBER_CARD] = TRUE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_MEMBER_CARD));

    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_OAKS_LETTER));
    sPostgame = FALSE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_OAKS_LETTER));
    sPostgame = TRUE;
    sFlags[FLAG_CAUGHT_SHAYMIN] = TRUE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_OAKS_LETTER));

    sFlags[FLAG_CAUGHT_DIALGA] = sFlags[FLAG_CAUGHT_PALKIA] = TRUE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_AZURE_FLUTE));
    sFlags[FLAG_CAUGHT_GIRATINA] = TRUE;
    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_AZURE_FLUTE));
    sConfig->mythicalEvents = FALSE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_AZURE_FLUTE) && !Legendaries_IsEventUnlocked(DISTRIBUTION_EVENT_ARCEUS));
}

static void TestBrainGifts(void)
{
    FieldSystem *field = &sFieldSystem;
    Reset();
    assert(Legendaries_NextBrainGift(field, FALSE) == SPECIES_NONE);
    sVars[VAR_BATTLE_HALL_PRINT_STATE] = 3; // Earned, not handed over yet
    sVars[VAR_BATTLE_CASTLE_PRINT_STATE] = 4;
    sVars[VAR_BATTLE_TOWER_PRINT_STATE] = 2;
    assert(Legendaries_NextBrainGift(field, FALSE) == SPECIES_MANAPHY);
    assert(Legendaries_NextBrainGift(field, TRUE) == SPECIES_NONE);
    sLocation.mapHeaderID = MAP_HEADER_BATTLE_CASTLE;
    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_BRAIN_GIFT_HERE));
    sFlags[FLAG_RECEIVED_BRAIN_GIFT_MANAPHY] = TRUE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_BRAIN_GIFT));
    sFlags[FLAG_RECEIVED_BRAIN_GIFT_MANAPHY] = FALSE;
    sConfig->frontierBrainMythicals = FALSE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_BRAIN_GIFT));
}

static void EndWave(int first, int last)
{
    for (int slot = first; slot <= last; slot++) {
        RunRoamer *roamer = &RunConfig_Get()->roamers[slot - ROAMING_SLOT_MAX];
        assert(roamer->state == RUN_ROAMER_ROAMING);
        roamer->state = RUN_ROAMER_CAUGHT;
    }
}

static void TestRoamers(void)
{
    FieldSystem *field = &sFieldSystem;
    const u32 beasts = 1u << ROAMING_SLOT_RAIKOU | 1u << ROAMING_SLOT_ENTEI | 1u << ROAMING_SLOT_SUICUNE;
    const u32 latis = 1u << ROAMING_SLOT_LATIAS | 1u << ROAMING_SLOT_LATIOS;
    Reset();
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_NONE && sActivated == 0); // No birds yet
    sFlags[FLAG_ACTIVATED_ROAMING_LEGENDARY_BIRDS] = TRUE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS)); // The birds roam

    sVars[VAR_ROAMING_MOLTRES_STATE] = sVars[VAR_ROAMING_ZAPDOS_STATE] = ROAMER_STATE_CAPTURED;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS));
    sVars[VAR_ROAMING_ARTICUNO_STATE] = ROAMER_STATE_CAPTURED;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS)); // Oak congratulates first
    sFlags[FLAG_CAUGHT_ROAMING_LEGENDARY_BIRDS] = TRUE;
    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS));
    sFlags[FLAG_CAUGHT_ROAMING_LEGENDARY_BIRDS] = FALSE;

    // A defeated bird ends the wave too; one that's back is sent out along with the beasts.
    sVars[VAR_ROAMING_ARTICUNO_STATE] = ROAMER_STATE_RESET;
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_BEASTS);
    assert(sActivated == (beasts | 1u << ROAMING_SLOT_ARTICUNO) && sVars[VAR_ROAMING_ARTICUNO_STATE] == ROAMER_STATE_ROAMING);
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_NONE);

    // Entei is defeated, the others caught: next wave. After the League it returns.
    sActivated = 0;
    Legendaries_SetRoamerState(SPECIES_RAIKOU, ROAMER_STATE_CAPTURED);
    Legendaries_SetRoamerState(SPECIES_ENTEI, ROAMER_STATE_DEFEATED);
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_NONE);
    Legendaries_SetRoamerState(SPECIES_SUICUNE, ROAMER_STATE_CAPTURED);
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_LATIS && sActivated == latis);
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_NONE);
    Legendaries_OnLeagueCleared(NULL);
    sActivated = 0;
    assert(Legendaries_SendOutRoamers(field) == ROAMERS_RETURN && sActivated == 1u << ROAMING_SLOT_ENTEI);
    Legendaries_SetRoamerState(SPECIES_ENTEI, ROAMER_STATE_CAPTURED);
    EndWave(ROAMING_SLOT_LATIAS, ROAMING_SLOT_LATIOS);
    Legendaries_OnLeagueCleared(NULL);
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS));

    // Snorlax comes back too, unless it was caught.
    RunConfig_Get()->snorlax = RUN_SCENE_DEFEATED;
    Legendaries_OnLeagueCleared(NULL);
    assert(RunConfig_Get()->snorlax == RUN_SCENE_WAITING);
    RunConfig_Get()->snorlax = RUN_SCENE_CAUGHT;
    Legendaries_OnLeagueCleared(NULL);
    assert(RunConfig_Get()->snorlax == RUN_SCENE_CAUGHT);

    RunConfig_Get()->roamers[0].state = RUN_ROAMER_RESET;
    assert(Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS));
    sConfig->extraRoamers = FALSE;
    assert(!Legendaries_CheckEvent(field, LEGENDARY_EVENT_ROAMERS));
}

static BOOL IsOut(u16 mapHeaderID)
{
    sLocation.mapHeaderID = mapHeaderID;
    sFlags[FLAG_HIDE_HIDDEN_LEGENDARY] = 2;
    Legendaries_OnInitScript(&sFieldSystem, INIT_SCRIPT_ON_TRANSITION);
    assert(sFlags[FLAG_HIDE_HIDDEN_LEGENDARY] != 2);
    return !sFlags[FLAG_HIDE_HIDDEN_LEGENDARY];
}

static void TestHidden(void)
{
    FieldSystem *field = &sFieldSystem;
    Reset();
    assert(IsOut(MAP_HEADER_MT_CORONET_B1F) && IsOut(MAP_HEADER_VICTORY_ROAD_1F_ROOM_3));
    assert(!IsOut(MAP_HEADER_ROUTE_220) && !IsOut(MAP_HEADER_ROUTE_209_LOST_TOWER_5F) && !IsOut(MAP_HEADER_SPEAR_PILLAR));
    sCaught[SPECIES_ARTICUNO] = sCaught[SPECIES_ZAPDOS] = TRUE;
    assert(!IsOut(MAP_HEADER_ROUTE_220));
    sCaught[SPECIES_MOLTRES] = TRUE;
    assert(IsOut(MAP_HEADER_ROUTE_220));
    sCaught[SPECIES_RAIKOU] = sCaught[SPECIES_ENTEI] = sCaught[SPECIES_SUICUNE] = TRUE;
    assert(IsOut(MAP_HEADER_ROUTE_209_LOST_TOWER_5F));
    sCaught[SPECIES_SUICUNE] = FALSE;
    assert(!IsOut(MAP_HEADER_ROUTE_209_LOST_TOWER_5F));
    sConfig->extraRoamers = FALSE; // The beasts don't exist then
    assert(IsOut(MAP_HEADER_ROUTE_209_LOST_TOWER_5F));

    // Heatran traded in doesn't open its room for Groudon.
    sCaught[SPECIES_HEATRAN] = TRUE;
    assert(!IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));
    sFlags[FLAG_CAUGHT_HEATRAN] = TRUE;
    assert(IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));
    assert(Legendaries_HiddenSpecies(field) == SPECIES_GROUDON);

    // Losing leaves it there; caught is for good; defeated until the League.
    assert(Legendaries_FinishHiddenBattle(field, BATTLE_RESULT_LOSE) == HIDDEN_LEGENDARY_LOST && IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));
    assert(Legendaries_FinishHiddenBattle(field, BATTLE_RESULT_PLAYER_FLED) == HIDDEN_LEGENDARY_GONE && !IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));
    Legendaries_OnLeagueCleared(NULL);
    assert(IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));
    assert(Legendaries_FinishHiddenBattle(field, BATTLE_RESULT_CAPTURED_MON) == HIDDEN_LEGENDARY_CAUGHT);
    Legendaries_OnLeagueCleared(NULL);
    assert(!IsOut(MAP_HEADER_STARK_MOUNTAIN_ROOM_3));

    sCaught[SPECIES_GROUDON] = sCaught[SPECIES_KYOGRE] = TRUE;
    assert(IsOut(MAP_HEADER_SPEAR_PILLAR));
    sConfig->hiddenLegendaries = FALSE;
    assert(!IsOut(MAP_HEADER_SPEAR_PILLAR) && !IsOut(MAP_HEADER_MT_CORONET_B1F));
    sConfig->hiddenLegendaries = TRUE;
    sPostgame = FALSE;
    assert(!IsOut(MAP_HEADER_MT_CORONET_B1F));
}

int main(void)
{
    TestItems();
    TestBrainGifts();
    TestRoamers();
    TestHidden();
    puts("Legendaries: key items, Frontier Brain gifts, roamer waves and hidden legendaries checked.");
    return 0;
}
