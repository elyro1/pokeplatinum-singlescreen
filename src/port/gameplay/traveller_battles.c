#include "port/gameplay/traveller_battles.h"

#include <stdlib.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/items.h"
#include "constants/pokemon.h"
#include "generated/ai_flags.h"
#include "generated/game_records.h"
#include "generated/genders.h"
#include "generated/moves.h"
#include "generated/species.h"
#include "generated/text_banks.h"

#include "field/field_system.h"
#include "struct_defs/trainer_data.h"

#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/level_cap.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/trainer_moves.h"
#include "port/gameplay/trainer_randomizer.h"
#include "port/gameplay/traveller_cast.h"

#include "charcode_util.h"
#include "game_records.h"
#include "heap.h"
#include "math_util.h"
#include "message.h"
#include "narc.h"
#include "pokemon.h"
#include "rtc.h"
#include "save_player.h"
#include "savedata.h"
#include "system_data.h"
#include "system_flags.h"
#include "trainer_data.h"
#include "trainer_info.h"
#include "unk_02054884.h"
#include "vars_flags.h"

#define WISH_ODDS       3 // One in so many wants to battle
#define LEGENDARY_ODDS  5 // One in so many trips
#define GIFT_ODDS       4
#define PEOPLE_MAX      96

// Badges from which they get smarter; veterans are always ahead.
#define STRONG_MOVES_FROM         7
#define VETERAN_STRONG_MOVES_FROM 3
#define EVAL_ATTACK_FROM          2
#define EXPERT_FROM               6
#define ITEM_FROM                 5 // A veteran's strongest holds a berry.

#define IV_BASE         6
#define IV_VETERAN_BASE 12
#define IV_PER_BADGE    1

typedef struct TravellerOpponent {
    int person;
    u32 roll;
    u16 defeatMessage;
    int badges;
    int size;
    TravellerMon mons[MAX_PARTY_SIZE];
} TravellerOpponent;

static TravellerOpponent sOpponent = { .person = TRAVELLER_NOBODY };
static s32 sBeatenOn[PEOPLE_MAX]; // Day, counted from 1
static u32 sBattlesFought;

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

static s32 Today(FieldSystem *field)
{
    return RTC_ConvertDateToDay(&SaveData_GetGameTime(field->saveData)->date) + 1;
}

static void GetProgress(FieldSystem *field, TravellerProgress *progress)
{
    const Party *party = SaveData_GetParty(field->saveData);
    int count = 0, sum = 0;

    *progress = (TravellerProgress) {
        .badges = TrainerInfo_BadgeCount(SaveData_GetTrainerInfo(field->saveData)),
        .champion = SystemFlag_CheckGameCompleted(SaveData_GetVarsFlags(field->saveData)),
    };
    for (int i = 0; i < Party_GetCurrentCount(party); i++) {
        Pokemon *mon = Party_GetPokemonBySlotIndex(party, i);
        if (!Pokemon_GetValue(mon, MON_DATA_IS_EGG, NULL)) {
            int level = Pokemon_GetValue(mon, MON_DATA_LEVEL, NULL);
            progress->highest = level > progress->highest ? level : progress->highest;
            sum += level;
            count++;
        }
    }
    progress->average = count != 0 ? sum / count : 0;
    if (GameplayConfig_Get()->expCap != EXP_CAP_NONE) {
        int cap = LevelCap_GetCurrent();
        progress->highest = progress->highest < cap ? progress->highest : cap;
        progress->average = progress->average < cap ? progress->average : cap;
    }
}

static int MakeTeam(FieldSystem *field, int person, u32 roll, TravellerMon *mons, int *partnerSlot)
{
    TravellerProgress progress;
    GetProgress(field, &progress);
    int size = TravellerCast_Team(person, &progress, Mix(roll, 'L') % LEGENDARY_ODDS == 0, mons, partnerSlot);

    for (int i = 0; i < size; i++) {
        mons[i].species = TrainerRandomizer_MapSpecies(0, TravellerCast_Class(person), mons[i].species, mons[i].level);
    }
    return size;
}

// PLATINUM_DEBUG_TRAVELLER_BATTLE=1: everybody who can wants to.
static BOOL IsForced(void)
{
    static int sForced = -1;
    if (sForced < 0) {
        const char *value = getenv("PLATINUM_DEBUG_TRAVELLER_BATTLE");
        sForced = value != NULL && value[0] != '\0' && value[0] != '0';
    }
    return sForced;
}

enum TravellerWish TravellerBattles_Wish(FieldSystem *field, int person, u32 roll)
{
    GameRecords *records = SaveData_GetGameRecords(field->saveData);
    u32 fought = GameRecords_GetRecordValue(records, RECORD_TRAINER_BATTLES_FOUGHT);

    // Fewer battles than before: a save was loaded in which today's haven't happened.
    if (fought < sBattlesFought) {
        memset(sBeatenOn, 0, sizeof(sBeatenOn));
    }
    sBattlesFought = fought;
    if (!PortOptions_TravellerBattles() || person == TRAVELLER_NOBODY) {
        return TRAVELLER_WANTS_NOTHING;
    }
    if (sBeatenOn[person] == Today(field)) {
        return TRAVELLER_HAS_BATTLED;
    }
    // Two against one would be the partner's battle too.
    if (Party_AliveMonsCount(SaveData_GetParty(field->saveData)) == 0 || SystemFlag_CheckHasPartner(SaveData_GetVarsFlags(field->saveData))) {
        return TRAVELLER_WANTS_NOTHING;
    }
    return IsForced() || Mix(roll, 'B') % WISH_ODDS == 0 ? TRAVELLER_WANTS_BATTLE : TRAVELLER_WANTS_NOTHING;
}

u16 TravellerBattles_PartnerSpecies(FieldSystem *field, int person, u32 roll)
{
    TravellerMon mons[MAX_PARTY_SIZE];
    int slot = 0;

    MakeTeam(field, person, roll, mons, &slot);
    return mons[slot].species;
}

u16 TravellerBattles_Prepare(FieldSystem *field, int person, u32 roll, u16 defeatMessage)
{
    sOpponent = (TravellerOpponent) {
        .person = person,
        .roll = roll,
        .defeatMessage = defeatMessage,
        .badges = TrainerInfo_BadgeCount(SaveData_GetTrainerInfo(field->saveData)),
    };
    sOpponent.size = MakeTeam(field, person, roll, sOpponent.mons, NULL);
    return TRAVELLER_TRAINER_ID_START + person;
}

u16 TravellerBattles_Won(FieldSystem *field)
{
    // By badges: up to two, up to five, more
    static const u16 sGifts[][4] = {
        { ITEM_POTION, ITEM_POKE_BALL, ITEM_ORAN_BERRY, ITEM_ANTIDOTE },
        { ITEM_SUPER_POTION, ITEM_GREAT_BALL, ITEM_SITRUS_BERRY, ITEM_REPEL },
        { ITEM_HYPER_POTION, ITEM_ULTRA_BALL, ITEM_SITRUS_BERRY, ITEM_FULL_HEAL },
    };
    u32 roll = Mix(sOpponent.roll, 'G');

    sBeatenOn[sOpponent.person] = Today(field);
    sBattlesFought = GameRecords_GetRecordValue(SaveData_GetGameRecords(field->saveData), RECORD_TRAINER_BATTLES_FOUGHT);
    if (roll % GIFT_ODDS != 0) {
        return ITEM_NONE;
    }
    return sGifts[sOpponent.badges <= 2 ? 0 : sOpponent.badges <= 5 ? 1 : 2][Mix(roll, 'I') % 4];
}

static String *NewText(u16 message, enum HeapID heapID)
{
    MessageLoader *loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_TRAVELLERS, heapID);
    String *text = MessageLoader_GetNewString(loader, message);

    MessageLoader_Free(loader);
    return text;
}

void TravellerBattles_SetName(StringTemplate *names, int index, int person)
{
    String *name = NewText(TravellerCast_Name(person), HEAP_ID_FIELD1);

    StringTemplate_SetString(names, index, name, 0, 1, GAME_LANGUAGE);
    String_Free(name);
}

BOOL TravellerBattles_IsVirtual(int trainerID)
{
    return sOpponent.person != TRAVELLER_NOBODY && trainerID == TRAVELLER_TRAINER_ID_START + sOpponent.person;
}

void TravellerBattles_Load(int trainerID, Trainer *trainer)
{
    BOOL veteran = TravellerCast_IsVeteran(sOpponent.person);

    memset(trainer, 0, sizeof(*trainer));
    trainer->header.monDataType = TRDATATYPE_BASE;
    trainer->header.trainerType = TravellerCast_Class(trainerID - TRAVELLER_TRAINER_ID_START);
    trainer->header.partySize = sOpponent.size;
    trainer->header.battleType = BATTLE_TYPE_SINGLES;
    trainer->header.aiMask = AI_FLAG_BASIC;
    if (veteran || sOpponent.badges >= EVAL_ATTACK_FROM) {
        trainer->header.aiMask |= AI_FLAG_EVAL_ATTACK;
    }
    if (veteran && sOpponent.badges >= EXPERT_FROM) {
        trainer->header.aiMask |= AI_FLAG_EXPERT;
    }
}

void TravellerBattles_LoadParty(void *party)
{
    TrainerMonBase *mons = party;

    for (int i = 0; i < sOpponent.size; i++) {
        mons[i] = (TrainerMonBase) { .level = sOpponent.mons[i].level, .species = sOpponent.mons[i].species };
    }
}

void TravellerBattles_BuildParty(Party *party, enum HeapID heapID)
{
    BOOL veteran = TravellerCast_IsVeteran(sOpponent.person);
    BOOL strongMoves = sOpponent.badges >= (veteran ? VETERAN_STRONG_MOVES_FROM : STRONG_MOVES_FROM);
    int ivs = (veteran ? IV_VETERAN_BASE : IV_BASE) + IV_PER_BADGE * sOpponent.badges;
    // As for the game's own trainers, the personality's low byte sets gender and ability by the trainer's gender.
    u8 genderMod = TrainerClass_Gender(TravellerCast_Class(sOpponent.person)) == GENDER_FEMALE ? 120 : 136;
    Pokemon *mon = Pokemon_New(heapID);

    Party_InitWithCapacity(party, MAX_PARTY_SIZE);
    for (int i = 0; i < sOpponent.size; i++) {
        const TravellerMon *from = &sOpponent.mons[i];
        // It stays the same one when it evolves.
        u32 personality = (Mix(Mix('M', sOpponent.person), from->member) & 0xFFFF00) | genderMod;

        Pokemon_InitWith(mon, from->species, from->level, ivs, TRUE, personality, OTID_NOT_SHINY, 0);
        if (strongMoves) {
            u16 moves[LEARNED_MOVES_MAX];

            TrainerMoves_Pick(from->species, 0, from->level, moves);
            for (int slot = 0; slot < LEARNED_MOVES_MAX && moves[0] != MOVE_NONE; slot++) {
                Pokemon_ResetMoveSlot(mon, moves[slot], slot);
            }
        }
        if (veteran && sOpponent.badges >= ITEM_FROM && i == sOpponent.size - 1) {
            u16 item = ITEM_SITRUS_BERRY;

            Pokemon_SetValue(mon, MON_DATA_HELD_ITEM, &item);
        }
        Party_AddPokemon(party, mon);
    }
    Heap_Free(mon);
}

String *TravellerBattles_NewName(int trainerID, enum HeapID heapID)
{
    return NewText(TravellerCast_Name(trainerID - TRAVELLER_TRAINER_ID_START), heapID);
}

BOOL TravellerBattles_HasMessage(enum TrainerMessageType type)
{
    return type == TRMSG_DEFEAT;
}

void TravellerBattles_LoadMessage(enum TrainerMessageType type, String *string, enum HeapID heapID)
{
    if (!TravellerBattles_HasMessage(type)) {
        String_Clear(string);
        return;
    }
    String *text = NewText(sOpponent.defeatMessage, heapID);

    String_Copy(string, text);
    String_Free(text);
}
